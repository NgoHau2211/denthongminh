#include "mqttclient.h"
#include "database.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDebug>
#include <QDateTime>

// =====================================================
// MQTT 3.1.1 Packet Types
// =====================================================
namespace MqttPacketType {
    const quint8 CONNECT     = 0x10;
    const quint8 CONNACK     = 0x20;
    const quint8 PUBLISH     = 0x30;
    const quint8 PUBACK      = 0x40;
    const quint8 SUBSCRIBE   = 0x82;  // with QoS 1 flag
    const quint8 SUBACK      = 0x90;
    const quint8 PINGREQ     = 0xC0;
    const quint8 PINGRESP    = 0xD0;
    const quint8 DISCONNECT  = 0xE0;
}

// MQTT Topics (phải khớp với codenew.ino)
static const char *TOPIC_GAS           = "sensor/fire_alarm/gas";
static const char *TOPIC_FLAME         = "sensor/fire_alarm/flame";
static const char *TOPIC_STATUS        = "sensor/fire_alarm/status";
static const char *TOPIC_BUZZER        = "sensor/fire_alarm/buzzer";
static const char *TOPIC_SENSOR_STATUS = "sensor/fire_alarm/sensor_status";
static const char *TOPIC_COMMAND       = "sensor/fire_alarm/command";
static const char *TOPIC_TELEMETRY     = "sensor/fire_alarm/telemetry";


// =====================================================
// Constructor / Destructor
// =====================================================

MqttClient::MqttClient(QObject *parent)
    : QObject(parent)
    , m_socket(new QTcpSocket(this))
    , m_pingTimer(new QTimer(this))
    , m_reconnectTimer(new QTimer(this))
    , m_port(1883)
    , m_connected(false)
    , m_shouldConnect(false)
    , m_wildcardMode(false)
    , m_packetId(0)
{
    // Socket signals
    connect(m_socket, &QTcpSocket::connected,
            this, &MqttClient::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &MqttClient::onSocketDisconnected);
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_socket, &QAbstractSocket::errorOccurred,
            this, &MqttClient::onSocketError);
#else
    connect(m_socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
            this, &MqttClient::onSocketError);
#endif
    connect(m_socket, &QTcpSocket::readyRead,
            this, &MqttClient::onReadyRead);

    // Ping timer — giữ kết nối (mỗi 15 giây)
    m_pingTimer->setInterval(15000);
    connect(m_pingTimer, &QTimer::timeout, this, &MqttClient::sendPing);

    // Reconnect timer — thử kết nối lại (mỗi 5 giây)
    m_reconnectTimer->setInterval(5000);
    connect(m_reconnectTimer, &QTimer::timeout, this, &MqttClient::tryReconnect);
}

MqttClient::~MqttClient()
{
    disconnectFromBroker();
}

bool MqttClient::isConnected() const
{
    return m_connected;
}


// =====================================================
// Public Slots
// =====================================================

void MqttClient::connectToBroker(const QString &host, int port,
                                  const QString &user, const QString &password)
{
    m_host     = host;
    m_port     = port;
    m_user     = user;
    m_password = password;
    m_shouldConnect  = true;
    m_wildcardMode   = false;  // chế độ bình thường
    m_discoveredDevices.clear();

    qDebug() << "[MQTT] Connecting to" << host << ":" << port;

    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }

    m_socket->connectToHost(host, static_cast<quint16>(port));
}

/// Kết nối và quét wildcard để phát hiện tất cả thiết bị
void MqttClient::startDiscoveryScan(const QString &host, int port,
                                     const QString &user, const QString &password)
{
    m_host     = host;
    m_port     = port;
    m_user     = user;
    m_password = password;
    m_shouldConnect  = true;
    m_wildcardMode   = true;   // chế độ quét
    m_discoveredDevices.clear();

    qDebug() << "[MQTT] Starting discovery scan...";

    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }

    m_socket->connectToHost(host, static_cast<quint16>(port));
}

void MqttClient::disconnectFromBroker()
{
    m_shouldConnect = false;
    m_pingTimer->stop();
    m_reconnectTimer->stop();

    if (m_connected) {
        m_socket->write(buildDisconnectPacket());
        m_socket->flush();
    }

    m_connected = false;
    m_socket->abort();
    emit connectionStateChanged(false);
}

