# BÀI 01: TỔNG QUAN CÔNG NGHỆ LORA VÀ CÁC THAM SỐ LỚP VẬT LÝ (PHY)

> Tóm tắt: Tìm hiểu sự khác biệt giữa LoRa và LoRaWAN, nguyên lý điều chế Chirp Spread Spectrum, cách cân bằng 3 tham số SF, BW, CR và công thức tính Time-on-Air theo Datasheet SX1278.

---

## 1. LoRa Là Gì? Phân Biệt LoRa Và LoRaWAN

Trong các dự án IoT, khái niệm **LoRa** và **LoRaWAN** thường được nhắc cùng nhau nhưng chúng đảm nhiệm hai tầng tách biệt trong mô hình mạng:

- **LoRa (Long Range)** là công nghệ điều chế vô tuyến nằm ở **lớp vật lý (Physical Layer - PHY)** thuộc sở hữu của Semtech. LoRa quy định cách mã hóa dữ liệu nhị phân thành tín hiệu RF để truyền qua không gian với tầm xa lớn, độ nhạy thu cực cao và khả năng chống nhiễu vượt trội.
- **LoRaWAN** là chuẩn giao thức mạng ở **lớp MAC và Network Layer** (do liên minh LoRa Alliance định nghĩa), hoạt động bên trên lớp vật lý LoRa để quản lý định danh thiết bị, bảo mật AES-128, điều chỉnh tốc độ thích ứng (ADR), phân lớp hoạt động (Class A, B, C) và kết nối lên Server qua Gateway.

| Tiêu Chí So Sánh | LoRa (Lớp Vật Lý - PHY) | LoRaWAN (Lớp Giao Thức - MAC/Network) |
| :--- | :--- | :--- |
| **Phạm vi xử lý** | Điều chế sóng mang, SF, BW, CR, Preamble, CRC phần cứng | Định tuyến gói tin, Join mạng, mã hóa AES-128, quản lý Gateway |
| **Mô hình phù hợp** | Điểm-điểm (P2P), mạng Star nội bộ đơn giản | Hệ thống IoT diện rộng hàng trăm/nghìn node kết nối Cloud |
| **Yêu cầu phần cứng** | Chỉ cần MCU (như STM32F103) + chip transceiver SX1278 | Node + Gateway đa kênh (như SX1301/SX1302) + Network Server |

> [!NOTE]
> Khi lập trình trực tiếp chip SX1278 với STM32 qua giao tiếp SPI, bạn đang làm việc trực tiếp ở **tầng vật lý LoRa (LoRa PHY)**. Nắm chắc tầng PHY giúp bạn làm chủ hoàn toàn mọi kết nối P2P cũng như tạo nền tảng vững chắc nếu sau này triển khai ngăn xếp LoRaWAN.

---

## 2. Nguyên Lý Điều Chế Chirp Spread Spectrum (CSS)

Khác với các kỹ thuật điều chế băng hẹp truyền thống như **FSK** (Frequency Shift Keying) hay **OOK** (On-Off Keying), modem LoRa sử dụng kỹ thuật trải phổ **Chirp Spread Spectrum (CSS)** kết hợp mã sửa lỗi tiến (**Forward Error Correction - FEC**):

