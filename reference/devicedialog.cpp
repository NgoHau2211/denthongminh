#include "devicedialog.h"
#include "ui_devicedialog.h"
#include "database.h"
#include <QMessageBox>
#include <QInputDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QDialogButtonBox>
#include "mqttclient.h"

DeviceDialog::DeviceDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::DeviceDialog)
{
    ui->setupUi(this);
    this->setAttribute(Qt::WA_QuitOnClose, false);
    
    scanClient = new MqttClient(this);
    isScanning = false;
    
    connect(ui->scanDeviceButton, &QPushButton::clicked, this, &DeviceDialog::on_scanDeviceButton_clicked);
    connect(ui->addDeviceButton, &QPushButton::clicked, this, &DeviceDialog::on_addDeviceButton_clicked);
    connect(ui->deleteDeviceButton, &QPushButton::clicked, this, &DeviceDialog::on_deleteDeviceButton_clicked);
    connect(ui->closeButton, &QPushButton::clicked, this, &DeviceDialog::on_closeButton_clicked);
    
    connect(scanClient, &MqttClient::connectionStateChanged, this, &DeviceDialog::onMqttConnected);
    connect(scanClient, &MqttClient::telemetryReceived,      this, &DeviceDialog::onTelemetryReceived);
    connect(scanClient, &MqttClient::deviceDiscovered,       this, &DeviceDialog::onDeviceDiscovered);

    loadDevices();
}

DeviceDialog::~DeviceDialog()
{
    if (scanClient) {
        scanClient->disconnect();
    }
    delete ui;
}

void DeviceDialog::loadDevices()
{
    ui->deviceTableWidget->setRowCount(0);
    // Cập nhật header hiển thị thêm cột Active và Topic
    ui->deviceTableWidget->setColumnCount(5);
    ui->deviceTableWidget->setHorizontalHeaderLabels(
        QStringList() << "ID" << "Tên" << "Loại" << "Topic" << "Trạng thái");
    ui->deviceTableWidget->horizontalHeader()->setStretchLastSection(true);

    QList<Device> devices = DatabaseManager::instance().getAllDevices();

    for (int i = 0; i < devices.size(); ++i) {
        ui->deviceTableWidget->insertRow(i);
        ui->deviceTableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(devices[i].id)));
        ui->deviceTableWidget->setItem(i, 1, new QTableWidgetItem(devices[i].name));
        ui->deviceTableWidget->setItem(i, 2, new QTableWidgetItem(devices[i].type));
        ui->deviceTableWidget->setItem(i, 3, new QTableWidgetItem(devices[i].topicPrefix));
        QTableWidgetItem *activeItem = new QTableWidgetItem(devices[i].isActive ? "✅ Hoạt động" : "❌ Tắt");
        activeItem->setForeground(devices[i].isActive ? QBrush(QColor("#66bb6a")) : QBrush(QColor("#ef5350")));
        ui->deviceTableWidget->setItem(i, 4, activeItem);
    }
}

void DeviceDialog::on_scanDeviceButton_clicked()
{
    if (isScanning) return;

    isScanning = true;
    ui->scanDeviceButton->setText(tr("Đang quét... (10s)"));
    ui->scanDeviceButton->setEnabled(false);

    // Dùng startDiscoveryScan để phát hiện tất cả thiết bị
    scanClient->startDiscoveryScan("192.168.137.229", 1883, "smartlight", "SL-Iot-4dB7wQ9nT2xK6pR8");

    // Tự dừng sau 10 giây nếu không tìm thấy thêm thiết bị
    QTimer::singleShot(10000, this, [this]() {
        if (isScanning) {
            isScanning = false;
            scanClient->disconnectFromBroker();
            ui->scanDeviceButton->setText(tr("Quét thiết bị"));
            ui->scanDeviceButton->setEnabled(true);
            if (ui->deviceTableWidget->rowCount() == 0) {
                QMessageBox::information(this, tr("Quét xong"),
                    tr("Không tìm thấy thiết bị nào.\nĐảm bảo ESP32 đang online và gửi dữ liệu."));
            }
        }
    });
}

void DeviceDialog::onMqttConnected(bool connected)
{
    if (!connected && isScanning) {
        isScanning = false;
        ui->scanDeviceButton->setText(tr("Quét thiết bị"));
        ui->scanDeviceButton->setEnabled(true);
        QMessageBox::warning(this, tr("Lỗi quét"), tr("Không thể kết nối đến MQTT Broker."));
    }
}