void MqttClient::publishCommand(const QString &command)
{
    publish(QString::fromLatin1(TOPIC_COMMAND), command.toUtf8());
}

void MqttClient::publish(const QString &topic, const QByteArray &payload, bool retain)
{
    if (!m_connected) {
        qDebug() << "[MQTT] Cannot publish — not connected";
        return;
    }

    QByteArray packet = buildPublishPacket(topic, payload, retain);
    m_socket->write(packet);
    m_socket->flush();
    qDebug() << "[MQTT] Published" << topic << ":" << payload;
}


// =====================================================
// Socket Slots
// =====================================================

void MqttClient::onSocketConnected()
{
    qDebug() << "[MQTT] TCP connected, sending CONNECT packet...";

    // Tạo client ID duy nhất
    QString clientId = QStringLiteral("QtFireAlarm_%1")
                       .arg(QDateTime::currentMSecsSinceEpoch() % 100000);

    QByteArray packet = buildConnectPacket(clientId, m_user, m_password);
    m_socket->write(packet);
    m_socket->flush();
}

void MqttClient::onSocketDisconnected()
{
    qDebug() << "[MQTT] TCP disconnected";
    m_connected = false;
    m_pingTimer->stop();
    emit connectionStateChanged(false);

    // Tự động reconnect nếu user vẫn muốn kết nối
    if (m_shouldConnect && !m_reconnectTimer->isActive()) {
        m_reconnectTimer->start();
    }
}

void MqttClient::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error);
    QString errMsg = m_socket->errorString();
    qDebug() << "[MQTT] Socket error:" << errMsg;
    emit errorOccurred(errMsg);

    if (m_shouldConnect && !m_reconnectTimer->isActive()) {
        m_reconnectTimer->start();
    }
}

void MqttClient::onReadyRead()
{
    m_readBuffer.append(m_socket->readAll());
    processPackets();
}

void MqttClient::sendPing()
{
    if (m_connected) {
        m_socket->write(buildPingreqPacket());
        m_socket->flush();
    }
}

void MqttClient::tryReconnect()
{
    if (!m_shouldConnect) {
        m_reconnectTimer->stop();
        return;
    }

    if (m_connected) {
        m_reconnectTimer->stop();
        return;
    }

    qDebug() << "[MQTT] Attempting reconnect...";
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }
    m_socket->connectToHost(m_host, static_cast<quint16>(m_port));
}


// =====================================================
// MQTT Protocol — Build Packets
// =====================================================

quint16 MqttClient::nextPacketId()
{
    m_packetId++;
    if (m_packetId == 0) m_packetId = 1;
    return m_packetId;
}

QByteArray MqttClient::encodeUtf8String(const QString &str)
{
    QByteArray utf8 = str.toUtf8();
    QByteArray result;
    result.append(static_cast<char>((utf8.size() >> 8) & 0xFF));
    result.append(static_cast<char>(utf8.size() & 0xFF));
    result.append(utf8);
    return result;
}

QByteArray MqttClient::encodeRemainingLength(int length)
{
    QByteArray encoded;
    do {
        quint8 byte = static_cast<quint8>(length % 128);
        length /= 128;
        if (length > 0) {
            byte |= 0x80;
        }
        encoded.append(static_cast<char>(byte));
    } while (length > 0);
    return encoded;
}

QByteArray MqttClient::buildConnectPacket(const QString &clientId,
                                           const QString &user,
                                           const QString &password)
{
    // Variable header
    QByteArray varHeader;
    // Protocol name "MQTT"
    varHeader.append(encodeUtf8String(QStringLiteral("MQTT")));
    // Protocol level: 4 (MQTT 3.1.1)
    varHeader.append(static_cast<char>(0x04));

    // Connect flags
    quint8 flags = 0x02; // Clean session
    if (!user.isEmpty()) {
        flags |= 0x80; // Username flag
        if (!password.isEmpty()) {
            flags |= 0x40; // Password flag
        }
    }
    varHeader.append(static_cast<char>(flags));

    // Keep alive: 30 seconds
    varHeader.append(static_cast<char>(0x00));
    varHeader.append(static_cast<char>(0x1E)); // 30

    // Payload
    QByteArray payload;
    payload.append(encodeUtf8String(clientId));
    if (!user.isEmpty()) {
        payload.append(encodeUtf8String(user));
        if (!password.isEmpty()) {
            payload.append(encodeUtf8String(password));
        }
    }

    // Fixed header
    QByteArray packet;
    packet.append(static_cast<char>(MqttPacketType::CONNECT));
    packet.append(encodeRemainingLength(varHeader.size() + payload.size()));
    packet.append(varHeader);
    packet.append(payload);

    return packet;
}

