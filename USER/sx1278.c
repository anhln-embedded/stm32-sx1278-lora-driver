/**
  ******************************************************************************
  * @file    sx1278.c
  * @brief   High-level SX1278 LoRa driver implementation
  ******************************************************************************
  */

#include "sx1278.h"

/**
  * @brief  Populates config struct with standard recommended defaults
  */
void SX1278_GetDefaultConfig(SX1278_Config_t *config)
{
    if (config == 0) return;
    config->frequency       = 433000000;          /* 433 MHz */
    config->power           = 17;                 /* +17 dBm */
    config->spreadingFactor = SX1278_SF_7;        /* SF7 */
    config->bandwidth       = SX1278_BW_125_KHZ;  /* 125 kHz */
    config->codingRate      = SX1278_CR_4_5;      /* 4/5 */
    config->syncWord        = 0x12;               /* Default LoRa private network */
    config->preambleLength  = 8;                  /* 8 symbols */
    config->crcOn           = SX1278_CRC_ON;      /* Enable payload CRC */
}

/**
  * @brief  Initializes hardware, verifies chip presence, and configures modem
  */
uint8_t SX1278_Init(const SX1278_Config_t *config)
{
    SX1278_Config_t cfg;

    if (config == 0)
    {
        SX1278_GetDefaultConfig(&cfg);
        config = &cfg;
    }

    /* 1. Initialize SysTick delay & low-level hardware */
    Delay_Init();
    SX1278_HW_Init();

    /* 2. Hardware reset */
    SX1278_Reset();

    /* 3. Check chip version (expected 0x12) */
    uint8_t version = SX1278_GetChipVersion();
    if (version != SX1278_CHIP_VERSION)
    {
        return SX1278_ERROR; /* Chip communication failed */
    }

    /* 4. Switch to Sleep mode before enabling LoRa mode */
    SX1278_Sleep();
    Delay_ms(10);

    /* 5. Set LoRa mode + Sleep mode */
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_SLEEP);
    Delay_ms(10);

    /* 6. Configure carrier frequency */
    SX1278_SetFrequency(config->frequency);

    /* 7. Configure FIFO base addresses (0x00 for full 256-byte half-duplex buffer) */
    SX1278_WriteReg(SX1278_REG_FIFO_TX_BASE_ADDR, 0x00);
    SX1278_WriteReg(SX1278_REG_FIFO_RX_BASE_ADDR, 0x00);

    /* 8. Enable LNA boost for maximum receiver sensitivity */
    SX1278_WriteReg(SX1278_REG_LNA, SX1278_ReadReg(SX1278_REG_LNA) | 0x03);

    /* 9. Configure Modem Config 3: Enable AGC */
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_3, SX1278_AGC_AUTO_ON);

    /* 10. Configure Bandwidth, Coding Rate, Spreading Factor, CRC */
    SX1278_SetBandwidth(config->bandwidth);
    SX1278_SetCodingRate(config->codingRate);
    SX1278_SetSpreadingFactor(config->spreadingFactor);
    SX1278_SetCrc(config->crcOn);

    /* 11. Symbol timeout */
    SX1278_WriteReg(SX1278_REG_SYMB_TIMEOUT_LSB, 0x08);

    /* 12. Preamble length */
    SX1278_SetPreambleLength(config->preambleLength);

    /* 13. Sync word */
    SX1278_SetSyncWord(config->syncWord);

    /* 14. Output power */
    SX1278_SetTxPower(config->power, (config->power > 17) ? 1 : 0);

    /* 15. Clear all IRQ flags */
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    /* 16. Enter Standby mode */
    SX1278_Standby();

    return SX1278_OK;
}

/**
  * @brief  Reads chip silicon version (0x12 expected for SX1276/7/8)
  */
uint8_t SX1278_GetChipVersion(void)
{
    return SX1278_ReadReg(SX1278_REG_VERSION);
}

/**
  * @brief  Sets carrier frequency in Hz
  */
void SX1278_SetFrequency(uint32_t freq)
{
    uint64_t frf = ((uint64_t)freq << 19) / 32000000ULL;
    SX1278_WriteReg(SX1278_REG_FRF_MSB, (uint8_t)(frf >> 16));
    SX1278_WriteReg(SX1278_REG_FRF_MID, (uint8_t)(frf >> 8));
    SX1278_WriteReg(SX1278_REG_FRF_LSB, (uint8_t)(frf >> 0));
}

/**
  * @brief  Sets output power in dBm (2 to 20 dBm)
  */
