# Tài Liệu Nghiên Cứu Chuyên Sâu LoRa Và Lập Trình Driver SX1278 Từ Datasheet

Tài liệu này tổng hợp kiến thức từ nguyên lý vật lý của điều chế LoRa, phân tích chi tiết kiến trúc phần cứng và bản đồ thanh ghi của chip **Semtech SX1278** (dựa trên *SX1276/77/78/79 Datasheet Rev. 7 - May 2020*), đến quy trình cấu hình và lập trình driver C thực tế trên vi điều khiển **STM32F103C8T6** (STM32 Standard Peripheral Library).

---

## 1. Tổng Quan Về Công Nghệ LoRa

### 1.1 LoRa là gì? Phân biệt LoRa và LoRaWAN

Trong các tài liệu kỹ thuật, khái niệm **LoRa** và **LoRaWAN** thường bị dùng lẫn lộn, nhưng về mặt kiến trúc mạng chúng nằm ở hai tầng hoàn toàn khác nhau:

- **LoRa (Long Range)** là công nghệ điều chế vô tuyến ở **tầng vật lý (PHY Layer)** do Semtech sở hữu bản quyền. LoRa định nghĩa cách biến đổi chuỗi bit nhị phân thành sóng vô tuyến RF, cho phép truyền đi rất xa với công suất tiêu thụ thấp và khả năng chống nhiễu cao.
- **LoRaWAN** là giao thức mạng ở **tầng MAC và Network Layer** (do LoRa Alliance chuẩn hóa), xây dựng bên trên lớp vật lý LoRa để quản lý địa chỉ thiết bị, mã hóa AES-128, điều khiển tốc độ thích ứng (ADR), phân lớp thiết bị (Class A/B/C) và giao tiếp với Gateway / Network Server.

> [!NOTE]
> Trong phạm vi project với vi điều khiển STM32 và module SX1278 kết nối điểm-điểm (Peer-to-Peer / Star đơn giản), ta đang làm việc trực tiếp ở **tầng PHY của LoRa** thông qua bộ thanh ghi SPI của SX1278, không cần chạy toàn bộ ngăn xếp giao thức LoRaWAN.

### 1.2 Nguyên lý điều chế Chirp Spread Spectrum (CSS)

Khác với các phương pháp điều chế băng hẹp truyền thống như **FSK** (Frequency Shift Keying) hay **OOK** (On-Off Keying), modem LoRa sử dụng kỹ thuật trải phổ **Chirp Spread Spectrum (CSS)** kết hợp mã sửa lỗi tiến (**Forward Error Correction - FEC**):

1. **Tín hiệu Chirp**: Tần số sóng mang quét liên tục và tuyến tính theo thời gian trong toàn bộ dải thông kênh `BW` (up-chirp tăng dần từ `-BW/2` lên `+BW/2`, down-chirp giảm dần). Một **symbol** dữ liệu được mã hóa bằng vị trí dịch pha/tần số khởi điểm của chirp.
2. **Thu tín hiệu dưới ngưỡng nhiễu (Negative SNR)**: Nhờ năng lượng mỗi bit được trải rộng trên nhiều chip, bộ giải điều chế tương quan (correlation demodulator) của SX1278 có thể phục hồi chính xác dữ liệu ngay cả khi công suất tín hiệu thu **yếu hơn nhiễu nền tới -20 dB** (tại `SF12`). Theo Datasheet mục 1, độ nhạy của LoRa vượt trội FSK ít nhất `8 dB` ở tốc độ tối đa và hơn `20 dB` khi dùng thạch anh giá rẻ `20 ppm`.
3. **Tính trực giao giữa các Spreading Factor**: Các tín hiệu LoRa dùng `SF` khác nhau gần như trực giao với nhau (`SF6` đến `SF12`), do đó nhiều node có thể phát đồng thời trên cùng một kênh tần số với các `SF` khác nhau mà ít gây xung đột lẫn nhau.
4. **Khả năng kháng nhiễu và nới lỏng sai số thạch anh**:
   - Khả năng loại bỏ nhiễu đồng kênh GMSK lên tới `20 dB`; loại bỏ tín hiệu sóng liên tục (CW) đồng kênh đạt `5 dB` (`SF7`) đến `19.5 dB` (`SF12`).
   - Sai số tần số tối đa cho phép giữa bộ phát và bộ thu lên tới `±25% × BW` (lưu ý với `SF10`, `SF11`, `SF12`, giới hạn chặt hơn tương ứng theo Datasheet Table 10 là `±200 ppm`, `±100 ppm` và `±50 ppm`).

### 1.3 Ba tham số PHY cốt lõi và sự đánh đổi (Trade-off)

Khi thiết kế liên kết LoRa trên SX1278, người lập trình điều khiển trực tiếp 3 tham số quyết định sự cân bằng giữa **cự ly truyền (Link Budget)**, **tốc độ dữ liệu (Data Rate)** và **thời gian phát sóng (Time-on-Air / Năng lượng)**:

#### 1.3.1 Spreading Factor (SF)

`SF` biểu thị logarit cơ số 2 của số lượng chip trên mỗi symbol (`Chips / symbol = 2^SF`). Theo **Table 13** của Datasheet:

| Spreading Factor | Số Chip / Symbol (`2^SF`) | Ngưỡng SNR Giải Điều Chế (LoRa Demodulator SNR) | Đặc Điểm Sử Dụng |
| :---: | :---: | :---: | :--- |
| `SF6` | `64` | `-5 dB` | Tốc độ cao nhất; **bắt buộc Implicit Header** và tinh chỉnh riêng thanh ghi |
| `SF7` | `128` | `-7.5 dB` | Cân bằng tốt giữa tốc độ và tầm xa (mặc định phổ biến) |
| `SF8` | `256` | `-10 dB` | Tăng độ nhạy thêm ~2.5 dB so với SF7 |
| `SF9` | `512` | `-12.5 dB` | Tầm trung-xa, thường dùng trong vùng nhiễu |
| `SF10` | `1024` | `-15 dB` | Tầm xa, thời gian phát dài |
| `SF11` | `2048` | `-17.5 dB` | Tầm rất xa; cần bật `LowDataRateOptimize` ở `BW ≤ 125 kHz` |
| `SF12` | `4096` | `-20 dB` | Độ nhạy tối đa; cần bật `LowDataRateOptimize` ở `BW ≤ 250 kHz` |

> [!IMPORTANT]
> Cả bên phát (TX) và bên thu (RX) bắt buộc phải cấu hình **cùng một giá trị SF** vì các SF khác nhau là trực giao. Riêng trường hợp **SF6** là chế độ đặc biệt theo Datasheet mục 4.1.1.2, bắt buộc thực hiện đủ 4 bước:
> 1. Đặt `SpreadingFactor = 6` trong `RegModemConfig2` (`0x1E`).
> 2. Chuyển sang **Implicit Header Mode** (`ImplicitHeaderModeOn = 1` trong `RegModemConfig1`).
> 3. Đặt trường `DetectionOptimize` (`bits 2:0` của `RegDetectOptimize` `0x31`) thành `0b101` (`0x05`).
> 4. Ghi `0x0C` vào thanh ghi `RegDetectionThreshold` (`0x37`).
> Khi chuyển lại `SF7`–`SF12`, phải trả `DetectionOptimize` về `0x03` và `RegDetectionThreshold` về `0x0A`.

#### 1.3.2 Signal Bandwidth (BW)

