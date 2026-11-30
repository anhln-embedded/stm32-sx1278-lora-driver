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

| Bài Học | Chủ Đề Trọng Tâm | Liên Kết Đọc Bài |
| :---: | :--- | :--- |
| **Bài 01** | Phân biệt LoRa vs LoRaWAN, điều chế CSS, 3 tham số `SF`/`BW`/`CR`, công thức và bài toán `Time-on-Air` | [Bài 01: Tổng quan công nghệ LoRa và các tham số lớp vật lý (PHY)](/chuyen-de/lora-sx1278/bai-01-tong-quan-lora-va-tham-so-phy) |
| **Bài 02** | Biến thể SX1278, RF Front-End (`RFO_LF` vs `PA_BOOST`), bảo vệ `OCP`, sơ đồ chân QFN-28, nguồn và Reset | [Bài 02: Kiến trúc phần cứng Semtech SX1278 và ghép nối STM32F103](/chuyen-de/lora-sx1278/bai-02-kien-truc-phan-cung-sx1278-va-stm32) |
| **Bài 03** | Giao thức SPI Mode 0, bản đồ thanh ghi LoRa (`0x00`–`0x4D`), quản lý FIFO 256 byte, ngắt `RegIrqFlags` và `DIO0–DIO5` | [Bài 03: Giao thức SPI, bản đồ thanh ghi và FIFO 256 byte trên SX1278](/chuyen-de/lora-sx1278/bai-03-giao-tiep-spi-va-ban-do-thanh-ghi-sx1278) |
| **Bài 04** | Máy trạng thái LoRa, quy trình khởi tạo 16 bước, TX, Single/Continuous RX, công thức RSSI/SNR và CAD | [Bài 04: Máy trạng thái, quy trình khởi tạo, truyền nhận và tính RSSI/SNR](/chuyen-de/lora-sx1278/bai-04-quy-trinh-khoi-tao-truyen-nhan-va-rssi-snr) |
| **Bài 05** | Kiến trúc driver 3 tầng, code mẫu TX tiết kiệm pin, RX ngắt ngoài `EXTI1`, Listen-Before-Talk với CAD và checklist debug | [Bài 05: Thực hành xây dựng ứng dụng LoRa trên STM32F103 và xử lý lỗi thực chiến](/chuyen-de/lora-sx1278/bai-05-thuc-hanh-driver-stm32-va-toi-uu-loi-thuong-gap) |

---

## 3. Đối Tượng Và Yêu Cầu Chuẩn Bị

### 3.1 Kiến thức nền tảng cần có

- Lập trình C cơ bản cho vi điều khiển (thao tác bit `|`, `&`, `~`, `<<`, `>>`, con trỏ và cấu trúc `struct`).
- Kiến thức cơ bản về GPIO, ngắt ngoài (EXTI), bộ định thời SysTick và chuẩn giao tiếp SPI trên STM32F103.

### 3.2 Phần cứng và công cụ thực hành

- **Vi điều khiển**: 2 kit STM32F103C8T6 (BluePill) kèm mạch nạp ST-Link V2.
- **Module RF**: 2 module SX1278 `433 MHz` (ví dụ Ra-01 hoặc Ra-02) kèm anten `433 MHz` trở kháng `50 Ω`.
- **Phần mềm**: Keil MDK-ARM (uVision 5) sử dụng STM32F10x Standard Peripheral Library (SPL).

> [!CAUTION]
> Trước khi cấp nguồn cho mạch thực hành, luôn kiểm tra hai nguyên tắc an toàn phần cứng:
> - **Nguồn cấp chuẩn `3.3 V`**: SX1278 có giới hạn hoạt động `1.8 V – 3.7 V` (tuyệt đối không cấp `5 V`).
> - **Luôn gắn anten trước khi phát**: Phát công suất `+17 dBm` hoặc `+20 dBm` khi hở tải anten có thể gây hỏng tầng khuếch đại công suất `PA_BOOST`.

---

👉 Bắt đầu ngay với [Bài 01: Tổng quan công nghệ LoRa và các tham số lớp vật lý (PHY)](/chuyen-de/lora-sx1278/bai-01-tong-quan-lora-va-tham-so-phy).
