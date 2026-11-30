/**
  ******************************************************************************
  * @file    main.c
  * @brief   LoRa SX1278 data transmission/reception program using STM32 SPL
  *
  *  Pinout connection diagram between SX1278 and STM32F103C8T6:
  *  -------------------------------------------------------------
  *  SX1278        | STM32F103C8T6 | Function
  *  -------------------------------------------------------------
  *  SCK           | PA5           | SPI1_SCK
  *  MISO          | PA6           | SPI1_MISO
  *  MOSI          | PA7           | SPI1_MOSI
  *  NSS           | PA4           | GPIO Output (Software Chip Select)
  *  RESET         | PB0           | GPIO Output
  *  DIO0          | PB1           | EXTI1 (Rising-edge interrupt on TxDone/RxDone)
  *  VCC           | 3.3V          | 3.3V power supply (Do NOT apply 5V!)
  *  GND           | GND           | Ground
  *  -------------------------------------------------------------
  *  Status LED    | PC13          | Onboard BluePill LED (Active LOW)
  ******************************************************************************
  */

#include "stm32f10x.h"
#include "sx1278.h"
#include <stdio.h>
#include <string.h>

/* ========================================================================== */
/* SELECT OPERATION MODE:                                                     */
/*   1 = TRANSMITTER mode (PING)                                              */
/*   0 = RECEIVER mode    (PONG)                                              */
/* ========================================================================== */
#define LORA_MODE_TX          0

/* Onboard LED PC13 on STM32 BluePill board */
#define LED_PIN               GPIO_Pin_13
#define LED_PORT              GPIOC
#define LED_CLK               RCC_APB2Periph_GPIOC

static void LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = LED_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(LED_PORT, &GPIO_InitStructure);

    GPIO_SetBits(LED_PORT, LED_PIN); /* Turn off LED (PC13 active LOW) */
}

static void LED_Toggle(void)
{
    LED_PORT->ODR ^= LED_PIN;
}

/* DIO0 interrupt flag set when a packet is received or transmission finishes */
static volatile uint8_t s_dio0_flag = 0;

static void On_DIO0_Trigger(void)
{
    s_dio0_flag = 1;
}

int main(void)
{
    SX1278_Config_t loraCfg;
    uint8_t rxBuffer[64];
    char txBuffer[64];
    uint32_t packetCount = 0;
    SX1278_PacketInfo_t pktInfo;

    /* 1. Initialize PC13 LED for status indication */
    LED_Init();

    /* 2. Configure LoRa parameters */
    SX1278_GetDefaultConfig(&loraCfg);
    loraCfg.frequency       = 433000000;          /* Frequency 433 MHz */
    loraCfg.power           = 17;                 /* Output power +17 dBm */
    loraCfg.spreadingFactor = SX1278_SF_7;        /* Spreading Factor 7 */
    loraCfg.bandwidth       = SX1278_BW_125_KHZ;  /* Bandwidth 125 kHz */
    loraCfg.codingRate      = SX1278_CR_4_5;      /* Coding Rate 4/5 */
    loraCfg.crcOn           = SX1278_CRC_ON;      /* Enable CRC check */

    /* 3. Initialize SX1278 (verify hardware and SPI communication) */
    if (SX1278_Init(&loraCfg) != SX1278_OK)
    {
        /* Initialization error: Chip not responding (check SPI wiring and 3.3V supply) */
        while (1)
        {
            LED_Toggle();
            Delay_ms(100); /* Blink rapidly to indicate hardware error */
        }
    }

    /* Register DIO0 interrupt handler on PB1 (EXTI1) */
    SX1278_SetDIO0_Callback(On_DIO0_Trigger);

#if (LORA_MODE_TX == 1)
    /* ---------------------------------------------------------------------- */
    /*                          TRANSMITTER MODE                              */
    /* ---------------------------------------------------------------------- */
    while (1)
    {
        packetCount++;
        sprintf(txBuffer, "Hello LoRa #%u", (unsigned int)packetCount);

        /* Transmit packet with 2000 ms timeout */
        if (SX1278_Transmit((uint8_t *)txBuffer, strlen(txBuffer), 2000) == SX1278_OK)
        {
            /* Transmission succeeded: blink LED */
            LED_Toggle();
            Delay_ms(50);
            LED_Toggle();
        }

        /* Wait 1 second before transmitting the next packet */
        Delay_ms(1000);
    }

#else
    /* ---------------------------------------------------------------------- */
    /*                            RECEIVER MODE                               */
    /* ---------------------------------------------------------------------- */
    /* Start continuous receive mode */
    SX1278_StartReceive();

    while (1)
    {
        /* Check for incoming packet (via polling or DIO0 interrupt flag) */
        if (SX1278_Available() || s_dio0_flag)
        {
            s_dio0_flag = 0;

            uint8_t len = SX1278_Receive(rxBuffer, sizeof(rxBuffer) - 1, &pktInfo);
            if (len > 0)
            {
                rxBuffer[len] = '\0'; /* Null-terminate received string */

                /* Packet received successfully: toggle LED */
                LED_Toggle();

                /* Received payload is stored in rxBuffer
                 * Signal quality metrics are in pktInfo.rssi (dBm) and pktInfo.snr (dB)
                 */
            }

            /* Return modem to Continuous RX mode to receive the next packet */
            SX1278_StartReceive();
        }

        Delay_ms(10);
    }
#endif
}
