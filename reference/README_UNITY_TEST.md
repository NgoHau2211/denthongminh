# BÁO CÁO TOÀN DIỆN 30 KỊCH BẢN KIỂM THỬ UNITY TEST CHO DỰ ÁN ESP32

Dự án đã mở rộng đầy đủ **30 Kịch bản kiểm thử (Test Cases)** chuyên sâu, bao phủ mọi trường hợp hoạt động bình thường, biên giới hạn (edge case), xung nhiễu và sự cố phần cứng/mạng.

---

## BẢNG CHI TIẾT 30 TEST CASES

### NHÓM 1: CẢM BIẾN 1 - KHÍ GAS MQ-2 (GPIO 35 & ADC)
| Mã Test | Tên Test Case | Mục đích kiểm thử | Dữ liệu giả mô phỏng (Mock Data) | Kết quả kỳ vọng |
|---|---|---|---|---|
| `TC_GAS_01` | Khởi tạo mặc định an toàn | Đảm bảo hệ thống khi vừa boot không báo động sai | Giá trị khởi tạo từ `init()` | `isDetected = false`, `count = 0` |
| `TC_GAS_02` | Không khí sạch 10 chu kỳ | Kiểm tra hoạt động ổn định trong môi trường sạch | Chuỗi 10 mẫu `{LOW, LOW, ...}` | `isDetected = false` liên tục |
| `TC_GAS_03` | Lọc xung nhiễu 1 chu kỳ | Khử xung gai điện áp nhấp nháy 1 lần | Chuỗi `{HIGH, LOW, LOW}` | Bộ đếm = 1 rồi tự reset về 0 |
| `TC_GAS_04` | Lọc nhiễu 4 lần sát ngưỡng | Khử chuỗi xung nhiễu dài nhưng chưa đủ 5 lần | Chuỗi 4 lần `{HIGH, HIGH, HIGH, HIGH, LOW}` | Không báo động, reset về 0 |
| `TC_GAS_05` | Xác nhận Gas đúng 5 chu kỳ | Kích hoạt cảnh báo khi phát hiện rò rỉ thật | Chuỗi 5 lần `{HIGH, HIGH, HIGH, HIGH, HIGH}` | Đúng chu kỳ thứ 5: `isDetected = true` |
| `TC_GAS_06` | Duy trì báo động kéo dài | Duy trì cảnh báo khi nồng độ gas còn cao | Chuỗi 8 lần `HIGH` liên tục | Giữ nguyên trạng thái báo động |
| `TC_GAS_07` | Tự phục hồi khi gas tan | Tắt báo động khi không khí sạch trở lại | Đang báo động -> Nhận 1 mẫu `{LOW}` | `isDetected = false`, `count = 0` |
| `TC_GAS_08` | Gas chập chờn ngắt quãng | Không báo động sai khi tín hiệu đứt đoạn | Chuỗi chập chờn `{HIGH, HIGH, LOW, HIGH, ...}` | Không đủ 5 lần liên tục -> Không báo |
| `TC_GAS_09` | Đọc ADC = 0 | Kiểm tra hiệu chuẩn không khí tuyệt đối sạch | ADC = 0 (tương ứng 0 PPM) | `PPM = 0`, không kích hoạt ngưỡng |
| `TC_GAS_10` | Đọc ADC cực đại 4095 | Kiểm tra nồng độ khí gas vượt ngưỡng nguy hiểm | ADC = 4095 (tương ứng 1000 PPM) | Ngưỡng 400 PPM: Báo động nguy hiểm |

---