1. **Tín hiệu Chirp**: Một symbol LoRa được tạo thành từ tín hiệu **chirp** có biên độ không đổi (constant envelope), tần số quét tuyến tính theo thời gian trong toàn bộ dải thông kênh $BW$. Giá trị dữ liệu của symbol được biểu diễn qua độ dịch pha/tần số tại thời điểm bắt đầu của chirp.
2. **Giải điều chế dưới ngưỡng nhiễu (Negative SNR)**: Nhờ mỗi bit thông tin được trải ra thành hàng chục đến hàng nghìn chip, bộ giải điều chế tương quan của SX1278 có thể phục hồi chính xác tín hiệu ngay cả khi công suất tín hiệu yếu hơn nền nhiễu tới **-20 dB** (tại **SF12**). Theo Datasheet Semtech, độ nhạy của LoRa tốt hơn FSK tối thiểu **8 dB** ở tốc độ cao nhất và hơn **20 dB** khi dùng thạch anh giá rẻ **20 ppm**.
3. **Tính trực giao giữa các Spreading Factor**: Các gói tin sử dụng $SF$ khác nhau (**SF6** đến **SF12**) gần như trực giao với nhau. Điều này cho phép nhiều thiết bị phát trên cùng một tần số với các $SF$ khác nhau mà ít gây can nhiễu chéo.
4. **Khả năng kháng nhiễu và nới lỏng sai số thạch anh**:
   - Chịu được nhiễu đồng kênh GMSK lên tới **20 dB** và nhiễu sóng liên tục (CW) từ **5 dB** (**SF7**) đến **19.5 dB** (**SF12**).
   - Sai số lệch tần số tối đa cho phép giữa bên phát và bên thu lên tới **±25% × BW** (riêng ở mức SF10, SF11, SF12, Datasheet Table 10 giới hạn chặt hơn ở mức **±200 ppm**, **±100 ppm** và **±50 ppm**).

---

## 3. Ba Tham Số PHY Cốt Lõi Và Sự Đánh Đổi

Khi cấu hình SX1278, người thiết kế kiểm soát liên kết vô tuyến thông qua 3 tham số chính. Tăng tầm xa luôn đi kèm đánh đổi về tốc độ dữ liệu và thời gian chiếm kênh.

### 3.1 Spreading Factor (SF6 đến SF12)

$SF$ biểu thị logarit cơ số 2 của số lượng chip trên một symbol ($\text{Chips / symbol} = 2^{SF}$). Theo **Table 13** của Datasheet SX1278:

| Spreading Factor | Số Chip / Symbol ($2^{SF}$) | Ngưỡng SNR Yêu Cầu | Đặc Điểm Ứng Dụng |
| :---: | :---: | :---: | :--- |
| **SF6** | 64 | -5.0 dB | Tốc độ cao nhất; **bắt buộc dùng Implicit Header** |
| **SF7** | 128 | -7.5 dB | Cân bằng tốt giữa tốc độ và cự ly (phổ biến nhất) |
| **SF8** | 256 | -10.0 dB | Tăng nhẹ độ nhạy thêm ~2.5 dB |
| **SF9** | 512 | -12.5 dB | Phù hợp khu vực có vật cản hoặc nhiễu trung bình |
| **SF10** | 1024 | -15.0 dB | Tầm xa, thời gian phát bắt đầu dài đáng kể |
| **SF11** | 2048 | -17.5 dB | Tầm rất xa; cần bật `LowDataRateOptimize` ở BW ≤ 125 kHz |
| **SF12** | 4096 | -20.0 dB | Độ nhạy tối đa; thời gian phát rất dài, tiêu hao pin lớn |

> [!IMPORTANT]
> Cả bên phát (TX) và bên thu (RX) bắt buộc cấu hình **cùng một giá trị SF**. Riêng **SF6** là trường hợp đặc biệt theo Datasheet mục 4.1.1.2, yêu cầu thiết lập đủ 4 điểm sau:
> 1. Đặt `SpreadingFactor = 6` trong `RegModemConfig2` (`0x1E`).
> 2. Chuyển sang **Implicit Header Mode** (`ImplicitHeaderModeOn = 1` trong `RegModemConfig1`).
> 3. Đặt `DetectionOptimize` (bits 2:0 của thanh ghi `0x31`) bằng `0b101` (`0x05`).
> 4. Ghi `0x0C` vào thanh ghi `RegDetectionThreshold` (`0x37`).
> Khi quay lại **SF7–SF12**, phải khôi phục `0x31[2:0] = 0x03` và `0x37 = 0x0A`.

### 3.2 Signal Bandwidth (BW)

Trong LoRa, $BW$ là **băng thông toàn kênh (double-sideband)**, hỗ trợ 10 mức từ **7.8 kHz** đến **500 kHz** (cài tại bits 7:4 của `RegModemConfig1` `0x1D`):

