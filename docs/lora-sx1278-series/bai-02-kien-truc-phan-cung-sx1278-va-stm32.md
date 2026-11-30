# BÀI 02: KIẾN TRÚC PHẦN CỨNG SEMTECH SX1278 VÀ GHÉP NỐI STM32F103

> Tóm tắt: Khám phá cấu trúc RF Front-End của SX1278, phân biệt RFO_LF và PA_BOOST, tính toán bảo vệ quá dòng OCP, sơ đồ chân QFN-28, kết nối STM32F103C8T6 và quy trình Reset chuẩn.

---

## 1. So Sánh SX1278 Trong Họ Chip SX1276/77/78/79

Theo **Table 1** trong Semtech Datasheet (Rev. 7), dòng chip SX127x gồm 4 biến thể dùng chung kiến trúc lõi số và tập thanh ghi, nhưng khác nhau ở dải tần số RF và dải `SF` hỗ trợ:

| Mã Chip | Dải Tần Số Hỗ Trợ | Spreading Factor | Băng Thông (`BW`) | Bitrate Hiệu Dụng | Độ Nhạy Ước Tính |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **SX1276** | `137 – 1020 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |
| **SX1277** | `137 – 1020 MHz` | `6 – 9` | `7.8 – 500 kHz` | `0.11 – 37.5 kbps` | `-111` đến `-139 dBm` |
| **SX1278** | `137 – 525 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |
| **SX1279** | `137 – 960 MHz` | `6 – 12` | `7.8 – 500 kHz` | `0.018 – 37.5 kbps` | `-111` đến `-148 dBm` |

**SX1278** là phiên bản tối ưu cho dải tần UHF thấp gồm **Band 3 (`137 – 175 MHz`)** và **Band 2 (`410 – 525 MHz`)**, rất phổ biến tại Việt Nam và châu Á với băng tần ISM `433 MHz`. Chip đạt độ nhạy tới **`-148 dBm`** và tổng quỹ đường truyền (**Link Budget**) tối đa **`168 dB`**.

---

## 2. Kiến Trúc Khối Thu Phát RF Front-End

SX1278 là bộ thu phát **bán song công (Half-Duplex)** theo kiến trúc **Low-IF** (Section 3 & Section 5 Datasheet):

### 2.1 Khối thu (RX Chain & LNA)

- Tín hiệu RF từ anten đi vào chân `RFI_LF` (pin 1), được khuếch đại qua bộ **LNA (Low-Noise Amplifier)** có ngõ vào đơn (single-ended) để giảm linh kiện phối hợp trở kháng bên ngoài.
- Sau LNA, tín hiệu được chuyển sang dạng vi sai (differential) để triệt hài bậc 2, trộn với bộ dao động nội (Fractional-N PLL) về trung tần IF thành hai kênh I/Q, rồi số hóa bằng cặp **Sigma-Delta ADC**. Toàn bộ quá trình lọc, AGC và giải điều chế LoRa đều diễn ra trong miền số.
- Thanh ghi `RegLna` (`0x0C`) cho phép chỉnh độ lợi từ `G1` (lớn nhất) đến `G6` (`-48 dB`). Khi bật `AgcAutoOn = 1` trong `RegModemConfig3` (`0x26`), vòng lặp AGC tự động chọn bậc LNA tối ưu.

### 2.2 Khối phát (`RFO_LF` vs `PA_BOOST` và chế độ `+20 dBm`)

Theo **Table 33** và **Figure 40** Datasheet, trên SX1278 có 2 bộ khuếch đại công suất khả dụng cho dải tần thấp:

| Chân Ngõ Ra | Bit `PaSelect` (`RegPaConfig[7]`) | Dải Công Suất | Đặc Tính Kỹ Thuật & Công Thức |
| :--- | :---: | :---: | :--- |
| **`RFO_LF`** (Pin 28) | `0` | `-4` đến `+14/+15 dBm` | Hiệu suất cao, không qua ổn áp `VR_PA` (công suất thay đổi theo `VDD`)<br>`Pmax = 10.8 + 0.6 × MaxPower`<br>`Pout = Pmax - (15 - OutputPower)` |
| **`PA_BOOST`** (Pin 27) | `1` | `+2` đến `+17 dBm` (liên tục)<br>`+20 dBm` (High Power) | Dùng bộ ổn áp nội `VR_PA` (ổn định `±1 dB` theo `VDD 2.4–3.7 V` và `-40..+85°C`)<br>`Pout = 17 - (15 - OutputPower)` |