QByteArray MqttClient::buildSubscribePacket(quint16 packetId,
                                             const QString &topic, quint8 qos)
{
    // Variable header: packet identifier
    QByteArray varHeader;
    varHeader.append(static_cast<char>((packetId >> 8) & 0xFF));
    varHeader.append(static_cast<char>(packetId & 0xFF));

    // Payload: topic filter + QoS
    QByteArray payload;
    payload.append(encodeUtf8String(topic));
    payload.append(static_cast<char>(qos));

    // Fixed header
    QByteArray packet;
    packet.append(static_cast<char>(MqttPacketType::SUBSCRIBE));
    packet.append(encodeRemainingLength(varHeader.size() + payload.size()));
    packet.append(varHeader);
    packet.append(payload);

    return packet;
}

QByteArray MqttClient::buildPublishPacket(const QString &topic,
                                           const QByteArray &payload,
                                           bool retain)
{
    // Variable header: topic name (no packet ID for QoS 0)
    QByteArray varHeader;
    varHeader.append(encodeUtf8String(topic));

    // Fixed header
    quint8 fixedByte = MqttPacketType::PUBLISH;
    if (retain) fixedByte |= 0x01;

    QByteArray packet;
    packet.append(static_cast<char>(fixedByte));
    packet.append(encodeRemainingLength(varHeader.size() + payload.size()));
    packet.append(varHeader);
    packet.append(payload);

    return packet;
}

QByteArray MqttClient::buildPingreqPacket()
{
    QByteArray packet;
    packet.append(static_cast<char>(MqttPacketType::PINGREQ));
    packet.append(static_cast<char>(0x00));
    return packet;
}

QByteArray MqttClient::buildDisconnectPacket()
{
    QByteArray packet;
    packet.append(static_cast<char>(MqttPacketType::DISCONNECT));
    packet.append(static_cast<char>(0x00));
    return packet;
}


// =====================================================
// MQTT Protocol — Parse Incoming Packets
// =====================================================

void MqttClient::processPackets()
{
    while (m_readBuffer.size() >= 2) {
        // Đọc fixed header
        quint8 packetType = static_cast<quint8>(m_readBuffer.at(0)) & 0xF0;
        // quint8 flags      = static_cast<quint8>(m_readBuffer.at(0)) & 0x0F;

        // Decode remaining length
        int multiplier = 1;
        int remainingLength = 0;
        int lengthBytes = 0;

        for (int i = 1; i < m_readBuffer.size() && i < 5; i++) {
            quint8 byte = static_cast<quint8>(m_readBuffer.at(i));
            remainingLength += (byte & 0x7F) * multiplier;
            multiplier *= 128;
            lengthBytes++;
            if ((byte & 0x80) == 0) break;
        }

        // Kiểm tra đã nhận đủ dữ liệu chưa
        int totalPacketSize = 1 + lengthBytes + remainingLength;
        if (m_readBuffer.size() < totalPacketSize) {
            break; // Chờ thêm dữ liệu
        }

        // Lấy packet ra khỏi buffer
        QByteArray packet = m_readBuffer.left(totalPacketSize);
        m_readBuffer.remove(0, totalPacketSize);

        // Xử lý theo loại packet
        switch (packetType) {
        case MqttPacketType::CONNACK:
            handleConnack(packet);
            break;
        case MqttPacketType::PUBLISH:
            handlePublish(packet);
            break;
        case MqttPacketType::SUBACK:
            handleSuback(packet);
            break;
        case MqttPacketType::PINGRESP:
            handlePingresp();
            break;
        default:
            qDebug() << "[MQTT] Unknown packet type:" << Qt::hex << packetType;
            break;
        }
    }
}