Khác với modem FSK dùng băng thông một biên (single sideband), `BW` trong LoRa là **băng thông toàn kênh (double sideband)**, cho phép chọn từ `7.8 kHz` đến `500 kHz` (cài trong bits `7:4` của `RegModemConfig1` `0x1D`):

| Giá Trị Bit `Bw[7:4]` | Hex Dịch Trái (`<< 4`) | Băng Thông (`kHz`) | Lưu Ý Phần Cứng Theo Datasheet |
| :---: | :---: | :---: | :--- |
| `0000` | `0x00` | `7.8` | Yêu cầu TCXO để đáp ứng sai số tần số |
| `0001` | `0x10` | `10.4` | Yêu cầu TCXO |
| `0010` | `0x20` | `15.6` | Yêu cầu TCXO |
| `0011` | `0x30` | `20.8` | Yêu cầu TCXO |
| `0100` | `0x40` | `31.25` | Yêu cầu TCXO |
| `0101` | `0x50` | `41.7` | Yêu cầu TCXO |
| `0110` | `0x60` | `62.5` | Dùng được thạch anh thường (XTAL) |
| `0111` | `0x70` | `125` | Băng thông tiêu chuẩn mặc định |
| `1000` | `0x80` | `250` | Không hỗ trợ ở băng tần `169 MHz` (Band 3) |
| `1001` | `0x90` | `500` | Không hỗ trợ ở `169 MHz`; cần errata tối ưu độ nhạy |

> [!WARNING]
> Theo Datasheet mục 4.1 (Table 12), với mọi băng thông **nhỏ hơn 62.5 kHz**, nhà sản xuất khuyến cáo bắt buộc dùng **TCXO** làm nguồn xung tham chiếu `32 MHz` thay cho thạch anh thường (XTAL), nếu không độ trôi tần số sẽ vượt ngưỡng cho phép và gây rớt gói tin.

#### 1.3.3 Coding Rate (CR)

LoRa sử dụng mã sửa lỗi tiến vòng (Cyclic Error Coding) để phát hiện và sửa lỗi bit do nhiễu xung ngắn trên kênh truyền. Theo **Table 14** của Datasheet (`bits 3:1` của `RegModemConfig1`):

| Giá Trị `CodingRate[3:1]` | Tỷ Lệ Mã Hóa (`CR`) | Hệ Số Dư Thừa (`Overhead Ratio`) | Ghi Chú |
| :---: | :---: | :---: | :--- |
| `001` (`CR = 1`) | `4/5` | `1.25` | Mặc định, ít dư thừa nhất |
| `010` (`CR = 2`) | `4/6` | `1.50` | Cân bằng chống nhiễu nhẹ |
| `011` (`CR = 3`) | `4/7` | `1.75` | Chống nhiễu khá tốt |
| `100` (`CR = 4`) | `4/8` | `2.00` | Mạnh nhất; phần Header luôn tự dùng `4/8` |

### 1.4 Công thức tốc độ Symbol, Bitrate và Time-on-Air (ToA)

Theo mục **4.1.1.5** và **4.1.1.7** trong Datasheet SX1278:

1. **Tốc độ Symbol (`Rs`) và Chu kỳ Symbol (`Ts`)**:
   - `Rs = BW / (2^SF)` (đơn vị: symbols/s, với `BW` tính bằng Hz)
   - `Ts = 1 / Rs = (2^SF) / BW` (đơn vị: giây)
   - Tốc độ chip bằng đúng `BW` (1 chip mỗi giây trên mỗi Hz băng thông).

2. **Tốc độ Bit danh định (`Rb`)**:
   - `Rb = SF × (BW / (2^SF)) × (4 / (4 + CR))` (với `CR ∈ {1, 2, 3, 4}`)

3. **Thời gian phát gói tin (Time-on-Air - `T_packet`)**:
   - Thời gian Preamble:
     `T_preamble = (n_preamble + 4.25) × Ts`
   - Số symbol của phần Payload (+ Header nếu bật):
     `n_payload = 8 + max( ceil((8 × PL - 4 × SF + 28 + 16 × CRC - 20 × IH) / (4 × (SF - 2 × DE))) × (CR + 4), 0 )`
     Trong đó:
     - `PL`: Số byte payload (`1` đến `255`).
     - `SF`: `6` đến `12`.
     - `CRC`: `1` nếu bật CRC payload, `0` nếu tắt.
     - `IH`: `0` nếu dùng Explicit Header, `1` nếu dùng Implicit Header.
     - `DE`: `1` nếu bật `LowDataRateOptimize` (bắt buộc khi `Ts > 16 ms`), `0` nếu tắt.
     - `CR`: `1` (`4/5`), `2` (`4/6`), `3` (`4/7`), `4` (`4/8`).
   - Tổng thời gian phát sóng:
     `T_payload = n_payload × Ts`
     `T_packet = T_preamble + T_payload`

**Ví dụ tính thực tế với cấu hình mặc định trong project (`USER/main.c`):**
- Cấu hình: `BW = 125 kHz` (`125000 Hz`), `SF = 7`, `CR = 4/5` (`CR = 1`), `n_preamble = 8`, `CRC = 1`, `IH = 0`, `DE = 0`, gửi chuỗi `"Hello LoRa #1"` (`PL = 13 bytes`).
- `Ts = 2^7 / 125000 = 128 / 125000 = 1.024 ms` (nhỏ hơn `16 ms`, không cần `LowDataRateOptimize`).
- `T_preamble = (8 + 4.25) × 1.024 ms = 12.544 ms`.
- Tử số payload: `8×13 - 4×7 + 28 + 16×1 - 20×0 = 104 - 28 + 28 + 16 = 120`.
- Mẫu số: `4 × (7 - 0) = 28`.
- `ceil(120 / 28) = ceil(4.2857) = 5`.
- `n_payload = 8 + 5 × (1 + 4) = 8 + 25 = 33 symbols`.
- `T_payload = 33 × 1.024 ms = 33.792 ms`.
- Tổng thời gian chiếm kênh `T_packet = 12.544 + 33.792 = 46.336 ms`.

---

## 2. Kiến Trúc Phần Cứng Chip Semtech SX1278

### 2.1 So sánh các biến thể trong họ SX1276/77/78/79

Theo **Table 1** của Datasheet, bốn mã chip dùng chung gần như toàn bộ lõi digital và tập thanh ghi, nhưng khác nhau về dải tần số RF và phạm vi `SF`:

| Mã Chip | Dải Tần Số Hỗ Trợ | Spreading Factor | Băng Thông (`BW`) | Bitrate Hiệu Dụng | Độ Nhạy Ước Tính |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **SX1276** | `137 – 1020 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |
| **SX1277** | `137 – 1020 MHz` | `6 – 9` | `7.8 – 500 kHz` | `0.11 – 37.5 kbps` | `-111` đến `-139 dBm` |
| **SX1278** | `137 – 525 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |
| **SX1279** | `137 – 960 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |

**SX1278** chuyên dụng cho các băng tần UHF thấp (như `169 MHz` Band 3 và `433 MHz / 470 MHz / 500 MHz` Band 2), với độ nhạy tối đa `-148 dBm` (`BW = 7.8 kHz, SF = 12`) và quỹ đường truyền (link budget) tối đa `168 dB`.

### 2.2 Kiến trúc RF Front-End, LNA, PA và Bảo vệ quá dòng (OCP)

SX1278 là bộ thu phát **bán song công (Half-Duplex), kiến trúc Low-IF** (Section 3 & Section 5 Datasheet):

1. **Khối thu (RX Chain & LNA)**:
   - Tín hiệu RF vào chân `RFI_LF` (pin 1) qua bộ khuếch đại tạp âm thấp **LNA** (single-ended input) → chuyển sang tín hiệu vi sai (differential) để triệt hài bậc 2 → bộ trộn I/Q hạ xuống trung tần IF → cặp ADC Sigma-Delta chuyển đổi sang miền số.
   - Thanh ghi `RegLna` (`0x0C`) cho phép chọn độ lợi `LnaGain` (`G1` cao nhất đến `G6 = -48 dB`) và điều chỉnh dòng LNA. Khi bật `AgcAutoOn = 1` trong `RegModemConfig3` (`0x26`), vòng lặp AGC phần cứng tự động chỉnh LNA gain theo mức tín hiệu vào.

2. **Khối phát (TX Power Amplifiers - `RFO_LF` vs `PA_BOOST`)**:
   Theo **Table 33** và **Figure 40** Datasheet, SX1278 có 2 đường khuếch đại công suất khả dụng cho dải tần thấp:
   - **`RFO_LF` (`PaSelect = 0`, pin 28)**: PA hiệu suất cao, không qua bộ ổn áp nội (`VR_PA`). Công suất ra từ `-4` đến `+14/+15 dBm` theo công thức:
     `Pmax = 10.8 + 0.6 × MaxPower [dBm]`
     `Pout = Pmax - (15 - OutputPower) [dBm]`
     Nhược điểm: công suất phụ thuộc trực tiếp vào điện áp nguồn `VDD`.
   - **`PA_BOOST` (`PaSelect = 1`, pin 27)**: PA ổn áp độ ổn định cao (`±1 dB` theo nguồn `2.4–3.7 V` và nhiệt độ `-40°C` đến `+85°C`).
     - Chế độ mặc định (`RegPaDac` `0x4D` = `0x84`): công suất từ `+2` đến `+17 dBm`:
       `Pout = 17 - (15 - OutputPower) [dBm]`
     - Chế độ công suất cao **`+20 dBm`** (`RegPaDac` `0x4D` = `0x87`, `OutputPower = 15`): theo **Table 34, 35, 36**, bắt buộc `VDD` trong dải `2.4 – 3.7 V`, **Duty Cycle tối đa 1%**, và **VSWR anten tối đa 3:1**.

   > [!IMPORTANT]
   > Đa số các module SX1278 thương mại phổ biến (như Ra-01 / Ra-02 Ai-Thinker) đấu ngõ ra anten vào chân **`PA_BOOST`**. Nếu cấu hình nhầm `PaSelect = 0` (`RFO_LF`), công suất phát ra anten sẽ cực yếu hoặc gần như không phát được.

3. **Bảo vệ quá dòng `RegOcp` (`0x0B`)**:
   Theo **Table 37** Datasheet, bộ giới hạn dòng `OcpTrim` (`bits 4:0`) bảo vệ PA và pin khỏi dòng đỉnh quá lớn:
   - Nếu `OcpTrim ≤ 15`: `I_max = 45 + 5 × OcpTrim [mA]` (`45` đến `120 mA`; mặc định `OcpTrim = 0x0B` → `100 mA`).
   - Nếu `15 < OcpTrim ≤ 27`: `I_max = -30 + 10 × OcpTrim [mA]` (`130` đến `240 mA`).
   - Nếu `OcpTrim > 27`: `I_max = 240 mA`.
   - Lưu ý: Khi phát `+20 dBm` (`IDDT ≈ 120 mA`), cần nâng `OcpTrim` lên ít nhất `140 mA` (ví dụ `0x20 | 0x11` hoặc `0x20 | 0x1B` trong driver) để tránh OCP cắt dòng PA gây méo hoặc mất công suất.

### 2.3 Sơ đồ chân QFN-28 của SX1278 và ghép nối với STM32F103C8T6

Theo **Figure 2** và **Table 2** của Datasheet, trên **SX1278** (khác với SX1276/77/79), hai chân `21` và `22` được nối xuống `GND` vì chip không có khối RF tần số cao (HF Band):

| Chân SX1278 (QFN-28) | Tên Chân | Hướng | Kết Nối STM32F103C8T6 | Chức Năng Trong Project |
| :---: | :--- | :---: | :---: | :--- |
| `16` | `SCK` | Input | `PA5` (`SPI1_SCK`) | Xung nhịp SPI (`AF_PP`, tối đa `10 MHz`) |
| `17` | `MISO` | Output | `PA6` (`SPI1_MISO`) | Dữ liệu từ SX1278 về MCU (`IN_FLOATING`) |
| `18` | `MOSI` | Input | `PA7` (`SPI1_MOSI`) | Dữ liệu từ MCU ra SX1278 (`AF_PP`) |
| `19` | `NSS` | Input | `PA4` (`GPIO Output`) | Chọn chip SPI mức thấp (`Software CS`) |
| `7` | `NRESET` | I/O | `PB0` (`GPIO Output`) | Reset phần cứng chip (tác động mức LOW) |
| `8` | `DIO0` | I/O | `PB1` (`EXTI1`) | Ngắt báo `RxDone` / `TxDone` / `CadDone` |
| `9–13` | `DIO1–DIO5` | I/O | Không dùng / Tùy chọn | Ngắt phụ (`RxTimeout`, `ValidHeader`, `ClkOut`...) |
| `3, 14, 24` | `VBAT_*` | Power | `3.3 V` | Nguồn cấp (`1.8 V – 3.7 V`) |
| `0, 15, 21, 22, 23, 26` | `GND` | Ground | `GND` | Mass chung (kể cả Exposed Pad `0`) |

> [!CAUTION]
> **Tuyệt đối không cấp nguồn `5 V` cho SX1278!**
> Theo Table 3 & Table 4 Datasheet, điện áp hoạt động `VDDop` là `1.8 V – 3.7 V` và giới hạn chịu đựng tuyệt đối `VDDmr` là `3.9 V`. Mức logic SPI/GPIO của STM32F103 (`3.3 V`) tương thích trực tiếp (`VIH ≥ 0.8×VDD`, `VIL ≤ 0.2×VDD`), tuyệt đối không dùng Arduino `5 V` nối trực tiếp vào chân SX1278 mà không có mạch chuyển mức.

### 2.4 Tiêu thụ năng lượng và quy trình Reset phần cứng

Theo **Table 6** và **Table 10** (ở `VDD = 3.3 V`, `FXOSC = 32 MHz`, `25°C`):

| Trạng Thái Hoạt Động | Dòng Tiêu Thụ Điển Hình | Ghi Chú |
| :--- | :---: | :--- |
| `Sleep` | `0.2 µA` (tối đa `1 µA`) | Tắt bộ dao động thạch anh, xóa FIFO, giữ nguyên thanh ghi cấu hình |
| `Idle` (RC Osc) | `1.5 µA` | Chỉ giữ mạch RC `62.5 kHz` |
| `Standby` | `1.6 mA` (tối đa `1.8 mA`) | Bật thạch anh `32 MHz` + khối baseband LoRa |
| `FSRx` (Synthesizer) | `5.8 mA` | Bật PLL, tắt RF Front-End |
| `LoRa RX` (Band 2&3, `125 kHz`) | `11.5 mA` | `11.0 mA` (`≤ 62.5 kHz`), `12.4 mA` (`250 kHz`), `13.8 mA` (`500 kHz`) |
| `LoRa TX +13 dBm` (`RFO_LF`) | `28 mA` | Rất tiết kiệm điện khi không cần công suất cao |
| `LoRa TX +17 dBm` (`PA_BOOST`) | `87 – 90 mA` | Cấu hình chuẩn trong project hiện tại |
| `LoRa TX +20 dBm` (`PA_BOOST`) | `120 mA` | Giới hạn Duty Cycle `≤ 1%` |

**Quy trình Reset chip (Section 7.2 Datasheet):**
- **POR (Power-On Reset)**: Khi cấp nguồn `VDD`, thả nổi chân `NRESET` và chờ ít nhất `10 ms` sau khi POR kết thúc trước khi gửi lệnh SPI.
- **Manual Reset**: Kéo `NRESET` xuống mức `0` trong tối thiểu `> 100 µs` (lưu ý dòng phụ có thể lên tới `1 mA` trong lúc giữ mức `0`), sau đó thả về mức `1` (hoặc High-Z) và chờ ít nhất `5 ms` trước khi truy cập SPI.

---

## 3. Giao Tiếp SPI Và Bản Đồ Thanh Ghi LoRa Trên SX1278

### 3.1 Giao thức SPI Slave

Theo mục **4.3** và **Table 11** của Datasheet:
- Chuẩn SPI: **Mode 0** (`CPOL = 0`, `CPHA = 0`), thứ tự bit **MSB-first**, tốc độ xung nhịp `SCK` tối đa **`10 MHz`**.
- Trong STM32F103 với `PCLK2 = 72 MHz`, cấu hình `SPI_BaudRatePrescaler_16` cho tốc độ `4.5 MHz` (an toàn và dư biên độ timing `t_ch ≥ 50 ns`, `t_cl ≥ 50 ns`).
- Cấu trúc khung truyền SPI:
  1. Kéo `NSS` xuống `LOW` (`t_nsetup ≥ 30 ns` trước cạnh lên `SCK` đầu tiên).
  2. Gửi byte địa chỉ 8-bit:
     - **Bit 7 (`wnr`)**: `1` = Ghi (Write), `0` = Đọc (Read).
     - **Bits 6..0**: Địa chỉ thanh ghi 7-bit (`0x00` đến `0x7F`).
  3. Gửi/nhận 1 byte dữ liệu (**Single Access**) hoặc nhiều byte liên tiếp trong khi giữ `NSS` ở `LOW`:
     - **Burst Access** (với các thanh ghi khác `0x00`): địa chỉ nội bộ tự động tăng `+1` sau mỗi byte.
     - **FIFO Access** (khi địa chỉ là `0x00`): địa chỉ thanh ghi giữ nguyên ở `0x00`, con trỏ nội `RegFifoAddrPtr` tự động tăng `+1` sau mỗi byte đọc/ghi.
  4. Nhả `NSS` lên `HIGH` (`t_nhold ≥ 100 ns` sau cạnh xuống `SCK` cuối, và giữ `HIGH` tối thiểu `t_nhigh ≥ 20 ns` giữa hai khung SPI).

Đoạn mã HAL SPI trích xuất và chuẩn hóa từ `USER/sx1278_spi.c`:

```c
// Khởi tạo SPI1 ở Mode 0 (CPOL=0, CPHA=0), MSB-first, 72 MHz / 16 = 4.5 MHz
uint8_t SX1278_SPI_Transfer(uint8_t data)
{
    uint32_t timeout = 100000;

    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET)
    {
        if (--timeout == 0) return 0xFF;
    }
    SPI_I2S_SendData(SPI1, data);

    timeout = 100000;
    while (SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) == RESET)
    {
        if (--timeout == 0) return 0xFF;
    }
    return (uint8_t)SPI_I2S_ReceiveData(SPI1);
}

