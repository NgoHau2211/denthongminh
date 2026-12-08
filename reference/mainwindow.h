#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>

class QTimer;
class MqttClient;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    // ─── Điều khiển ──────────────────────
    void startMonitoring();
    void stopMonitoring();
    void resetAlarm();
    void openAlarmHistory();
    void openDeviceManagement();
    void logout();
    void updateClock();

    // ─── MQTT data slots ─────────────────
    void onGasReceived(bool detected);
    void onFlameReceived(bool detected);
    void onStatusReceived(const QString &status);
    void onBuzzerReceived(bool on);
    void onTelemetryReceived(const QJsonObject &data);

    // ─── MQTT connection ─────────────────
    void onMqttConnectionChanged(bool connected);
    void onMqttError(const QString &errorMessage);

private:
    void setStatus(class QLabel *label, bool alarm);
    void addLogEntry(const QString &device, const QString &status);

    Ui::MainWindow *ui;
    QTimer *clockTimer;

    // MQTT
    MqttClient *mqttClient;
    bool mqttConnected;

    // Theo dõi trạng thái
    bool lastGasState;
    bool lastFlameState;
};
#endif // MAINWINDOW_H
