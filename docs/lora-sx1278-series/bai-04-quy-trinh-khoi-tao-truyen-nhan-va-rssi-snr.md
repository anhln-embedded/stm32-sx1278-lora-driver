# BÀI 04: MÁY TRẠNG THÁI, QUY TRÌNH KHỞI TẠO, TRUYỀN NHẬN VÀ TÍNH RSSI/SNR

> Tóm tắt: Phân tích máy trạng thái LoRa Modem, viết hoàn chỉnh các hàm khởi tạo, truyền gói tin (TX), nhận gói tin (Single/Continuous RX), tính RSSI/SNR chính xác và quét kênh CAD.

---

## 1. Sơ Đồ Máy Trạng Thái Hoạt Động (State Machine)

Theo **Table 16** và **Figures 9–11** trong Datasheet SX1278, modem LoRa vận hành dựa trên các trạng thái được điều khiển bằng 3 bit `Mode[2:0]` trong thanh ghi `RegOpMode` (`0x01`):

<p align="center">
  <img src="images/sx1278_state_machine.svg" width="900" alt="Sơ đồ máy trạng thái hoạt động modem LoRa SX1278">
</p>

> [!NOTE]
> Từ bất kỳ trạng thái nào, MCU đều có thể chuyển sang trạng thái khác bằng cách ghi `RegOpMode`. Tuy nhiên theo Datasheet Figure 9, việc **nạp dữ liệu vào FIFO TX** và **cấu hình các thanh ghi tĩnh** chỉ được phép thực hiện khi chip đang ở chế độ `STANDBY` (hoặc `SLEEP` đối với thanh ghi cấu hình).

---

## 2. Quy Trình Khởi Tạo Modem Chuẩn Datasheet

Một hàm khởi tạo `SX1278_Init()` chuẩn (xem đầy đủ trong [sx1278.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278.h) và [sx1278.c](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278.c)) phải thực hiện lần lượt theo trình tự 16 bước để đảm bảo chip thoát khỏi trạng thái FSK mặc định và vào đúng băng tần, đúng công suất:

```c
// Khởi tạo phần cứng, kiểm tra RegVersion == 0x12 và cấu hình modem LoRa
uint8_t SX1278_Init(const SX1278_Config_t *config)
{
    SX1278_Config_t cfg;
    if (config == 0)
    {
        SX1278_GetDefaultConfig(&cfg);
        config = &cfg;
    }

    // 1. Khởi tạo SysTick delay & ngoại vi STM32 (GPIO, SPI1, EXTI1)
    Delay_Init();
    SX1278_HW_Init();

    // 2. Reset phần cứng (> 100 us LOW, chờ >= 5 ms)
    SX1278_Reset();

    // 3. Kiểm tra giao tiếp SPI qua RegVersion (0x42), giá trị đúng là 0x12
    if (SX1278_ReadReg(SX1278_REG_VERSION) != 0x12)
    {
        return SX1278_ERROR;
    }

    // 4. Đưa về Sleep mode (bắt buộc trước khi bật LongRangeMode)
    SX1278_WriteReg(SX1278_REG_OP_MODE, 0x00);
    Delay_ms(10);

    // 5. Bật LoRa Mode (bit 7) + LowFrequencyModeOn (bit 3) ở trạng thái Sleep
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_SLEEP);
    Delay_ms(10);

    // 6. Cài đặt tần số sóng mang 24-bit: FRF = (freq_hz << 19) / 32000000
    SX1278_SetFrequency(config->frequency);

    // 7. Dùng toàn bộ 256 byte FIFO cho Half-Duplex (TX & RX Base = 0x00)
    SX1278_WriteReg(SX1278_REG_FIFO_TX_BASE_ADDR, 0x00);
    SX1278_WriteReg(SX1278_REG_FIFO_RX_BASE_ADDR, 0x00);

    // 8. Bật LNA boost & Automatic Gain Control (AGC)
    SX1278_WriteReg(SX1278_REG_LNA, SX1278_ReadReg(SX1278_REG_LNA) | 0x03);
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_3, SX1278_AGC_AUTO_ON);

    // 9. Cài đặt tham số PHY: BW, CR, SF (tự bật LowDataRateOptimize nếu cần), CRC
    SX1278_SetBandwidth(config->bandwidth);
    SX1278_SetCodingRate(config->codingRate);
    SX1278_SetSpreadingFactor(config->spreadingFactor);
    SX1278_SetCrc(config->crcOn);

    // 10. Thiết lập SymbTimeout, Preamble, SyncWord và công suất phát + OCP
    SX1278_WriteReg(SX1278_REG_SYMB_TIMEOUT_LSB, 0x08);
    SX1278_SetPreambleLength(config->preambleLength);
    SX1278_SetSyncWord(config->syncWord);
    SX1278_SetTxPower(config->power, (config->power > 17) ? 1 : 0);

    // 11. Xóa toàn bộ cờ ngắt và đưa chip về STANDBY sẵn sàng hoạt động
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
    SX1278_Standby();

    return SX1278_OK;
}
```

