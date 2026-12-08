#ifndef MQTTCLIENT_H
#define MQTTCLIENT_H

#include <QObject>
#include <QJsonObject>
#include <QTcpSocket>
#include <QTimer>
#include <QString>
#include <QByteArray>
#include <QVector>

/**
 * MqttClient — Pure Qt MQTT 3.1.1 client (không cần thư viện ngoài)
 *
 * Triển khai protocol MQTT 3.1.1 trực tiếp trên QTcpSocket.
 * Hỗ trợ: CONNECT, SUBSCRIBE, PUBLISH, PINGREQ/PINGRESP, DISCONNECT
 *
 * Thiết kế cho project cảnh báo cháy:
 *   ESP32 (cảm biến) ──WiFi──> MQTT Broker ──WiFi──> Qt App (dashboard)
 */
class MqttClient : public QObject
{
    Q_OBJECT

public:
    explicit MqttClient(QObject *parent = nullptr);
    ~MqttClient();

    bool isConnected() const;

public slots:
    /// Kết nối đến MQTT broker (chế độ bình thường)
    void connectToBroker(const QString &host, int port = 1883,
                         const QString &user = QString(),
                         const QString &password = QString());

    /// Kết nối và quét wildcard để phát hiện tất cả thiết bị
    /// Khi phát hiện thiết bị mới sẽ emit signal deviceDiscovered(deviceId, topicPrefix)
    void startDiscoveryScan(const QString &host, int port = 1883,
                            const QString &user = QString(),
                            const QString &password = QString());

    /// Ngắt kết nối
    void disconnectFromBroker();

    /// Gửi command đến ESP32 qua topic "home/fire-alarm/command"
    void publishCommand(const QString &command);

    /// Publish tùy ý
    void publish(const QString &topic, const QByteArray &payload, bool retain = false);

signals:
    // ─── Dữ liệu sensor ─────────────────────────
    void gasReceived(bool detected);
    void flameReceived(bool detected);
    void statusReceived(const QString &status);
    void buzzerReceived(bool on);
    void telemetryReceived(const QJsonObject &data);

    // ─── Thiết bị được phát hiện (quét wildcard) ─────
    /// Phát hiện thiết bị mới qua wildcard scan
    /// deviceId: ví dụ "ESP32_1a2b3c", topicPrefix: "home/fire-alarm/ESP32_1a2b3c"
    void deviceDiscovered(const QString &deviceId, const QString &topicPrefix);

    // ─── Trạng thái kết nối ─────────────────────
    void connectionStateChanged(bool connected);
    void errorOccurred(const QString &errorMessage);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onReadyRead();
    void sendPing();
    void tryReconnect();

private:
    QTcpSocket *m_socket;
    QTimer     *m_pingTimer;
    QTimer     *m_reconnectTimer;

    QString m_host;
    int     m_port;
    QString m_user;
    QString m_password;
    bool    m_connected;        // MQTT CONNACK received
    bool    m_shouldConnect;    // user wants connection
    bool    m_wildcardMode;     // true = quét wildcard để phát hiện thiết bị
    QStringList m_discoveredDevices; // danh sách deviceId đã phát hiện
    quint16 m_packetId;

    QByteArray m_readBuffer;

    // ─── MQTT Protocol helpers ──────────────────
    quint16 nextPacketId();

    // Build packets
    QByteArray buildConnectPacket(const QString &clientId,
                                  const QString &user,
                                  const QString &password);
    QByteArray buildSubscribePacket(quint16 packetId,
                                    const QString &topic, quint8 qos = 0);
    QByteArray buildPublishPacket(const QString &topic,
                                  const QByteArray &payload,
                                  bool retain = false);
    QByteArray buildPingreqPacket();
    QByteArray buildDisconnectPacket();

    // Encode helpers
    static QByteArray encodeUtf8String(const QString &str);
    static QByteArray encodeRemainingLength(int length);

    // Parse incoming
    void processPackets();
    void handleConnack(const QByteArray &packet);
    void handlePublish(const QByteArray &packet);
    void handleSuback(const QByteArray &packet);
    void handlePingresp();

    // Subscribe to fire alarm topics
    void subscribeAllTopics();

    // Dispatch received messages to signals
    void dispatchMessage(const QString &topic, const QByteArray &payload);
};

#endif // MQTTCLIENT_H
