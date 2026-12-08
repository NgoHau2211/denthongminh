#include "DashboardBackend.h"

#include <QDateTime>
#include <QCryptographicHash>
#include <QDebug>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QRandomGenerator>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QTextStream>
#include <QTimer>
#include <QVariant>
#include <mosquitto.h>

#include <chrono>

namespace {

constexpr int kHistoryLimit = 41;

}  // namespace

DashboardBackend::DashboardBackend(QObject* parent)
    : QObject(parent),
      settings_("./config.ini", QSettings::IniFormat) {
  selectedMode_ = QString::fromLatin1("auto");
  deviceId_ = settings_.value(
      "mqtt/device_id", "esp32-light-00000000").toString();
  baseTopic_ = QStringLiteral("smartlight/%1").arg(deviceId_);
  setupDatabase();
  ensureDefaultAdmin();
  loadBaselineHistory();
  baselineTimer_ = new QTimer(this);
  baselineTimer_->setSingleShot(true);
  connect(baselineTimer_, &QTimer::timeout,
          this, &DashboardBackend::finishBaselineCapture);
          
  scanTimer_ = new QTimer(this);
  scanTimer_->setSingleShot(true);
  connect(scanTimer_, &QTimer::timeout, this, [this]() {
      scanActive_ = false;
      setRootProperty("scanActive", false);
      const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
      auto it = discoveredDevicesLastSeenMs_.begin();
      while (it != discoveredDevicesLastSeenMs_.end()) {
        if (nowMs - it.value() > 6000) {
          it = discoveredDevicesLastSeenMs_.erase(it);
        } else {
          ++it;
        }
      }
      refreshDiscoveredDevices();
      setRootProperty(
          "deviceMessage",
          discoveredDevicesLastSeenMs_.isEmpty()
              ? "Quét xong: không tìm thấy thiết bị online"
              : QStringLiteral("Quét xong: tìm thấy %1 thiết bị online")
                    .arg(discoveredDevicesLastSeenMs_.size()));
  });

  scanHeartbeatTimer_ = new QTimer(this);
  scanHeartbeatTimer_->setInterval(1000);
  connect(scanHeartbeatTimer_, &QTimer::timeout, this, [this]() {
      const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
      constexpr qint64 kScanDeviceTimeoutMs = 6000;
      bool changed = false;
      auto it = discoveredDevicesLastSeenMs_.begin();
      while (it != discoveredDevicesLastSeenMs_.end()) {
        if (nowMs - it.value() > kScanDeviceTimeoutMs) {
          it = discoveredDevicesLastSeenMs_.erase(it);
          changed = true;
        } else {
          ++it;
        }
      }
      if (changed) {
        refreshDiscoveredDevices();
      }
      if (scanActive_) {
        setRootProperty(
            "deviceMessage",
            discoveredDevicesLastSeenMs_.isEmpty()
                ? "Đang quét các thiết bị ESP32 online..."
                : QStringLiteral("Đang quét: tìm thấy %1 thiết bị online")
                      .arg(discoveredDevicesLastSeenMs_.size()));
      } else if (changed) {
        setRootProperty(
            "deviceMessage",
            discoveredDevicesLastSeenMs_.isEmpty()
                ? "Tất cả thiết bị đã offline"
                : QStringLiteral("Hiện có %1 thiết bị online")
                      .arg(discoveredDevicesLastSeenMs_.size()));
      }
  });

  deviceWatchdog_ = new QTimer(this);
  deviceWatchdog_->setSingleShot(true);
  deviceWatchdog_->setInterval(6000);
  connect(deviceWatchdog_, &QTimer::timeout, this, [this]() {
    setRootProperty("deviceAvailable", false);
    setRootProperty("radarOnline", false);
    setRootProperty("actionMessage", "Mất kết nối với thiết bị ESP32");
  });

  setupMqtt();
}

DashboardBackend::~DashboardBackend() {
  shuttingDown_.store(true);
  root_.clear();
  if (mqtt_ != nullptr) {
    mosquitto_connect_callback_set(mqtt_, nullptr);
    mosquitto_disconnect_callback_set(mqtt_, nullptr);
    mosquitto_message_callback_set(mqtt_, nullptr);
    mosquitto_disconnect(mqtt_);
    mosquitto_loop_stop(mqtt_, true);
    mosquitto_destroy(mqtt_);
    mqtt_ = nullptr;
  }
  mosquitto_lib_cleanup();
}

void DashboardBackend::attachRoot(QObject* root) {
  root_ = root;
  if (root_ == nullptr) {
    return;
  }

  connect(
      root_,
      SIGNAL(saveSettingsRequested(
          double,double,int,int,bool,int)),
      this,
      SLOT(saveSettings(
          double,double,int,int,bool,int)));
  connect(
      root_,
      SIGNAL(baselineStartRequested(int)),
      this,
      SLOT(startBaseline(int)));
  connect(
      root_,
      SIGNAL(baselineClearRequested()),
      this,
      SLOT(clearBaseline()));
  connect(
      root_,
      SIGNAL(modeRequested(QString)),
      this,
      SLOT(setMode(QString)));
  connect(
      root_,
      SIGNAL(relayRequested(bool)),
      this,
      SLOT(setRelay(bool)));
  connect(
      root_,
      SIGNAL(ldrEnabledRequested(bool)),
      this,
      SLOT(setLdrEnabled(bool)));
  connect(root_, SIGNAL(loginRequested(QString,QString)),
          this, SLOT(login(QString,QString)));
  connect(root_, SIGNAL(registerRequested(QString,QString)),
          this, SLOT(registerAccount(QString,QString)));
  connect(root_, SIGNAL(logoutRequested()), this, SLOT(logout()));
  connect(root_, SIGNAL(addUserRequested(QString,QString)),
          this, SLOT(addUser(QString,QString)));
  connect(root_, SIGNAL(deleteUserRequested(QString)),
          this, SLOT(deleteUser(QString)));
  connect(root_, SIGNAL(adminUserDevicesRequested(QString)),
          this, SLOT(refreshAdminUserDevices(QString)));
  connect(root_, SIGNAL(addDeviceRequested(QString,QString,QString)),
          this, SLOT(addDevice(QString,QString,QString)));
  connect(root_, SIGNAL(updateDeviceRequested(QString,QString,QString,QString)),
          this, SLOT(updateDevice(QString,QString,QString,QString)));
  connect(root_, SIGNAL(deleteDeviceRequested(QString)),
          this, SLOT(deleteDevice(QString)));
  connect(root_, SIGNAL(pairDeviceRequested(QString,QString,QString,QString)),
          this, SLOT(pairDevice(QString,QString,QString,QString)));
  connect(root_, SIGNAL(selectDeviceRequested(QString)),
          this, SLOT(selectDevice(QString)));
  connect(root_, SIGNAL(refreshHistoryRequested(QString)),
          this, SLOT(refreshHistory(QString)));
  connect(root_, SIGNAL(clearHistoryRequested(QString)),
          this, SLOT(clearHistory(QString)));
  connect(root_, SIGNAL(exportHistoryCsvRequested(QString,QString)),
          this, SLOT(exportHistoryCsv(QString,QString)));
  connect(root_, SIGNAL(startDeviceScanRequested()),
          this, SLOT(startDeviceScan()));

  setRootProperty("deviceId", deviceId_);
  setRootProperty("mqttConnected", mqttConnected_);
  setRootProperty("manualMode", false);
  setRootProperty("authenticated", false);
  setRootProperty("discoveredDevices", QVariantList{});
  setRootProperty("currentUsername", QString{});
  setRootProperty("currentRole", QString{});
  if (!baselineHistory_.isEmpty()) {
    setRootProperty("baselineData", baselineHistory_);
  }
}

QString DashboardBackend::passwordHash(
    const QString& password, const QString& salt) {
  const QByteArray input = salt.toUtf8() + ':' + password.toUtf8();
  return QString::fromLatin1(
      QCryptographicHash::hash(input, QCryptographicHash::Sha256).toHex());
}