### 2.1 Cài đặt tần số sóng mang và công suất phát

Theo mục **4.1.4** của Datasheet, bộ tổng hợp tần số Fractional-N PLL có bước tần cố định $F_{STEP} = \frac{32\text{ MHz}}{2^{19}} \approx 61.035\text{ Hz}$ và tần số sóng mang $F_{RF}$ được tính theo công thức:

$$F_{STEP} = \frac{F_{XOSC}}{2^{19}}, \qquad F_{RF} = F_{STEP} \times \text{Frf}(23:0)$$

Để tránh tràn số 32-bit khi tính giá trị `Frf` từ tần số `freq` (Hz), phải ép kiểu `uint64_t`:

```c
// Cài đặt tần số sóng mang (Hz), ví dụ 433000000 -> 0x6C4000
void SX1278_SetFrequency(uint32_t freq)
{
    uint64_t frf = ((uint64_t)freq << 19) / 32000000ULL;
    SX1278_WriteReg(SX1278_REG_FRF_MSB, (uint8_t)(frf >> 16));
    SX1278_WriteReg(SX1278_REG_FRF_MID, (uint8_t)(frf >> 8));
    SX1278_WriteReg(SX1278_REG_FRF_LSB, (uint8_t)(frf >> 0));
}

// Cài đặt công suất phát trên chân PA_BOOST (+2 dBm đến +20 dBm) kèm OCP
void SX1278_SetTxPower(uint8_t power, uint8_t usePaDac)
{
    if (usePaDac)
    {
        if (power > 20) power = 20;
        if (power < 2)  power = 2;

        SX1278_WriteReg(SX1278_REG_PA_DAC, 0x87);        // Bật chế độ +20 dBm
        SX1278_WriteReg(SX1278_REG_OCP, 0x20 | 0x1B);    // OCP = 240 mA (tối thiểu >= 140 mA)
        SX1278_WriteReg(SX1278_REG_PA_CONFIG, 0x80 | (power - 5));
    }
    else
    {
        if (power > 17) power = 17;
        if (power < 2)  power = 2;

        SX1278_WriteReg(SX1278_REG_PA_DAC, 0x84);        // Chế độ chuẩn max +17 dBm
        SX1278_WriteReg(SX1278_REG_OCP, 0x20 | 0x0B);    // OCP = 100 mA
        SX1278_WriteReg(SX1278_REG_PA_CONFIG, 0x80 | (power - 2));
    }
}
```

### 2.2 Xử lý tự động `LowDataRateOptimize` và trường hợp `SF6`

Khi thiết lập Spreading Factor, driver cần tự động xử lý cả 2 quy tắc đặc biệt của Datasheet (`SF6` và `Ts > 16 ms`):