void SX1278_WriteReg(uint8_t reg, uint8_t value)
{
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg | 0x80); // Bit 7 = 1: Ghi thanh ghi
    SX1278_SPI_Transfer(value);
    SX1278_NSS_High();
}

uint8_t SX1278_ReadReg(uint8_t reg)
{
    uint8_t value;
    SX1278_NSS_Low();
    SX1278_SPI_Transfer(reg & 0x7F); // Bit 7 = 0: Đọc thanh ghi
    value = SX1278_SPI_Transfer(0x00);
    SX1278_NSS_High();
    return value;
}
```

### 3.2 Bản đồ thanh ghi chế độ LoRa

SX1278 có hai không gian thanh ghi khác nhau cho **FSK/OOK** và **LoRa** từ vùng địa chỉ `0x0D` trở đi (Section 6.4 Datasheet).

> [!IMPORTANT]
> **Quy tắc chuyển sang chế độ LoRa (`RegOpMode` - `0x01`):**
> Bit `7` (`LongRangeMode`) **CHỈ được phép sửa đổi khi chip đang ở chế độ `SLEEP` (`Mode[2:0] = 000`)**. Mọi lệnh ghi bit `7` ở các trạng thái khác (như `STANDBY` mặc định sau khi bật nguồn!) sẽ bị phần cứng **bỏ qua**.
> Vì vậy, trình tự bắt buộc khi khởi tạo là: đưa chip về `SLEEP` (`0x00` hoặc `0x08`) trước, rồi mới ghi `0x88` (`LongRangeMode = 1`, `LowFrequencyModeOn = 1`, `Mode = SLEEP`).

Bảng các thanh ghi trọng yếu trong chế độ LoRa (Section 6.4 Datasheet & `USER/sx1278_registers.h`):

| Địa Chỉ | Tên Thanh Ghi | Reset | Chức Năng Chính & Chi Tiết Bit Quan Trọng |
| :---: | :--- | :---: | :--- |
| `0x00` | `RegFifo` | `0x00` | Cổng đọc/ghi FIFO 256 byte (bị xóa & không truy cập được ở `SLEEP`) |
| `0x01` | `RegOpMode` | `0x01` | `[7]` `LongRangeMode` (`1`=LoRa), `[6]` `AccessSharedReg`, `[3]` `LowFrequencyModeOn` (`1`=LF), `[2:0]` `Mode` |
| `0x06–0x08` | `RegFrfMsb/Mid/Lsb` | `0x6C8000` | Tần số sóng mang 24-bit (`434.000 MHz` mặc định); chỉ có hiệu lực khi vào `FSTX`/`FSRX` hoặc ghi xong `FrfLsb` |
| `0x09` | `RegPaConfig` | `0x4F` | `[7]` `PaSelect` (`1`=`PA_BOOST`), `[6:4]` `MaxPower`, `[3:0]` `OutputPower` |
| `0x0B` | `RegOcp` | `0x2B` | `[5]` `OcpOn` (`1`=Bật), `[4:0]` `OcpTrim` (`0x0B` → `100 mA`) |
| `0x0C` | `RegLna` | `0x20` | `[7:5]` `LnaGain` (`001`=G1 max), `[1:0]` `LnaBoostHf` (`11`=Boost 150% cho HF) |
| `0x0D` | `RegFifoAddrPtr` | `0x00` | Con trỏ địa chỉ SPI hiện tại trong FIFO 256 byte |
| `0x0E` | `RegFifoTxBaseAddr` | `0x80` | Địa chỉ nền FIFO cho bộ phát TX |
| `0x0F` | `RegFifoRxBaseAddr` | `0x00` | Địa chỉ nền FIFO cho bộ thu RX |
| `0x10` | `RegFifoRxCurrentAddr` | `n/a` | Địa chỉ bắt đầu của gói tin mới nhất vừa nhận được trong FIFO |
| `0x11` | `RegIrqFlagsMask` | `0x00` | Mặt nạ ngắt (`1` = che/tắt ngắt, `0` = cho phép ngắt) |
| `0x12` | `RegIrqFlags` | `0x00` | Cờ trạng thái ngắt (`write 1 to clear`): `RxTimeout`, `RxDone`, `PayloadCrcError`, `ValidHeader`, `TxDone`, `CadDone`, `FhssChangeChannel`, `CadDetected` |
| `0x13` | `RegRxNbBytes` | `n/a` | Số byte payload của gói tin mới nhất vừa nhận |
| `0x18` | `RegModemStat` | `0x32` | Trạng thái thời gian thực của modem RX (`Signal detected`, `Signal synchronized`, `RX on-going`, `Header info valid`, `Modem clear`) |
| `0x19` | `RegPktSnrValue` | `n/a` | Ước lượng SNR của gói tin cuối (số bù 2 có dấu, nhân 4) |
| `0x1A` | `RegPktRssiValue` | `n/a` | RSSI trung bình của gói tin cuối |
| `0x1B` | `RegRssiValue` | `n/a` | RSSI tức thời hiện tại của kênh |
| `0x1C` | `RegHopChannel` | `n/a` | `[7]` `PllTimeout`, `[6]` `CrcOnPayload` (trích từ header ở Explicit mode), `[5:0]` `FhssPresentChannel` |
| `0x1D` | `RegModemConfig1` | `0x72` | `[7:4]` `Bw`, `[3:1]` `CodingRate`, `[0]` `ImplicitHeaderModeOn` |
| `0x1E` | `RegModemConfig2` | `0x70` | `[7:4]` `SpreadingFactor`, `[3]` `TxContinuousMode`, `[2]` `RxPayloadCrcOn`, `[1:0]` `SymbTimeout(9:8)` |
| `0x1F` | `RegSymbTimeoutLsb` | `0x64` | 8 bit thấp của `SymbTimeout` (tính theo số symbol, dùng cho `RXSINGLE`) |
| `0x20–0x21` | `RegPreambleMsb/Lsb` | `0x0008` | Chiều dài preamble (`PreambleLength + 4.25` symbol) |
| `0x22` | `RegPayloadLength` | `0x01` | Chiều dài payload (bắt buộc cài cho TX và cho RX ở Implicit mode; không được bằng `0`) |
| `0x23` | `RegMaxPayloadLength` | `0xFF` | Giới hạn chiều dài payload tối đa (vượt ngưỡng này sẽ báo lỗi Header CRC) |
| `0x26` | `RegModemConfig3` | `0x00` | `[3]` `LowDataRateOptimize` (bắt buộc `1` khi `Ts > 16 ms`), `[2]` `AgcAutoOn` |
| `0x31` | `RegDetectOptimize` | `0xC3` | `[7]` `AutomaticIFOn`, `[2:0]` `DetectionOptimize` (`0x03` cho SF7–12, `0x05` cho SF6) |
| `0x37` | `RegDetectionThreshold` | `0x0A` | Ngưỡng phát hiện (`0x0A` cho SF7–12, `0x0C` cho SF6) |
| `0x39` | `RegSyncWord` | `0x12` | Từ đồng bộ mạng (`0x12` mạng riêng, `0x34` dành riêng cho LoRaWAN) |
| `0x40–0x41` | `RegDioMapping1/2` | `0x00` | Ánh xạ chức năng cho các chân `DIO0`–`DIO5` |
| `0x42` | `RegVersion` | `0x12` | Mã phiên bản silicon chip (`0x12` dùng để kiểm tra giao tiếp SPI thành công) |
| `0x4D` | `RegPaDac` | `0x84` | `0x84` = chuẩn (`≤ +17 dBm`); `0x87` = bật `+20 dBm` trên `PA_BOOST` |

### 3.3 Quản lý bộ đệm FIFO 256 byte

Theo mục **4.1.2.3** (Figure 8) của Datasheet:
- LoRa modem sở hữu riêng một vùng RAM FIFO **256 byte** hai cổng (dual-port).
- Mặc định sau khi Reset: nửa dưới (`0x00`–`0x7F`, 128 byte) dành cho RX (`RegFifoRxBaseAddr = 0x00`) và nửa trên (`0x80`–`0xFF`, 128 byte) dành cho TX (`RegFifoTxBaseAddr = 0x80`).
- Với các ứng dụng **bán song công** (không thu và phát cùng lúc) nhưng cần gửi/nhận gói tin lớn tới **255 byte**, ta có thể đặt cả `RegFifoTxBaseAddr = 0x00` và `RegFifoRxBaseAddr = 0x00` như trong `SX1278_Init()` của project.
- **Các quy tắc sống còn khi dùng FIFO**:
  1. **Chỉ nạp FIFO TX ở chế độ `STANDBY`** (không ghi được ở `SLEEP`). Trước khi ghi burst vào `0x00`, phải gán `RegFifoAddrPtr = RegFifoTxBaseAddr`.
  2. **FIFO không tự xóa** khi chuyển giữa các mode `STANDBY` / `TX` / `RX` (chỉ bị xóa khi vào `SLEEP`). Do đó ở chế độ `RXCONTINUOUS`, con trỏ nhận nội bộ sẽ ghi nối tiếp gói sau ngay sau gói trước! Để đọc chính xác gói vừa nhận, luôn đặt `RegFifoAddrPtr = ReadReg(RegFifoRxCurrentAddr)` rồi đọc `ReadReg(RegRxNbBytes)` byte từ `RegFifo`.
  3. **Dữ liệu bị lỗi CRC vẫn được ghi vào FIFO**, vì vậy phải luôn kiểm tra bit `PayloadCrcError` trước khi sử dụng dữ liệu đọc ra.

### 3.4 Ngắt `RegIrqFlags` và ánh xạ chân `DIO0`–`DIO5`

Thanh ghi `RegIrqFlags` (`0x12`) chứa 8 cờ ngắt (xóa từng cờ bằng cách ghi bit `1` vào chính vị trí cờ đó):

- Bit 7 (`0x80`): `RxTimeout` — Hết thời gian chờ preamble trong chế độ `RXSINGLE`.
- Bit 6 (`0x40`): `RxDone` — Nhận xong hoàn toàn 1 gói tin.
- Bit 5 (`0x20`): `PayloadCrcError` — Gói tin nhận được bị sai CRC.
- Bit 4 (`0x10`): `ValidHeader` — Đã thu được Header hợp lệ (ở Explicit mode).
- Bit 3 (`0x08`): `TxDone` — Đã phát xong hoàn toàn gói tin.
- Bit 2 (`0x04`): `CadDone` — Hoàn tất quét kênh `CAD`.
- Bit 1 (`0x02`): `FhssChangeChannel` — Yêu cầu chuyển kênh nhảy tần FHSS.
- Bit 0 (`0x01`): `CadDetected` — Phát hiện có preamble LoRa trên kênh khi chạy `CAD`.

Bảng ánh xạ 2 bit cho chân `DIO0` (`bits 7:6` của `RegDioMapping1` `0x40`) theo **Table 18**:

| `Dio0Mapping[7:6]` | Giá Trị Ghi Vào `RegDioMapping1` | Sự Kiện Kích Cạnh Lên Trên `DIO0` |
| :---: | :---: | :--- |
| `00` | `0x00` | `RxDone` (dùng khi nhận gói tin) |
| `01` | `0x40` | `TxDone` (dùng khi phát gói tin bằng ngắt) |
| `10` | `0x80` | `CadDone` (dùng khi quét kênh bằng ngắt) |
| `11` | `0xC0` | Không sử dụng |

> [!TIP]
> Trong `USER/sx1278.c` của project hiện tại, hàm `SX1278_Transmit()` đang dùng phương pháp **polling** thanh ghi `RegIrqFlags & 0x08` nên vẫn hoạt động chính xác. Tuy nhiên, nếu bạn muốn nâng cấp sang chế độ **phát non-blocking dùng ngắt `DIO0`**, bạn phải đổi lệnh ghi `RegDioMapping1` trong `SX1278_Transmit()` từ `0x00` sang `0x40` (`01 << 6`) để `DIO0` xuất xung cạnh lên khi `TxDone`.

---

## 4. Máy Trạng Thái Và Quy Trình Cấu Hình Thực Tế

### 4.1 Sơ đồ máy trạng thái hoạt động của SX1278

Theo **Table 16** và **Figures 9–11** trong Datasheet, có thể chuyển qua lại giữa các mode bằng cách ghi `Mode[2:0]` vào `RegOpMode` (`0x01`):

<p align="center">
  <img src="images/sx1278_state_machine.svg" width="900" alt="Sơ đồ máy trạng thái hoạt động modem LoRa SX1278">
</p>

### 4.2 Quy trình khởi tạo chuẩn (Initialization Sequence)

Dưới đây là trình tự khởi tạo chuẩn hóa từ Datasheet và được triển khai trong `SX1278_Init()` (`USER/sx1278.c`):

1. **Khởi tạo MCU**: Bật SysTick (`1 ms`), cấu hình GPIO (`NSS`, `NRESET`, `DIO0` EXTI1) và `SPI1` Mode 0.
2. **Reset phần cứng**: Kéo `NRESET = 0` trong `5 ms` (`> 100 µs`), kéo lên `1` và đợi `10 ms` (`> 5 ms`).
3. **Kiểm tra danh tính chip**: Đọc `RegVersion` (`0x42`). Nếu kết quả khác `0x12`, kiểm tra lại dây SPI hoặc nguồn `3.3 V`.
4. **Kích hoạt chế độ LoRa**: Chuyển về `SLEEP` (`0x00`), sau đó ghi `0x88` (`LongRangeMode = 1 | LowFrequencyModeOn = 1 | SLEEP`).
5. **Cài tần số sóng mang (`RegFrf` `0x06–0x08`)**:
   Theo công thức `FRF = FSTEP × Frf(23:0)` với `FSTEP = 32,000,000 / 2^19 ≈ 61.035 Hz`:
   `Frf = ((uint64_t)freq_hz << 19) / 32000000ULL`
   Ví dụ với `433,000,000 Hz`: `Frf = 7094272 = 0x6C4000` (`Msb = 0x6C`, `Mid = 0x40`, `Lsb = 0x00`).
6. **Cấu hình FIFO & RF Front-End**:
   - Ghi `RegFifoTxBaseAddr = 0x00` và `RegFifoRxBaseAddr = 0x00`.
   - Bật `AgcAutoOn` (`0x04`) trong `RegModemConfig3` (`0x26`).
   - Cấu hình `BW`, `CR`, `SF`, `CRC`, `LowDataRateOptimize` (tự động bật nếu `Ts > 16 ms`), `PreambleLength`, `SyncWord`.
7. **Cấu hình công suất phát (`PA_BOOST`) & OCP**:
   - Từ `+2` đến `+17 dBm`: `RegPaDac = 0x84`, `RegOcp = 0x2B` (`100 mA`), `RegPaConfig = 0x80 | (power - 2)`.
   - Tại `+20 dBm`: `RegPaDac = 0x87`, `RegOcp = 0x3B` (`240 mA`) hoặc tối thiểu `140 mA`, `RegPaConfig = 0x8F`.
8. **Xóa toàn bộ cờ ngắt (`0xFF` vào `0x12`)** và chuyển sang `STANDBY` (`0x89`).

### 4.3 Quy trình truyền gói tin (TX Sequence - Figure 9 Datasheet)

<p align="center">
  <img src="images/sx1278_tx_sequence.svg" width="680" alt="Lưu đồ truyền dữ liệu LoRa theo Datasheet Figure 9">
</p>

Để phát một gói tin kích thước `length` byte (`1..255`):

1. Đưa chip về `STANDBY` (bắt buộc để ghi FIFO).
2. Ánh xạ `DIO0` sang `TxDone` nếu dùng ngắt (`RegDioMapping1 = 0x40`) và xóa cờ ngắt (`RegIrqFlags = 0xFF`).
3. Đặt `RegFifoAddrPtr = 0x00` (bằng `RegFifoTxBaseAddr`) và ghi `RegPayloadLength = length`.
4. Ghi `length` byte dữ liệu vào `RegFifo` (`0x00`) bằng chế độ Burst/FIFO SPI.
5. Chuyển `RegOpMode` sang chế độ `TX` (`0x8B`).
6. Đợi cờ `TxDone` (`RegIrqFlags & 0x08`) hoặc ngắt cạnh lên trên `DIO0`. Chip sẽ **tự động quay về `STANDBY`** ngay sau khi phát xong!
7. Xóa cờ `TxDone` (ghi `0x08` vào `RegIrqFlags`).

### 4.4 Quy trình nhận gói tin (Single RX vs Continuous RX - Figure 10 Datasheet)

<p align="center">
  <img src="images/sx1278_rx_sequence.svg" width="900" alt="Lưu đồ nhận dữ liệu LoRa Single RX và Continuous RX theo Datasheet Figure 10">
</p>

SX1278 hỗ trợ hai cơ chế thu với mục đích sử dụng hoàn toàn khác nhau:

| Tiêu Chí | Single Receive (`RXSINGLE` - `110`) | Continuous Receive (`RXCONTINUOUS` - `101`) |
| :--- | :--- | :--- |
| **Ứng dụng phù hợp** | Thiết bị dùng pin, biết trước cửa sổ thời gian gói tin đến | Gateway / Node nguồn lưới, nhận gói tin bất kỳ lúc nào |
| **Cơ chế Timeout** | Có `RxTimeout` sau `SymbTimeout × Ts` (`4..1023` symbols) | **Không bao giờ** sinh `RxTimeout` |
| **Trạng thái sau `RxDone`** | Tự động chuyển về `STANDBY` | Vẫn ở nguyên `RXCONTINUOUS` đợi gói tiếp theo |
| **Quản lý con trỏ FIFO** | Reset `FifoAddrPtr = FifoRxBaseAddr` mỗi lần gọi | Phải đọc theo `FifoRxCurrentAddr` trước khi gói mới ghi đè |

**Quy trình kiểm tra CRC chuẩn theo Datasheet (Mục 4.1.1.6, trang 30):**

- **Ở Explicit Header Mode (`ImplicitHeaderModeOn = 0`)**:
  Bit `RxPayloadCrcOn` trên bên thu **không có tác dụng** quyết định xem gói có CRC hay không; thông tin này nằm trong Header gói tin nhận được! Theo Datasheet:
  1. Khi có `RxDone`, đọc bit `6` (`CrcOnPayload`) của thanh ghi `RegHopChannel` (`0x1C`).
  2. Nếu `CrcOnPayload == 1`, kiểm tra tiếp `PayloadCrcError` (`bit 5` của `RegIrqFlags`). Nếu bit này bằng `1` thì gói tin bị lỗi CRC và phải hủy bỏ.
  3. Nếu `CrcOnPayload == 0`, bên phát không gắn CRC cho payload (tuy nhiên bản thân Header luôn được bảo vệ bởi CRC riêng của Header).
- **Ở Implicit Header Mode (`ImplicitHeaderModeOn = 1`)**:
  Không có Header truyền qua không trung, nên **cả bên TX và RX bắt buộc phải cài `RxPayloadCrcOn` giống hệt nhau**. Nếu TX tắt CRC (`0`) mà RX bật CRC (`1`), mọi gói nhận được sẽ luôn báo sai CRC (`CRC is always wrong`).

### 4.5 Công thức tính RSSI và SNR chính xác trong LoRa Mode

Theo mục **3.5.5** và mô tả thanh ghi `0x19`–`0x1B` của Datasheet:

1. **Tính SNR (`dB`)**:
   Thanh ghi `RegPktSnrValue` (`0x19`) là số nguyên **có dấu 8-bit dạng bù 2 (`int8_t`)**, giá trị gấp 4 lần SNR thực tế:
   `SNR (dB) = ((int8_t)ReadReg(0x19)) × 0.25`

2. **Tính RSSI của gói tin (`Packet Strength`, `dBm`)**:
   - Với **SX1278** dùng cổng tần số thấp (**LF port**, `< 525 MHz`), hằng số nền là **`-164`** (với cổng HF `868/915 MHz` trên SX1276 là `-157`):
   - Đọc `pktRssi = ReadReg(0x1A)` (`uint8_t`):
     - Nếu `SNR < 0` (tín hiệu nằm dưới ngưỡng nhiễu nền):
       `RSSI (dBm) = -164 + pktRssi + SNR` (tức `-164 + pktRssi + PacketSnr × 0.25`)
     - Nếu `SNR ≥ 0` và cần độ chính xác tuyến tính cao ở tín hiệu mạnh (`RSSI > -100 dBm`):
       `RSSI (dBm) = -164 + (16 × pktRssi) / 15`
     - Ở mức cơ bản (như trong `SX1278_GetPacketRSSI()` hiện tại):
       `RSSI (dBm) = -164 + pktRssi`

```c
// Tính toán RSSI và SNR đầy đủ theo Section 3.5.5 Datasheet SX1278 (LF Band < 525 MHz)
void SX1278_GetPacketMetrics(int16_t *rssi_dbm, float *snr_db)
{
    int8_t  snrRaw  = (int8_t)SX1278_ReadReg(SX1278_REG_PKT_SNR_VALUE);
    uint8_t rssiRaw = SX1278_ReadReg(SX1278_REG_PKT_RSSI_VALUE);
    float   snr     = (float)snrRaw * 0.25f;

    if (snr_db) *snr_db = snr;

    if (rssi_dbm)
    {
        if (snr < 0.0f)
        {
            *rssi_dbm = (int16_t)(-164 + (int16_t)rssiRaw + (int16_t)snr);
        }
        else
        {
            // Hiệu chỉnh độ dốc 16/15 cho tín hiệu mạnh theo Note 3 mục 3.5.5
            *rssi_dbm = (int16_t)(-164 + ((int16_t)rssiRaw * 16) / 15);
        }
    }
}
```

### 4.6 Tính năng nâng cao: Channel Activity Detection (CAD)

Vì LoRa có thể thu được tín hiệu dưới ngưỡng nhiễu nền, việc đọc `RSSI` thông thường không đủ để phát hiện xem kênh có đang có gói LoRa khác truyền hay không. Do đó SX1278 tích hợp chế độ **CAD** (Section 4.1.3, Figures 11–13 Datasheet):

<p align="center">
  <img src="images/sx1278_cad_flow.svg" width="740" alt="Lưu đồ quét kênh CAD LoRa theo Datasheet Figure 11">
</p>

- **Nguyên lý**: Chip bật thu trong đúng `(2^SF + 32) / BW` giây (khoảng `1` symbol) để lấy mẫu kênh, sau đó tắt khối RF và chạy tương quan số (tiêu tốn ít điện hơn, khoảng `5.2 – 8.3 mA`) trong gần `1` symbol tiếp theo. Tổng thời gian CAD chỉ khoảng **`1.75` đến `2.25` symbol**.
- **Kết quả**: Khi xong, chip tự về `STANDBY`, bật cờ `CadDone` (`bit 2` của `RegIrqFlags`). Nếu phát hiện preamble LoRa, cờ `CadDetected` (`bit 0`) cũng bật lên đồng thời.
- **Ứng dụng**:
  1. **Listen-Before-Talk (LBT)**: Kiểm tra kênh rỗi trước khi gọi `SX1278_Transmit()` để tránh đụng độ gói tin.
  2. **Tiết kiệm pin khi nghe kênh**: MCU ngủ sâu, định kỳ đánh thức SX1278 chạy CAD trong ~2 symbol thay vì mở `RXCONTINUOUS` liên tục; chỉ chuyển sang RX khi `CadDetected == 1`.

```c
// Quét kênh bằng chế độ CAD (trả về 1 nếu phát hiện preamble LoRa, 0 nếu kênh rỗi)
uint8_t SX1278_CheckChannelActivity(void)
{
    uint8_t irq;

    SX1278_Standby();
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    // Chuyển sang chế độ CAD (Mode = 111)
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_CAD);

    // Đợi cờ CadDone (bit 2 = 0x04)
    while (!(SX1278_ReadReg(SX1278_REG_IRQ_FLAGS) & SX1278_IRQ_CAD_DONE_MASK));

    irq = SX1278_ReadReg(SX1278_REG_IRQ_FLAGS);
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    return (irq & SX1278_IRQ_CAD_DETECTED_MASK) ? 1 : 0;
}
```

---

## 5. Phân Tích Mã Nguồn Project & Ví Dụ Code Thực Tế

### 5.1 Kiến trúc phân tầng của project hiện tại

Project trong workspace được tổ chức sạch sẽ theo mô hình 3 tầng tách biệt giữa phần cứng vi điều khiển và logic LoRa:

<p align="center">
  <img src="images/sx1278_driver_architecture.svg" width="900" alt="Kiến trúc driver SX1278 3 tầng trên STM32F103">
</p>

- [sx1278_registers.h](../USER/sx1278_registers.h): Chứa toàn bộ địa chỉ thanh ghi và hằng số bit-mask LoRa.
- [sx1278_spi.h](../USER/sx1278_spi.h) và [sx1278_spi.c](../USER/sx1278_spi.c): Lớp trừu tượng phần cứng (HAL) cho `SPI1`, `NSS`, `RESET`, ngắt ngoài `EXTI1` trên `PB1` (`DIO0`) và bộ định thời `SysTick` `1 ms`.
- [sx1278.h](../USER/sx1278.h) và [sx1278.c](../USER/sx1278.c): Các API mức cao `SX1278_Init`, `SX1278_Transmit`, `SX1278_StartReceive`, `SX1278_Receive`, `SX1278_GetPacketRSSI`, `SX1278_GetPacketSNR`.
- [main.c](../USER/main.c): Chương trình ứng dụng minh họa 2 vai trò Transmitter (`LORA_MODE_TX = 1`) và Receiver (`LORA_MODE_TX = 0`).

### 5.2 Ví dụ 1: Node Phát dữ liệu định kỳ kết hợp chế độ Sleep tiết kiệm pin

Khi làm cảm biến chạy pin, sau khi truyền xong một gói tin, ta nên đưa SX1278 về `SX1278_Sleep()` (`0.2 µA`) thay vì để ở `Standby` (`1.6 mA`):

```c
// Ví dụ Transmitter tối ưu năng lượng: Init -> Transmit -> Sleep
#include "stm32f10x.h"
#include "sx1278.h"
#include <stdio.h>
#include <string.h>

