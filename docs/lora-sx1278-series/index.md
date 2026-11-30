# CHUYÊN ĐỀ: LÀM CHỦ CÔNG NGHỆ LORA VÀ LẬP TRÌNH DRIVER SX1278 TRÊN STM32

> Tóm tắt: Chuyên đề gồm 5 bài viết chuyên sâu đi từ nguyên lý vật lý điều chế LoRa, kiến trúc phần cứng chip Semtech SX1278 theo Datasheet chính hãng đến thiết kế hoàn chỉnh bộ driver C trên vi điều khiển STM32F103C8T6.

---

## 1. Giới Thiệu Chuyên Đề

Công nghệ truyền thông không dây tầm xa công suất thấp (**LPWAN - Low-Power Wide-Area Network**) đang đóng vai trò xương sống trong các hệ thống IoT công nghiệp, nông nghiệp thông minh và quan trắc môi trường. Trong đó, **LoRa** nổi bật nhờ khả năng đạt cự ly hàng kilomet chỉ với vài chục miliwatt công suất phát và độ nhạy thu xuống tới `-148 dBm`.

Tuy nhiên, phần lớn lập trình viên nhúng khi mới tiếp cận thường chỉ cài đặt thư viện có sẵn mà chưa nắm vững bản chất bên dưới: tại sao phải vào chế độ `Sleep` mới bật được LoRa, khi nào bắt buộc bật `LowDataRateOptimize`, cách tính công suất `PA_BOOST` và bảo vệ quá dòng `OCP`, hay làm thế nào để đọc `RSSI`/`SNR` chính xác khi tín hiệu chìm dưới nền nhiễu.

Chuyên đề này được biên soạn bám sát **Semtech SX1276/77/78/79 Datasheet (Rev. 7)** kết hợp triển khai thực tế trên **STM32F103C8T6 (BluePill)** bằng thư viện chuẩn **STM32 SPL** và trình biên dịch **Keil MDK-ARM**.

---

## 2. Lộ Trình Nội Dung Chuyên Đề

<p align="center">
  <img src="images/lora_series_roadmap.svg" width="900" alt="Lộ trình 5 bài chuyên đề LoRa SX1278 và STM32F103">
</p>

| Bài Học | Tên Bài Viết | Chủ Đề Trọng Tâm |
| :---: | :--- | :--- |
| **Bài 01** | **Tổng quan công nghệ LoRa và các tham số lớp vật lý (PHY)** | Phân biệt LoRa vs LoRaWAN, điều chế CSS, 3 tham số SF/BW/CR, công thức và bài toán Time-on-Air |
| **Bài 02** | **Kiến trúc phần cứng Semtech SX1278 và ghép nối STM32F103** | Biến thể SX1278, RF Front-End (`RFO_LF` vs `PA_BOOST`), bảo vệ `OCP`, sơ đồ chân QFN-28, nguồn và Reset |
| **Bài 03** | **Giao thức SPI, bản đồ thanh ghi và FIFO 256 byte trên SX1278** | Giao thức SPI Mode 0, bản đồ thanh ghi LoRa (`0x00`–`0x4D`), quản lý FIFO 256 byte, ngắt `RegIrqFlags` và `DIO0–DIO5` |
| **Bài 04** | **Máy trạng thái, quy trình khởi tạo, truyền nhận và tính RSSI/SNR** | Máy trạng thái LoRa, quy trình khởi tạo 16 bước, TX, Single/Continuous RX, công thức RSSI/SNR và CAD |
| **Bài 05** | **Thực hành xây dựng ứng dụng LoRa trên STM32F103 và xử lý lỗi thực chiến** | Kiến trúc driver 3 tầng, code mẫu TX tiết kiệm pin, RX ngắt ngoài `EXTI1`, Listen-Before-Talk với CAD và checklist debug |

---

## 3. Đối Tượng Và Yêu Cầu Chuẩn Bị

### 3.1 Kiến thức nền tảng cần có

- Lập trình C cơ bản cho vi điều khiển (thao tác bit `|`, `&`, `~`, `<<`, `>>`, con trỏ và cấu trúc `struct`).
- Kiến thức cơ bản về GPIO, ngắt ngoài (EXTI), bộ định thời SysTick và chuẩn giao tiếp SPI trên STM32F103.

### 3.2 Phần cứng và công cụ thực hành

- **Vi điều khiển**: 2 kit STM32F103C8T6 (BluePill) kèm mạch nạp ST-Link V2.
- **Module RF**: 2 module SX1278 `433 MHz` (ví dụ Ra-01 hoặc Ra-02) kèm anten `433 MHz` trở kháng `50 Ω`.
- **Phần mềm**: Keil MDK-ARM (uVision 5) sử dụng STM32F10x Standard Peripheral Library (SPL).
- **Mã nguồn mẫu đầy đủ (GitHub)**: [stm32-sx1278-lora-driver](https://github.com/anhln-embedded/stm32-sx1278-lora-driver) (bao gồm toàn bộ driver C trong `USER/`, project Keil uVision trong `MDK/` và tài liệu chuyên đề trong `docs/`).

> [!CAUTION]
> Trước khi cấp nguồn cho mạch thực hành, luôn kiểm tra hai nguyên tắc an toàn phần cứng:
> - **Nguồn cấp chuẩn `3.3 V`**: SX1278 có giới hạn hoạt động `1.8 V – 3.7 V` (tuyệt đối không cấp `5 V`).
> - **Luôn gắn anten trước khi phát**: Phát công suất `+17 dBm` hoặc `+20 dBm` khi hở tải anten có thể gây hỏng tầng khuếch đại công suất `PA_BOOST`.

---

👉 **Bài tiếp theo: Bài 01 — Tổng quan công nghệ LoRa và các tham số lớp vật lý (PHY)**
