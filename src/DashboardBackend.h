#ifndef DASHBOARD_BACKEND_H
#define DASHBOARD_BACKEND_H

#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QSettings>
#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <QVariantList>

#include <atomic>

struct mosquitto;
struct mosquitto_message;
class QTimer;

class DashboardBackend final : public QObject {
  Q_OBJECT

 public:
  explicit DashboardBackend(QObject* parent = nullptr);
  ~DashboardBackend() override;

  void attachRoot(QObject* root);

 public slots:
  void saveSettings(
      double lightLow,
      double lightHigh,
      int radarThreshold,
      int maxGate,
      bool ldrEnabled,
      int delaySeconds);
  void startBaseline(int seconds);
  void clearBaseline();
  void setMode(const QString& mode);
  void setRelay(bool enabled);
  void setLdrEnabled(bool enabled);
  void login(const QString& username, const QString& password);
  void registerAccount(const QString& username, const QString& password);
  void logout();
  void addUser(const QString& username, const QString& password);
  void deleteUser(const QString& username);
  void refreshAdminUserDevices(const QString& username);
  void addDevice(const QString& name, const QString& deviceId,
                 const QString& location);
  void updateDevice(const QString& originalDeviceId, const QString& name,
                    const QString& deviceId, const QString& location);
  void deleteDevice(const QString& deviceId);
  void pairDevice(const QString& productCode, const QString& deviceId,
                  const QString& name, const QString& location);
  void selectDevice(const QString& deviceId);
  void refreshHistory(const QString& deviceId);
  void clearHistory(const QString& deviceId);
  void exportHistoryCsv(const QString& deviceId, const QString& path);
  void startDeviceScan();

 private:
  static void mqttConnectCallback(
      mosquitto* client,
      void* userData,
      int result);
  static void mqttDisconnectCallback(
      mosquitto* client,
      void* userData,
      int result);
  static void mqttMessageCallback(
      mosquitto* client,
      void* userData,
      const mosquitto_message* message);

  void setupDatabase();
  void setupMqtt();
  void ensureDefaultAdmin();
  void refreshUsers();
  void refreshDevices();
  void refreshProducts();
  void refreshDiscoveredDevices();
  void finishBaselineCapture();
  void recordAuthEvent(const QString& username, const QString& event);
  void recordActivity(const QString& eventType,
                      const QString& description,
                      const QString& mode = QString(),
                      const QString& deviceId = QString());
  void saveDeviceMode(const QString& mode);
  QString loadDeviceMode(const QString& deviceId) const;
  static QString passwordHash(
      const QString& password, const QString& salt);
  void handleMqttConnected(int result);
  void handleMqttDisconnected(int result);
  void handleMqttMessage(
      const QString& topic,
      const QByteArray& payload,
      bool retain = false);
  void applyStatus(
      const QJsonObject& data,
      const QByteArray& payload);
  void publishCommand(const QJsonObject& command);
  void setRootProperty(
      const char* name,
      const QVariant& value);
  void storeReading(
      const QJsonObject& data,
      const QByteArray& payload);
  void storeLampEvent(
      bool oldState,
      bool newState,
      const QString& mode);
  void saveBaselineHistory();
  void loadBaselineHistory();
  void log(
      const QString& severity,
      const QString& source,
      const QString& message);
  static void appendLimited(
      QVariantList& values,
      const QVariant& value,
      int limit = 41);
  static int maxArrayValue(const QJsonObject& data,
                           const QString& key,
                           int firstIndex = 0);
  static double averageArrayValue(const QJsonObject& data,
                                  const QString& key,
                                  int firstIndex = 0);
  QString commandId() const;

  QSettings settings_;
  QString deviceId_;
  QString baseTopic_;
  QSqlDatabase database_;
  QPointer<QObject> root_;
  mosquitto* mqtt_{};
  bool mqttConnected_{};
  bool seenStatus_{};
  bool lastLamp_{};
  bool baselineWasCollecting_{};
  QVariantList brightnessHistory_;
  QVariantList movingHistory_;
  QVariantList stationaryHistory_;
  QVariantList currentRadarHistory_;
  QVariantList baselineHistory_;
  QVariantList baselineCapture_;
  QVariantList timeHistory_;
  int chartRevision_{};
  QString currentUsername_;
  QString currentRole_;
  QMap<QString, qint64> discoveredDevicesLastSeenMs_;
  qint64 scanStartMs_{0};
  QTimer* baselineTimer_{};
  bool baselineSessionActive_{};
  bool suppressDeviceCollecting_{};
  QTimer* scanTimer_{};
  QTimer* scanHeartbeatTimer_{};
  QTimer* deviceWatchdog_{};
  bool scanActive_{};
  QString pendingMode_;
  QString selectedMode_;
  int modeRequestSerial_{};
  qint64 modeSyncDeadlineMs_{};
  qint64 lastAutoPresenceAt_{};
  qint64 lastAutoCommandAt_{};
  int radarOfflineReports_{};
  int presenceAboveReports_{};
  int presenceBelowReports_{};
  int readingsUntilCleanup_{200};
  bool detectedPresence_{};
  bool deviceControlActive_{};
  std::atomic_bool statusMessageQueued_{false};
  std::atomic<qint64> lastStatusQueuedMs_{0};
  std::atomic_bool shuttingDown_{false};
};

#endif