```c
// Thiết lập SF6..SF12 kèm xử lý ngưỡng SF6 và LowDataRateOptimize
void SX1278_SetSpreadingFactor(uint8_t sf)
{
    if (sf < SX1278_SF_6)  sf = SX1278_SF_6;
    if (sf > SX1278_SF_12) sf = SX1278_SF_12;

    if (sf == SX1278_SF_6)
    {
        SX1278_WriteReg(SX1278_REG_DETECT_OPTIMIZE, 0xC5);     // DetectionOptimize = 0b101
        SX1278_WriteReg(SX1278_REG_DETECTION_THRESHOLD, 0x0C); // Ngưỡng riêng cho SF6
    }
    else
    {
        SX1278_WriteReg(SX1278_REG_DETECT_OPTIMIZE, 0xC3);     // DetectionOptimize = 0b011
        SX1278_WriteReg(SX1278_REG_DETECTION_THRESHOLD, 0x0A); // Mặc định SF7..SF12
    }

    // Tự động bật LowDataRateOptimize cho SF11 / SF12 (Ts > 16 ms tại BW 125 kHz)
    uint8_t config3 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_3);
    if (sf == SX1278_SF_11 || sf == SX1278_SF_12)
        config3 |= SX1278_LOW_DATA_RATE_OPTIMIZE_ON;
    else
        config3 &= ~SX1278_LOW_DATA_RATE_OPTIMIZE_ON;
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_3, config3);

    uint8_t config2 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_2);
    config2 = (config2 & 0x0F) | sf;
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_2, config2);
}
```

---

## 3. Quy Trình Truyền Dữ Liệu (TX Sequence)

Theo **Figure 9** của Datasheet, trình tự phát một gói tin có timeout an toàn như sau:

<p align="center">
  <img src="images/sx1278_tx_sequence.svg" width="680" alt="Lưu đồ truyền dữ liệu LoRa theo Datasheet Figure 9">
</p>

1. Chuyển modem về `STANDBY`.
2. Cấu hình `RegDioMapping1 = 0x40` (`01 << 6` để ánh xạ `TxDone` lên chân `DIO0` nếu dùng ngắt) và xóa toàn bộ cờ `RegIrqFlags = 0xFF`.
3. Đặt `RegFifoAddrPtr = 0x00` (bằng `FifoTxBaseAddr`) và ghi `RegPayloadLength = length`.
4. Ghi `length` byte payload vào `RegFifo` (`0x00`) qua `SX1278_WriteBurst()`.
5. Chuyển sang chế độ `TX` (`0x8B`).
6. Chờ cờ `TxDone` (`0x08`) bật lên (hoặc chờ ngắt `DIO0`). Ngay khi xong, phần cứng **tự động chuyển về `STANDBY`**.
7. Xóa cờ `TxDone` bằng cách ghi `0x08` vào `RegIrqFlags`.

```c
// Truyền gói tin LoRa (blocking kèm timeout_ms)
uint8_t SX1278_Transmit(const uint8_t *payload, uint8_t length, uint32_t timeout_ms)
{
    uint32_t elapsed = 0;

    SX1278_Standby();

    // Ánh xạ DIO0 -> TxDone (bits 7:6 = 01 -> 0x40) và xóa hết cờ IRQ
    SX1278_WriteReg(SX1278_REG_DIO_MAPPING_1, 0x40);
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);

    // Đặt con trỏ FIFO về 0x00, khai báo độ dài và nạp dữ liệu
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, 0x00);
    SX1278_WriteReg(SX1278_REG_PAYLOAD_LENGTH, length);
    SX1278_WriteBurst(SX1278_REG_FIFO, payload, length);

    // Kích hoạt phát (TX Mode)
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_TX);

    // Chờ cờ TxDone hoặc timeout
    while (!(SX1278_ReadReg(SX1278_REG_IRQ_FLAGS) & SX1278_IRQ_TX_DONE_MASK))
    {
        Delay_ms(1);
        if (++elapsed >= timeout_ms)
        {
            SX1278_Standby();
            SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
            return SX1278_TIMEOUT;
        }
    }

    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_TX_DONE_MASK);
    SX1278_Standby();
    return SX1278_OK;
}
```

---

## 4. Quy Trình Nhận Dữ Liệu: Single RX Và Continuous RX