### NHÓM 2: CẢM BIẾN 2 - LỬA FLAME SENSOR (GPIO 34) & BÁO CHÁY
| Mã Test | Tên Test Case | Mục đích kiểm thử | Dữ liệu giả mô phỏng (Mock Data) | Kết quả kỳ vọng |
|---|---|---|---|---|
| `TC_FLAME_01` | Khởi tạo mặc định | Kiểm tra trạng thái an toàn ban đầu | Giá trị khởi tạo mặc định | `isDetected = false` |
| `TC_FLAME_02` | Môi trường không có lửa | Kiểm tra đọc liên tục khi không có tia lửa | Chuỗi 6 mẫu `{LOW, LOW, ...}` | `isDetected = false` |
| `TC_FLAME_03` | Lọc chớp sáng đèn flash | Khử nhiễu ánh sáng chớp tắt 1 chu kỳ | Chuỗi `{HIGH, LOW, LOW}` | Reset về 0, không báo động giả |
| `TC_FLAME_04` | Lọc nhiễu quang 3 chu kỳ | Khử nhiễu ánh sáng mặt trời/đèn huỳnh quang | Chuỗi 3 lần `{HIGH, HIGH, HIGH, LOW}` | Reset về 0, không báo động giả |
| `TC_FLAME_05` | Xác nhận lửa đúng 5 chu kỳ | Kích hoạt báo động khi ngọn lửa cháy ổn định | Chuỗi 5 chu kỳ `HIGH` liên tiếp | `isDetected = true` |
| `TC_FLAME_06` | Tự tắt khi dập lửa | Tắt cảnh báo khi ngọn lửa bị dập tắt | Đang báo động -> Nhận 1 mẫu `{LOW}` | `isDetected = false` |
| `TC_FLAME_07` | Ma trận báo động: Normal | Hệ thống bình thường (Gas=0, Flame=0) | Cặp `(0, 0)` | `ALARM_NORMAL`, Buzzer = OFF |
| `TC_FLAME_08` | Ma trận báo động: Gas | Cảnh báo rò rỉ khí gas (Gas=1, Flame=0) | Cặp `(1, 0)` | `ALARM_GAS_WARNING`, Buzzer = ON |
| `TC_FLAME_09` | Ma trận báo động: Lửa | Cảnh báo phát hiện tia lửa (Gas=0, Flame=1) | Cặp `(0, 1)` | `ALARM_FLAME_WARNING`, Buzzer = ON |
| `TC_FLAME_10` | Ma trận báo động: BÁO CHÁY | BÁO CHÁY NGUY CẤP (Gas=1, Flame=1) | Cặp `(1, 1)` | `ALARM_FIRE_CRITICAL`, Buzzer = ON |

---

### NHÓM 3: TRUYỀN THÔNG - KẾT NỐI WIFI / BLE
| Mã Test | Tên Test Case | Mục đích kiểm thử | Dữ liệu giả mô phỏng (Mock Data) | Kết quả kỳ vọng |
|---|---|---|---|---|
| `TC_WIFI_01` | Khởi tạo WiFi Manager | Kiểm tra thông số SSID, Pass, Max Retries | Cấu hình ban đầu | `state = WIFI_DISCONNECTED` |
| `TC_WIFI_02` | Kết nối thành công ngay | Kết nối thành công ở chu kỳ đầu tiên | Phản hồi `WL_CONNECTED` ngay bước 1 | `state = WIFI_CONNECTED`, lưu IP |
| `TC_WIFI_03` | Kết nối sau 4 chu kỳ chờ | Kết nối thành công sau thời gian bắt tay sóng | Chuỗi `{IDLE, IDLE, IDLE, CONNECTED}` | `state = WIFI_CONNECTED` |
| `TC_WIFI_04` | Xử lý Timeout | Ngắt kết nối an toàn khi thử quá 20 lần | Chuỗi `DISCONNECTED` 20 lần | `state = WIFI_TIMEOUT` |
| `TC_WIFI_05` | Sai mật khẩu WiFi | Nhận diện lỗi xác thực từ Router | Phản hồi `WL_CONNECT_FAILED` | `state = WIFI_AUTH_ERROR` |
| `TC_WIFI_06` | Phát hiện mất mạng | Nhận diện sự cố rớt mạng đột ngột | `CONNECTED` -> `CONNECTION_LOST` | `state = WIFI_DISCONNECTED` |
| `TC_WIFI_07` | Giữ thời gian chờ Retry | Không spam kết nối khi mới rớt mạng | Thời gian chờ 2300ms (< 5000ms) | Giữ nguyên `DISCONNECTED` chờ |
| `TC_WIFI_08` | Tự động Reconnect | Tự kết nối lại sau khoảng thời gian 5000ms | Sau 5000ms -> Thử lại -> `CONNECTED` | Tự động phục hồi kết nối thành công |
| `TC_WIFI_09` | Phân loại 4 mức RSSI | Đo và phân loại chất lượng cường độ sóng | RSSI: -45, -65, -78, -95 dBm | `EXCELLENT`, `GOOD`, `WEAK`, `POOR` |
| `TC_WIFI_10` | RSSI biên / Mất sóng | Xử lý giá trị lỗi hoặc không có sóng | RSSI = 0 dBm hoặc < -120 dBm | Phân loại `NO_SIGNAL` chính xác |
