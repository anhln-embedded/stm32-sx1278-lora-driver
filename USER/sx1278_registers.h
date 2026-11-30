/**
  ******************************************************************************
  * @file    sx1278_registers.h
  * @brief   SX1278 LoRa Modem Register Map & Bit Definitions
  ******************************************************************************
  */

#ifndef __SX1278_REGISTERS_H
#define __SX1278_REGISTERS_H

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*                          SX1278 Internal Registers                         */
/* ========================================================================== */
#define SX1278_REG_FIFO                       0x00
#define SX1278_REG_OP_MODE                    0x01
#define SX1278_REG_FRF_MSB                    0x06
#define SX1278_REG_FRF_MID                    0x07
#define SX1278_REG_FRF_LSB                    0x08
#define SX1278_REG_PA_CONFIG                  0x09
#define SX1278_REG_PA_RAMP                    0x0A
#define SX1278_REG_OCP                        0x0B
#define SX1278_REG_LNA                        0x0C
#define SX1278_REG_FIFO_ADDR_PTR              0x0D
#define SX1278_REG_FIFO_TX_BASE_ADDR          0x0E
#define SX1278_REG_FIFO_RX_BASE_ADDR          0x0F
#define SX1278_REG_FIFO_RX_CURRENT_ADDR       0x10
#define SX1278_REG_IRQ_FLAGS_MASK             0x11
#define SX1278_REG_IRQ_FLAGS                  0x12
#define SX1278_REG_RX_NB_BYTES                0x13
#define SX1278_REG_RX_HEADER_CNT_VALUE_MSB    0x14
#define SX1278_REG_RX_HEADER_CNT_VALUE_LSB    0x15
#define SX1278_REG_RX_PACKET_CNT_VALUE_MSB    0x16
#define SX1278_REG_RX_PACKET_CNT_VALUE_LSB    0x17
#define SX1278_REG_MODEM_STAT                 0x18
#define SX1278_REG_PKT_SNR_VALUE              0x19
#define SX1278_REG_PKT_RSSI_VALUE             0x1A
#define SX1278_REG_RSSI_VALUE                 0x1B
#define SX1278_REG_HOP_CHANNEL                0x1C
#define SX1278_REG_MODEM_CONFIG_1             0x1D
#define SX1278_REG_MODEM_CONFIG_2             0x1E
#define SX1278_REG_SYMB_TIMEOUT_LSB           0x1F
#define SX1278_REG_PREAMBLE_MSB               0x20
#define SX1278_REG_PREAMBLE_LSB               0x21
#define SX1278_REG_PAYLOAD_LENGTH             0x22
#define SX1278_REG_MAX_PAYLOAD_LENGTH         0x23
#define SX1278_REG_HOP_PERIOD                 0x24
#define SX1278_REG_FIFO_RX_BYTE_ADDR          0x25
#define SX1278_REG_MODEM_CONFIG_3             0x26
#define SX1278_REG_FEI_MSB                    0x28
#define SX1278_REG_FEI_MID                    0x29
#define SX1278_REG_FEI_LSB                    0x2A
#define SX1278_REG_RSSI_WIDEBAND              0x2C
#define SX1278_REG_DETECT_OPTIMIZE            0x31
#define SX1278_REG_INVERT_IQ                  0x33
#define SX1278_REG_DETECTION_THRESHOLD        0x37
#define SX1278_REG_SYNC_WORD                  0x39
#define SX1278_REG_INVERT_IQ2                 0x3B
#define SX1278_REG_DIO_MAPPING_1              0x40
#define SX1278_REG_DIO_MAPPING_2              0x41
#define SX1278_REG_VERSION                    0x42
#define SX1278_REG_TCXO                       0x4B
#define SX1278_REG_PA_DAC                     0x4D

/* ========================================================================== */
/*                          Operation Mode Definitions                        */
/* ========================================================================== */
#define SX1278_MODE_LONG_RANGE_MODE           0x80  /* Bit 7: LoRa mode */
#define SX1278_MODE_ACCESS_SHARED_REG         0x40  /* Bit 6: FSK register access */
#define SX1278_MODE_LOW_FREQUENCY_MODE        0x08  /* Bit 3: Access Low Freq (<525MHz) */