void SX1278_SetTxPower(uint8_t power, uint8_t usePaDac)
{
    if (usePaDac)
    {
        if (power > 20) power = 20;
        if (power < 2)  power = 2;

        /* Enable PA_DAC for +20dBm */
        SX1278_WriteReg(SX1278_REG_PA_DAC, SX1278_PA_DAC_ENABLE);
        /* Set OCP to 140mA */
        SX1278_WriteReg(SX1278_REG_OCP, 0x20 | 0x1B);
        /* Output power: Pout = 17 - (15 - OutputPower) -> OutputPower = power - 5 */
        SX1278_WriteReg(SX1278_REG_PA_CONFIG, SX1278_PA_BOOST | (power - 5));
    }
    else
    {
        if (power > 17) power = 17;
        if (power < 2)  power = 2;

        /* Disable PA_DAC (+17dBm max) */
        SX1278_WriteReg(SX1278_REG_PA_DAC, SX1278_PA_DAC_DISABLE);
        /* Set OCP to 100mA */
        SX1278_WriteReg(SX1278_REG_OCP, 0x20 | 0x0B);
        SX1278_WriteReg(SX1278_REG_PA_CONFIG, SX1278_PA_BOOST | (power - 2));
    }
}

/**
  * @brief  Sets Spreading Factor (SF6 to SF12)
  */
void SX1278_SetSpreadingFactor(uint8_t sf)
{
    if (sf < SX1278_SF_6)  sf = SX1278_SF_6;
    if (sf > SX1278_SF_12) sf = SX1278_SF_12;

    if (sf == SX1278_SF_6)
    {
        SX1278_WriteReg(SX1278_REG_DETECT_OPTIMIZE, 0xC5);
        SX1278_WriteReg(SX1278_REG_DETECTION_THRESHOLD, 0x0C);
    }
    else
    {
        SX1278_WriteReg(SX1278_REG_DETECT_OPTIMIZE, 0xC3);
        SX1278_WriteReg(SX1278_REG_DETECTION_THRESHOLD, 0x0A);
    }

    /* Auto LowDataRateOptimize for SF11 / SF12 */
    uint8_t config3 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_3);
    if (sf == SX1278_SF_11 || sf == SX1278_SF_12)
    {
        config3 |= SX1278_LOW_DATA_RATE_OPTIMIZE_ON;
    }
    else
    {
        config3 &= ~SX1278_LOW_DATA_RATE_OPTIMIZE_ON;
    }
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_3, config3);

    /* Update SF bits in RegModemConfig2 */
    uint8_t config2 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_2);
    config2 = (config2 & 0x0F) | sf;
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_2, config2);
}

/**
  * @brief  Sets Signal Bandwidth
  */
void SX1278_SetBandwidth(uint8_t bw)
{
    uint8_t config1 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_1);
    config1 = (config1 & 0x0F) | bw;
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_1, config1);
}

/**
  * @brief  Sets Error Coding Rate
  */
void SX1278_SetCodingRate(uint8_t cr)
{
    uint8_t config1 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_1);
    config1 = (config1 & 0xF1) | cr;
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_1, config1);
}

/**
  * @brief  Sets Sync Word
  */
void SX1278_SetSyncWord(uint8_t syncWord)
{
    SX1278_WriteReg(SX1278_REG_SYNC_WORD, syncWord);
}

/**
  * @brief  Sets preamble length
  */
void SX1278_SetPreambleLength(uint16_t length)
{
    SX1278_WriteReg(SX1278_REG_PREAMBLE_MSB, (uint8_t)(length >> 8));
    SX1278_WriteReg(SX1278_REG_PREAMBLE_LSB, (uint8_t)(length >> 0));
}

/**
  * @brief  Enables or disables CRC check
  */
void SX1278_SetCrc(uint8_t crcOn)
{
    uint8_t config2 = SX1278_ReadReg(SX1278_REG_MODEM_CONFIG_2);
    if (crcOn)
    {
        config2 |= SX1278_CRC_ON;
    }
    else
    {
        config2 &= ~SX1278_CRC_ON;
    }
    SX1278_WriteReg(SX1278_REG_MODEM_CONFIG_2, config2);
}

/**
  * @brief  Places module into Sleep mode
  */
void SX1278_Sleep(void)
{
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_SLEEP);
}

/**
  * @brief  Places module into Standby mode
  */
void SX1278_Standby(void)
{
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_STDBY);
}

/**
  * @brief  Transmits a packet over LoRa (blocking with timeout)
  * @param  payload: Data buffer to transmit
  * @param  length: Number of bytes to transmit (max 255)
  * @param  timeout_ms: Timeout in milliseconds
  * @return SX1278_OK on success, SX1278_TIMEOUT on timeout
  */
