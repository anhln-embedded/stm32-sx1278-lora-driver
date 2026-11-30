# BÀI 03: GIAO THỨC SPI, BẢN ĐỒ THANH GHI VÀ FIFO 256 BYTE TRÊN SX1278

> Tóm tắt: Làm chủ giao thức SPI Mode 0 trên SX1278, cấu trúc tập thanh ghi chế độ LoRa, cơ chế cấp phát bộ đệm FIFO 256 byte, hệ thống cờ ngắt RegIrqFlags và ánh xạ chân DIO0–DIO5.

---

## 1. Giao Thức SPI Slave Của SX1278

### 1.1 Thông số điện và cấu trúc khung truyền

Theo mục **4.3 (Section 2.2 SPI Interface)** và **Table 11** của Datasheet, SX1278 giao tiếp với vi điều khiển dưới vai trò **SPI Slave**:

- **Chế độ SPI**: **Mode 0** (`CPOL = 0`, `CPHA = 0`) — lấy mẫu dữ liệu trên cạnh lên `SCK` và dịch bit ở cạnh xuống `SCK`, truyền **MSB trước (MSB-first)**.
- **Tốc độ `SCK` tối đa**: **`10 MHz`** (với thời gian mức cao/thấp tối thiểu `t_ch ≥ 50 ns`, `t_cl ≥ 50 ns`). Trên STM32F103 (`PCLK2 = 72 MHz`), chọn bộ chia `SPI_BaudRatePrescaler_16` để đạt `4.5 MHz` rất ổn định.
- **Timing chân `NSS` (Chip Select)**:
  - `t_nsetup ≥ 30 ns`: từ khi kéo `NSS` xuống `LOW` đến cạnh lên `SCK` đầu tiên.
  - `t_nhold ≥ 100 ns`: từ cạnh xuống `SCK` cuối cùng đến khi nhả `NSS` lên `HIGH`.
  - `t_nhigh ≥ 20 ns`: thời gian giữ `NSS = HIGH` giữa hai lần truy cập SPI liên tiếp.

Mỗi khung giao tiếp SPI bắt đầu bằng 1 byte địa chỉ (`wnr` + 7-bit address):

<p align="center">
  <img src="images/sx1278_spi_frame.svg" width="900" alt="Khung giao tiếp SPI Mode 0 trên SX1278 theo Datasheet Figure 38">
</p>

SX1278 hỗ trợ 3 chế độ truy cập trong khi kéo giữ `NSS = LOW`:
1. **Single Access**: Gửi 1 byte địa chỉ + 1 byte dữ liệu rồi nhả `NSS`.
2. **Burst Access**: Gửi 1 byte địa chỉ (`≠ 0x00`) rồi đọc/ghi liên tiếp nhiều byte; bộ đếm địa chỉ nội tự động tăng `+1` sau mỗi byte.
3. **FIFO Access**: Gửi địa chỉ `0x00` (`RegFifo`), sau đó truyền liên tục nhiều byte dữ liệu; địa chỉ giữ nguyên tại `0x00` nhưng con trỏ nội `RegFifoAddrPtr` tự động tăng `+1`.

### 1.2 Triển khai tầng HAL SPI1 trên STM32F103 (SPL)

Đoạn mã dưới đây (xem bản đầy đủ tại [sx1278_spi.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_spi.h) và [sx1278_spi.c](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_spi.c)) khởi tạo `SPI1`, `NSS (PA4)`, `RESET (PB0)`, `DIO0 (PB1 - EXTI1)` và các hàm đọc/ghi Single + Burst:

```c
// Khởi tạo SPI1 Mode 0 (4.5 MHz), NSS (PA4), RESET (PB0) và DIO0 EXTI1 (PB1)
void SX1278_HW_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    SPI_InitTypeDef  SPI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_SPI1  | RCC_APB2Periph_AFIO, ENABLE);

    // NSS (PA4) - Output Push-Pull, mặc định HIGH
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_4;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    GPIO_SetBits(GPIOA, GPIO_Pin_4);

    // RESET (PB0) - Output Push-Pull, mặc định HIGH
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_0;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_SetBits(GPIOB, GPIO_Pin_0);

    // SPI1 SCK (PA5) & MOSI (PA7) - Alternate Function Push-Pull
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_5 | GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // SPI1 MISO (PA6) - Input Floating
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_6;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // DIO0 (PB1) - Input Pull-Down kích EXTI1 cạnh lên
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    // Cấu hình SPI1: Full-Duplex, Master, 8-bit, CPOL=0, CPHA=0, 4.5 MHz
    SPI_InitStructure.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    SPI_InitStructure.SPI_Mode              = SPI_Mode_Master;
    SPI_InitStructure.SPI_DataSize          = SPI_DataSize_8b;
    SPI_InitStructure.SPI_CPOL              = SPI_CPOL_Low;
    SPI_InitStructure.SPI_CPHA              = SPI_CPHA_1Edge;
    SPI_InitStructure.SPI_NSS               = SPI_NSS_Soft;
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16;
    SPI_InitStructure.SPI_FirstBit          = SPI_FirstBit_MSB;
    SPI_InitStructure.SPI_CRCPolynomial     = 7;
    SPI_Init(SPI1, &SPI_InitStructure);
    SPI_Cmd(SPI1, ENABLE);

    // Cấu hình ngắt ngoài EXTI1 cho PB1 (DIO0)
    GPIO_EXTILineConfig(GPIO_PortSourceGPIOB, GPIO_PinSource1);
    EXTI->IMR  |= ((uint32_t)0x00002);  // Bật ngắt Line 1
    EXTI->EMR  &= ~((uint32_t)0x00002); // Tắt event
    EXTI->RTSR |= ((uint32_t)0x00002);  // Kích hoạt cạnh lên (Rising Edge)
    EXTI->FTSR &= ~((uint32_t)0x00002); // Tắt cạnh xuống

    NVIC_InitStructure.NVIC_IRQChannel                   = EXTI1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}
```

Các hàm giao tiếp SPI mức thanh ghi và Burst cho FIFO:

```c
// Đọc/Ghi Single và Burst qua SPI1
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
    GPIO_ResetBits(GPIOA, GPIO_Pin_4); // NSS Low
    SX1278_SPI_Transfer(reg | 0x80);   // Bit 7 = 1 (Write)
    SX1278_SPI_Transfer(value);
    GPIO_SetBits(GPIOA, GPIO_Pin_4);   // NSS High
}

uint8_t SX1278_ReadReg(uint8_t reg)
{
    uint8_t value;
    GPIO_ResetBits(GPIOA, GPIO_Pin_4);
    SX1278_SPI_Transfer(reg & 0x7F);   // Bit 7 = 0 (Read)
    value = SX1278_SPI_Transfer(0x00);
    GPIO_SetBits(GPIOA, GPIO_Pin_4);
    return value;
}

void SX1278_WriteBurst(uint8_t reg, const uint8_t *buffer, uint8_t length)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_4);
    SX1278_SPI_Transfer(reg | 0x80);
    for (uint8_t i = 0; i < length; i++)
    {
        SX1278_SPI_Transfer(buffer[i]);
    }
    GPIO_SetBits(GPIOA, GPIO_Pin_4);
}

void SX1278_ReadBurst(uint8_t reg, uint8_t *buffer, uint8_t length)
{
    GPIO_ResetBits(GPIOA, GPIO_Pin_4);
    SX1278_SPI_Transfer(reg & 0x7F);
    for (uint8_t i = 0; i < length; i++)
    {
        buffer[i] = SX1278_SPI_Transfer(0x00);
    }
    GPIO_SetBits(GPIOA, GPIO_Pin_4);
}
```

---

## 2. Bản Đồ Thanh Ghi Chế Độ LoRa

Theo mục **6.4 (Section 4.4 LoRa Mode Register Map)** trong Datasheet, tập thanh ghi từ địa chỉ `0x0D` đến `0x3F` sẽ thay đổi ý nghĩa hoàn toàn khi chuyển từ chế độ FSK/OOK sang LoRa.

> [!IMPORTANT]
> **Quy tắc bắt buộc với thanh ghi `RegOpMode` (`0x01`):**
> - Bit 7 (`LongRangeMode`) **CHỈ có thể ghi khi chip đang ở chế độ `SLEEP` (`Mode[2:0] = 000`)**. Mọi thao tác ghi bit 7 ở các mode khác (kể cả `STANDBY` mặc định sau khi bật nguồn) đều bị chip bỏ qua.
> - Bit 3 (`LowFrequencyModeOn`) cần đặt bằng `1` khi làm việc với SX1278 ở dải tần thấp (`< 525 MHz`).
> - Các thanh ghi cấu hình tĩnh của LoRa chỉ nên ghi khi chip đang ở `SLEEP` hoặc `STANDBY`.

Bảng tổng hợp các thanh ghi LoRa cốt lõi:

| Địa Chỉ | Tên Thanh Ghi | Reset | Mô Tả Chi Tiết Từng Trường Bit |
| :---: | :--- | :---: | :--- |
| `0x00` | `RegFifo` | `0x00` | Cổng vào/ra FIFO 256 byte (bị xóa và không truy cập được ở `SLEEP`) |
| `0x01` | `RegOpMode` | `0x01` | `[7]` `LongRangeMode`, `[6]` `AccessSharedReg`, `[3]` `LowFrequencyModeOn`, `[2:0]` `Mode` (`000` Sleep, `001` Stdby, `011` TX, `101` RxCont, `110` RxSingle, `111` CAD) |
| `0x06–0x08` | `RegFrfMsb/Mid/Lsb` | `0x6C8000` | Tần số sóng mang 24-bit (`434.000 MHz` mặc định); chỉ áp dụng khi vào `FSTX`/`FSRX` |
| `0x09` | `RegPaConfig` | `0x4F` | `[7]` `PaSelect` (`1`=`PA_BOOST`), `[6:4]` `MaxPower`, `[3:0]` `OutputPower` |
| `0x0B` | `RegOcp` | `0x2B` | `[5]` `OcpOn` (`1`=Bật), `[4:0]` `OcpTrim` (`0x0B` → `100 mA`) |
| `0x0C` | `RegLna` | `0x20` | `[7:5]` `LnaGain` (`001`=G1 max), `[1:0]` `LnaBoostHf` |
| `0x0D` | `RegFifoAddrPtr` | `0x00` | Con trỏ địa chỉ SPI hiện tại trong FIFO |
| `0x0E` | `RegFifoTxBaseAddr` | `0x80` | Địa chỉ nền FIFO cho bộ phát TX |
| `0x0F` | `RegFifoRxBaseAddr` | `0x00` | Địa chỉ nền FIFO cho bộ thu RX |
| `0x10` | `RegFifoRxCurrentAddr` | `n/a` | Địa chỉ bắt đầu trong FIFO của gói tin vừa thu xong |
| `0x11` | `RegIrqFlagsMask` | `0x00` | Mặt nạ ngắt (`1` = vô hiệu hóa cờ ngắt tương ứng) |
| `0x12` | `RegIrqFlags` | `0x00` | Các cờ ngắt (`write 1 to clear`) |
| `0x13` | `RegRxNbBytes` | `n/a` | Số byte payload đã nhận của gói tin cuối |
| `0x18` | `RegModemStat` | `0x32` | Trạng thái modem RX (`Signal detected`, `Signal synchronized`, `Header info valid`...) |
| `0x19` | `RegPktSnrValue` | `n/a` | Giá trị `SNR × 4` của gói cuối (số bù 2 có dấu 8-bit) |
| `0x1A` | `RegPktRssiValue` | `n/a` | RSSI gói tin cuối |
| `0x1B` | `RegRssiValue` | `n/a` | RSSI tức thời của kênh |
| `0x1C` | `RegHopChannel` | `n/a` | `[7]` `PllTimeout`, `[6]` `CrcOnPayload` (ở Explicit mode), `[5:0]` `FhssPresentChannel` |
| `0x1D` | `RegModemConfig1` | `0x72` | `[7:4]` `Bw`, `[3:1]` `CodingRate`, `[0]` `ImplicitHeaderModeOn` |
| `0x1E` | `RegModemConfig2` | `0x70` | `[7:4]` `SpreadingFactor`, `[3]` `TxContinuousMode`, `[2]` `RxPayloadCrcOn`, `[1:0]` `SymbTimeout(9:8)` |
| `0x1F` | `RegSymbTimeoutLsb` | `0x64` | 8 bit thấp của `SymbTimeout` (mặc định `0x64 = 100` symbols) |
| `0x20–0x21` | `RegPreambleMsb/Lsb` | `0x0008` | Chiều dài preamble (mặc định `8`, phát thực tế `8 + 4.25` symbols) |
| `0x22` | `RegPayloadLength` | `0x01` | Chiều dài payload tính bằng byte (cấm đặt bằng `0`) |
| `0x23` | `RegMaxPayloadLength` | `0xFF` | Chiều dài payload tối đa cho phép khi thu |
| `0x26` | `RegModemConfig3` | `0x00` | `[3]` `LowDataRateOptimize`, `[2]` `AgcAutoOn` |
| `0x31` | `RegDetectOptimize` | `0xC3` | `[7]` `AutomaticIFOn`, `[2:0]` `DetectionOptimize` (`0x03` SF7–12; `0x05` SF6) |
| `0x37` | `RegDetectionThreshold` | `0x0A` | Ngưỡng phát hiện (`0x0A` SF7–12; `0x0C` SF6) |
| `0x39` | `RegSyncWord` | `0x12` | Sync Word (`0x12` mạng riêng, `0x34` dành riêng cho LoRaWAN) |
| `0x40–0x41` | `RegDioMapping1/2` | `0x00` | Ánh xạ sự kiện ra chân `DIO0`–`DIO5` |
| `0x42` | `RegVersion` | `0x12` | Phiên bản silicon chip (`0x12`) |
| `0x4D` | `RegPaDac` | `0x84` | `0x84` = chuẩn (`≤ +17 dBm`); `0x87` = bật `+20 dBm` |

