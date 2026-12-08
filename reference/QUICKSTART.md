# Hướng dẫn chạy và test Hệ thống cảnh báo cháy

## 1. Chạy ứng dụng trên Raspberry Pi

```bash
cd /home/ngocanh/hello/build
./hello
```

Hoặc chạy với XDisplay nếu dùng SSH:
```bash
export DISPLAY=:0
./hello
```

## 2. Giao diện hiện tại

Ứng dụng chạy ở **chế độ Simulation** - tạo dữ liệu ngẫu nhiên để test giao diện:

### Các phần chính:
- **Flame Sensor (Cảm biến lửa)**: Hiển thị trạng thái phát hiện/không phát hiện
- **MQ-2 Gas Sensor (Cảm biến khí)**: Hiển thị giá trị PPM với màu:
  - 🟢 **Green** (0-199 ppm): An toàn
  - 🟡 **Yellow** (200-399 ppm): Cảnh báo  
  - 🔴 **Red** (400+ ppm): Nguy hiểm
- **Gas Chart**: Biểu đồ lịch sử 100 giá trị cuối
- **Log Table**: Ghi lại tất cả sự kiện với thời gian
- **Buzzer Status**: Hiển thị trạng thái chuông báo
- **Big Alarm Label**: Cảnh báo lớn khi phát hiện lửa

### Nút điều khiển:
- **Start Monitoring**: Bắt đầu chế độ simulation
- **Stop Monitoring**: Dừng simulation
- **Reset Alarm**: Xóa cảnh báo
- **Test Buzzer**: Test còi

## 3. Thêm MQTT sau này

Khi bạn muốn kết nối MQTT thực sự (từ cảm biến MQ-2 hoặc ESP32):

### Cài đặt Qt MQTT từ source:
```bash
git clone https://github.com/qt/qtmqtt.git
cd qtmqtt
qmake
make
sudo make install
```

Hoặc dùng PyMQTT để gửi dữ liệu test:

### Cài Mosquitto broker:
```bash
sudo apt-get install mosquitto mosquitto-clients
sudo systemctl start mosquitto
```

### Test gửi dữ liệu:
```bash
# Flame sensor alarm
mosquitto_pub -h localhost -t "sensor/fire" -m "1"

# Gas sensor reading
mosquitto_pub -h localhost -t "sensor/gas" -m "350"

# Buzzer on
mosquitto_pub -h localhost -t "sensor/buzzer" -m "1"
```

## 4. Code hiện tại

- ✅ **mainwindow.h/cpp**: Xử lý UI + simulation
- ✅ **mainwindow.ui**: Giao diện XML
- ✅ **gaschart.cpp/h**: Biểu đồ khí
- ✅ **login.cpp/h**: Đăng nhập (optional)
- ✅ **CMakeLists.txt**: Build configuration

## 5. Cấu trúc để thêm MQTT sau

Khi cần MQTT, sửa `setupMqtt()` từ mainwindow.cpp:

```cpp
void MainWindow::setupMqtt()
{
    mqttClient = new QMqttClient(this);
    mqttClient->setHostname("192.168.x.x");  // IP MQTT broker
    mqttClient->setPort(1883);
    
    connect(mqttClient, &QMqttClient::connected, this, &MainWindow::onMqttConnected);
    connect(mqttClient, &QMqttClient::disconnected, this, &MainWindow::onMqttDisconnected);
    connect(mqttClient, QOverload<QMqttClient::ClientError>::of(&QMqttClient::error),
            this, &MainWindow::onMqttConnectionError);
}
```

## 6. Thêm dòng này vào mainwindow.h nếu dùng MQTT:
```cpp
#include <QMqttClient>
```

Rồi bỏ comment `setupMqtt()` trong constructor và implement các hàm MQTT.

---

**Hiện tại**: Giao diện + simulation hoàn chỉnh, sẵn sàng test
**Tiếp theo**: Thêm MQTT khi bạn có cảm biến thực tế
