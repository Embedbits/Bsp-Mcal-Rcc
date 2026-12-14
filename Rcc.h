/**
 * \author Mr.Nobody
 * \file Rcc.h
 * \ingroup Rcc
 * \brief Rcc module common functionality header file.
 *
 * This file contains the common functionality used internally by the module,
 * and shall provide interface between the module and the application.
 *
 */

#ifndef RCC_RCC_H
#define RCC_RCC_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Rcc_Types.h"                      /* Module types definition        */
/* ============================= TYPEDEFS =================================== */

/** \brief RCC peripheral blocks IDs */
typedef enum rcc_BlockList_t
{
    /*------------------------------ System core -----------------------------*/
    RCC_BLOCK_FLASH    = 0u, /**< Flash memory interface */
    RCC_BLOCK_SYSCFG       , /**< System configuration controller */
    RCC_BLOCK_PWR          , /**< Power interface */
    RCC_BLOCK_DBGMCU       , /**< Debug support */
    RCC_BLOCK_SYSTICK      , /**< SysTick module (no clock enable) */
    RCC_BLOCK_IWDG         , /**< Independent watchdog (clocked by LSI, no clock enable) */
    RCC_BLOCK_RTC          , /**< Real Time Clock (RTCEN in RTC domain register CSR1) */
    RCC_BLOCK_RTCAPB       , /**< Real Time Clock APB interface */
    RCC_BLOCK_SRAM         , /**< SRAM (sleep mode clock only) */
    RCC_BLOCK_DMA1         , /**< DMA1 and DMAMUX1 */
    RCC_BLOCK_WWDG         , /**< Window watchdog */
#if defined(RCC_APBENR1_CRSEN)
    RCC_BLOCK_CRS          , /**< Clock Recovery System */
#endif /* RCC_APBENR1_CRSEN */
    RCC_BLOCK_GPIOA        , /**< IO port A */
    RCC_BLOCK_GPIOB        , /**< IO port B */
    RCC_BLOCK_GPIOC        , /**< IO port C */
#if defined(RCC_IOPENR_GPIODEN)
    RCC_BLOCK_GPIOD        , /**< IO port D */
#endif /* RCC_IOPENR_GPIODEN */
    RCC_BLOCK_GPIOF        , /**< IO port F */
    /*-------------------------------- Timers --------------------------------*/
    RCC_BLOCK_TIM1         , /**< TIM1 */
#if defined(RCC_APBENR1_TIM2EN)
    RCC_BLOCK_TIM2         , /**< TIM2 */
#endif /* RCC_APBENR1_TIM2EN */
    RCC_BLOCK_TIM3         , /**< TIM3 */
    RCC_BLOCK_TIM14        , /**< TIM14 */
#if defined(RCC_APBENR2_TIM15EN)
    RCC_BLOCK_TIM15        , /**< TIM15 */
#endif /* RCC_APBENR2_TIM15EN */
    RCC_BLOCK_TIM16        , /**< TIM16 */
    RCC_BLOCK_TIM17        , /**< TIM17 */
    /*----------------------------- Connectivity -----------------------------*/
    RCC_BLOCK_SPI1         , /**< SPI 1 / I2S 1 */
#if defined(RCC_APBENR1_SPI2EN)
    RCC_BLOCK_SPI2         , /**< SPI 2 */
#endif /* RCC_APBENR1_SPI2EN */
    RCC_BLOCK_I2S1         , /**< I2S kernel clock of SPI1 (no clock enable) */
    RCC_BLOCK_I2C1         , /**< I2C 1 */
#if defined(RCC_APBENR1_I2C2EN)
    RCC_BLOCK_I2C2         , /**< I2C 2 */
#endif /* RCC_APBENR1_I2C2EN */
    RCC_BLOCK_USART1       , /**< USART 1 */
    RCC_BLOCK_USART2       , /**< USART 2 */
#if defined(RCC_APBENR1_USART3EN)
    RCC_BLOCK_USART3       , /**< USART 3 */
#endif /* RCC_APBENR1_USART3EN */
#if defined(RCC_APBENR1_USART4EN)
    RCC_BLOCK_USART4       , /**< USART 4 */
#endif /* RCC_APBENR1_USART4EN */
#if defined(RCC_APBENR1_FDCAN1EN)
    RCC_BLOCK_FDCAN1       , /**< FDCAN 1 */
#endif /* RCC_APBENR1_FDCAN1EN */
#if defined(RCC_APBENR1_USBEN)
    RCC_BLOCK_USB          , /**< USB */
#endif /* RCC_APBENR1_USBEN */
    /*-------------------------------- Analog --------------------------------*/
    RCC_BLOCK_ADC          , /**< ADC */
    /*------------------------------- Computing ------------------------------*/
    RCC_BLOCK_CRC          , /**< CRC */
    RCC_BLOCK_LIST_CNT
}   rcc_BlockList_t;


/**
 * \brief List of possible clock sources used to read clock frequency.
 *
 */
typedef enum
{
    RCC_CLK_SRC_SYSCLK = 0u, /**< System clock source                                          */
    RCC_CLK_SRC_AHBCLK,      /**< Advanced High-performance Bus clock source (HCLK)            */
    RCC_CLK_SRC_APBCLK,      /**< Advanced Peripheral Bus (APB) clock source (PCLK)            */
    RCC_CLK_SRC_APBTIMCLK,   /**< Timer kernel clock (TIMPCLK = PCLK x1 / x2)                  */
    RCC_CLK_SRC_HSICLK,      /**< 48MHz High Speed Internal (HSI48) clock, not divided         */
    RCC_CLK_SRC_HSIKERCLK,   /**< HSI48 kernel clock (HSIKER = HSI48 / HSIKERDIV)              */
#if defined(RCC_CR_HSIUSB48ON)
    RCC_CLK_SRC_HSIUSB48CLK, /**< 48MHz USB High Speed Internal (HSIUSB48) clock source        */
#endif /* RCC_CR_HSIUSB48ON */
    RCC_CLK_SRC_HSECLK,      /**< High Speed External clock source                             */
    RCC_CLK_SRC_HSERTCCLK,   /**< High Speed External clock divided by 32 (RTC clock)          */
    RCC_CLK_SRC_LSICLK,      /**< 32kHz Low Speed Internal (LSI) oscillator clock source       */
    RCC_CLK_SRC_LSECLK,      /**< Low Speed External clock source                              */
    RCC_CLK_SRC_CNT          /**< Count of clock sources                                       */
}   rcc_ClkSrcId_t;


/** \brief Position of a bit or a field in a register */
typedef uint8_t rcc_BitPos_t;


/** \brief Not shifted value (or mask) of a register field with up to 8 bits */
typedef uint8_t rcc_FieldVal_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

#ifdef __cplusplus
}
#endif

#endif /* RCC_RCC_H */
