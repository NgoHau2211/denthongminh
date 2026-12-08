#include <QGuiApplication>
#include <QDir>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QThread>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QQmlApplicationEngine>
#include <QStandardPaths>
#include <QUrl>
#include <QTimer>
#include <QFileInfo>

#include <cstdlib>

#include "DashboardBackend.h"

int main(int argc, char* argv[]) {
  setenv("QT_QUICK_CONTROLS_STYLE", "Basic", 1);

  QGuiApplication application(argc, argv);
  const int instanceLock =
      open("/tmp/smartlight-dashboard.instance.lock", O_CREAT | O_RDWR, 0666);
  if (instanceLock < 0 || flock(instanceLock, LOCK_EX | LOCK_NB) != 0) {
    qCritical("SmartLight Dashboard is already running");
    return 5;
  }
  fchmod(instanceLock, 0666);
  const QString applicationDirectory =
      QCoreApplication::applicationDirPath();
  const QString packagedConfig =
      applicationDirectory + QStringLiteral("/smartlight-config.ini");
  const QString packagedSchema =
      applicationDirectory + QStringLiteral("/smartlight-schema.sql");
  if (QFileInfo::exists(packagedConfig) &&
      QFileInfo::exists(packagedSchema)) {
    const QString dataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDirectory + QStringLiteral("/database"));
    if (!QFileInfo::exists(dataDirectory + QStringLiteral("/config.ini"))) {
      QFile::copy(packagedConfig, dataDirectory + QStringLiteral("/config.ini"));
    }
    QFile::remove(dataDirectory + QStringLiteral("/database/schema.sql"));
    QFile::copy(packagedSchema,
                dataDirectory + QStringLiteral("/database/schema.sql"));
    QDir::setCurrent(dataDirectory);
  }
  QQmlApplicationEngine engine;
  DashboardBackend backend;

  engine.load(
      QUrl(QStringLiteral(
          "qrc:/SmartLightDashboard/qml/"
          "SmartLightPreview.qml")));
  if (engine.rootObjects().isEmpty()) {
    return 1;
  }

  backend.attachRoot(engine.rootObjects().constFirst());
  if (QCoreApplication::arguments().contains("--auth-self-test")) {
    QObject* root = engine.rootObjects().constFirst();
    backend.registerAccount("selftest_user", "selftest123");
    backend.login("selftest_user", "selftest123");
    const bool passed = root->property("authenticated").toBool() &&
        root->property("currentRole").toString() == "user";
    qInfo() << (passed ? "AUTH_SELF_TEST_OK" : "AUTH_SELF_TEST_FAILED")
            << root->property("authMessage").toString();
    return passed ? 0 : 2;
  }
  if (QCoreApplication::arguments().contains("--history-self-test")) {
    QObject* root = engine.rootObjects().constFirst();
    backend.registerAccount("history_test", "history123");
    backend.login("history_test", "history123");
    backend.pairDevice("ESP32_SMARTLIGHT", "history-test-device",
                       "Thiết bị kiểm tra", "Phòng test");
    backend.selectDevice("history-test-device");
    backend.setMode("manual");
    backend.setRelay(true);
    backend.setRelay(false);
    backend.refreshHistory("history-test-device");
    root->setProperty("userPage", "history");
    QTimer::singleShot(1500, &application, &QCoreApplication::quit);
    const int result = application.exec();
    const bool passed = root->property("historyData").toList().size() >= 3;
    qInfo() << (passed ? "HISTORY_SELF_TEST_OK"
                       : "HISTORY_SELF_TEST_FAILED")
            << root->property("historyData").toList().size();
    return result == 0 && passed ? 0 : 3;
  }
  if (QCoreApplication::arguments().contains("--full-self-test")) {
    QObject* root = engine.rootObjects().constFirst();
    const bool requireMqtt =
        QCoreApplication::arguments().contains("--require-mqtt");
    const QString testDeviceId = root->property("deviceId").toString().isEmpty()
        ? QStringLiteral("full-test-device")
        : root->property("deviceId").toString();
    QStringList failures;
    const auto check = [&failures](bool condition, const QString& name) {
      if (!condition) failures.append(name);
    };
    const auto showPage = [&application, root](const char* page) {
      root->setProperty("userPage", page);
      application.processEvents();
    };
    if (requireMqtt) {
      QElapsedTimer mqttWait;
      mqttWait.start();
      while (!root->property("mqttConnected").toBool() &&
             mqttWait.elapsed() < 8000) {
        application.processEvents();
        QThread::msleep(20);
      }
      check(root->property("mqttConnected").toBool(), "mqtt connection");
      backend.startDeviceScan();
      QElapsedTimer scanWait;
      scanWait.start();
      while (root->property("scanActive").toBool() &&
             scanWait.elapsed() < 12000) {
        application.processEvents();
        QThread::msleep(20);
      }
      check(!root->property("discoveredDevices").toList().isEmpty(),
            "mqtt device scan");
      qInfo() << "MQTT_SCAN_FOUND"
              << root->property("discoveredDevices").toList();
    }

    backend.login("admin", "1234");
    check(root->property("authenticated").toBool(), "admin login");
    backend.addUser("full_test_user", "fulltest123");
    check(root->property("users").toList().size() >= 2, "add user");
    backend.logout();
    check(!root->property("authenticated").toBool(), "admin logout");

    backend.login("full_test_user", "fulltest123");
    check(root->property("currentRole").toString() == "user", "user login");
    showPage("devices");
    backend.pairDevice("ESP32_SMARTLIGHT", testDeviceId,
                       "Đèn kiểm thử", "Phòng kiểm thử");
    check(!root->property("devices").toList().isEmpty(), "pair device");
    backend.selectDevice(testDeviceId);
    check(root->property("activeDeviceId").toString() == testDeviceId,
          "select device");

    showPage("dashboard");
    backend.setMode("manual");
    backend.setRelay(true);
    if (requireMqtt) {
      QElapsedTimer holdWait;
      holdWait.start();
      while (holdWait.elapsed() < 3000) {
        application.processEvents();
        QThread::msleep(20);
      }
      check(root->property("lampOn").toBool(), "manual lamp stays on");
    }
    backend.setRelay(false);
    if (requireMqtt) {
      QElapsedTimer offWait;
      offWait.start();
      while (offWait.elapsed() < 1500) {
        application.processEvents();
        QThread::msleep(20);
      }
      check(!root->property("lampOn").toBool(), "manual lamp stays off");
    }
    backend.setMode("auto");
    backend.setLdrEnabled(true);
    backend.setLdrEnabled(false);
    backend.saveSettings(25, 40, 10, 6, true, 15);
    backend.startBaseline(1);
    backend.clearBaseline();
    application.processEvents();
    check(!root->property("manualMode").toBool(), "mode controls");

    backend.setMode("manual");
    backend.logout();
    backend.login("full_test_user", "fulltest123");
    backend.selectDevice(testDeviceId);
    application.processEvents();
    check(root->property("manualMode").toBool(), "persist manual mode");
    backend.setMode("auto");
    backend.logout();
    backend.login("full_test_user", "fulltest123");
    backend.selectDevice(testDeviceId);
    application.processEvents();
    check(!root->property("manualMode").toBool(), "persist auto mode");

    showPage("history");
    backend.refreshHistory(testDeviceId);
    application.processEvents();
    check(root->property("historyData").toList().size() >= 4,
          "load history");
    for (int i = 0; i < 100; ++i) {
      showPage((i % 2) == 0 ? "dashboard" : "history");
      if ((i % 2) != 0) backend.refreshHistory(testDeviceId);
    }
    check(root->property("historyData").toList().size() >= 4,
          "history page stress");
    const QString exportPath = QStringLiteral("/tmp/smartlight-full-test-%1.csv")
        .arg(QCoreApplication::applicationPid());
    backend.exportHistoryCsv(testDeviceId, exportPath);
    check(QFileInfo(exportPath).exists() && QFileInfo(exportPath).size() > 20,
          "export history");
    backend.clearHistory(testDeviceId);
    check(root->property("historyData").toList().isEmpty(), "clear history");
    QFile::remove(exportPath);

    showPage("devices");
    const QString updatedDeviceId = testDeviceId + QStringLiteral("-updated");
    backend.updateDevice(testDeviceId, "Đèn đã sửa",
                         updatedDeviceId, "Phòng mới");
    backend.deleteDevice(updatedDeviceId);
    check(root->property("devices").toList().isEmpty(), "delete device");
    backend.logout();
    backend.login("admin", "1234");
    backend.deleteUser("full_test_user");
    backend.logout();
    application.processEvents();
    check(!root->property("authenticated").toBool(), "final logout");

    if (failures.isEmpty()) {
      qInfo() << "FULL_SELF_TEST_OK";
      return 0;
    }
    qCritical() << "FULL_SELF_TEST_FAILED" << failures;
    return 4;
  }
  return application.exec();
}