void MqttClient::handleConnack(const QByteArray &packet)
{
    if (packet.size() < 4) return;

    quint8 returnCode = static_cast<quint8>(packet.at(3));

    if (returnCode == 0x00) {
        qDebug() << "[MQTT] CONNACK: Connection accepted!";
        m_connected = true;
        m_reconnectTimer->stop();
        m_pingTimer->start();
        emit connectionStateChanged(true);

        // Subscribe tất cả topics
        subscribeAllTopics();
    } else {
        QString errMsg;
        switch (returnCode) {
        case 0x01: errMsg = "Unacceptable protocol version"; break;
        case 0x02: errMsg = "Identifier rejected"; break;
        case 0x03: errMsg = "Server unavailable"; break;
        case 0x04: errMsg = "Bad username or password"; break;
        case 0x05: errMsg = "Not authorized"; break;
        default:   errMsg = QString("Unknown error: %1").arg(returnCode); break;
        }
        qDebug() << "[MQTT] CONNACK failed:" << errMsg;
        emit errorOccurred(errMsg);
    }
}

void MqttClient::handlePublish(const QByteArray &packet)
{
    if (packet.size() < 4) return;

    // Decode remaining length to find where variable header starts
    int idx = 1;
    int remainingLength = 0;
    int multiplier = 1;
    for (; idx < packet.size() && idx < 5; idx++) {
        quint8 byte = static_cast<quint8>(packet.at(idx));
        remainingLength += (byte & 0x7F) * multiplier;
        multiplier *= 128;
        if ((byte & 0x80) == 0) {
            idx++;
            break;
        }
    }

    if (idx + 2 > packet.size()) return;
    int topicLen = (static_cast<quint8>(packet.at(idx)) << 8)
                 | static_cast<quint8>(packet.at(idx + 1));
    idx += 2;

    if (idx + topicLen > packet.size()) return;
    QString topic = QString::fromUtf8(packet.mid(idx, topicLen));
    idx += topicLen;

    // Handle Packet Identifier if QoS > 0
    quint8 flags = static_cast<quint8>(packet.at(0)) & 0x0F;
    int qos = (flags >> 1) & 0x03;
    if (qos > 0) {
        if (idx + 2 > packet.size()) return;
        quint16 packetId = (static_cast<quint8>(packet.at(idx)) << 8) | static_cast<quint8>(packet.at(idx + 1));
        idx += 2;
        
        // Gửi PUBACK nếu QoS 1
        if (qos == 1) {
            QByteArray puback;
            puback.append(static_cast<char>(MqttPacketType::PUBACK));
            puback.append(static_cast<char>(0x02));
            puback.append(static_cast<char>((packetId >> 8) & 0xFF));
            puback.append(static_cast<char>(packetId & 0xFF));
            m_socket->write(puback);
            m_socket->flush();
        }
    }

    // Payload
    QByteArray payload = packet.mid(idx);

    qDebug() << "[MQTT] Received:" << topic << "=" << payload;
    dispatchMessage(topic, payload);
}

void MqttClient::handleSuback(const QByteArray &packet)
{
    Q_UNUSED(packet);
    qDebug() << "[MQTT] SUBACK received — subscription confirmed";
}

void MqttClient::handlePingresp()
{
    // Broker trả lời ping — kết nối OK
}


// =====================================================
// Subscribe & Dispatch
// =====================================================