void DashboardBackend::ensureDefaultAdmin() {
  if (!database_.isOpen()) {
    return;
  }
  const QString salt = QString::number(
      QRandomGenerator::global()->generate64(), 16);
  QSqlQuery insert(database_);
  insert.prepare(
      "INSERT INTO users(username,password_hash,password_salt,role,created_at) "
      "VALUES (?,?,?,?,?) "
      "ON CONFLICT(username) DO UPDATE SET "
      "password_hash=excluded.password_hash," 
      "password_salt=excluded.password_salt,role='admin'");
  insert.addBindValue("admin");
  insert.addBindValue(passwordHash("1234", salt));
  insert.addBindValue(salt);
  insert.addBindValue("admin");
  insert.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!insert.exec()) {
    log("ERROR", "AUTH", insert.lastError().text());
  }
}

void DashboardBackend::registerAccount(
    const QString& username, const QString& password) {
  const QString normalized = username;
  if (normalized.isEmpty() || password.isEmpty()) {
    setRootProperty("authMessage", "Không được để trống tài khoản hoặc mật khẩu");
    return;
  }
  if (!database_.isOpen()) {
    setRootProperty("authMessage", "Database chưa sẵn sàng");
    return;
  }
  QSqlQuery existing(database_);
  existing.prepare(
      "SELECT password_hash,password_salt,role FROM users "
      "WHERE username=? COLLATE NOCASE");
  existing.addBindValue(normalized);
  if (!existing.exec()) {
    setRootProperty("authMessage",
                    QStringLiteral("Lỗi SQL: %1")
                        .arg(existing.lastError().text()));
    return;
  }
  if (existing.next()) {
    setRootProperty("authMessage", "Tên tài khoản đã tồn tại");
    return;
  }
  const QString salt = QString::number(
      QRandomGenerator::global()->generate64(), 16);
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO users(username,password_hash,password_salt,role,created_at) "
      "VALUES (?,?,?,?,?)");
  query.addBindValue(normalized);
  query.addBindValue(passwordHash(password, salt));
  query.addBindValue(salt);
  query.addBindValue("user");
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!query.exec()) {
    setRootProperty("authMessage",
                    QStringLiteral("Không thể tạo tài khoản: %1")
                        .arg(query.lastError().text()));
    return;
  }
  recordAuthEvent(normalized, "registered");
  setRootProperty("authMessage", "Đăng ký thành công");
}

void DashboardBackend::login(
    const QString& username, const QString& password) {
  const QString normalized = username;
  if (normalized.isEmpty() || password.isEmpty()) {
    setRootProperty("authMessage", "Không được để trống tài khoản hoặc mật khẩu");
    return;
  }
  if (!database_.isOpen()) {
    setRootProperty("authMessage", "Database chưa sẵn sàng");
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "SELECT password_hash,password_salt,role FROM users "
      "WHERE username=? COLLATE NOCASE");
  query.addBindValue(normalized);
  const bool defaultAdmin =
      normalized.compare(QStringLiteral("admin"), Qt::CaseInsensitive) == 0 &&
      password == QStringLiteral("1234");
  const bool accountFound = query.exec() && query.next();
  const bool storedPasswordMatches =
      accountFound && query.value(0).toString() ==
          passwordHash(password, query.value(1).toString());
  if (!defaultAdmin && !storedPasswordMatches) {
    recordAuthEvent(normalized, "login_failed");
    setRootProperty("authMessage", "Tài khoản hoặc mật khẩu không đúng");
    return;
  }
  currentUsername_ = defaultAdmin ? QStringLiteral("admin") : normalized;
  currentRole_ = defaultAdmin ? QStringLiteral("admin")
                              : query.value(2).toString();
  QSqlQuery update(database_);
  update.prepare(
      "UPDATE users SET last_login_at=? WHERE username=? COLLATE NOCASE");
  update.addBindValue(QDateTime::currentSecsSinceEpoch());
  update.addBindValue(normalized);
  update.exec();
  recordAuthEvent(normalized, "login_success");
  setRootProperty("currentUsername", currentUsername_);
  setRootProperty("currentRole", currentRole_);
  setRootProperty("authMessage", QString{});
  setRootProperty("authenticated", true);
  if (currentRole_ == "admin") {
    refreshUsers();
  } else {
    setRootProperty("activeDeviceId", QString{});
    setRootProperty("userPage", "devices");
    refreshProducts();
    refreshDevices();
  }
}

void DashboardBackend::logout() {
  if (!currentUsername_.isEmpty()) {
    recordAuthEvent(currentUsername_, "logout");
  }
  currentUsername_.clear();
  currentRole_.clear();
  deviceControlActive_ = false;
  selectedMode_.clear();
  pendingMode_.clear();
  ++modeRequestSerial_;
  if (scanHeartbeatTimer_ != nullptr) {
    scanHeartbeatTimer_->stop();
  }
  discoveredDevicesLastSeenMs_.clear();
  setRootProperty("authenticated", false);
  setRootProperty("currentUsername", QString{});
  setRootProperty("currentRole", QString{});
  setRootProperty("authMessage", QString{});
  setRootProperty("users", QVariantList{});
  setRootProperty("devices", QVariantList{});
  setRootProperty("products", QVariantList{});
  setRootProperty("discoveredDevices", QVariantList{});
  setRootProperty("activeDeviceId", QString{});
  setRootProperty("manualMode", false);
}

void DashboardBackend::addUser(
    const QString& username, const QString& password) {
  const QString normalized = username;
  if (currentRole_ != "admin") {
    setRootProperty("adminMessage", "Bạn không có quyền quản trị");
    return;
  }
  if (normalized.isEmpty() || password.isEmpty()) {
    setRootProperty("adminMessage", "Không được để trống tài khoản hoặc mật khẩu");
    return;
  }
  const QString salt = QString::number(
      QRandomGenerator::global()->generate64(), 16);
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO users(username,password_hash,password_salt,role,created_at) "
      "VALUES (?,?,?,?,?)");
  query.addBindValue(normalized);
  query.addBindValue(passwordHash(password, salt));
  query.addBindValue(salt);
  query.addBindValue("user");
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!query.exec()) {
    setRootProperty("adminMessage",
                    query.lastError().nativeErrorCode() == "2067"
                        ? "Tên tài khoản đã tồn tại"
                        : query.lastError().text());
    return;
  }
  recordAuthEvent(currentUsername_,
                  QStringLiteral("user_created:%1").arg(normalized));
  setRootProperty("adminMessage",
                  QStringLiteral("Đã thêm tài khoản %1").arg(normalized));
  refreshUsers();
}

void DashboardBackend::refreshDevices() {
  QVariantList devices;
  if (currentRole_ == "user") {
    QSqlQuery query(database_);
    query.prepare(
        "SELECT name,device_id,location,product_code FROM devices "
        "WHERE owner_username=? COLLATE NOCASE ORDER BY name COLLATE NOCASE");
    query.addBindValue(currentUsername_);
    if (query.exec()) {
      while (query.next()) {
        QVariantMap device;
        device.insert("name", query.value(0));
        device.insert("deviceId", query.value(1));
        device.insert("location", query.value(2));
        device.insert("productCode", query.value(3));
        devices.append(device);
      }
    }
  }
  setRootProperty("devices", devices);
}

void DashboardBackend::refreshAdminUserDevices(const QString& username) {
  QVariantList devices;
  if (currentRole_ != "admin") {
    setRootProperty("adminUserDevices", devices);
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "SELECT name,device_id,location,product_code,created_at "
      "FROM devices WHERE owner_username=? COLLATE NOCASE "
      "ORDER BY name COLLATE NOCASE");
  query.addBindValue(username);
  if (query.exec()) {
    while (query.next()) {
      QVariantMap device;
      device.insert("name", query.value(0));
      device.insert("deviceId", query.value(1));
      device.insert("location", query.value(2));
      device.insert("productCode", query.value(3));
      device.insert("createdAt", query.value(4));
      devices.append(device);
    }
  }
  setRootProperty("adminSelectedUser", username);
  setRootProperty("adminUserDevices", devices);
}