> [!IMPORTANT]
> **Lưu ý thiết kế mạch module thương mại:**
> Đa số các module SX1278 phổ biến (như Ai-Thinker Ra-01 / Ra-02) nối anten qua mạch lọc ra chân **`PA_BOOST`**. Nếu lập trình nhầm `PaSelect = 0` (`RFO_LF`), tín hiệu phát ra gần như không tới được anten.
> Khi sử dụng mức công suất tối đa **`+20 dBm`** (`RegPaDac = 0x87`, `OutputPower = 15`), Datasheet (Table 34–36) bắt buộc tuân thủ:
> - Nguồn cấp `VDD` trong khoảng **`2.4 V – 3.7 V`**.
> - **Duty Cycle phát tối đa `1%`** (không phát liên tục để tránh quá nhiệt).
> - Hệ số sóng đứng anten **VSWR tối đa `3:1`**.

### 2.3 Bộ bảo vệ quá dòng Over Current Protection (`RegOcp`)

Để bảo vệ tầng PA khi tải anten bị hở/ngắn mạch hoặc bảo vệ nguồn pin dòng xả thấp, SX1278 tích hợp mạch giới hạn dòng `OCP` tại thanh ghi `RegOcp` (`0x0B`), điều khiển qua `OcpOn` (`bit 5`) và `OcpTrim` (`bits 4:0`):

- Nếu `OcpTrim ≤ 15`: `I_max = 45 + 5 × OcpTrim [mA]` (`45` đến `120 mA`; mặc định `0x0B` → `100 mA`).
- Nếu `15 < OcpTrim ≤ 27`: `I_max = -30 + 10 × OcpTrim [mA]` (`130` đến `240 mA`).
- Nếu `OcpTrim > 27`: `I_max = 240 mA`.

> [!TIP]
> Giá trị `I_max` chỉ giới hạn dòng cho riêng khối PA (tổng dòng chip tối đa bằng `I_max + IDDFS`). Khi phát `+17 dBm` hoặc `+20 dBm` (`IDDT` từ `90 mA` đến `120 mA`), cần chỉnh `OcpTrim` lên `140 mA` trở lên (ví dụ `0x20 | 0x11` hoặc `0x20 | 0x1B`) để OCP không bóp nghẹt công suất đỉnh.

---

## 3. Sơ Đồ Chân QFN-28 Và Đấu Nối Với STM32F103C8T6

Theo **Figure 2** và **Table 2** của Datasheet, trên **SX1278** hai chân `21` và `22` được nối cố định xuống `GND` (khác với SX1276/77/79 dùng cho `RFI_HF` và `RFO_HF`).

Bảng kết nối phần cứng chuẩn giữa module **SX1278** và kit **STM32F103C8T6 (BluePill)**:

| Chân SX1278 (QFN-28) | Tên Tín Hiệu | Kết Nối STM32F103C8T6 | Cấu Hình GPIO / Ngoại Vi Trên STM32 |
| :---: | :--- | :---: | :--- |
| `16` | `SCK` | `PA5` | `SPI1_SCK` (`GPIO_Mode_AF_PP`, `50 MHz`) |
| `17` | `MISO` | `PA6` | `SPI1_MISO` (`GPIO_Mode_IN_FLOATING`) |
| `18` | `MOSI` | `PA7` | `SPI1_MOSI` (`GPIO_Mode_AF_PP`, `50 MHz`) |
| `19` | `NSS` | `PA4` | `GPIO_Mode_Out_PP` (Software Chip Select, mặc định `HIGH`) |
| `7` | `NRESET` | `PB0` | `GPIO_Mode_Out_PP` (Active `LOW`, mặc định `HIGH`) |
| `8` | `DIO0` | `PB1` | `GPIO_Mode_IPD` + `EXTI1` ngắt cạnh lên (`TxDone`/`RxDone`) |
| `3, 14, 24` | `VCC` (`VBAT`) | `3.3 V` | Nguồn ổn áp sạch `3.3 V` (dòng đáp ứng ≥ `150 mA`) |
| `0, 15, 21, 22, 23, 26` | `GND` | `GND` | Mass chung toàn mạch |
| *(Trên BluePill)* | `Status LED` | `PC13` | `GPIO_Mode_Out_PP`, `2 MHz` (Active `LOW` báo trạng thái) |

> [!CAUTION]
> **Cảnh báo điện áp tuyệt đối (Table 3 & Table 4 Datasheet):**
> - Điện áp hoạt động cho phép `VDDop`: **`1.8 V – 3.7 V`** (giới hạn phá hủy tuyệt đối `VDDmr`: `3.9 V`).
> - Tuyệt đối **không cấp nguồn `5 V`** hoặc nối thẳng chân TX/SPI của MCU `5 V` vào SX1278 vì sẽ làm cháy chip ngay lập tức. Mức logic `3.3 V` của STM32F103 tương thích trực tiếp với ngưỡng `VIH ≥ 0.8 × VDD` và `VIL ≤ 0.2 × VDD` của SX1278.

