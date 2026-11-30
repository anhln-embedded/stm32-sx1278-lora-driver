/**
  ******************************************************************************
  * @file    sx1278.h
  * @brief   High-level SX1278 LoRa driver header
  ******************************************************************************
  */

#ifndef __SX1278_H
#define __SX1278_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f10x.h"
#include "sx1278_registers.h"
#include "sx1278_spi.h"

/* Return status codes */
#define SX1278_OK             0
#define SX1278_ERROR          1
#define SX1278_TIMEOUT        2
#define SX1278_CRC_ERROR      3

/* Configuration structure for LoRa modem */
typedef struct {
    uint32_t frequency;         /* Carrier frequency in Hz (e.g. 433000000) */
    uint8_t  power;             /* Output power in dBm (2 to 20) */
    uint8_t  spreadingFactor;   /* SX1278_SF_6 to SX1278_SF_12 */
    uint8_t  bandwidth;         /* SX1278_BW_7_8_KHZ to SX1278_BW_500_KHZ */
    uint8_t  codingRate;        /* SX1278_CR_4_5 to SX1278_CR_4_8 */
    uint8_t  syncWord;          /* Sync word byte (default 0x12) */
    uint16_t preambleLength;    /* Preamble length in symbols (default 8) */
    uint8_t  crcOn;             /* SX1278_CRC_ON or SX1278_CRC_OFF */
} SX1278_Config_t;

/* Received packet metadata */
typedef struct {
    int16_t rssi;               /* RSSI in dBm */
    float   snr;                /* SNR in dB */
    uint8_t length;             /* Number of received payload bytes */
} SX1278_PacketInfo_t;

/* ========================================================================== */
/*                             Function Prototypes                            */
/* ========================================================================== */

/**
  * @brief  Populates config struct with standard recommended defaults:
  *         433MHz, 17dBm, SF7, BW125kHz, CR4/5, CRC On, SyncWord 0x12
  */
void    SX1278_GetDefaultConfig(SX1278_Config_t *config);

/**
  * @brief  Initializes hardware and configures SX1278 modem
  * @return SX1278_OK (0) if chip verified (version 0x12), SX1278_ERROR (1) on failure
  */
uint8_t SX1278_Init(const SX1278_Config_t *config);

/**
  * @brief  Reads chip silicon version (should return 0x12)
  */
uint8_t SX1278_GetChipVersion(void);

/* Modem parameter setters */
void    SX1278_SetFrequency(uint32_t freq);
void    SX1278_SetTxPower(uint8_t power, uint8_t usePaDac);
void    SX1278_SetSpreadingFactor(uint8_t sf);
void    SX1278_SetBandwidth(uint8_t bw);
void    SX1278_SetCodingRate(uint8_t cr);
void    SX1278_SetSyncWord(uint8_t syncWord);
void    SX1278_SetPreambleLength(uint16_t length);
void    SX1278_SetCrc(uint8_t crcOn);

/* Low power modes */
void    SX1278_Sleep(void);
void    SX1278_Standby(void);

/* Transmit & Receive */
uint8_t SX1278_Transmit(const uint8_t *payload, uint8_t length, uint32_t timeout_ms);
void    SX1278_StartReceive(void);
uint8_t SX1278_Available(void);
uint8_t SX1278_Receive(uint8_t *buffer, uint8_t maxLength, SX1278_PacketInfo_t *packetInfo);

/* Signal quality getters */
int16_t SX1278_GetPacketRSSI(void);
float   SX1278_GetPacketSNR(void);

#ifdef __cplusplus
}
#endif

#endif /* __SX1278_H */
