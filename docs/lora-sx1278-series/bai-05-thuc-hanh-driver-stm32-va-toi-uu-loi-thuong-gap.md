# BÀI 05: THỰC HÀNH XÂY DỰNG ỨNG DỤNG LORA TRÊN STM32F103 VÀ XỬ LÝ LỖI THỰC CHIẾN

> Tóm tắt: Triển khai kiến trúc driver 3 tầng trên STM32F103C8T6 với các ví dụ Transmitter tiết kiệm pin, Receiver ngắt ngoài EXTI1, Listen-Before-Talk với CAD và tổng hợp checklist xử lý lỗi thường gặp.

---

## 1. Kiến Trúc Driver 3 Tầng Cho STM32F103

Để mã nguồn dễ bảo trì và có thể tái sử dụng khi chuyển sang dòng vi điều khiển khác (như STM32F4, STM32G0 hoặc ESP32), driver SX1278 nên tách thành 3 tầng độc lập:

<p align="center">
  <img src="images/sx1278_driver_architecture.svg" width="900" alt="Kiến trúc driver SX1278 3 tầng trên STM32F103">
</p>

| Tệp Mã Nguồn | Vai Trò Trong Kiến Trúc | Phụ Thuộc Vi Điều Khiển? |
| :--- | :--- | :---: |
| [sx1278_registers.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_registers.h) | Định nghĩa địa chỉ thanh ghi, hằng số mode, mặt nạ bit theo Datasheet | Không (100% độc lập phần cứng) |
| [sx1278_spi.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_spi.h) / [sx1278_spi.c](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278_spi.c) | Khởi tạo `SPI1`, `NSS`, `NRESET`, `EXTI1 (DIO0)`, hàm `Delay_ms` và đọc/ghi burst | Có (viết bằng STM32 SPL) |
| [sx1278.h](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278.h) / [sx1278.c](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/sx1278.c) | Khởi tạo modem, cài tần số/công suất/SF/BW/CR, truyền/nhận gói, tính RSSI/SNR | Không (chỉ gọi qua API của HAL) |
| [main.c](https://github.com/anhln-embedded/stm32-sx1278-lora-driver/blob/main/USER/main.c) | Logic ứng dụng (Node phát cảm biến, Gateway thu, LED trạng thái, UART...) | Tùy ứng dụng |

> [!TIP]
> **Tải toàn bộ project Keil MDK-ARM và mã nguồn mẫu trên GitHub:**
> [https://github.com/anhln-embedded/stm32-sx1278-lora-driver](https://github.com/anhln-embedded/stm32-sx1278-lora-driver)

---

## 2. Thực Hành 1: Node Phát Tiết Kiệm Năng Lượng (Transmit + Sleep)

Đối với các node cảm biến dùng pin (đo nhiệt độ, độ ẩm, mực nước), phần lớn thời gian SX1278 phải nằm ở chế độ **`SLEEP`** (`0.2 µA`). Sau mỗi chu kỳ truyền xong, gọi `SX1278_Sleep()` ngay lập tức để ngắt nguồn bộ dao động `32 MHz` và PLL:

```c
// Node Transmitter gửi bản tin chu kỳ và đưa SX1278 vào Sleep (0.2 uA)
#include "stm32f10x.h"
#include "sx1278.h"
#include <stdio.h>
#include <string.h>

static void LED_Init(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);
    gpio.GPIO_Pin   = GPIO_Pin_13;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOC, &gpio);
    GPIO_SetBits(GPIOC, GPIO_Pin_13); // PC13 Active LOW -> Tắt LED
}

int main(void)
{
    SX1278_Config_t cfg;
    char txBuf[64];
    uint32_t packetCount = 0;

    LED_Init();

    SX1278_GetDefaultConfig(&cfg);
    cfg.frequency       = 433000000;          // 433 MHz
    cfg.power           = 17;                 // +17 dBm (PA_BOOST)
    cfg.spreadingFactor = SX1278_SF_7;        // SF7
    cfg.bandwidth       = SX1278_BW_125_KHZ;  // 125 kHz
    cfg.codingRate      = SX1278_CR_4_5;      // 4/5
    cfg.syncWord        = 0x12;               // Mạng riêng
    cfg.crcOn           = SX1278_CRC_ON;

    if (SX1278_Init(&cfg) != SX1278_OK)
    {
        // Nháy LED nhanh báo lỗi giao tiếp SPI hoặc nguồn 3.3 V
        while (1)
        {
            GPIOC->ODR ^= GPIO_Pin_13;
            Delay_ms(100);
        }
    }

    while (1)
    {
        packetCount++;
        snprintf(txBuf, sizeof(txBuf), "Hello LoRa #%lu", (unsigned long)packetCount);

        if (SX1278_Transmit((uint8_t *)txBuf, (uint8_t)strlen(txBuf), 2000) == SX1278_OK)
        {
            // Nháy LED ngắn báo phát thành công
            GPIO_ResetBits(GPIOC, GPIO_Pin_13);
            Delay_ms(50);
            GPIO_SetBits(GPIOC, GPIO_Pin_13);
        }

        // Đưa SX1278 vào Sleep để giảm dòng từ 1.6 mA xuống ~0.2 uA
        SX1278_Sleep();
        Delay_ms(5000);
    }
}
```

> [!TIP]
> Khi gọi lại `SX1278_Transmit()` sau lúc `Sleep()`, hàm đã gọi sẵn `SX1278_Standby()` ở đầu hàm để đánh thức bộ dao động thạch anh `32 MHz` trước khi nạp FIFO. Nhờ thanh ghi cấu hình không bị mất trong `Sleep`, bạn không cần chạy lại `SX1278_Init()`.

---

## 3. Thực Hành 2: Node Thu Dùng Ngắt Ngoài `DIO0` (`EXTI1`)

Ở chế độ nhận liên tục (`RXCONTINUOUS`), việc dùng ngắt ngoài trên chân `PB1` (`DIO0`) giúp MCU chỉ đọc SPI khi thực sự có gói tin hợp lệ vừa hoàn tất (`RxDone`):

```c
// Node Receiver dùng ngắt ngoài EXTI1 (DIO0) và đọc chất lượng tín hiệu RSSI/SNR
#include "stm32f10x.h"
#include "sx1278.h"

static volatile uint8_t s_dio0Flag = 0;

static void On_DIO0_Trigger(void)
{
    s_dio0Flag = 1; // Chỉ bật cờ trong ISR
}

int main(void)
{
    SX1278_Config_t cfg;
    SX1278_PacketInfo_t pktInfo;
    uint8_t rxBuf[128];

    SX1278_GetDefaultConfig(&cfg);
    cfg.frequency       = 433000000;
    cfg.spreadingFactor = SX1278_SF_7;        // Khớp 100% với Node phát
    cfg.bandwidth       = SX1278_BW_125_KHZ;
    cfg.codingRate      = SX1278_CR_4_5;
    cfg.syncWord        = 0x12;
    cfg.crcOn           = SX1278_CRC_ON;

    if (SX1278_Init(&cfg) != SX1278_OK)
    {
        while (1);
    }

    SX1278_SetDIO0_Callback(On_DIO0_Trigger);
    SX1278_StartReceive(); // Bật RXCONTINUOUS (DIO0 = RxDone)

    while (1)
    {
        if (s_dio0Flag)
        {
            s_dio0Flag = 0;

            uint8_t len = SX1278_Receive(rxBuf, sizeof(rxBuf) - 1, &pktInfo);
            if (len > 0)
            {
                rxBuf[len] = '\0';
                // Dữ liệu nằm trong rxBuf; cường độ sóng trong pktInfo.rssi và pktInfo.snr
            }

            // Đưa về RXCONTINUOUS để dọn con trỏ FIFO cho gói kế tiếp
            SX1278_StartReceive();
        }
    }
}
```

> [!WARNING]
> **Nguyên tắc vàng với ngắt SPI:**
> Tuyệt đối **không đọc/ghi SPI bên trong hàm ngắt `EXTI1_IRQHandler`**. Nếu hàm `main()` đang truy cập SPI dở dang mà ngắt xảy ra và kéo chân `NSS`, khung truyền SPI sẽ bị xung đột và treo bus. Luôn chỉ set cờ `volatile` trong ISR và đọc FIFO ở vòng lặp chính.

---

## 4. Thực Hành 3: Chống Đụng Độ Gói Tin Bằng `CAD` (Listen-Before-Talk)

Khi nhiều node phát cùng hoạt động trên một kênh tần số `433 MHz`, có thể kết hợp **CAD** trước khi truyền để giảm tỷ lệ xung đột gói tin:

```c
// Truyền dữ liệu an toàn theo cơ chế Listen-Before-Talk (CAD + Backoff ngẫu nhiên)
uint8_t SX1278_TransmitWithLBT(const uint8_t *payload, uint8_t len, uint8_t maxRetries)
{
    for (uint8_t attempt = 0; attempt < maxRetries; attempt++)
    {
        // Quét kênh trong ~2 symbol xem có node khác đang phát LoRa hay không
        if (SX1278_CheckChannelActivity() == 0)
        {
            // Kênh rỗi -> tiến hành phát ngay
            return SX1278_Transmit(payload, len, 2000);
        }

        // Kênh đang bận -> chờ lùi (backoff) trước khi quét lại
        Delay_ms(50 + (attempt * 35));
    }
    return SX1278_ERROR; // Kênh bận quá số lần thử cho phép
}
```

---

## 5. Checklist 6 Lỗi Kinh Điển Khi Lập Trình SX1278

Khi mạch không thu/phát được hoặc tỷ lệ rớt gói cao, hãy kiểm tra lần lượt 6 lỗi phổ biến nhất dưới đây:

| STT | Hiện Tượng Lỗi | Nguyên Nhân Gốc Rễ | Cách Khắc Phục Chuẩn Theo Datasheet |
| :---: | :--- | :--- | :--- |
| **1** | Đọc `RegVersion` ra `0x00` hoặc `0xFF` | Sai dây SPI (`MOSI`/`MISO` đảo), `NSS` không kéo xuống `LOW`, chưa chờ sau Reset hoặc mất nguồn `3.3 V` | Kiểm tra lại `PA4–PA7`, `PB0`, dùng `CPOL=0 / CPHA=0` (`≤ 10 MHz`) và chờ ≥ `5–10 ms` sau Reset |
| **2** | Ghi `RegOpMode` không vào được LoRa (`bit 7` vẫn bằng `0`) | Ghi `LongRangeMode = 1` khi chip đang ở `STANDBY` thay vì `SLEEP` | Chuyển về `SLEEP` (`0x00`) trước, sau đó mới ghi `0x88` (`LongRangeMode | LF | SLEEP`) |
| **3** | `SF11` / `SF12` nhận toàn lỗi CRC hoặc không nhận được | Thời gian 1 symbol `Ts > 16 ms` làm lệch pha trong quá trình thu | Bắt buộc bật bit `LowDataRateOptimize` (`0x08` trong `RegModemConfig3` `0x26`) ở **cả 2 đầu TX và RX** |
| **4** | Cấu hình `SF6` không giao tiếp được | `SF6` không hỗ trợ Explicit Header và dùng ngưỡng phát hiện riêng | Bật `ImplicitHeaderModeOn = 1`, cài `RegDetectOptimize[2:0] = 0x05` và `RegDetectionThreshold = 0x0C` |
| **5** | Phát xong một vài gói thì chip Reset hoặc tầm rất ngắn | Nguồn `3.3 V` sụt áp khi phát đỉnh `+17/+20 dBm` (`90–120 mA`) hoặc dùng nhầm `RFO_LF` trên mạch nối `PA_BOOST` | Lắp tụ `10 µF + 100 nF` sát module, chọn `PaSelect = 1` (`PA_BOOST`) và chỉnh `RegOcp` ≥ `140 mA` cho `+20 dBm` |
| **6** | Dùng ngắt `DIO0` cho `TxDone` nhưng ngắt không bao giờ nhảy | `RegDioMapping1` (`0x40`) đang để `0x00` (ánh xạ `RxDone` thay vì `TxDone`) | Ghi `0x40` (`01 << 6`) vào `RegDioMapping1` trước khi vào chế độ `TX` nếu dùng ngắt `DIO0` |

> [!NOTE]
> Ngoài 6 lỗi trên, nếu bạn cấu hình băng thông **`BW = 500 kHz`**, hãy tham khảo thêm các thanh ghi Errata trong Datasheet Rev. 7 (`RegDetectOptimize` bit 7 `AutomaticIFOn`, `RegHighBWOptimize1` `0x36` và `RegHighBWOptimize2` `0x3A`) để đạt độ nhạy thu tốt nhất.

---

## 6. Tổng Kết Chuyên Đề

Qua 5 bài học trong chuyên đề, bạn đã đi trọn vẹn từ nền tảng lý thuyết điều chế **Chirp Spread Spectrum** của LoRa, cấu trúc RF và chân ghép nối của **Semtech SX1278**, giao thức **SPI Mode 0**, bản đồ thanh ghi và **FIFO 256 byte**, cho tới cách xây dựng và tối ưu bộ driver C chạy thực tế trên **STM32F103**.

Nền tảng này giúp bạn tự tin mở rộng sang các hệ thống phức tạp hơn như mạng cảm biến đa nút có đánh địa chỉ/ACK, nhảy tần **FHSS** (`RegHopPeriod`) hoặc tích hợp vào ngăn xếp giao thức **LoRaWAN**.

---

👉 **Hoàn thành chuyên đề: LoRa & Driver SX1278 trên STM32F103**