---

## 4. Đặc Tính Nguồn Điện Và Quy Trình Reset Phần Cứng

### 4.1 Mức tiêu thụ năng lượng theo từng chế độ

Theo **Table 6** và **Table 10** Datasheet (đo ở `VDD = 3.3 V`, thạch anh `32 MHz`, `25°C`):

| Chế Độ Hoạt Động | Dòng Tiêu Thụ Điển Hình | Ý Nghĩa Thiết Kế Hệ Thống |
| :--- | :---: | :--- |
| `SLEEP` | `0.2 µA` (tối đa `1 µA`) | Chế độ ngủ sâu; mất FIFO nhưng giữ nguyên toàn bộ cấu hình thanh ghi |
| `STANDBY` | `1.6 mA` | Bật sẵn thạch anh `32 MHz` và baseband; chuẩn bị nạp FIFO phát/thu |
| `FSRx` / `FSTx` | `5.8 mA` | Khóa vòng PLL tổng hợp tần số |
| `LoRa RX` (`BW = 125 kHz`, Band 2&3) | `11.5 mA` | Thu liên tục; cần tắt/dùng CAD nếu chạy pin dung lượng nhỏ |
| `LoRa TX +13 dBm` (`RFO_LF`) | `28 mA` | Phù hợp ứng dụng khoảng cách vừa, tối ưu dòng đỉnh |
| `LoRa TX +17 dBm` (`PA_BOOST`) | `87 – 90 mA` | Công suất mặc định phổ biến cho cự ly xa |
| `LoRa TX +20 dBm` (`PA_BOOST`) | `120 mA` | Cần nguồn LDO đủ dòng và tụ lọc `10 µF + 100 nF` sát chân nguồn |

### 4.2 Quy trình Reset phần cứng (POR & Manual Reset)

Theo mục **5.2 (Section 7.2)** của Datasheet, SX1278 hỗ trợ hai cơ chế reset:

1. **Power-On Reset (POR)**: Khi mới cấp nguồn `VDD`, để chân `NRESET` thả nổi và chờ tối thiểu **`10 ms`** sau chu trình POR trước khi gửi bất kỳ lệnh SPI nào.
2. **Manual Reset**: Khi khởi động lại phần mềm mà không ngắt nguồn `VDD`:
   - Kéo chân `NRESET` xuống mức `0` trong ít nhất **`> 100 µs`** (lưu ý: trong lúc kéo `0`, dòng tiêu thụ trên `VDD` có thể tăng thêm khoảng `1 mA`).
   - Nhả `NRESET` lên mức `1` (hoặc High-Z) và chờ tối thiểu **`5 ms`** trước khi giao tiếp SPI.

```c
// Manual Reset theo Section 7.2.2 Datasheet (giữ LOW > 100 us, chờ >= 5 ms sau khi nhả)
void SX1278_Reset(void)
{
    GPIO_ResetBits(GPIOB, GPIO_Pin_0); // Kéo NRESET (PB0) xuống LOW
    Delay_ms(5);                       // Giữ LOW 5 ms (dư chuẩn > 100 us)
    GPIO_SetBits(GPIOB, GPIO_Pin_0);   // Đưa NRESET lên HIGH
    Delay_ms(10);                      // Chờ ổn định (>= 5 ms) trước khi gọi SPI
}
```

---

## 5. Tổng Kết

- SX1278 hoạt động ở dải tần thấp `137 – 525 MHz`; các module `433 MHz` phổ biến thường nối anten qua chân `PA_BOOST`.
- Cần cấp nguồn `3.3 V` đủ dòng đỉnh (`≥ 150 mA`), chỉnh `RegOcp` phù hợp khi phát công suất cao và luôn thực hiện trình tự Reset chờ đủ `5–10 ms` trước khi đọc thanh ghi SPI.

---

⬅️ [Bài 01: Tổng quan công nghệ LoRa và các tham số lớp vật lý (PHY)](/chuyen-de/lora-sx1278/bai-01-tong-quan-lora-va-tham-so-phy) | ➡️ [Bài 03: Giao thức SPI, bản đồ thanh ghi và FIFO 256 byte trên SX1278](/chuyen-de/lora-sx1278/bai-03-giao-tiep-spi-va-ban-do-thanh-ghi-sx1278)