uint8_t SX1278_Transmit(const uint8_t *payload, uint8_t length, uint32_t timeout_ms)
{
    SX1278_Standby();

    /* Map DIO0 to TxDone (bits 7:6 = 00) */
    SX1278_WriteReg(SX1278_REG_DIO_MAPPING_1, 0x00);

    /* Clear all IRQ flags */
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    /* Set FIFO pointer to transmit base */
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, 0x00);
    SX1278_WriteReg(SX1278_REG_PAYLOAD_LENGTH, length);

    /* Write data into FIFO */
    SX1278_WriteBurst(SX1278_REG_FIFO, payload, length);

    /* Enter TX mode */
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_TX);

    /* Wait for TxDone flag (either from register or DIO0 pin) */
    uint32_t elapsed = 0;
    while (!(SX1278_ReadReg(SX1278_REG_IRQ_FLAGS) & SX1278_IRQ_TX_DONE_MASK))
    {
        Delay_ms(1);
        elapsed++;
        if (elapsed >= timeout_ms)
        {
            SX1278_Standby();
            SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);
            return SX1278_TIMEOUT;
        }
    }

    /* Clear TxDone IRQ flag */
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_TX_DONE_MASK);

    /* Return to Standby */
    SX1278_Standby();

    return SX1278_OK;
}

/**
  * @brief  Starts Continuous Receive mode
  */
void SX1278_StartReceive(void)
{
    SX1278_Standby();

    /* Map DIO0 to RxDone (bits 7:6 = 00) */
    SX1278_WriteReg(SX1278_REG_DIO_MAPPING_1, 0x00);

    /* Clear IRQ flags */
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    /* Reset FIFO address pointer to RX base address */
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, 0x00);

    /* Enter Continuous RX mode */
    SX1278_WriteReg(SX1278_REG_OP_MODE, SX1278_MODE_LONG_RANGE_MODE |
                                        SX1278_MODE_LOW_FREQUENCY_MODE |
                                        SX1278_MODE_RX_CONTINUOUS);
}

/**
  * @brief  Checks whether a valid packet has been received
  * @return 1 if packet available, 0 otherwise
  */
uint8_t SX1278_Available(void)
{
    uint8_t irq = SX1278_ReadReg(SX1278_REG_IRQ_FLAGS);
    return (irq & SX1278_IRQ_RX_DONE_MASK) ? 1 : 0;
}

/**
  * @brief  Retrieves received packet payload and signal metrics
  * @param  buffer: Buffer to store received bytes
  * @param  maxLength: Maximum capacity of buffer
  * @param  packetInfo: Optional pointer to receive RSSI/SNR metadata (can be NULL)
  * @return Number of payload bytes read, or 0 if no valid packet/CRC error
  */
uint8_t SX1278_Receive(uint8_t *buffer, uint8_t maxLength, SX1278_PacketInfo_t *packetInfo)
{
    uint8_t irq = SX1278_ReadReg(SX1278_REG_IRQ_FLAGS);

    if (!(irq & SX1278_IRQ_RX_DONE_MASK))
    {
        return 0; /* No packet received yet */
    }

    /* Check CRC error */
    if (irq & SX1278_IRQ_PAYLOAD_CRC_ERROR_MASK)
    {
        SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);
        return 0;
    }

    /* Read number of received bytes */
    uint8_t length = SX1278_ReadReg(SX1278_REG_RX_NB_BYTES);
    if (length > maxLength)
    {
        length = maxLength;
    }

    /* Set FIFO pointer to beginning of received packet */
    uint8_t currentAddr = SX1278_ReadReg(SX1278_REG_FIFO_RX_CURRENT_ADDR);
    SX1278_WriteReg(SX1278_REG_FIFO_ADDR_PTR, currentAddr);

    /* Read data from FIFO */
    SX1278_ReadBurst(SX1278_REG_FIFO, buffer, length);

    /* Populate metadata if requested */
    if (packetInfo != 0)
    {
        packetInfo->length = length;
        packetInfo->rssi   = SX1278_GetPacketRSSI();
        packetInfo->snr    = SX1278_GetPacketSNR();
    }

    /* Clear all IRQ flags */
    SX1278_WriteReg(SX1278_REG_IRQ_FLAGS, SX1278_IRQ_ALL_MASK);

    return length;
}

/**
  * @brief  Returns Packet RSSI in dBm
  */
int16_t SX1278_GetPacketRSSI(void)
{
    /* For LF band (< 525 MHz), RSSI = -164 + PacketRssi */
    uint8_t rssiRaw = SX1278_ReadReg(SX1278_REG_PKT_RSSI_VALUE);
    return (int16_t)rssiRaw - 164;
}

/**
  * @brief  Returns Packet SNR in dB
  */
float SX1278_GetPacketSNR(void)
{
    int8_t snrRaw = (int8_t)SX1278_ReadReg(SX1278_REG_PKT_SNR_VALUE);
    return (float)snrRaw * 0.25f;
}