#define SX1278_MODE_SLEEP                     0x00
#define SX1278_MODE_STDBY                     0x01
#define SX1278_MODE_FSTX                      0x02
#define SX1278_MODE_TX                        0x03
#define SX1278_MODE_FSRX                      0x04
#define SX1278_MODE_RX_CONTINUOUS             0x05
#define SX1278_MODE_RX_SINGLE                 0x06
#define SX1278_MODE_CAD                       0x07

/* ========================================================================== */
/*                             IRQ Flag Definitions                           */
/* ========================================================================== */
#define SX1278_IRQ_RX_TIMEOUT_MASK            0x80
#define SX1278_IRQ_RX_DONE_MASK               0x40
#define SX1278_IRQ_PAYLOAD_CRC_ERROR_MASK     0x20
#define SX1278_IRQ_VALID_HEADER_MASK          0x10
#define SX1278_IRQ_TX_DONE_MASK               0x08
#define SX1278_IRQ_CAD_DONE_MASK              0x04
#define SX1278_IRQ_FHSS_CHANGE_CHANNEL_MASK   0x02
#define SX1278_IRQ_CAD_DETECTED_MASK          0x01
#define SX1278_IRQ_ALL_MASK                   0xFF

/* ========================================================================== */
/*                             Bandwidth (SignalBw)                           */
/* ========================================================================== */
#define SX1278_BW_7_8_KHZ                     (0x00 << 4)
#define SX1278_BW_10_4_KHZ                    (0x01 << 4)
#define SX1278_BW_15_6_KHZ                    (0x02 << 4)
#define SX1278_BW_20_8_KHZ                    (0x03 << 4)
#define SX1278_BW_31_25_KHZ                   (0x04 << 4)
#define SX1278_BW_41_7_KHZ                    (0x05 << 4)
#define SX1278_BW_62_5_KHZ                    (0x06 << 4)
#define SX1278_BW_125_KHZ                     (0x07 << 4)
#define SX1278_BW_250_KHZ                     (0x08 << 4)
#define SX1278_BW_500_KHZ                     (0x09 << 4)

/* ========================================================================== */
/*                             Coding Rate                                    */
/* ========================================================================== */
#define SX1278_CR_4_5                         (0x01 << 1)
#define SX1278_CR_4_6                         (0x02 << 1)
#define SX1278_CR_4_7                         (0x03 << 1)
#define SX1278_CR_4_8                         (0x04 << 1)

/* ========================================================================== */
/*                          Spreading Factor (SF)                             */
/* ========================================================================== */
#define SX1278_SF_6                           (6 << 4)
#define SX1278_SF_7                           (7 << 4)
#define SX1278_SF_8                           (8 << 4)
#define SX1278_SF_9                           (9 << 4)
#define SX1278_SF_10                          (10 << 4)
#define SX1278_SF_11                          (11 << 4)
#define SX1278_SF_12                          (12 << 4)

/* ========================================================================== */
/*                             Header & CRC Settings                          */
/* ========================================================================== */
#define SX1278_EXPLICIT_HEADER                0x00
#define SX1278_IMPLICIT_HEADER                0x01

#define SX1278_CRC_OFF                        0x00
#define SX1278_CRC_ON                         0x04  /* Bit 2 of RegModemConfig2 */

#define SX1278_AGC_AUTO_ON                    0x04  /* Bit 2 of RegModemConfig3 */
#define SX1278_LOW_DATA_RATE_OPTIMIZE_ON      0x08  /* Bit 3 of RegModemConfig3 */

/* ========================================================================== */
/*                             PA Configuration                               */
/* ========================================================================== */
#define SX1278_PA_BOOST                       0x80
#define SX1278_PA_RFO                         0x00
#define SX1278_PA_DAC_ENABLE                  0x87  /* High power +20dBm */
#define SX1278_PA_DAC_DISABLE                 0x84  /* Default +17dBm */

/* Expected silicon version for SX1276/7/8 */
#define SX1278_CHIP_VERSION                   0x12

#ifdef __cplusplus
}
#endif

#endif /* __SX1278_REGISTERS_H */