Định nghĩa thanh ghi chuẩn trong file [sx1278_registers.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_registers.h):

```c
// Trích xuất định nghĩa thanh ghi & mặt nạ bit LoRa cho SX1278
#define SX1278_REG_FIFO                       0x00
#define SX1278_REG_OP_MODE                    0x01
#define SX1278_REG_FRF_MSB                    0x06
#define SX1278_REG_FRF_MID                    0x07
#define SX1278_REG_FRF_LSB                    0x08
#define SX1278_REG_PA_CONFIG                  0x09
#define SX1278_REG_OCP                        0x0B
#define SX1278_REG_LNA                        0x0C
#define SX1278_REG_FIFO_ADDR_PTR              0x0D
#define SX1278_REG_FIFO_TX_BASE_ADDR          0x0E
#define SX1278_REG_FIFO_RX_BASE_ADDR          0x0F
#define SX1278_REG_FIFO_RX_CURRENT_ADDR       0x10
#define SX1278_REG_IRQ_FLAGS                  0x12
#define SX1278_REG_RX_NB_BYTES                0x13
#define SX1278_REG_PKT_SNR_VALUE              0x19
#define SX1278_REG_PKT_RSSI_VALUE             0x1A
#define SX1278_REG_HOP_CHANNEL                0x1C
#define SX1278_REG_MODEM_CONFIG_1             0x1D
#define SX1278_REG_MODEM_CONFIG_2             0x1E
#define SX1278_REG_SYMB_TIMEOUT_LSB           0x1F
#define SX1278_REG_PREAMBLE_MSB               0x20
#define SX1278_REG_PREAMBLE_LSB               0x21
#define SX1278_REG_PAYLOAD_LENGTH             0x22
#define SX1278_REG_MODEM_CONFIG_3             0x26
#define SX1278_REG_DETECT_OPTIMIZE            0x31
#define SX1278_REG_DETECTION_THRESHOLD        0x37
#define SX1278_REG_SYNC_WORD                  0x39
#define SX1278_REG_DIO_MAPPING_1              0x40
#define SX1278_REG_VERSION                    0x42
#define SX1278_REG_PA_DAC                     0x4D
```

---

## 3. Tổ Chức Bộ Đệm FIFO 256 Byte

Theo mục **4.1.2.3 (Figure 8)** của Datasheet, bộ giải điều chế LoRa sử dụng một RAM FIFO **256 byte** độc lập với FSK:

<p align="center">
  <img src="images/sx1278_fifo_memory.svg" width="900" alt="Tổ chức bộ đệm FIFO 256 byte trong LoRa Mode theo Datasheet Figure 8">
</p>

- **Chế độ mặc định (128B RX + 128B TX)**: `RegFifoRxBaseAddr = 0x00`, `RegFifoTxBaseAddr = 0x80`.
- **Chế độ bán song công tối đa 256 byte**: Vì SX1278 không thể vừa phát vừa thu đồng thời, ta thường gán **cả `RegFifoTxBaseAddr = 0x00` và `RegFifoRxBaseAddr = 0x00`** để dùng trọn `256` byte RAM cho mỗi lần truyền/nhận.
- **Ba đặc tính quan trọng của FIFO theo Datasheet**:
  1. FIFO **bị xóa sạch** khi vào `SLEEP` và không truy cập được trong `SLEEP`.
  2. FIFO **không tự xóa** khi chuyển giữa `STANDBY`, `TX`, `RXSINGLE`, `RXCONTINUOUS` — dữ liệu gói mới ở `RXCONTINUOUS` được ghi nối tiếp ngay sau gói cũ. Do đó khi đọc gói thu được, phải đặt `RegFifoAddrPtr = ReadReg(RegFifoRxCurrentAddr)` rồi đọc đúng `ReadReg(RegRxNbBytes)` byte.
  3. Mọi byte nhận được (kể cả **khi sai CRC**) đều được ghi vào FIFO, nên phần mềm phải tự kiểm tra cờ lỗi CRC trước khi xử lý payload.

