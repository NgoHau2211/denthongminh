#include "mainwindow.h"
#include <QCloseEvent>
#include "./ui_mainwindow.h"
#include "mqttclient.h"
#include "devicedialog.h"
#include "historydialog.h"
#include "database.h"

#include <QTimer>
#include <QMessageBox>
#include <QLabel>
#include <QFont>
#include <QDateTime>
#include <QVBoxLayout>
#include <QProgressBar>
#include <QTableWidgetItem>
#include <QJsonObject>
#include <QDebug>

// ─── MQTT Broker config (khớp với codenew.ino) ──────
static const QString MQTT_BROKER_HOST = QStringLiteral("192.168.137.229");
static const int     MQTT_BROKER_PORT = 1883;
static const QString MQTT_BROKER_USER = QStringLiteral("smartlight");
static const QString MQTT_BROKER_PASS = QStringLiteral("SL-Iot-4dB7wQ9nT2xK6pR8");


// =====================================================
// Constructor
// =====================================================

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , clockTimer(nullptr)
    , mqttClient(nullptr)
    , mqttConnected(false)
    , lastGasState(false)
    , lastFlameState(false)
{
    ui->setupUi(this);

    // ─── Dark SCADA-style theme ────────────────────
    this->setStyleSheet(
        "QMainWindow{background:#07121a;}"
        "QWidget#centralwidget{background:#07121a;}"
        "QGroupBox{color:#e0e6ea; font-weight:600; border:1px solid #1f6f8b; border-radius:8px; margin-top:12px; padding-top:16px;}"
        "QGroupBox::title{subcontrol-origin:margin; left:12px; padding:0 6px;}"
        "QLabel{color:#e0e6ea;}"
        "QPushButton{background:#1f6f8b; color:white; border-radius:6px; padding:8px 12px; font-weight:600;}"
        "QPushButton:hover{background:#287d9b;}"
        "QPushButton:pressed{background:#155a6e;}"
        "QTableWidget{background:#0a1a24; color:#e0e6ea; border:1px solid #1f6f8b; gridline-color:#1a3040;}"
        "QTableWidget::item{padding:4px;}"
        "QHeaderView::section{background:#0f2230; color:#e0e6ea; border:1px solid #1a3040; padding:4px;}"
    );

    // ─── Title styling ─────────────────────────────
    ui->titleLabel->setStyleSheet(
        "QLabel{font-size:24px; font-weight:800; color:#00e5ff;"
        "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #0a1a24,stop:0.5 #0f2a38,stop:1 #0a1a24);"
        "border-radius:8px; padding:12px;}"
    );

    // ─── Icon & status fonts ───────────────────────
    QFont iconFont;
    iconFont.setPointSize(34);
    ui->fireIcon->setFont(iconFont);
    ui->gasIcon->setFont(iconFont);
    ui->buzzerIcon->setFont(iconFont);

    QFont statusFont;
    statusFont.setPointSize(16);
    statusFont.setBold(true);
    ui->fireStatusLabel->setFont(statusFont);
    ui->gasValueLabel->setFont(statusFont);
    ui->buzzerStatusLabel->setFont(statusFont);

    // ─── System status label styling ───────────────
    ui->systemStatusLabel->setStyleSheet(
        "QLabel{font-size:18px; font-weight:700; color:#90caf9; padding:8px;}"
    );

    // ─── MQTT status labels styling ────────────────
    ui->mqttStatusLabel->setStyleSheet("QLabel{color:#ff9800; font-weight:600;}");
    ui->rssiLabel->setStyleSheet("QLabel{color:#78909c;}");
    ui->uptimeLabel->setStyleSheet("QLabel{color:#78909c;}");

    // ─── Initial statuses ──────────────────────────
    setStatus(ui->fireStatusLabel, false);
    ui->gasValueLabel->setText("---");
    ui->gasProgressBar->setValue(0);
    ui->buzzerStatusLabel->setText("OFF");
    ui->buzzerStatusLabel->setStyleSheet(
        "QLabel{background:#37474f; color:#b0bec5; padding:6px; border-radius:6px;}"
    );
    ui->espStatusLabel->setStyleSheet("QLabel{color:#ef5350; font-weight:600;}");

    // ─── Log table ─────────────────────────────────
    ui->logTable->setColumnCount(3);
    QStringList headers;
    headers << tr("Thời gian") << tr("Thiết bị") << tr("Trạng thái");
    ui->logTable->setHorizontalHeaderLabels(headers);
    ui->logTable->horizontalHeader()->setStretchLastSection(true);

    // ─── MQTT Client ───────────────────────────────
    mqttClient = new MqttClient(this);

    connect(mqttClient, &MqttClient::gasReceived,
            this, &MainWindow::onGasReceived);
    connect(mqttClient, &MqttClient::flameReceived,
            this, &MainWindow::onFlameReceived);
    connect(mqttClient, &MqttClient::statusReceived,
            this, &MainWindow::onStatusReceived);
    connect(mqttClient, &MqttClient::buzzerReceived,
            this, &MainWindow::onBuzzerReceived);
    connect(mqttClient, &MqttClient::telemetryReceived,
            this, &MainWindow::onTelemetryReceived);
    connect(mqttClient, &MqttClient::connectionStateChanged,
            this, &MainWindow::onMqttConnectionChanged);
    connect(mqttClient, &MqttClient::errorOccurred,
            this, &MainWindow::onMqttError);

    // ─── Button connections ────────────────────────
    connect(ui->startButton,      &QPushButton::clicked, this, &MainWindow::startMonitoring);
    connect(ui->stopButton,       &QPushButton::clicked, this, &MainWindow::stopMonitoring);
    connect(ui->resetAlarmButton, &QPushButton::clicked, this, &MainWindow::resetAlarm);
    connect(ui->alarmHistoryButton, &QPushButton::clicked, this, &MainWindow::openAlarmHistory);
    connect(ui->deviceManageButton, &QPushButton::clicked, this, &MainWindow::openDeviceManagement);
    connect(ui->logoutButton, &QPushButton::clicked, this, &MainWindow::logout);

    // ─── Clock timer ───────────────────────────────
    clockTimer = new QTimer(this);
    connect(clockTimer, &QTimer::timeout, this, &MainWindow::updateClock);
    clockTimer->start(1000);

    // ─── Auto start monitoring chỉ khi có thiết bị active ────
    if (DatabaseManager::instance().hasActiveDevices()) {
        QTimer::singleShot(500, this, &MainWindow::startMonitoring);
    } else {
        ui->systemStatusLabel->setText(tr("Chưa có thiết bị nào — vào Quản lý thiết bị để thêm"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:16px; font-weight:600; color:#90caf9; padding:8px;}"
        );
    }
}


// =====================================================
// Helper Functions
// =====================================================

void MainWindow::setStatus(QLabel *label, bool alarm)
{
    if (alarm) {
        label->setText(tr("PHÁT HIỆN"));
        label->setStyleSheet(
            "QLabel{background-color:#c62828; color:white; padding:6px; border-radius:6px;"
            "font-weight:700;}"
        );
    } else {
        label->setText(tr("KHÔNG PHÁT HIỆN"));
        label->setStyleSheet(
            "QLabel{background-color:#2e7d32; color:white; padding:6px; border-radius:6px;"
            "font-weight:700;}"
        );
    }
}

void MainWindow::addLogEntry(const QString &device, const QString &status)
{
    int row = ui->logTable->rowCount();
    ui->logTable->insertRow(row);

    QTableWidgetItem *timeItem = new QTableWidgetItem(
        QDateTime::currentDateTime().toString("HH:mm:ss dd/MM/yyyy")
    );
    QTableWidgetItem *deviceItem = new QTableWidgetItem(device);
    QTableWidgetItem *statusItem = new QTableWidgetItem(status);

    // Màu đỏ cho cảnh báo
    if (status.contains("PHÁT HIỆN") || status.contains("ON") || status.contains("FIRE")) {
        statusItem->setForeground(QBrush(QColor("#ef5350")));
        statusItem->setFont(QFont(statusItem->font().family(), -1, QFont::Bold));
    } else {
        statusItem->setForeground(QBrush(QColor("#66bb6a")));
    }

    ui->logTable->setItem(row, 0, timeItem);
    ui->logTable->setItem(row, 1, deviceItem);
    ui->logTable->setItem(row, 2, statusItem);

    // Auto-scroll xuống cuối
    ui->logTable->scrollToBottom();

    // Giới hạn 200 dòng log
    while (ui->logTable->rowCount() > 200) {
        ui->logTable->removeRow(0);
    }
}


// =====================================================
// Control Slots
// =====================================================

void MainWindow::startMonitoring()
{
    // Kiểm tra có thiết bị active không trước khi kết nối
    if (!DatabaseManager::instance().hasActiveDevices()) {
        QMessageBox::information(this, tr("Thông báo"),
            tr("Chưa có thiết bị nào được thêm vào hệ thống.\n"
               "Vui lòng vào Quản lý thiết bị và Quét để thêm thiết bị."));
        ui->systemStatusLabel->setText(tr("Chưa có thiết bị nào — vào Quản lý thiết bị để thêm"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:16px; font-weight:600; color:#90caf9; padding:8px;}"
        );
        return;
    }

    qDebug() << "[UI] Starting monitoring — connecting to MQTT broker...";

    ui->espStatusLabel->setText(tr("ESP32: Đang kết nối..."));
    ui->espStatusLabel->setStyleSheet("QLabel{color:#ff9800; font-weight:600;}");

    mqttClient->connectToBroker(MQTT_BROKER_HOST, MQTT_BROKER_PORT, MQTT_BROKER_USER, MQTT_BROKER_PASS);

    addLogEntry("System", "Bắt đầu giám sát — kết nối MQTT...");
}

void MainWindow::stopMonitoring()
{
    qDebug() << "[UI] Stopping monitoring";

    mqttClient->disconnectFromBroker();

    ui->espStatusLabel->setText(tr("ESP32: Disconnected"));
    ui->espStatusLabel->setStyleSheet("QLabel{color:#ef5350; font-weight:600;}");
    ui->systemStatusLabel->setText(tr("Trạng thái: Đã dừng giám sát"));

    addLogEntry("System", "Dừng giám sát");
}

void MainWindow::resetAlarm()
{
    setStatus(ui->fireStatusLabel, false);
    ui->bigAlarmLabel->setVisible(false);
    ui->buzzerStatusLabel->setText("OFF");
    ui->buzzerStatusLabel->setStyleSheet(
        "QLabel{background:#37474f; color:#b0bec5; padding:6px; border-radius:6px;}"
    );
    ui->systemStatusLabel->setText(tr("Trạng thái: BÌNH THƯỜNG"));
    ui->systemStatusLabel->setStyleSheet(
        "QLabel{font-size:18px; font-weight:700; color:#66bb6a; padding:8px;}"
    );

    // Gửi command reset đến ESP32
    if (mqttConnected) {
        mqttClient->publishCommand("RESET");
        addLogEntry("System", "Đã gửi lệnh RESET đến ESP32");
    }

    lastGasState = false;
    lastFlameState = false;
    addLogEntry("System", "Reset alarm");
}

void MainWindow::openAlarmHistory()
{
    HistoryDialog dialog(this);
    dialog.exec();
}

void MainWindow::openDeviceManagement()
{
    DeviceDialog dialog(this);
    dialog.exec();

    // Sau khi đóng dialog: kiểm tra lại thiết bị
    if (DatabaseManager::instance().hasActiveDevices()) {
        if (!mqttConnected) {
            startMonitoring();
        }
    } else {
        // Không còn thiết bị nào → dừng kết nối
        if (mqttConnected) {
            stopMonitoring();
        }
        ui->systemStatusLabel->setText(tr("Chưa có thiết bị nào — vào Quản lý thiết bị để thêm"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:16px; font-weight:600; color:#90caf9; padding:8px;}"
        );
        // Reset UI về trạng thái trống
        setStatus(ui->fireStatusLabel, false);
        ui->gasValueLabel->setText("---");
        ui->gasProgressBar->setValue(0);
        ui->buzzerStatusLabel->setText("OFF");
    }
}

void MainWindow::updateClock()
{
    ui->clockLabel->setText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
}


// =====================================================
// MQTT Data Slots — Nhận dữ liệu thật từ ESP32
// =====================================================

void MainWindow::onGasReceived(bool detected)
{
    // Chỉ xử lý nếu có thiết bị active
    if (!DatabaseManager::instance().hasActiveDevices()) return;

    // Cập nhật hiển thị gas
    if (detected) {
        ui->gasValueLabel->setText(tr("PHÁT HIỆN GAS"));
        ui->gasValueLabel->setStyleSheet("QLabel{color:#ef5350; font-weight:700;}");
        ui->gasProgressBar->setValue(1);
        ui->gasProgressBar->setStyleSheet("QProgressBar::chunk{background:#ef5350;}");
    } else {
        ui->gasValueLabel->setText(tr("An toàn"));
        ui->gasValueLabel->setStyleSheet("QLabel{color:#66bb6a; font-weight:700;}");
        ui->gasProgressBar->setValue(0);
        ui->gasProgressBar->setStyleSheet("QProgressBar::chunk{background:#66bb6a;}");
    }

    // Log khi trạng thái thay đổi
    if (detected != lastGasState) {
        lastGasState = detected;
        addLogEntry("MQ-2 Gas",
                     detected ? "⚠ PHÁT HIỆN GAS/KHÓI" : "✅ An toàn");
                     
        if (detected) {
            DatabaseManager::instance().addAlarm("Phát hiện Gas/Khói", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
        }
    }
}

void MainWindow::onFlameReceived(bool detected)
{
    // Chỉ xử lý nếu có thiết bị active
    if (!DatabaseManager::instance().hasActiveDevices()) return;

    setStatus(ui->fireStatusLabel, detected);

    // Log khi trạng thái thay đổi
    if (detected != lastFlameState) {
        lastFlameState = detected;
        addLogEntry("Cảm biến Lửa",
                     detected ? "🔥 PHÁT HIỆN LỬA" : "✅ An toàn");
                     
        if (detected) {
            DatabaseManager::instance().addAlarm("Phát hiện Lửa", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
        }
    }
}

void MainWindow::onStatusReceived(const QString &status)
{
    // Cập nhật trạng thái hệ thống từ ESP32
    if (status == QLatin1String("NORMAL")) {
        ui->systemStatusLabel->setText(tr("Trạng thái: BÌNH THƯỜNG ✅"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:18px; font-weight:700; color:#66bb6a; padding:8px;}"
        );
        ui->bigAlarmLabel->setVisible(false);

    } else if (status == QLatin1String("GAS")) {
        ui->systemStatusLabel->setText(tr("⚠ CẢNH BÁO: PHÁT HIỆN GAS/KHÓI"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:18px; font-weight:700; color:#ffa726; padding:8px;"
            "background:#3e2723; border-radius:6px;}"
        );
        ui->bigAlarmLabel->setVisible(false);

    } else if (status == QLatin1String("FLAME")) {
        ui->systemStatusLabel->setText(tr("🔥 CẢNH BÁO: PHÁT HIỆN LỬA"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:18px; font-weight:700; color:#ff7043; padding:8px;"
            "background:#3e2723; border-radius:6px;}"
        );
        ui->bigAlarmLabel->setVisible(false);

    } else if (status == QLatin1String("FIRE")) {
        ui->systemStatusLabel->setText(tr("🔥🔥 BÁO CHÁY: GAS + LỬA 🔥🔥"));
        ui->systemStatusLabel->setStyleSheet(
            "QLabel{font-size:20px; font-weight:800; color:white; padding:12px;"
            "background:#b71c1c; border-radius:8px;}"
        );
        ui->bigAlarmLabel->setVisible(true);
        ui->bigAlarmLabel->setStyleSheet(
            "QLabel{background:#b71c1c; color:white; font-size:28px; font-weight:800;"
            "border-radius:8px; padding:12px;}"
        );
        addLogEntry("SYSTEM", "🔥🔥 BÁO CHÁY: GAS + LỬA");

    } else if (status == QLatin1String("online")) {
        ui->espStatusLabel->setText(tr("ESP32: Online ✅"));
        ui->espStatusLabel->setStyleSheet("QLabel{color:#66bb6a; font-weight:600;}");
        addLogEntry("ESP32", "Online — kết nối thành công");

    } else if (status == QLatin1String("offline")) {
        ui->espStatusLabel->setText(tr("ESP32: Offline ❌"));
        ui->espStatusLabel->setStyleSheet("QLabel{color:#ef5350; font-weight:600;}");
        addLogEntry("ESP32", "Offline");
    }
}

void MainWindow::onBuzzerReceived(bool on)
{
    if (on) {
        ui->buzzerStatusLabel->setText("ON 🔔");
        ui->buzzerStatusLabel->setStyleSheet(
            "QLabel{background:#f57f17; color:black; padding:6px; border-radius:6px; font-weight:700;}"
        );
    } else {
        ui->buzzerStatusLabel->setText("OFF");
        ui->buzzerStatusLabel->setStyleSheet(
            "QLabel{background:#37474f; color:#b0bec5; padding:6px; border-radius:6px;}"
        );
    }
}

void MainWindow::onTelemetryReceived(const QJsonObject &data)
{
    // Cập nhật trạng thái hiển thị
    if (data.contains("status")) {
        onStatusReceived(data["status"].toString());
    }
    
    if (data.contains("gas_detected")) {
        onGasReceived(data["gas_detected"].toBool());
    } else if (data.contains("gasDetected")) {
        onGasReceived(data["gasDetected"].toBool());
    } else if (data.contains("gas")) {
        onGasReceived(data["gas"].toInt() == 1);
    }
    
    if (data.contains("flame_detected")) {
        onFlameReceived(data["flame_detected"].toBool());
    } else if (data.contains("flameDetected")) {
        onFlameReceived(data["flameDetected"].toBool());
    } else if (data.contains("flame")) {
        onFlameReceived(data["flame"].toInt() == 1);
    }
    
    if (data.contains("alarm")) {
        onBuzzerReceived(data["alarm"].toBool());
    } else if (data.contains("buzzer")) {
        onBuzzerReceived(data["buzzer"].toInt() == 1);
    }

    // Cập nhật RSSI (cường độ WiFi)
    if (data.contains("rssi")) {
        int rssi = data["rssi"].toInt();
        QString rssiText = QString("WiFi RSSI: %1 dBm").arg(rssi);
        if (rssi > -50) {
            rssiText += " (Tốt)";
            ui->rssiLabel->setStyleSheet("QLabel{color:#66bb6a;}");
        } else if (rssi > -70) {
            rssiText += " (TB)";
            ui->rssiLabel->setStyleSheet("QLabel{color:#ffa726;}");
        } else {
            rssiText += " (Yếu)";
            ui->rssiLabel->setStyleSheet("QLabel{color:#ef5350;}");
        }
        ui->rssiLabel->setText(rssiText);
    }

    // Cập nhật uptime
    if (data.contains("uptimeMs")) {
        qint64 uptimeMs = static_cast<qint64>(data["uptimeMs"].toDouble());
        int seconds = static_cast<int>((uptimeMs / 1000) % 60);
        int minutes = static_cast<int>((uptimeMs / 60000) % 60);
        int hours   = static_cast<int>((uptimeMs / 3600000) % 24);
        int days    = static_cast<int>(uptimeMs / 86400000);

        QString uptimeText;
        if (days > 0) {
            uptimeText = QString("Uptime: %1d %2h %3m %4s")
                         .arg(days).arg(hours).arg(minutes).arg(seconds);
        } else {
            uptimeText = QString("Uptime: %1h %2m %3s")
                         .arg(hours).arg(minutes).arg(seconds);
        }
        ui->uptimeLabel->setText(uptimeText);
    }
}


// =====================================================
// MQTT Connection Slots
// =====================================================

void MainWindow::onMqttConnectionChanged(bool connected)
{
    mqttConnected = connected;

    if (connected) {
        ui->mqttStatusLabel->setText(tr("MQTT: Connected ✅"));
        ui->mqttStatusLabel->setStyleSheet("QLabel{color:#66bb6a; font-weight:600;}");
        ui->espStatusLabel->setText(tr("ESP32: Đang chờ dữ liệu..."));
        ui->espStatusLabel->setStyleSheet("QLabel{color:#ffa726; font-weight:600;}");
        ui->systemStatusLabel->setText(tr("Trạng thái: Đã kết nối MQTT — chờ dữ liệu ESP32"));

        addLogEntry("MQTT", "Kết nối broker thành công");
    } else {
        ui->mqttStatusLabel->setText(tr("MQTT: Disconnected ❌"));
        ui->mqttStatusLabel->setStyleSheet("QLabel{color:#ef5350; font-weight:600;}");

        addLogEntry("MQTT", "Mất kết nối broker");
    }
}

void MainWindow::onMqttError(const QString &errorMessage)
{
    qDebug() << "[UI] MQTT error:" << errorMessage;
    addLogEntry("MQTT Error", errorMessage);

    statusBar()->showMessage(tr("MQTT Error: %1").arg(errorMessage), 5000);
}


// =====================================================
// Destructor
// =====================================================

MainWindow::~MainWindow()
{
    if (mqttClient) {
        mqttClient->disconnect();
    }
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    qApp->quit();
    event->accept();
}

void MainWindow::logout()
{
    qApp->exit(1000);
}
