# stm32-sx1278-lora-driver

Bare-metal **SX1278 LoRa** driver and TX/RX example for **STM32F103C8T6 (BluePill)** using the STM32 Standard Peripheral Library (SPL) and Keil MDK-ARM (`ARMCLANG V6.24`), accompanied by a detailed Vietnamese research series based on the official Semtech SX1276/77/78/79 Datasheet (Rev. 7).

## Project Structure

- `USER/` — Application and 3-layer SX1278 driver source code:
  - `sx1278_registers.h` — SX1278 LoRa register map, operation modes, IRQ masks, BW/CR/SF, and PA definitions
  - `sx1278_spi.h` / `sx1278_spi.c` — Hardware abstraction layer (`SPI1` Mode 0, `NSS`, `NRESET`, `EXTI1` on `DIO0`, `SysTick` 1 ms delay)
  - `sx1278.h` / `sx1278.c` — High-level LoRa modem APIs (`SX1278_Init`, `SX1278_Transmit`, `SX1278_StartReceive`, `SX1278_Receive`, RSSI/SNR)
  - `main.c` — TX/RX demo selectable via `LORA_MODE_TX` (`1` = Transmitter, `0` = Receiver)
- `MDK/` — Keil uVision 5 project (`lora.uvprojx`), debugger settings (`lora.uvoptx`, `DebugConfig/`), and CMSIS/SPL runtime files (`RTE/`)
- `docs/` — Comprehensive Vietnamese documentation & SVG diagrams:
  - `docs/lora-sx1278-series/index.md` — 5-part web-ready technical series (LoRa PHY, SX1278 hardware, SPI/registers/FIFO, state machine & TX/RX/CAD, STM32 examples & troubleshooting)
  - `docs/SX1278_LoRa_Research_Guide.md` — Consolidated single-file research guide
- `SX1278-Datasheet.pdf` — Semtech SX1276/77/78/79 Datasheet (Rev. 7 - May 2020)

## Hardware Pinout (STM32F103C8T6 ↔ SX1278)

| SX1278 | STM32F103C8T6 | Function |
| :--- | :---: | :--- |
| `SCK` | `PA5` | `SPI1_SCK` |
| `MISO` | `PA6` | `SPI1_MISO` |
| `MOSI` | `PA7` | `SPI1_MOSI` |
| `NSS` | `PA4` | GPIO Output (Software CS) |
| `RESET` | `PB0` | GPIO Output (Active LOW) |
| `DIO0` | `PB1` | `EXTI1` (Rising-edge interrupt on `RxDone`/`TxDone`) |
| `VCC` | `3.3V` | 3.3V supply (**Do NOT apply 5V!**) |
| `GND` | `GND` | Ground |
| Status LED | `PC13` | Onboard BluePill LED (Active LOW) |

## Default LoRa Configuration (`USER/main.c`)

- **Frequency**: `433 MHz`
- **Output Power**: `+17 dBm` (`PA_BOOST`)
- **Spreading Factor**: `SF7`
- **Bandwidth**: `125 kHz`
- **Coding Rate**: `4/5`
- **CRC**: Enabled (`SX1278_CRC_ON`)
- **Sync Word**: `0x12`