---

## 4. Hệ Thống Ngắt `RegIrqFlags` Và Ánh Xạ Chân `DIO0`–`DIO5`

### 4.1 Thanh ghi cờ ngắt `RegIrqFlags` (`0x12`)

Mọi bit trong `RegIrqFlags` đều có cơ chế **Write-1-to-Clear (rc)**: muốn xóa cờ nào, MCU ghi bit `1` vào đúng vị trí bit đó (ghi `0xFF` để xóa toàn bộ 8 cờ).

| Bit | Mặt Nạ Hex | Tên Cờ Ngắt | Ý Nghĩa |
| :---: | :---: | :--- | :--- |
| `7` | `0x80` | `RxTimeout` | Hết thời gian chờ preamble trong chế độ `RXSINGLE` |
| `6` | `0x40` | `RxDone` | Nhận xong toàn bộ gói tin |
| `5` | `0x20` | `PayloadCrcError` | Gói tin vừa nhận bị lỗi CRC payload |
| `4` | `0x10` | `ValidHeader` | Đã thu được Header hợp lệ (Explicit Header Mode) |
| `3` | `0x08` | `TxDone` | Đã phát xong toàn bộ gói tin ra anten |
| `2` | `0x04` | `CadDone` | Hoàn tất quá trình quét kênh `CAD` |
| `1` | `0x02` | `FhssChangeChannel` | Yêu cầu nhảy tần sang kênh tiếp theo (khi bật FHSS) |
| `0` | `0x01` | `CadDetected` | Phát hiện có tín hiệu LoRa trên kênh trong lúc chạy `CAD` |

### 4.2 Ánh xạ chân ngắt phần cứng `DIO0`–`DIO5` (`Table 18` Datasheet)

Để MCU không phải đọc thanh ghi `RegIrqFlags` liên tục, SX1278 cho phép đẩy các tín hiệu ngắt ra 6 chân `DIO0`–`DIO5` thông qua `RegDioMapping1` (`0x40`) và `RegDioMapping2` (`0x41`):

| Giá Trị `DIOxMapping` | `DIO0` (`0x40[7:6]`) | `DIO1` (`0x40[5:4]`) | `DIO2` (`0x40[3:2]`) | `DIO3` (`0x40[1:0]`) | `DIO4` (`0x41[7:6]`) | `DIO5` (`0x41[5:4]`) |
| :---: | :--- | :--- | :--- | :--- | :--- | :--- |
| `00` | `RxDone` | `RxTimeout` | `FhssChangeChannel` | `CadDone` | `CadDetected` | `ModeReady` |
| `01` | `TxDone` | `FhssChangeChannel` | `FhssChangeChannel` | `ValidHeader` | `PllLock` | `ClkOut` |
| `10` | `CadDone` | `CadDetected` | `FhssChangeChannel` | `PayloadCrcError` | `PllLock` | `ClkOut` |
| `11` | `-` | `-` | `-` | `-` | `-` | `-` |

> [!TIP]
> Trên các thiết kế tối giản chân nối như STM32 BluePill, bạn chỉ cần nối duy nhất chân **`DIO0` vào một chân ngắt ngoài (như `PB1 / EXTI1`)**:
> - Khi chuẩn bị **nhận (`RX`)**: ghi `RegDioMapping1 = 0x00` (`00 << 6`) → `DIO0` lên `HIGH` khi có `RxDone`.
> - Khi chuẩn bị **phát (`TX`)** bằng ngắt: ghi `RegDioMapping1 = 0x40` (`01 << 6`) → `DIO0` lên `HIGH` khi có `TxDone`.
> - Khi chạy **quét kênh (`CAD`)** bằng ngắt: ghi `RegDioMapping1 = 0x80` (`10 << 6`) → `DIO0` lên `HIGH` khi có `CadDone`.

---

## 5. Tổng Kết

- Giao thức SPI của SX1278 chạy ở Mode 0 (`CPOL=0, CPHA=0`), tốc độ tối đa `10 MHz`, dùng bit 7 của byte địa chỉ để phân biệt Ghi (`1`) / Đọc (`0`).
- Phải đưa chip về `SLEEP` trước khi ghi bit `LongRangeMode = 1`, đồng thời quản lý chặt con trỏ `RegFifoAddrPtr` và cơ chế `write-1-to-clear` trên `RegIrqFlags`.

---

👉 **Bài tiếp theo: Bài 04 — Máy trạng thái, quy trình khởi tạo, truyền nhận và tính RSSI/SNR**