void DashboardBackend::refreshProducts() {
  QVariantList products;
  QSqlQuery query(database_);
  if (query.exec(
          "SELECT product_code,name,description FROM products "
          "WHERE enabled=1 ORDER BY name")) {
    while (query.next()) {
      QVariantMap product;
      product.insert("productCode", query.value(0));
      product.insert("name", query.value(1));
      product.insert("description", query.value(2));
      products.append(product);
    }
  }
  setRootProperty("products", products);
}

void DashboardBackend::refreshDiscoveredDevices() {
  QVariantList devices;
  QStringList sortedIds = discoveredDevicesLastSeenMs_.keys();
  sortedIds.sort(Qt::CaseInsensitive);
  for (const QString& id : sortedIds) {
    devices.append(id);
  }
  setRootProperty("discoveredDevices", devices);
}

void DashboardBackend::pairDevice(
    const QString& productCode, const QString& deviceId,
    const QString& name, const QString& location) {
  if (currentRole_ != "user") {
    setRootProperty("deviceMessage", "Chỉ user được liên kết thiết bị");
    return;
  }
  const QString cleanId = deviceId.trimmed();
  if (cleanId.isEmpty()) {
    setRootProperty("deviceMessage", "Vui lòng nhập mã ESP");
    return;
  }
  QSqlQuery product(database_);
  product.prepare(
      "SELECT name FROM products WHERE product_code=? AND enabled=1");
  product.addBindValue(productCode);
  if (!product.exec() || !product.next()) {
    setRootProperty("deviceMessage", "Sản phẩm không hợp lệ");
    return;
  }
  const QString displayName = name.trimmed().isEmpty()
      ? product.value(0).toString() : name.trimmed();
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO devices(owner_username,device_id,name,location,"
      "created_at,updated_at,product_code) VALUES (?,?,?,?,?,?,?)");
  query.addBindValue(currentUsername_);
  query.addBindValue(cleanId);
  query.addBindValue(displayName);
  query.addBindValue(location.trimmed());
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(productCode);
  if (!query.exec()) {
    setRootProperty("deviceMessage", "Mã ESP đã được liên kết");
    return;
  }
  setRootProperty("deviceMessage", "Liên kết thiết bị thành công");
  refreshDevices();
}

void DashboardBackend::selectDevice(const QString& selectedDeviceId) {
  if (currentRole_ != "user") {
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "SELECT device_id FROM devices WHERE device_id=? "
      "AND owner_username=? COLLATE NOCASE");
  query.addBindValue(selectedDeviceId);
  query.addBindValue(currentUsername_);
  if (!query.exec() || !query.next()) {
    setRootProperty("deviceMessage", "Thiết bị không thuộc tài khoản này");
    return;
  }
  deviceId_ = query.value(0).toString();
  deviceControlActive_ = true;
  baseTopic_ = QStringLiteral("smartlight/%1").arg(deviceId_);
  brightnessHistory_.clear();
  movingHistory_.clear();
  stationaryHistory_.clear();
  currentRadarHistory_.clear();
  timeHistory_.clear();
  baselineHistory_.clear();
  baselineCapture_.clear();
  seenStatus_ = false;
  detectedPresence_ = false;
  presenceAboveReports_ = 0;
  presenceBelowReports_ = 0;
  loadBaselineHistory();
  setRootProperty("deviceId", deviceId_);
  setRootProperty("activeDeviceId", deviceId_);
  setRootProperty("deviceAvailable", false);
  deviceWatchdog_->start();
  setRootProperty("brightnessData", QVariantList{});
  setRootProperty("movingData", QVariantList{});
  setRootProperty("stationaryData", QVariantList{});
  setRootProperty("currentRadarData", QVariantList{});
  setRootProperty("timeLabels", QVariantList{});
  setRootProperty("baselineData", baselineHistory_);
  setRootProperty("baselineReady", !baselineHistory_.isEmpty());
  setRootProperty("chartRevision", ++chartRevision_);
  setRootProperty(
      "actionMessage",
      baselineHistory_.isEmpty()
          ? "Vui lòng thu phòng trống cho thiết bị này"
          : "Đã tải dữ liệu nền của thiết bị");
  if (mqttConnected_ && mqtt_ != nullptr) {
    const QStringList suffixes{"/status", "/ack", "/availability"};
    for (const QString& suffix : suffixes) {
      const QByteArray topic = (baseTopic_ + suffix).toUtf8();
      mosquitto_subscribe(mqtt_, nullptr, topic.constData(), 1);
    }
  }
  selectedMode_ = loadDeviceMode(deviceId_);
  if (selectedMode_.isEmpty()) {
    selectedMode_ = QStringLiteral("auto");
    saveDeviceMode(selectedMode_);
  }
  pendingMode_.clear();
  ++modeRequestSerial_;
  setRootProperty("manualMode", selectedMode_ == "manual");
  if (!selectedMode_.isEmpty()) {
    modeSyncDeadlineMs_ = QDateTime::currentMSecsSinceEpoch() + 3000;
    publishCommand({
        {"command_id", commandId()},
        {"mode", "manual"}});
  }
}

void DashboardBackend::addDevice(
    const QString& name, const QString& deviceId, const QString& location) {
  const QString cleanName = name.trimmed();
  const QString cleanId = deviceId.trimmed();
  if (currentRole_ != "user") {
    setRootProperty("deviceMessage", "Chỉ tài khoản user được quản lý thiết bị");
    return;
  }
  if (cleanName.isEmpty() || cleanId.size() < 3) {
    setRootProperty("deviceMessage", "Nhập tên và mã thiết bị hợp lệ");
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO devices(owner_username,device_id,name,location,created_at,updated_at) "
      "VALUES (?,?,?,?,?,?)");
  query.addBindValue(currentUsername_);
  query.addBindValue(cleanId);
  query.addBindValue(cleanName);
  query.addBindValue(location.trimmed());
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!query.exec()) {
    setRootProperty("deviceMessage", "Mã thiết bị đã tồn tại");
    return;
  }
  setRootProperty("deviceMessage", "Đã thêm thiết bị");
  refreshDevices();
}

void DashboardBackend::updateDevice(
    const QString& originalDeviceId, const QString& name,
    const QString& deviceId, const QString& location) {
  if (currentRole_ != "user" || name.trimmed().isEmpty() ||
      deviceId.trimmed().size() < 3) {
    setRootProperty("deviceMessage", "Thông tin thiết bị không hợp lệ");
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "UPDATE devices SET name=?,device_id=?,location=?,updated_at=? "
      "WHERE device_id=? COLLATE NOCASE AND owner_username=? COLLATE NOCASE");
  query.addBindValue(name.trimmed());
  query.addBindValue(deviceId.trimmed());
  query.addBindValue(location.trimmed());
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(originalDeviceId);
  query.addBindValue(currentUsername_);
  if (!query.exec() || query.numRowsAffected() != 1) {
    setRootProperty("deviceMessage", "Không thể cập nhật thiết bị");
    return;
  }
  setRootProperty("deviceMessage", "Đã cập nhật thiết bị");
  refreshDevices();
}

void DashboardBackend::deleteDevice(const QString& deviceId) {
  if (currentRole_ != "user") {
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "DELETE FROM devices WHERE device_id=? COLLATE NOCASE "
      "AND owner_username=? COLLATE NOCASE");
  query.addBindValue(deviceId);
  query.addBindValue(currentUsername_);
  if (!query.exec() || query.numRowsAffected() != 1) {
    setRootProperty("deviceMessage", "Không thể xóa thiết bị");
    return;
  }
  setRootProperty("deviceMessage", "Đã xóa thiết bị");
  refreshDevices();
}