Theo **Figure 10** và mục **4.1.3** Datasheet, SX1278 có 2 chế độ thu khác nhau về hành vi sau khi nhận xong và cơ chế timeout:

<p align="center">
  <img src="images/sx1278_rx_sequence.svg" width="900" alt="Lưu đồ nhận dữ liệu LoRa Single RX và Continuous RX theo Datasheet Figure 10">
</p>

| Tiêu Chí So Sánh | `RXSINGLE` (`Mode = 110`) | `RXCONTINUOUS` (`Mode = 101`) |
| :--- | :--- | :--- |
| **Kịch bản sử dụng** | Node chạy pin, chỉ mở cửa sổ nghe ngắn (ví dụ sau khi TX) | Gateway / Node nhận trực tuyến 24/7 |
| **Timeout phần cứng** | Có `RxTimeout` sau `SymbTimeout × Ts` (`4..1023` symbols) | Không bao giờ sinh `RxTimeout` |
| **Sau khi nhận `RxDone`** | Tự động quay về `STANDBY` | Vẫn ở `RXCONTINUOUS` đợi gói tiếp theo |
| **Đọc FIFO** | Reset `FifoAddrPtr = FifoRxBaseAddr` cho mỗi chu kỳ | Luôn gán `FifoAddrPtr = FifoRxCurrentAddr` |

### 4.1 Bảng kiểm tra CRC chuẩn theo Datasheet (Trang 30)

- **Với Explicit Header Mode (`ImplicitHeaderModeOn = 0`)**:
  Bit `RxPayloadCrcOn` bên thu **không dùng để bật/tắt kiểm tra CRC**. Thay vào đó, bên thu đọc bit `6` (`CrcOnPayload`) trong `RegHopChannel` (`0x1C`) sau khi có `RxDone`:
  - Nếu `CrcOnPayload == 1`: Kiểm tra `PayloadCrcError` trong `RegIrqFlags`.
  - Nếu `CrcOnPayload == 0`: Bên phát không gắn CRC, nên cờ `PayloadCrcError` sẽ không bao giờ bật dù dữ liệu bị nhiễu.
- **Với Implicit Header Mode (`ImplicitHeaderModeOn = 1`)**:
  Bắt buộc cài bit `RxPayloadCrcOn` giống nhau ở cả TX và RX (nếu TX = `0` mà RX = `1`, Datasheet cảnh báo *"CRC is always wrong"*).

### 4.2 Code mẫu Continuous RX (`SX1278_StartReceive` & `SX1278_Receive`)

```c
// Đưa modem vào chế độ lắng nghe liên tục (Continuous RX)
void SX1278_StartReceive(void)
{
    SX1278_Standby();
    SX1278_WriteReg(SX1278_REG_DIO_MAPPING_1, 0x00); // DIO0 -> RxDone
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);      // Xóa mọi cờ ngắt
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, 0x00);  // Reset con trỏ về RX Base
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_RX_CONTINUOUS);
}

// Đọc gói tin vừa nhận (trả về số byte đọc được, 0 nếu chưa có hoặc lỗi CRC)
uint8_t SX1278_Receive(uint8_t *buffer, uint8_t maxLength, SX1278_PacketInfo_t *packetInfo)
{
    uint8_t irq = SX1278_ReadReg(SX1278_REG_IRQ_FLAGS);
    if (!(irq & SX1278_IRQ_RX_DONE_MASK))
    {
        return 0;
    }

    // Kiểm tra lỗi CRC payload
    if (irq & SX1278_IRQ_PAYLOAD_CRC_ERROR_MASK)
    {
        SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
        return 0;
    }

    uint8_t length = SX1278_ReadReg(SX1278_REG_RX_NB_BYTES);
    if (length > maxLength) length = maxLength;

    // Đặt con trỏ FIFO tới đầu gói vừa nhận rồi đọc burst
    uint8_t currentAddr = SX1278_ReadReg(SX1278_REG_FIFO_RX_CURRENT_ADDR);
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, currentAddr);
    SX1278_ReadBurst(SX1278_REG_FIFO, buffer, length);

    if (packetInfo != 0)
    {
        packetInfo->length = length;
        packetInfo->snr    = SX1278_GetPacketSNR();
        packetInfo->rssi   = SX1278_GetPacketRSSI();
    }

    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
    return length;
}
```