int main(void)
{
    SX1278_Config_t cfg;
    char payload[48];
    uint32_t seq = 0;

    SX1278_GetDefaultConfig(&cfg);
    cfg.frequency       = 433000000;         // 433 MHz (Band 2)
    cfg.power           = 17;                // +17 dBm trên PA_BOOST
    cfg.spreadingFactor = SX1278_SF_9;       // Tăng tầm xa (SNR tối thiểu -12.5 dB)
    cfg.bandwidth       = SX1278_BW_125_KHZ; // 125 kHz
    cfg.codingRate      = SX1278_CR_4_5;     // 4/5
    cfg.syncWord        = 0x12;              // Mạng riêng (Private Network)
    cfg.crcOn           = SX1278_CRC_ON;

    if (SX1278_Init(&cfg) != SX1278_OK)
    {
        while (1); // Lỗi giao tiếp SPI hoặc cấp nguồn SX1278
    }

    while (1)
    {
        seq++;
        snprintf(payload, sizeof(payload), "NODE1,SEQ=%lu,TEMP=28.5", (unsigned long)seq);

        // Phát gói tin (timeout 2000 ms)
        if (SX1278_Transmit((uint8_t *)payload, (uint8_t)strlen(payload), 2000) == SX1278_OK)
        {
            // Đưa SX1278 vào Sleep (0.2 uA) trong thời gian chờ chu kỳ tiếp theo
            SX1278_Sleep();
        }

        Delay_ms(5000); // Nghỉ 5 giây trước lần gửi kế tiếp
    }
}
```

### 5.3 Ví dụ 2: Node Thu dùng ngắt ngoài DIO0 (EXTI1) và kiểm tra chất lượng sóng

Trong thực tế, tránh polling SPI liên tục khi không có gói tin để giảm nhiễu trên đường bus và tiết kiệm chu kỳ CPU. Ta dùng callback `On_DIO0_RxDone` kích từ `EXTI1_IRQHandler`:

```c
// Ví dụ Receiver dùng ngắt DIO0 (PB1) + đọc RSSI/SNR + lọc gói lỗi CRC
#include "stm32f10x.h"
#include "sx1278.h"