void DashboardBackend::deleteUser(const QString& username) {
  if (currentRole_ != "admin") {
    setRootProperty("adminMessage", "Bạn không có quyền quản trị");
    return;
  }
  QSqlQuery query(database_);
  query.prepare("DELETE FROM users WHERE username=? COLLATE NOCASE AND role='user'");
  query.addBindValue(username);
  if (!query.exec() || query.numRowsAffected() != 1) {
    setRootProperty("adminMessage", "Không thể xóa tài khoản này");
    return;
  }
  recordAuthEvent(currentUsername_,
                  QStringLiteral("user_deleted:%1").arg(username));
  setRootProperty("adminMessage",
                  QStringLiteral("Đã xóa tài khoản %1").arg(username));
  refreshUsers();
}

void DashboardBackend::refreshUsers() {
  QVariantList users;
  QSqlQuery query(database_);
  if (query.exec(
          "SELECT username,role,created_at,last_login_at FROM users "
          "ORDER BY role,username COLLATE NOCASE")) {
    while (query.next()) {
      QVariantMap user;
      user.insert("username", query.value(0));
      user.insert("role", query.value(1));
      user.insert("createdAt", query.value(2));
      user.insert("lastLoginAt", query.value(3));
      users.append(user);
    }
  }
  setRootProperty("users", users);
}

void DashboardBackend::recordAuthEvent(
    const QString& username, const QString& event) {
  if (!database_.isOpen()) {
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO auth_events(username,event,timestamp) VALUES (?,?,?)");
  query.addBindValue(username);
  query.addBindValue(event);
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.exec();
  QString description = event;
  if (event == "login_success") description = "Đăng nhập thành công";
  else if (event == "login_failed") description = "Đăng nhập thất bại";
  else if (event == "logout") description = "Đăng xuất";
  else if (event == "registered") description = "Đăng ký tài khoản";
  recordActivity("Tài khoản", description,
                 QStringLiteral(""), QStringLiteral(""));
}

void DashboardBackend::recordActivity(
    const QString& eventType, const QString& description,
    const QString& mode, const QString& deviceId) {
  if (!database_.isOpen()) return;
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO activity_events "
      "(device_id,username,timestamp,event_type,description,mode) "
      "VALUES (?,?,?,?,?,?)");
  query.addBindValue(deviceId.isNull() ? deviceId_ : deviceId);
  query.addBindValue(currentUsername_.isNull()
                         ? QStringLiteral("") : currentUsername_);
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(eventType);
  query.addBindValue(description);
  query.addBindValue(mode.isNull() ? QStringLiteral("") : mode);
  if (!query.exec()) log("ERROR", "SQL", query.lastError().text());
}

void DashboardBackend::saveDeviceMode(const QString& mode) {
  if (!database_.isOpen() || deviceId_.isEmpty() ||
      (mode != "manual" && mode != "auto")) return;
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO settings(key,value,updated_at) VALUES (?,?,?) "
      "ON CONFLICT(key) DO UPDATE SET value=excluded.value," 
      "updated_at=excluded.updated_at");
  query.addBindValue(QStringLiteral("device_mode/%1").arg(deviceId_));
  query.addBindValue(mode);
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!query.exec()) log("ERROR", "SQL", query.lastError().text());
}

QString DashboardBackend::loadDeviceMode(const QString& deviceId) const {
  if (!database_.isOpen() || deviceId.isEmpty()) return {};
  QSqlQuery query(database_);
  query.prepare("SELECT value FROM settings WHERE key=?");
  query.addBindValue(QStringLiteral("device_mode/%1").arg(deviceId));
  if (!query.exec() || !query.next()) return {};
  const QString mode = query.value(0).toString();
  return mode == "manual" || mode == "auto" ? mode : QString{};
}

void DashboardBackend::saveSettings(
    double lightLow,
    double lightHigh,
    int radarThreshold,
    int maxGate,
    bool ldrEnabled,
    int delaySeconds) {
  QJsonObject command{
      {"command_id", commandId()},
      {"light_low", lightLow},
      {"light_high", lightHigh},
      {"radar_threshold", radarThreshold},
      {"max_gate", maxGate},
      {"ldr_enabled", ldrEnabled},
      {"delay_seconds", delaySeconds}};
  publishCommand(command);
}

void DashboardBackend::startBaseline(int seconds) {
  baselineCapture_.clear();
  baselineSessionActive_ = true;
  suppressDeviceCollecting_ = false;
  setRootProperty("baselineCollecting", true);
  setRootProperty(
      "actionMessage",
      "Đang thu phòng trống...");
  publishCommand({
      {"command_id", commandId()},
      {"baseline", "start"},
      {"seconds", seconds}});
  baselineTimer_->start(qMax(1, seconds) * 1000);
}

void DashboardBackend::finishBaselineCapture() {
  if (!baselineSessionActive_) {
    return;
  }
  baselineSessionActive_ = false;
  suppressDeviceCollecting_ = true;
  baselineWasCollecting_ = false;
  if (baselineCapture_.isEmpty()) {
    baselineCapture_ = currentRadarHistory_;
  }
  if (!baselineCapture_.isEmpty()) {
    baselineHistory_ = baselineCapture_;
    while (baselineHistory_.size() < kHistoryLimit) {
      baselineHistory_.prepend(baselineHistory_.first());
    }
    saveBaselineHistory();
    setRootProperty("baselineData", baselineHistory_);
    setRootProperty("chartRevision", ++chartRevision_);
    setRootProperty("actionMessage", "Thu phòng trống hoàn tất");
  } else {
    setRootProperty(
        "actionMessage", "Không có dữ liệu radar để tạo đường nền");
  }
  setRootProperty("baselineSecondsRemaining", 0);
  setRootProperty("baselineCollecting", false);
}

void DashboardBackend::clearBaseline() {
  baselineTimer_->stop();
  baselineSessionActive_ = false;
  suppressDeviceCollecting_ = true;
  baselineWasCollecting_ = false;
  baselineHistory_.clear();
  baselineCapture_.clear();
  saveBaselineHistory();
  setRootProperty("baselineData", QVariantList{});
  setRootProperty("baselineReady", false);
  setRootProperty("baselineCollecting", false);
  setRootProperty("baselineSecondsRemaining", 0);
  setRootProperty("chartRevision", ++chartRevision_);
  setRootProperty("actionMessage", "Đã xóa đường nền");
  publishCommand({
      {"command_id", commandId()},
      {"baseline", "clear"}});
}

void DashboardBackend::setMode(const QString& mode) {
  if (mode != "manual" && mode != "auto") {
    return;
  }
  selectedMode_ = mode;
  saveDeviceMode(mode);
  modeSyncDeadlineMs_ = QDateTime::currentMSecsSinceEpoch() + 3000;
  pendingMode_.clear();
  ++modeRequestSerial_;
  setRootProperty("manualMode", mode == "manual");
  setRootProperty(
      "actionMessage",
      mode == "manual"
          ? "Đang chuyển sang thủ công..."
          : "Đã bật tự động do Raspberry Pi điều khiển");
  recordActivity("Chế độ",
                 mode == "manual" ? "Chuyển sang THỦ CÔNG"
                                  : "Chuyển sang TỰ ĐỘNG",
                 mode);
  publishCommand({
      {"command_id", commandId()},
      // Chế độ auto được Raspberry Pi tính toán. ESP32 luôn ở manual
      // để chấp nhận lệnh relay do Pi gửi xuống.
      {"mode", "manual"}});
}

void DashboardBackend::setRelay(bool enabled) {
  // Gửi mode và relay trong cùng một lệnh để ESP32 không kịp áp dụng lại
  // thuật toán tự động giữa hai gói MQTT riêng biệt.
  selectedMode_ = QStringLiteral("manual");
  saveDeviceMode(selectedMode_);
  modeSyncDeadlineMs_ = QDateTime::currentMSecsSinceEpoch() + 3000;
  setRootProperty("manualMode", true);
  setRootProperty("lampOn", enabled);
  QString relayMessage = enabled
      ? QString::fromLatin1("Đã gửi lệnh BẬT tới ")
      : QString::fromLatin1("Đã gửi lệnh TẮT tới ");
  relayMessage.append(baseTopic_);
  setRootProperty(
      "actionMessage",
      relayMessage);
  recordActivity("Đèn",
                 enabled ? "Bật đèn" : "Tắt đèn",
                 selectedMode_);
  publishCommand({
      {"command_id", commandId()},
      {"mode", "manual"},
      {"relay", enabled ? "on" : "off"}});
}