---

## 5. Công Thức Tính RSSI, SNR Và Quét Kênh CAD

### 5.1 Tính RSSI và SNR theo Section 3.5.5 Datasheet

- **SNR (dB)**: Đọc `RegPktSnrValue` (`0x19`) dạng số nguyên có dấu 8-bit (`int8_t`):

$$\text{SNR (dB)} = \frac{\text{PacketSnr}_{\text{2's complement}}}{4} = \text{PacketSnr} \times 0.25$$

- **RSSI trên SX1278 (cổng Low Frequency < 525 MHz, hằng số nền -164)**:
  - Khi $SNR < 0$ (tín hiệu yếu nằm dưới nền nhiễu):

$$\text{RSSI (dBm)} = -164 + \text{PacketRssi} + \text{PacketSnr} \times 0.25$$

  - Khi SNR ≥ 0 (tín hiệu mạnh, hiệu chỉnh độ dốc 16/15 theo Note 3 mục 3.5.5):

$$\text{RSSI (dBm)} = -164 + \frac{16}{15} \times \text{PacketRssi}$$

```c
// Tính SNR (dB) và RSSI (dBm) chính xác cho băng tần LF của SX1278
void SX1278_GetPacketMetrics(int16_t *rssi_dbm, float *snr_db)
{
    int8_t  snrRaw  = (int8_t)SX1278_ReadReg(SX1278_REG_PKT_SNR_VALUE);
    uint8_t rssiRaw = SX1278_ReadReg(SX1278_REG_PKT_RSSI_VALUE);
    float   snr     = (float)snrRaw * 0.25f;

    if (snr_db) *snr_db = snr;
    if (rssi_dbm)
    {
        if (snr < 0.0f)
            *rssi_dbm = (int16_t)(-164 + (int16_t)rssiRaw + (int16_t)snr);
        else
            *rssi_dbm = (int16_t)(-164 + ((int16_t)rssiRaw * 16) / 15);
    }
}
```

### 5.2 Tính năng Channel Activity Detection (CAD)

Chế độ **CAD** (Section 4.1.3, Figures 11–13) giúp phát hiện nhanh có gói tin LoRa đang truyền trên kênh hay không trong khoảng **`1.75` – `2.25` symbol**, kể cả khi tín hiệu nằm **dưới ngưỡng nhiễu** (nơi đọc RSSI thông thường sẽ bó tay):

<p align="center">
  <img src="images/sx1278_cad_flow.svg" width="740" alt="Lưu đồ quét kênh CAD LoRa theo Datasheet Figure 11">
</p>

```c
// Trả về 1 nếu phát hiện preamble LoRa trên kênh, 0 nếu kênh rỗi
uint8_t SX1278_CheckChannelActivity(void)
{
    SX1278_Standby();
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_CAD);

    while (!(SX1278_ReadReg(SX1278_REG_IRQ_FLAGS) & SX1278_IRQ_CAD_DONE_MASK));

    uint8_t irq = SX1278_ReadReg(SX1278_REG_IRQ_FLAGS);
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, 0xFF);
    return (irq & SX1278_IRQ_CAD_DETECTED_MASK) ? 1 : 0;
}
```

---

## 6. Tổng Kết

- Luôn tuân thủ thứ tự khởi tạo: `Reset` → Kiểm tra `RegVersion == 0x12` → `SLEEP` → Bật `LongRangeMode` → Cấu hình tần số/Modem/PA → `STANDBY`.
- Sử dụng công thức RSSI có bù `SNR` và hiệu chỉnh `16/15` để đánh giá chính xác chất lượng liên kết thực tế.

---

👉 **Bài tiếp theo: Bài 05 — Thực hành xây dựng ứng dụng LoRa trên STM32F103 và xử lý lỗi thực chiến**