| Giá Trị Bit `Bw[7:4]` | Giá Trị Byte (`<< 4`) | Băng Thông (kHz) | Yêu Cầu Phần Cứng Theo Datasheet |
| :---: | :---: | :---: | :--- |
| `0000` | `0x00` | 7.8 | Khuyến nghị dùng TCXO |
| `0001` | `0x10` | 10.4 | Khuyến nghị dùng TCXO |
| `0010` | `0x20` | 15.6 | Khuyến nghị dùng TCXO |
| `0011` | `0x30` | 20.8 | Khuyến nghị dùng TCXO |
| `0100` | `0x40` | 31.25 | Khuyến nghị dùng TCXO |
| `0101` | `0x50` | 41.7 | Khuyến nghị dùng TCXO |
| `0110` | `0x60` | 62.5 | Dùng được thạch anh thường (XTAL) |
| `0111` | `0x70` | 125 | Chuẩn mặc định phổ biến nhất |
| `1000` | `0x80` | 250 | Không hỗ trợ ở dải tần 169 MHz (Band 3) |
| `1001` | `0x90` | 500 | Không hỗ trợ ở 169 MHz; cần áp dụng Errata tối ưu độ nhạy |

> [!WARNING]
> Theo Datasheet Table 12, mọi cấu hình có **BW < 62.5 kHz** đều cần **TCXO 32 MHz** độ ổn định cao thay cho thạch anh thường, vì băng thông quá hẹp khiến sai số tần số tương đối dễ vượt ngưỡng ±25% × BW.

### 3.3 Coding Rate (CR)

LoRa sử dụng mã sửa lỗi tiến vòng để sửa các lỗi bit cục bộ trên đường truyền (cài tại bits 3:1 của `RegModemConfig1`):

| Giá Trị `CodingRate[3:1]` | Tỷ Lệ Mã Hóa ($CR$) | Hệ Số Dư Thừa (Overhead) | Ghi Chú |
| :---: | :---: | :---: | :--- |
| `001` (CR = 1) | 4/5 | 1.25 | Mặc định, tối ưu tốc độ |
| `010` (CR = 2) | 4/6 | 1.50 | Cân bằng chống nhiễu vừa |
| `011` (CR = 3) | 4/7 | 1.75 | Chống nhiễu khá tốt |
| `100` (CR = 4) | 4/8 | 2.00 | Khả năng sửa lỗi cao nhất (Header luôn dùng 4/8) |

---

## 4. Cấu Trúc Gói Tin LoRa Và Công Thức Time-on-Air (ToA)

### 4.1 Cấu trúc một khung truyền vật lý

Một gói tin LoRa gồm 3 phần nối tiếp nhau:

<p align="center">
  <img src="images/lora_packet_structure.svg" width="900" alt="Cấu trúc gói tin vật lý LoRa theo Datasheet Figure 6">
</p>

- **Preamble**: Chuỗi chirp giúp bộ thu đồng bộ thời gian và tần số. Thanh ghi `RegPreamble` mặc định bằng `8` tương ứng `8 + 4.25 = 12.25` symbol phát ra thực tế.
- **Explicit Header (mặc định)**: Mang thông tin độ dài payload (byte), `CR` của payload và cờ có bật `CRC` hay không. Nhờ đó bên thu tự giải mã đúng ngay cả khi chiều dài gói thay đổi linh hoạt.
- **Implicit Header**: Lược bỏ phần Header để rút ngắn thời gian phát (bắt buộc với `SF6`). Khi dùng chế độ này, cả TX và RX phải cài thủ công độ dài `RegPayloadLength`, `CR` và `CRC` giống hệt nhau.

### 4.2 Công thức tính Tốc độ Symbol và Time-on-Air

Theo mục **4.1.1.5** và **4.1.1.7** trong Datasheet SX1278:

1. **Tốc độ Symbol ($R_s$) và Chu kỳ 1 Symbol ($T_s$)**:

$$R_s = \frac{BW}{2^{SF}} \quad (\text{symbols/s}), \qquad T_s = \frac{1}{R_s} = \frac{2^{SF}}{BW} \quad (\text{giây})$$