void DashboardBackend::setLdrEnabled(bool enabled) {
  setRootProperty(
      "actionMessage",
      enabled
          ? "Đang bật cảm biến ánh sáng..."
          : "Đang tắt cảm biến ánh sáng...");
  publishCommand({
      {"command_id", commandId()},
      {"ldr_enabled", enabled}});
}

void DashboardBackend::setupDatabase() {
  const QString driver =
      settings_.value("database/driver", "QSQLITE").toString();
  database_ = QSqlDatabase::addDatabase(driver);
  database_.setDatabaseName(
      settings_.value("database/name", "smartlight.db").toString());

  if (driver != "QSQLITE") {
    database_.setHostName(
        settings_.value("database/host").toString());
    database_.setPort(
        settings_.value("database/port", 3306).toInt());
    database_.setUserName(
        settings_.value("database/username").toString());
    database_.setPassword(
        settings_.value("database/password").toString());
  }

  if (!database_.open()) {
    log("ERROR", "SQL", database_.lastError().text());
    return;
  }

  QFile schema("database/schema.sql");
  if (!schema.open(QIODevice::ReadOnly | QIODevice::Text)) {
    schema.setFileName("../database/schema.sql");
    schema.open(QIODevice::ReadOnly | QIODevice::Text);
  }
  if (!schema.isOpen()) {
    log("ERROR", "SQL", "Không mở được database/schema.sql");
    return;
  }

  const QString sql = QTextStream(&schema).readAll();
  for (const QString& statement :
       sql.split(';', Qt::SkipEmptyParts)) {
    const QString queryText = statement.trimmed();
    if (queryText.isEmpty()) {
      continue;
    }
    QSqlQuery query(database_);
    if (!query.exec(queryText)) {
      log("ERROR", "SQL", query.lastError().text());
    }
  }
  if (driver == "QSQLITE") {
    QSqlQuery migration(database_);
    migration.exec(
        "ALTER TABLE devices ADD COLUMN product_code TEXT NOT NULL "
        "DEFAULT 'ESP32_SMARTLIGHT'");
  }
}

void DashboardBackend::setupMqtt() {
  mosquitto_lib_init();
  const QByteArray clientId = QStringLiteral("smartlight-pi-qml-%1-%2")
      .arg(deviceId_)
      .arg(QString::number(QCoreApplication::applicationPid()))
      .toUtf8();
  mqtt_ = mosquitto_new(clientId.constData(), false, this);
  if (mqtt_ == nullptr) {
    log("ERROR", "MQTT", "Không tạo được MQTT client");
    return;
  }

  mosquitto_connect_callback_set(
      mqtt_, mqttConnectCallback);
  mosquitto_disconnect_callback_set(
      mqtt_, mqttDisconnectCallback);
  mosquitto_message_callback_set(
      mqtt_, mqttMessageCallback);
  mosquitto_reconnect_delay_set(mqtt_, 2, 30, true);

  const QByteArray username =
      settings_.value("mqtt/username").toString().toUtf8();
  const QByteArray password =
      settings_.value("mqtt/password").toString().toUtf8();
  if (!username.isEmpty()) {
    mosquitto_username_pw_set(
        mqtt_, username.constData(), password.constData());
  }

  const QByteArray host =
      settings_.value("mqtt/host", "192.168.137.206").toString().toUtf8();
  const int port = settings_.value("mqtt/port", 1883).toInt();
  const int connectResult =
      mosquitto_connect_async(mqtt_, host.constData(), port, 30);
  if (connectResult != MOSQ_ERR_SUCCESS) {
    log(
        "ERROR", "MQTT",
        QString::fromUtf8(mosquitto_strerror(connectResult)));
    return;
  }

  const int loopResult = mosquitto_loop_start(mqtt_);
  if (loopResult != MOSQ_ERR_SUCCESS) {
    log(
        "ERROR", "MQTT",
        QString::fromUtf8(mosquitto_strerror(loopResult)));
  }
}

void DashboardBackend::mqttConnectCallback(
    mosquitto*, void* userData, int result) {
  auto* self = static_cast<DashboardBackend*>(userData);
  if (self == nullptr || self->shuttingDown_.load()) return;
  QMetaObject::invokeMethod(
      self,
      [self, result] { self->handleMqttConnected(result); },
      Qt::QueuedConnection);
}

void DashboardBackend::mqttDisconnectCallback(
    mosquitto*, void* userData, int result) {
  auto* self = static_cast<DashboardBackend*>(userData);
  if (self == nullptr || self->shuttingDown_.load()) return;
  QMetaObject::invokeMethod(
      self,
      [self, result] {
        self->handleMqttDisconnected(result);
      },
      Qt::QueuedConnection);
}

void DashboardBackend::mqttMessageCallback(
    mosquitto*, void* userData,
    const mosquitto_message* message) {
  auto* self = static_cast<DashboardBackend*>(userData);
  if (self == nullptr || self->shuttingDown_.load() || message == nullptr ||
      message->topic == nullptr || message->payloadlen < 0) return;
  constexpr int kMaximumMqttPayload = 64 * 1024;
  if (message->payloadlen > kMaximumMqttPayload) return;
  const QString topic = QString::fromUtf8(message->topic);
  const bool isScanActive = self->scanActive_ || !self->discoveredDevicesLastSeenMs_.isEmpty();
  const bool statusMessage =
      topic.endsWith(QString::fromLatin1("/status"));
  if (statusMessage && !isScanActive) {
    const qint64 nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const qint64 previousMs = self->lastStatusQueuedMs_.load();
    if (nowMs - previousMs < 250 ||
        self->statusMessageQueued_.exchange(true)) {
      return;
    }
    self->lastStatusQueuedMs_.store(nowMs);
  }
  const QByteArray payload(
      static_cast<const char*>(message->payload),
      message->payloadlen);
  const bool retain = message->retain;
  QMetaObject::invokeMethod(
      self,
      [self, topic, payload, statusMessage, isScanActive, retain] {
        if (self->shuttingDown_.load()) return;
        self->handleMqttMessage(topic, payload, retain);
        if (statusMessage && !isScanActive) {
          self->statusMessageQueued_.store(false);
        }
      },
      Qt::QueuedConnection);
}

void DashboardBackend::handleMqttConnected(int result) {
  if (result != MOSQ_ERR_SUCCESS) {
    mqttConnected_ = false;
    setRootProperty("mqttConnected", false);
    log(
        "ERROR", "MQTT",
        QString::fromUtf8(mosquitto_connack_string(result)));
    return;
  }

  mqttConnected_ = true;
  setRootProperty("mqttConnected", true);
  const QStringList suffixes{
      "/status", "/ack", "/availability"};
  for (const QString& suffix : suffixes) {
    const QByteArray topic =
        (baseTopic_ + suffix).toUtf8();
    mosquitto_subscribe(
        mqtt_, nullptr, topic.constData(), 1);
  }
  log("INFO", "MQTT", "Đã kết nối broker");
}

void DashboardBackend::handleMqttDisconnected(int result) {
  mqttConnected_ = false;
  setRootProperty("mqttConnected", false);
  setRootProperty("deviceAvailable", false);
  if (deviceWatchdog_ != nullptr) deviceWatchdog_->stop();
  if (result != MOSQ_ERR_SUCCESS) {
    log(
        "WARN", "MQTT",
        QString::fromUtf8(mosquitto_strerror(result)));
  }
}

