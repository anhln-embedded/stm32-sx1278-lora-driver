/**
  ******************************************************************************
  * @file    sx1278_spi.h
  * @brief   Hardware abstraction layer for SX1278 using SPI1 & SPL
  *          Pinout:
  *            SCK   -> PA5 (SPI1_SCK)
  *            MISO  -> PA6 (SPI1_MISO)
  *            MOSI  -> PA7 (SPI1_MOSI)
  *            NSS   -> PA4 (GPIO Output, Software CS)
  *            RESET -> PB0 (GPIO Output)
  *            DIO0  -> PB1 (EXTI1 / GPIO Input)
  ******************************************************************************
  */

#ifndef __SX1278_SPI_H
#define __SX1278_SPI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f10x.h"

/* ========================================================================== */
/*                               Pin Definitions                              */
/* ========================================================================== */
/* NSS Pin: PA4 */
#define SX1278_NSS_GPIO_PORT        GPIOA
#define SX1278_NSS_GPIO_CLK         RCC_APB2Periph_GPIOA
#define SX1278_NSS_PIN              GPIO_Pin_4

/* RESET Pin: PB0 */
#define SX1278_RESET_GPIO_PORT      GPIOB
#define SX1278_RESET_GPIO_CLK       RCC_APB2Periph_GPIOB
#define SX1278_RESET_PIN            GPIO_Pin_0

/* DIO0 Pin: PB1 (EXTI1) */
#define SX1278_DIO0_GPIO_PORT       GPIOB
#define SX1278_DIO0_GPIO_CLK        RCC_APB2Periph_GPIOB
#define SX1278_DIO0_PIN             GPIO_Pin_1
#define SX1278_DIO0_EXTI_LINE       ((uint32_t)0x00002) /* EXTI Line 1 */
#define SX1278_DIO0_PORT_SOURCE     GPIO_PortSourceGPIOB
#define SX1278_DIO0_PIN_SOURCE      GPIO_PinSource1
#define SX1278_DIO0_IRQn            EXTI1_IRQn

/* SPI1 Pins: SCK (PA5), MISO (PA6), MOSI (PA7) */
#define SX1278_SPI                  SPI1
#define SX1278_SPI_CLK              RCC_APB2Periph_SPI1
#define SX1278_SPI_GPIO_PORT        GPIOA
#define SX1278_SPI_GPIO_CLK         RCC_APB2Periph_GPIOA
#define SX1278_SCK_PIN              GPIO_Pin_5
#define SX1278_MISO_PIN             GPIO_Pin_6
#define SX1278_MOSI_PIN             GPIO_Pin_7

/* ========================================================================== */
/*                             Function Prototypes                            */
/* ========================================================================== */
void    Delay_Init(void);
void    Delay_ms(uint32_t ms);
void    Delay_us(uint32_t us);

void    SX1278_HW_Init(void);
void    SX1278_Reset(void);
void    SX1278_NSS_Low(void);
void    SX1278_NSS_High(void);

uint8_t SX1278_SPI_Transfer(uint8_t data);
void    SX1278_WriteReg(uint8_t reg, uint8_t value);
uint8_t SX1278_ReadReg(uint8_t reg);
void    SX1278_WriteBurst(uint8_t reg, const uint8_t *buffer, uint8_t length);
void    SX1278_ReadBurst(uint8_t reg, uint8_t *buffer, uint8_t length);

uint8_t SX1278_ReadDIO0(void);

/* Callback invoked when DIO0 rising edge interrupt fires */
typedef void (*SX1278_DIO0_Callback_t)(void);
void    SX1278_SetDIO0_Callback(SX1278_DIO0_Callback_t callback);

#ifdef __cplusplus
}
#endif

#endif /* __SX1278_SPI_H */