2. **Tốc độ Bit danh định ($R_b$)**:

$$R_b = SF \times \frac{BW}{2^{SF}} \times \frac{4}{4 + CR} \quad (\text{bps})$$

3. **Tổng thời gian chiếm kênh $T_{packet}$ (Time-on-Air)**:

$$T_{packet} = T_{preamble} + T_{payload}$$

Trong đó:

$$T_{preamble} = (n_{preamble} + 4.25) \times T_s$$

$$T_{payload} = n_{payload} \times T_s$$

Số symbol của phần Payload ($n_{payload}$) được xác định theo công thức chính thức từ Semtech:

$$n_{payload} = 8 + \max\left( \left\lceil \frac{8PL - 4SF + 28 + 16CRC - 20IH}{4(SF - 2DE)} \right\rceil \times (CR + 4),\; 0 \right)$$

*Giải thích các biến số:*
- $PL$: Số byte payload (1 đến 255).
- $CRC$: Bằng 1 nếu bật CRC payload, bằng 0 nếu tắt.
- $IH$: Bằng 0 nếu dùng Explicit Header, bằng 1 nếu dùng Implicit Header.
- $DE$: Bằng 1 nếu bật `LowDataRateOptimize` (**bắt buộc khi $T_s > 16\text{ ms}$**), ngược lại bằng 0.
- $CR$: Chỉ số tỷ lệ mã hóa từ 1 đến 4 (tương ứng 4/5 đến 4/8).

### 4.3 Ví dụ tính toán thực tế cho cấu hình STM32

Giả sử hệ thống phát chuỗi `"Hello LoRa #1"` (**PL = 13 bytes**) với cấu hình phổ thông: **BW = 125 kHz**, **SF = 7**, **CR = 4/5** ($CR = 1$), $n_{preamble} = 8$, $CRC = 1$, $IH = 0$.

1. **Tính chu kỳ symbol ($T_s$)**:

$$T_s = \frac{2^7}{125000} = \frac{128}{125000} = 1.024\text{ ms}$$

Vì $T_s = 1.024\text{ ms} < 16\text{ ms}$ nên $DE = 0$.

2. **Tính thời gian Preamble ($T_{preamble}$)**:

$$T_{preamble} = (8 + 4.25) \times 1.024 = 12.544\text{ ms}$$

3. **Tính số symbol Payload ($n_{payload}$)**:

$$n_{payload} = 8 + \max\left( \left\lceil \frac{8(13) - 4(7) + 28 + 16(1) - 20(0)}{4(7 - 0)} \right\rceil \times (1 + 4),\; 0 \right)$$

$$n_{payload} = 8 + \left\lceil \frac{120}{28} \right\rceil \times 5 = 8 + 5 \times 5 = 33\text{ symbols}$$

4. **Tổng Time-on-Air ($T_{packet}$)**:

$$T_{payload} = 33 \times 1.024 = 33.792\text{ ms}$$

$$T_{packet} = 12.544 + 33.792 = 46.336\text{ ms}$$

Nếu giữ nguyên **13 bytes** và **125 kHz** nhưng tăng lên **SF12** ($T_s = 32.768\text{ ms} > 16\text{ ms}$, bắt buộc $DE = 1$), tổng thời gian phát sẽ tăng vọt lên khoảng **1.48 giây** (gấp hơn 30 lần so với SF7). Đây là con số cực kỳ quan trọng để thiết kế chu kỳ gửi tin, thời lượng pin và timeout truyền.

---

## 5. Tổng Kết

- LoRa là công nghệ điều chế CSS ở tầng PHY, cho phép thu tín hiệu dưới nền nhiễu ($SNR$ âm) nhờ đánh đổi thời gian truyền thông qua $SF$, $BW$ và $CR$.
- Luôn kiểm tra điều kiện $T_s > 16\text{ ms}$ để bật `LowDataRateOptimize` và cấu hình đồng bộ hai đầu phát/thu.

---

👉 **Bài tiếp theo: Bài 02 — Kiến trúc phần cứng Semtech SX1278 và ghép nối STM32F103**