void DashboardBackend::handleMqttMessage(
    const QString& topic,
    const QByteArray& payload,
    bool retain) {
  if (topic.endsWith(QString::fromLatin1("/status"))) {
    if (retain) {
      return;
    }
    const QStringList topicParts = topic.split('/');
    if (topicParts.size() >= 3 && topicParts.at(0) == "smartlight") {
      const QString incomingId = topicParts.at(1);
      const bool validId = incomingId.startsWith("esp32-light-") &&
          incomingId.size() > 12 && incomingId.size() <= 64;
      if (validId) {
        const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
        const bool wasPresent = discoveredDevicesLastSeenMs_.contains(incomingId);
        discoveredDevicesLastSeenMs_[incomingId] = nowMs;
        if (!wasPresent) {
          refreshDiscoveredDevices();
          if (scanActive_) {
            setRootProperty("deviceMessage",
                QStringLiteral("Đang quét: tìm thấy %1 thiết bị online")
                    .arg(discoveredDevicesLastSeenMs_.size()));
          }
        }
      }
      
      // Bỏ qua nếu đây không phải là thiết bị đang được điều khiển chính
      if (incomingId != deviceId_ && !deviceId_.isEmpty()) {
          return;
      }
      
      // Nếu là thiết bị chính, cập nhật thông số UI
      baseTopic_ = topic.left(topic.size() - 7);
      deviceId_ = incomingId;
      setRootProperty("deviceId", deviceId_);
      if (!retain) {
        setRootProperty("deviceAvailable", true);
        deviceWatchdog_->start();
      }
    }
    
    const QJsonDocument document =
        QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
      log("WARN", "MQTT", "Status JSON không hợp lệ");
      return;
    }
    applyStatus(document.object(), payload);
    return;
  }

  if (topic.endsWith(QString::fromLatin1("/ack"))) {
    const QJsonObject object =
        QJsonDocument::fromJson(payload).object();
    const bool ok = object.value("ok").toBool();
    const QString message =
        object.value("message").toString();
    QString displayMessage = message;
    if (message == "Applied") {
      displayMessage = "Đã áp dụng lệnh";
    } else if (message == "Baseline started") {
      displayMessage = "Đã bắt đầu thu phòng trống";
    } else if (message == "Baseline cleared") {
      displayMessage = "Đã xóa đường nền";
    } else if (
        message == "Room is not empty or radar is offline") {
      displayMessage = "Thu nền lỗi: phòng chưa trống";
    } else if (message == "Radar rejected range configuration") {
      displayMessage = "Radar không nhận cấu hình phạm vi";
    }
    setRootProperty("actionMessage", displayMessage);
    log(ok ? "INFO" : "ERROR", "ESP32", message);
    return;
  }

  if (topic.endsWith("/availability")) {
    const bool online = payload.trimmed() == "online";
    const QStringList parts = topic.split('/');
    if (parts.size() == 3 && parts.at(0) == "smartlight") {
      const QString discoveredId = parts.at(1);
      if (discoveredId == deviceId_) {
        setRootProperty("deviceAvailable", online);
        if (online) deviceWatchdog_->start();
        else deviceWatchdog_->stop();
      }
      const bool validId = discoveredId.startsWith("esp32-light-") &&
          discoveredId.size() > 12 && discoveredId.size() <= 64;
      if (validId && !online) {
        // Nhận bản tin offline -> loại bỏ ngay khỏi danh sách online
        if (discoveredDevicesLastSeenMs_.remove(discoveredId) > 0) {
          refreshDiscoveredDevices();
          if (scanActive_) {
            setRootProperty("deviceMessage",
                discoveredDevicesLastSeenMs_.isEmpty()
                    ? "Đang quét: chưa thấy thiết bị nào..."
                    : QStringLiteral("Đang quét: tìm thấy %1 thiết bị online")
                          .arg(discoveredDevicesLastSeenMs_.size()));
          } else {
            setRootProperty("deviceMessage",
                discoveredDevicesLastSeenMs_.isEmpty()
                    ? "Tất cả thiết bị đã offline"
                    : QStringLiteral("Hiện có %1 thiết bị online")
                          .arg(discoveredDevicesLastSeenMs_.size()));
          }
        }
      }
    }
    return;
  }
}