/// Nhận thông báo khi phát hiện thiết bị mới qua wildcard
void DeviceDialog::onDeviceDiscovered(const QString &deviceId, const QString &topicPrefix)
{
    // Kiểm tra xem thiết bị đã được thêm trong DB chưa
    QList<Device> existing = DatabaseManager::instance().getAllDevices();
    for (const Device &d : existing) {
        if (d.topicPrefix == topicPrefix) return; // đã có rồi
    }

    qDebug() << "[Scan] New device found:" << deviceId << topicPrefix;

    QMessageBox::StandardButton reply = QMessageBox::question(this,
        tr("Phát hiện thiết bị mới"),
        tr("Tìm thấy thiết bị:\n"
           "  ID: %1\n"
           "  Topic: %2\n\n"
           "Bạn có muốn thêm thiết bị này không?").arg(deviceId, topicPrefix),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        bool ok;
        QString name = QInputDialog::getText(this, tr("Tên thiết bị"),
                                             tr("Nhập tên:  (mặc định: %1)").arg(deviceId),
                                             QLineEdit::Normal, deviceId, &ok);
        if (ok && !name.isEmpty()) {
            if (DatabaseManager::instance().addDevice(name, "Cảm biến MQTT", "Quét tự động", topicPrefix, true)) {
                loadDevices();
                QMessageBox::information(this, tr("Thành công"),
                    tr("Đã thêm thiết bị '%1'\nApp sẽ nhận dữ liệu từ: %2").arg(name, topicPrefix));
            } else {
                QMessageBox::warning(this, tr("Lỗi"), tr("Không thể thêm (có thể đã tồn tại)."));
            }
        }
    }
}

void DeviceDialog::onTelemetryReceived(const QJsonObject &data)
{
    Q_UNUSED(data);
    // Không dùng nữa — đã được xử lý bởi onDeviceDiscovered()
}

void DeviceDialog::on_addDeviceButton_clicked()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Thêm thiết bị"));
    QFormLayout form(&dialog);

    QLineEdit *nameEdit = new QLineEdit(&dialog);
    QLineEdit *typeEdit = new QLineEdit(&dialog);
    QLineEdit *descEdit = new QLineEdit(&dialog);
    QLineEdit *topicEdit = new QLineEdit(&dialog);
    topicEdit->setText("sensor/fire_alarm");  // mặc định
    topicEdit->setPlaceholderText("Ví dụ: sensor/fire_alarm");

    form.addRow(tr("Tên thiết bị:"), nameEdit);
    form.addRow(tr("Loại:"), typeEdit);
    form.addRow(tr("Ghi chú:"), descEdit);
    form.addRow(tr("MQTT Topic prefix:"), topicEdit);

    QDialogButtonBox buttonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                               Qt::Horizontal, &dialog);
    form.addRow(&buttonBox);
    QObject::connect(&buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        QString name  = nameEdit->text();
        QString type  = typeEdit->text();
        QString desc  = descEdit->text();
        QString topic = topicEdit->text().trimmed();

        if (name.isEmpty()) {
            QMessageBox::warning(this, tr("Lỗi"), tr("Tên thiết bị không được để trống."));
            return;
        }
        if (topic.isEmpty()) {
            topic = "sensor/fire_alarm";
        }

        if (DatabaseManager::instance().addDevice(name, type, desc, topic, true)) {
            QMessageBox::information(this, tr("Thành công"),
                tr("Thêm thiết bị thành công!\nApp sẽ bắt đầu nhận dữ liệu từ thiết bị này."));
            loadDevices();
        } else {
            QMessageBox::warning(this, tr("Lỗi"), tr("Không thể thêm thiết bị."));
        }
    }
}

void DeviceDialog::on_deleteDeviceButton_clicked()
{
    int currentRow = ui->deviceTableWidget->currentRow();
    if (currentRow < 0) {
        QMessageBox::warning(this, tr("Lỗi"), tr("Vui lòng chọn một thiết bị để xóa."));
        return;
    }
    
    int id = ui->deviceTableWidget->item(currentRow, 0)->text().toInt();
    QString name = ui->deviceTableWidget->item(currentRow, 1)->text();
    
    QMessageBox::StandardButton reply = QMessageBox::question(this, tr("Xác nhận xóa"), tr("Bạn có chắc muốn xóa thiết bị '%1'?").arg(name), QMessageBox::Yes|QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        if (DatabaseManager::instance().deleteDevice(id)) {
            QMessageBox::information(this, tr("Thành công"), tr("Đã xóa thiết bị."));
            loadDevices();
        } else {
            QMessageBox::warning(this, tr("Lỗi"), tr("Không thể xóa thiết bị."));
        }
    }
}

void DeviceDialog::on_closeButton_clicked()
{
    accept();
}