void MqttClient::subscribeAllTopics()
{
    if (m_wildcardMode) {
        // Chế độ quét: subscribe wildcard để phát hiện tất cả thiết bị
        qDebug() << "[MQTT] Wildcard discovery scan: subscribing home/fire-alarm/+/telemetry";
        QByteArray pkt = buildSubscribePacket(nextPacketId(), "home/fire-alarm/+/telemetry", 0);
        m_socket->write(pkt);
        // Cũng subscribe topic cũ không có deviceID (tương thích ngược)
        pkt = buildSubscribePacket(nextPacketId(), "home/fire-alarm/telemetry", 0);
        m_socket->write(pkt);
        pkt = buildSubscribePacket(nextPacketId(), "sensor/fire_alarm/telemetry", 0);
        m_socket->write(pkt);
    } else {
        // Chế độ bình thường: chỉ nhận dữ liệu từ các thiết bị của người dùng hiện tại
        qDebug() << "[MQTT] Subscribing to user's active fire alarm devices...";

        QList<Device> activeDevices = DatabaseManager::instance().getActiveDevices();
        if (activeDevices.isEmpty()) {
            qDebug() << "[MQTT] No active devices for current user, not subscribing to anything.";
        }

        for (const Device &d : activeDevices) {
            QString prefix = d.topicPrefix;
            // Xóa dấu / ở cuối nếu có
            if (prefix.endsWith("/")) {
                prefix.chop(1);
            }
            
            // Subscribe từng topic telemetry, gas, flame, status cho thiết bị này
            QByteArray pkt = buildSubscribePacket(nextPacketId(), prefix + "/telemetry", 0);
            m_socket->write(pkt);
            pkt = buildSubscribePacket(nextPacketId(), prefix + "/gas", 0);
            m_socket->write(pkt);
            pkt = buildSubscribePacket(nextPacketId(), prefix + "/flame", 0);
            m_socket->write(pkt);
            pkt = buildSubscribePacket(nextPacketId(), prefix + "/status", 0);
            m_socket->write(pkt);
            
            qDebug() << "[MQTT] Subscribed to:" << prefix + "/#";
        }
    }
    m_socket->flush();
}

void MqttClient::dispatchMessage(const QString &topic, const QByteArray &payload)
{
    QString data = QString::fromUtf8(payload).trimmed();

    // ─── Chế độ quét wildcard: phát hiện thiết bị từ topic ───
    if (m_wildcardMode) {
        // Phân tích topic để lấy deviceId
        // Ví dụ: "home/fire-alarm/ESP32_1a2b3c/telemetry" -> deviceId = "ESP32_1a2b3c"
        QStringList parts = topic.split('/');
        QString deviceId;
        QString topicPrefix;

        if (parts.size() >= 4) {
            // dạng: home/fire-alarm/{deviceId}/telemetry
            deviceId    = parts[2];
            topicPrefix = parts[0] + "/" + parts[1] + "/" + parts[2];
        } else if (parts.size() == 3) {
            // dạng cũ: home/fire-alarm/telemetry hoặc sensor/fire_alarm/telemetry
            deviceId    = "ESP32_default";
            topicPrefix = parts[0] + "/" + parts[1];
        } else {
            deviceId    = "ESP32_unknown";
            topicPrefix = topic;
        }

        // Chỉ emit mỗi deviceId 1 lần
        if (!m_discoveredDevices.contains(deviceId)) {
            m_discoveredDevices.append(deviceId);
            qDebug() << "[MQTT] Discovered device:" << deviceId << "at prefix:" << topicPrefix;
            emit deviceDiscovered(deviceId, topicPrefix);
        }
        return; // Không xử lý data trong chế độ quét
    }

    // ─── Chế độ bình thường: xử lý data sensor ───
    if (topic == QLatin1String(TOPIC_GAS)) {
        emit gasReceived(data == QLatin1String("1"));
    }
    else if (topic == QLatin1String(TOPIC_FLAME)) {
        emit flameReceived(data == QLatin1String("1"));
    }
    else if (topic == QLatin1String(TOPIC_STATUS)) {
        emit statusReceived(data);
    }
    else if (topic == QLatin1String(TOPIC_BUZZER)) {
        emit buzzerReceived(data == QLatin1String("1"));
    }
    else if (topic == QLatin1String(TOPIC_TELEMETRY)) {
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            emit telemetryReceived(doc.object());
        } else {
            qDebug() << "[MQTT] Telemetry JSON parse error:" << err.errorString();
        }
    }
    else {
        // Topic có dạng home/fire-alarm/{deviceId}/{type}
        // Xử lý dữ liệu từ các thiết bị có deviceId trong topic
        QStringList parts = topic.split('/');
        if (parts.size() >= 4) {
            QString type = parts.last();
            if (type == "gas") {
                emit gasReceived(data == "1");
            } else if (type == "flame") {
                emit flameReceived(data == "1");
            } else if (type == "status") {
                emit statusReceived(data);
            } else if (type == "buzzer") {
                emit buzzerReceived(data == "1");
            } else if (type == "telemetry") {
                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
                if (err.error == QJsonParseError::NoError && doc.isObject()) {
                    emit telemetryReceived(doc.object());
                }
            }
        }
    }
}