void DashboardBackend::applyStatus(
    const QJsonObject& data,
    const QByteArray& payload) {
  const double brightness =
      data.value("brightness_pct").toDouble();
  const int movingEnergy =
      data.value("moving_energy").toInt();
  const int stationaryEnergy =
      data.value("static_energy").toInt();
  const int movingChartEnergy =
      maxArrayValue(data, "moving_gates", 2);
  const double stationaryChartEnergy =
      averageArrayValue(data, "stationary_gates", 2);
  const bool lamp = data.value("lamp").toBool();
  const bool ldrEnabled = data.value("ldr_enabled").toBool();
  const double lightLow = data.value("light_low").toDouble();
  const int delaySeconds = qMax(0, data.value("delay_seconds").toInt());
  const bool deviceCollecting =
      data.value("baseline_collecting").toBool();
  if (!deviceCollecting) {
    suppressDeviceCollecting_ = false;
  }
  const bool collecting = baselineSessionActive_ ||
      (deviceCollecting && !suppressDeviceCollecting_);
  const bool baselineReady =
      data.value("baseline_ready").toBool();
  const QString baselineMessage =
      data.value("baseline_message").toString();

  appendLimited(brightnessHistory_, brightness);
  appendLimited(
      movingHistory_,
      movingChartEnergy > 0 ? movingChartEnergy : movingEnergy);
  appendLimited(
      stationaryHistory_,
      stationaryChartEnergy > 0
          ? stationaryChartEnergy : stationaryEnergy);
  appendLimited(
      currentRadarHistory_,
      stationaryChartEnergy > 0
          ? stationaryChartEnergy : stationaryEnergy);

  if (collecting) {
    appendLimited(
        baselineCapture_,
        stationaryChartEnergy > 0
            ? stationaryChartEnergy : stationaryEnergy,
        kHistoryLimit);
  }
  const bool baselineJustCompleted =
      baselineWasCollecting_ &&
      !collecting &&
      baselineReady &&
      baselineMessage.startsWith("Da thu ") &&
      !baselineCapture_.isEmpty();
  if (baselineWasCollecting_ && !collecting) {
    setRootProperty("baselineSecondsRemaining", 0);
  }
  if (baselineJustCompleted) {
    baselineHistory_ = baselineCapture_;
    while (baselineHistory_.size() < kHistoryLimit) {
      baselineHistory_.prepend(baselineHistory_.first());
    }
    saveBaselineHistory();
    setRootProperty(
        "actionMessage", "Thu phòng trống hoàn tất");
  } else if (
      baselineWasCollecting_ && !collecting &&
      !baselineMessage.startsWith("Da thu ")) {
    setRootProperty(
        "actionMessage",
        baselineMessage.startsWith("Da huy")
            ? "Thu nền bị hủy: phát hiện có người"
            : "Thu nền chưa hoàn tất");
  }
  baselineWasCollecting_ = collecting;

  if (collecting && !baselineCapture_.isEmpty()) {
    setRootProperty("baselineData", baselineCapture_);
  } else if (baselineHistory_.isEmpty()) {
    const double baselineLevel =
        averageArrayValue(
            data, "baseline_stationary_gates", 2);
    QVariantList fallback;
    for (int i = 0; i < currentRadarHistory_.size(); ++i) {
      fallback.append(baselineLevel);
    }
    setRootProperty("baselineData", fallback);
  } else {
    setRootProperty("baselineData", baselineHistory_);
  }

  const double currentRadarLevel = stationaryChartEnergy > 0
      ? stationaryChartEnergy
      : stationaryEnergy;
  double baselineLevel = averageArrayValue(
      data, "baseline_stationary_gates", 2);
  if (!baselineHistory_.isEmpty()) {
    baselineLevel = baselineHistory_.constLast().toDouble();
  }
  const int radarThreshold = qMax(
      1, data.value("radar_threshold").toInt());
  const double presenceMargin = qMax(2.0, radarThreshold * 0.25);
  const bool hasBaseline = baselineReady || !baselineHistory_.isEmpty();
  const bool crossedBaseline = hasBaseline &&
      currentRadarLevel > baselineLevel + presenceMargin;
  if (crossedBaseline) {
    ++presenceAboveReports_;
    presenceBelowReports_ = 0;
    if (presenceAboveReports_ >= 2) {
      detectedPresence_ = true;
    }
  } else {
    presenceAboveReports_ = 0;
    ++presenceBelowReports_;
    if (presenceBelowReports_ >= 2) {
      detectedPresence_ = false;
    }
  }
  // Khi chưa thu đường nền, dùng trực tiếp kết quả presence của ESP32.
  // Khi đã có đường nền mới dùng phép so sánh năng lượng chi tiết của Pi.
  const bool presence = hasBaseline
      ? detectedPresence_
      : data.value("presence").toBool();

  qint64 timestamp =
      data.value("ts").toVariant().toLongLong();
  if (timestamp <= 0) {
    timestamp = QDateTime::currentSecsSinceEpoch();
  }
  const QString timeText =
      QDateTime::fromSecsSinceEpoch(timestamp, Qt::LocalTime, 0)
          .toString("dd/MM/yyyy HH:mm:ss");
  appendLimited(
      timeHistory_,
      QDateTime::fromSecsSinceEpoch(timestamp, Qt::LocalTime, 0)
          .toString("HH:mm:ss"));

  setRootProperty("brightnessPct", brightness);
  setRootProperty(
      "presenceDetected",
      presence);
  setRootProperty("lampOn", lamp);
  // data.mode là chế độ chấp hành của firmware, không phải chế độ logic UI.
  // Ở cả auto-Pi và thủ công, firmware đều phải ở manual để nhận relay.

  if (deviceControlActive_ && currentRole_ == "user" &&
      selectedMode_ == "auto") {
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const bool lightAllowsActivation = !ldrEnabled || brightness < lightLow;
    if (presence && lightAllowsActivation) {
      lastAutoPresenceAt_ = now;
    }
    const bool withinOffDelay = lastAutoPresenceAt_ > 0 &&
        now - lastAutoPresenceAt_ < delaySeconds;
    const bool desiredLamp = lightAllowsActivation &&
        (presence || withinOffDelay);
    if (desiredLamp != lamp && now - lastAutoCommandAt_ >= 2) {
      lastAutoCommandAt_ = now;
      publishCommand({
          {"command_id", commandId()},
          {"mode", "manual"},
          {"relay", desiredLamp ? "on" : "off"}});
      setRootProperty(
          "actionMessage",
          desiredLamp
              ? "Tự động: có người và đủ tối - bật đèn"
              : "Tự động: hết điều kiện - tắt đèn");
    }
  } else {
    lastAutoPresenceAt_ = 0;
  }
  const bool radarHasData = data.contains("moving_energy") ||
      data.contains("static_energy") || data.contains("moving_gates") ||
      data.contains("stationary_gates");
  const bool radarReportedOnline = radarHasData ||
      !data.contains("radar_online") ||
      data.value("radar_online").toBool();
  if (radarReportedOnline) {
    radarOfflineReports_ = 0;
  } else {
    ++radarOfflineReports_;
  }
  setRootProperty("radarOnline", radarOfflineReports_ < 3);
  setRootProperty("rssi", data.value("rssi").toInt());
  setRootProperty(
      "movingEnergy",
      movingChartEnergy > 0 ? movingChartEnergy : movingEnergy);
  setRootProperty(
      "stationaryEnergy",
      static_cast<int>(stationaryChartEnergy + 0.5));
  setRootProperty("latestTimeText", timeText);
  setRootProperty(
      "configLdrEnabled",
      ldrEnabled);
  setRootProperty(
      "configLightLow",
      lightLow);
  setRootProperty(
      "configLightHigh",
      data.value("light_high").toDouble());
  setRootProperty(
      "configRadarThreshold",
      radarThreshold);
  setRootProperty(
      "configDelaySeconds",
      delaySeconds);
  const int maxGate = data.value("max_gate").toInt(2);
  setRootProperty(
      "configRadarRangeIndex",
      qBound(0, maxGate - 2, 6));
  setRootProperty("baselineReady", baselineReady);
  setRootProperty("baselineCollecting", collecting);
  setRootProperty(
      "baselineProgress",
      data.value("baseline_progress_pct").toDouble());
  if (collecting) {
    setRootProperty(
        "actionMessage",
        QString("Đang thu nền: %1 %")
            .arg(data.value("baseline_progress_pct").toInt()));
  }
  setRootProperty("brightnessData", brightnessHistory_);
  setRootProperty("movingData", movingHistory_);
  setRootProperty("stationaryData", stationaryHistory_);
  setRootProperty(
      "currentRadarData", currentRadarHistory_);
  setRootProperty("timeLabels", timeHistory_);
  setRootProperty("chartRevision", ++chartRevision_);

  if (seenStatus_ && lamp != lastLamp_) {
    storeLampEvent(
        lastLamp_,
        lamp,
        data.value("mode").toString());
  }
  lastLamp_ = lamp;
  seenStatus_ = true;
  storeReading(data, payload);
}

void DashboardBackend::publishCommand(
    const QJsonObject& command) {
  if (!mqttConnected_ || mqtt_ == nullptr) {
    setRootProperty(
        "actionMessage",
        "Chưa kết nối MQTT");
    log("ERROR", "MQTT", "Chưa kết nối broker");
    return;
  }

  const QByteArray topic =
      (baseTopic_ + QStringLiteral("/command")).toUtf8();
  const QByteArray payload =
      QJsonDocument(command).toJson(
          QJsonDocument::Compact);
  const int result = mosquitto_publish(
      mqtt_,
      nullptr,
      topic.constData(),
      payload.size(),
      payload.constData(),
      1,
      false);
  if (result != MOSQ_ERR_SUCCESS) {
    log(
        "ERROR", "MQTT",
        QString::fromUtf8(mosquitto_strerror(result)));
  }
}

void DashboardBackend::setRootProperty(
    const char* name,
    const QVariant& value) {
  if (root_ != nullptr) {
    root_->setProperty(name, value);
  }
}

void DashboardBackend::storeReading(
    const QJsonObject& data,
    const QByteArray& payload) {
  if (!database_.isOpen()) {
    return;
  }
  qint64 timestamp =
      data.value("ts").toVariant().toLongLong();
  if (timestamp <= 0) {
    timestamp = QDateTime::currentSecsSinceEpoch();
  }

  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO sensor_readings "
      "(device_id,timestamp,brightness_pct,presence,"
      "moving_energy,static_energy,moving_distance_cm,"
      "static_distance_cm,lamp_state,mode,radar_online,"
      "rssi,payload) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)");
  query.addBindValue(data.value("device_id").toString());
  query.addBindValue(timestamp);
  query.addBindValue(data.value("brightness_pct").toDouble());
  query.addBindValue(data.value("presence").toBool());
  query.addBindValue(data.value("moving_energy").toInt());
  query.addBindValue(data.value("static_energy").toInt());
  query.addBindValue(
      data.value("moving_distance_cm").toInt());
  query.addBindValue(
      data.value("static_distance_cm").toInt());
  query.addBindValue(data.value("lamp").toBool());
  query.addBindValue(data.value("mode").toString());
  query.addBindValue(data.value("radar_online").toBool());
  query.addBindValue(data.value("rssi").toInt());
  query.addBindValue(QString::fromUtf8(payload));
  if (!query.exec()) {
    log("ERROR", "SQL", query.lastError().text());
  }
  // Dọn định kỳ, không chạy truy vấn nặng trên từng gói trạng thái.
  if (--readingsUntilCleanup_ <= 0) {
    readingsUntilCleanup_ = 200;
    QSqlQuery cleanup(database_);
    cleanup.prepare(
        "DELETE FROM sensor_readings WHERE device_id=? AND id NOT IN "
        "(SELECT id FROM sensor_readings WHERE device_id=? "
        "ORDER BY timestamp DESC,id DESC LIMIT 10000)");
    cleanup.addBindValue(deviceId_);
    cleanup.addBindValue(deviceId_);
    cleanup.exec();
  }
}