static volatile uint8_t g_rxReady = 0;

static void On_DIO0_RxDone(void)
{
    g_rxReady = 1; // Chỉ đặt cờ trong ISR, không gọi hàm SPI trong ngắt!
}

int main(void)
{
    SX1278_Config_t cfg;
    SX1278_PacketInfo_t info;
    uint8_t rxBuf[128];

    SX1278_GetDefaultConfig(&cfg);
    cfg.frequency       = 433000000;
    cfg.spreadingFactor = SX1278_SF_9;       // Phải khớp 100% với bên phát
    cfg.bandwidth       = SX1278_BW_125_KHZ;
    cfg.codingRate      = SX1278_CR_4_5;
    cfg.syncWord        = 0x12;
    cfg.crcOn           = SX1278_CRC_ON;

    if (SX1278_Init(&cfg) != SX1278_OK)
    {
        while (1);
    }

    SX1278_SetDIO0_Callback(On_DIO0_RxDone);
    SX1278_StartReceive(); // Đưa vào chế độ RXCONTINUOUS (DIO0 = RxDone)

    while (1)
    {
        if (g_rxReady)
        {
            g_rxReady = 0;

            uint8_t len = SX1278_Receive(rxBuf, sizeof(rxBuf) - 1, &info);
            if (len > 0)
            {
                rxBuf[len] = '\0';
                // Sử dụng rxBuf, info.rssi (dBm), info.snr (dB) để đẩy ra UART/OLED
            }

            // Đưa về RXCONTINUOUS để dọn con trỏ và đón gói tiếp theo
            SX1278_StartReceive();
        }
    }
}
```

> [!WARNING]
> **Không bao giờ gọi hàm đọc/ghi SPI (`SX1278_Receive`, `SX1278_ReadReg`) trực tiếp bên trong hàm ngắt `EXTI1_IRQHandler`!**
> Nếu vòng lặp chính cũng đang truy cập SPI tại thời điểm ngắt xảy ra, hai luồng cùng kéo `NSS` và truyền dữ liệu lên `SPI1` sẽ làm hỏng khung SPI. Hãy luôn dùng cờ `volatile` trong callback và xử lý SPI ở vòng lặp chính (hoặc Task trong RTOS).

### 5.4 Các lỗi phổ biến (Pitfalls) khi lập trình SX1278 cần tránh

1. **Quên vào `SLEEP` trước khi ghi `LongRangeMode = 1` (`0x80` vào `RegOpMode`)**:
   Khi mới cấp nguồn, chip mặc định ở `STANDBY` (`0x01`). Nếu ghi thẳng `0x81`, bit `LongRangeMode` không được set và chip vẫn kẹt ở chế độ FSK!
2. **Dùng `SF11` / `SF12` ở `BW ≤ 125 kHz` nhưng quên `LowDataRateOptimize`**:
   Khi `T_sym > 16 ms` (`SF11` @ `125 kHz` là `16.384 ms`, `SF12` @ `125 kHz` là `32.768 ms`), Datasheet **bắt buộc** bật bit 3 của `RegModemConfig3` (`0x26`) ở cả TX và RX, nếu không dữ liệu sẽ bị lỗi CRC liên tục do trôi pha thạch anh. (Driver trong `USER/sx1278.c` đã tự xử lý điều này cho `SF11`/`SF12`, tuy nhiên nếu hạ `BW ≤ 62.5 kHz` với `SF10`, `T_sym` cũng vượt `16 ms` nên cần kiểm tra điều kiện tổng quát `T_sym > 16.0f ms`).
3. **Cấu hình `SF6` nhưng giữ nguyên Explicit Header**:
   `SF6` không giải mã được Explicit Header; bắt buộc bật `ImplicitHeaderModeOn = 1` và ghi thêm `RegDetectOptimize` (`0x05`) + `RegDetectionThreshold` (`0x0C`).
4. **Dùng `BW = 500 kHz` nhưng không áp dụng Errata tối ưu độ nhạy**:
   Theo Datasheet Rev. 7 (`RegHighBWOptimize1` `0x36`, `RegHighBWOptimize2` `0x3A`, `RegDetectOptimize` bit 7 `AutomaticIFOn`), ở băng thông `500 kHz` cần cấu hình theo Errata của Semtech (tắt `AutomaticIFOn = 0` và cập nhật giá trị `0x36`/`0x3A`) để đạt độ nhạy tối ưu.
5. **Cấp nguồn yếu cho chế độ `+17 dBm` / `+20 dBm`**:
   Khi phát ở `+17 dBm` (`~90 mA`) hoặc `+20 dBm` (`~120 mA`), nếu dùng LDO yếu hoặc dây cấp nguồn mảnh dài gây sụt áp `VDD`, chip có thể tự Reset (Brown-out) hoặc rớt gói. Cần tụ lọc `10 µF + 100 nF` sát chân nguồn module SX1278.
6. **Sai băng tần và anten không khớp trở kháng**:
   SX1278 chỉ hỗ trợ `137 – 525 MHz` (phổ biến nhất là `433 MHz`). Không thể cấu hình tần số `868 MHz` hay `915 MHz` trên SX1278 (cần dùng SX1276/SX1279), và tuyệt đối **không phát công suất cao khi chưa gắn anten `50 Ω`** vì sóng phản xạ có thể làm nóng hoặc hỏng tầng công suất `PA_BOOST`.
