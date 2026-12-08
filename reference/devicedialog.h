#ifndef DEVICEDIALOG_H
#define DEVICEDIALOG_H

#include <QDialog>

class QJsonObject;
class MqttClient;

namespace Ui {
class DeviceDialog;
}

class DeviceDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DeviceDialog(QWidget *parent = nullptr);
    ~DeviceDialog();

private slots:
    void on_addDeviceButton_clicked();
    void on_scanDeviceButton_clicked();
    void on_deleteDeviceButton_clicked();
    void on_closeButton_clicked();
    void loadDevices();
    
    // MQTT Scan Slots
    void onMqttConnected(bool connected);
    void onTelemetryReceived(const QJsonObject &data);
    void onDeviceDiscovered(const QString &deviceId, const QString &topicPrefix);

private:
    Ui::DeviceDialog *ui;
    MqttClient *scanClient;
    bool isScanning;
};

#endif // DEVICEDIALOG_H