void DashboardBackend::storeLampEvent(
    bool oldState,
    bool newState,
    const QString& mode) {
  if (!database_.isOpen()) {
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO lamp_events "
      "(device_id,timestamp,old_state,new_state,reason,mode) "
      "VALUES (?,?,?,?,?,?)");
  query.addBindValue(deviceId_);
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(oldState);
  query.addBindValue(newState);
  query.addBindValue("ESP32 status change");
  query.addBindValue(mode);
  if (!query.exec()) {
    log("ERROR", "SQL", query.lastError().text());
  }
  recordActivity("Đèn",
                 newState ? "Đèn chuyển sang BẬT"
                          : "Đèn chuyển sang TẮT",
                 mode);
}

void DashboardBackend::saveBaselineHistory() {
  if (!database_.isOpen()) {
    return;
  }
  const QByteArray json =
      QJsonDocument::fromVariant(baselineHistory_)
          .toJson(QJsonDocument::Compact);
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO settings(key,value,updated_at) "
      "VALUES (?,?,?) "
      "ON CONFLICT(key) DO UPDATE SET "
      "value=excluded.value,updated_at=excluded.updated_at");
  query.addBindValue(
      QStringLiteral("baseline_history/%1").arg(deviceId_));
  query.addBindValue(QString::fromUtf8(json));
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  if (!query.exec()) {
    log("ERROR", "SQL", query.lastError().text());
  }
}

void DashboardBackend::loadBaselineHistory() {
  baselineHistory_.clear();
  if (!database_.isOpen()) {
    return;
  }
  QSqlQuery query(database_);
  query.prepare("SELECT value FROM settings WHERE key=?");
  query.addBindValue(
      QStringLiteral("baseline_history/%1").arg(deviceId_));
  if (!query.exec() || !query.next()) {
    return;
  }
  const QJsonDocument document =
      QJsonDocument::fromJson(
          query.value(0).toString().toUtf8());
  if (document.isArray()) {
    baselineHistory_ =
        document.array().toVariantList();
  }
}

void DashboardBackend::log(
    const QString& severity,
    const QString& source,
    const QString& message) {
  qWarning().noquote()
      << severity << source << message;
  if (!database_.isOpen()) {
    return;
  }
  QSqlQuery query(database_);
  query.prepare(
      "INSERT INTO system_logs"
      "(timestamp,severity,source,message) "
      "VALUES (?,?,?,?)");
  query.addBindValue(QDateTime::currentSecsSinceEpoch());
  query.addBindValue(severity);
  query.addBindValue(source);
  query.addBindValue(message);
  query.exec();
}

void DashboardBackend::appendLimited(
    QVariantList& values,
    const QVariant& value,
    int limit) {
  values.append(value);
  while (values.size() > limit) {
    values.removeFirst();
  }
}

int DashboardBackend::maxArrayValue(
    const QJsonObject& data,
    const QString& key,
    int firstIndex) {
  int maximum = 0;
  const QJsonArray values = data.value(key).toArray();
  for (int index = qMax(0, firstIndex);
       index < values.size(); ++index) {
    maximum = qMax(maximum, values.at(index).toInt());
  }
  return maximum;
}

double DashboardBackend::averageArrayValue(
    const QJsonObject& data,
    const QString& key,
    int firstIndex) {
  const QJsonArray values = data.value(key).toArray();
  double total = 0.0;
  int count = 0;
  for (int index = qMax(0, firstIndex);
       index < values.size(); ++index) {
    total += values.at(index).toDouble();
    ++count;
  }
  return count > 0 ? total / count : 0.0;
}

QString DashboardBackend::commandId() const {
  return deviceId_ + "_" + QString::number(QDateTime::currentMSecsSinceEpoch());
}

void DashboardBackend::startDeviceScan() {
    // 1. Dừng các bộ đếm quét cũ nếu đang chạy dở
    if (scanTimer_ != nullptr) scanTimer_->stop();
    if (scanHeartbeatTimer_ != nullptr) scanHeartbeatTimer_->stop();

    // 2. XÓA SẠCH HOÀN TOÀN danh sách và log cũ, bắt đầu từ con số 0
    discoveredDevicesLastSeenMs_.clear();
    refreshDiscoveredDevices();
    scanActive_ = true;
    scanStartMs_ = QDateTime::currentMSecsSinceEpoch();
    setRootProperty("scanActive", true);
    setRootProperty("deviceMessage", "Đang quét từ đầu: 0 thiết bị online...");

    // 3. Đăng ký nhận status live
    if (mqttConnected_ && mqtt_ != nullptr) {
        mosquitto_unsubscribe(mqtt_, nullptr, "smartlight/+/status");
        mosquitto_subscribe(mqtt_, nullptr, "smartlight/+/status", 1);
    }

    // 4. Bắt đầu đếm thời gian quét 10s và watchdog kiểm tra timeout
    if (scanHeartbeatTimer_ != nullptr) {
        scanHeartbeatTimer_->start();
    }
    scanTimer_->start(10000);
}




void DashboardBackend::refreshHistory(const QString& deviceId) {
    if (!database_.isOpen()) return;
    QVariantList historyData;
    QSqlQuery query(database_);
    query.prepare(
        "SELECT timestamp,username,event_type,description,mode "
        "FROM activity_events WHERE device_id=? OR device_id='' "
        "ORDER BY timestamp DESC,id DESC LIMIT 300");
    query.addBindValue(deviceId);
    if (query.exec()) {
        while (query.next()) {
            QVariantMap row;
            row["timestamp"] = QDateTime::fromSecsSinceEpoch(query.value("timestamp").toLongLong()).toString("yyyy-MM-dd HH:mm:ss");
            row["username"] = query.value("username").toString().isEmpty()
                ? QStringLiteral("Hệ thống") : query.value("username").toString();
            row["eventType"] = query.value("event_type").toString();
            row["description"] = query.value("description").toString();
            row["mode"] = query.value("mode").toString();
            historyData.append(row);
        }
    }
    setRootProperty("historyData", historyData);
}

void DashboardBackend::clearHistory(const QString& deviceId) {
    if (!database_.isOpen()) return;
    QSqlQuery query(database_);
    query.prepare("DELETE FROM activity_events WHERE device_id=? OR device_id=''");
    query.addBindValue(deviceId);
    if (query.exec()) {
        log("INFO", "History", "Đã xóa lịch sử của thiết bị " + deviceId);
        refreshHistory(deviceId);
    } else {
        log("ERROR", "History", "Lỗi xóa lịch sử: " + query.lastError().text());
    }
}

void DashboardBackend::exportHistoryCsv(const QString& deviceId, const QString& path) {
    if (!database_.isOpen()) return;
    
    // Remove "file://" prefix if it exists (which QML FileDialog adds on Linux/Windows)
    QString cleanPath = path;
    if (cleanPath.startsWith("file://")) {
        cleanPath = cleanPath.mid(7);
    }
    
    QFile file(cleanPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        log("ERROR", "History", "Không thể tạo file CSV tại: " + cleanPath);
        return;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << QString::fromUtf8("Thời gian,Người dùng,Loại hoạt động,Nội dung,Chế độ\n");
    
    QSqlQuery query(database_);
    query.prepare(
        "SELECT timestamp,username,event_type,description,mode "
        "FROM activity_events WHERE device_id=? OR device_id='' "
        "ORDER BY timestamp DESC,id DESC");
    query.addBindValue(deviceId);
    if (query.exec()) {
        while (query.next()) {
            QString timeStr = QDateTime::fromSecsSinceEpoch(query.value("timestamp").toLongLong()).toString("yyyy-MM-dd HH:mm:ss");
            QString username = query.value("username").toString();
            QString eventType = query.value("event_type").toString();
            QString description = query.value("description").toString();
            QString mode = query.value("mode").toString();
            auto csv = [](QString value) {
                value.replace('"', "\"\"");
                return '"' + value + '"';
            };
            out << csv(timeStr) << ',' << csv(username) << ','
                << csv(eventType) << ',' << csv(description) << ','
                << csv(mode) << '\n';
        }
    }
    file.close();
    log("INFO", "History", "Đã xuất file CSV thành công!");
}
