/**
 * \author Mr.Nobody
 * \file Rcc_ClkMux.h
 * \ingroup Rcc
 * \brief Reset & Clock Control (RCC) module Peripheral's Clock Multiplexer (ClkMux)
 *        component functionality header file.
 *
 * This file contains the interface functions and types used by the RCC
 * module Clock Multiplexer (ClkMux) component.
 * List of available peripherals with configurable clock sources:
 * - RTC (CSR1 RTCSEL)
 * - I2S1, I2C1, USART1, FDCAN1 (STM32C092), ADC (CCIPR)
 * - USB (CCIPR2, STM32C071)
 *
 */

#ifndef RCC_CLKMUX_RCC_CLKMUX_H
#define RCC_CLKMUX_RCC_CLKMUX_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Rcc_Types.h"                      /* Module types definition        */
/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ============================= TYPEDEFS =================================== */

/** \brief List of peripherals with configurable clock sources */
typedef enum
{
    /*------------------------------ System core -----------------------------*/
    RCC_CLK_MUX_RTC_NONE      = 0u, /**< Real Time Clock disabled */
    RCC_CLK_MUX_RTC_LSE           , /**< Real Time Clock active with Low Speed External (LSE) used as clock source */
    RCC_CLK_MUX_RTC_LSI           , /**< Real Time Clock active with Low Speed Internal (LSI) used as clock source */
    RCC_CLK_MUX_RTC_HSE_DIV32     , /**< Real Time Clock active with High Speed External oscillator (HSE) divided by 32 used as clock source */
    /*----------------------------- Connectivity -----------------------------*/
    RCC_CLK_MUX_I2S1_SYSCLK       , /**< I2S of SPI1 with system clock (SYSCLK) as clock source */
    RCC_CLK_MUX_I2S1_HSIKER       , /**< I2S of SPI1 with HSI kernel clock (HSIKER) as clock source */
    RCC_CLK_MUX_I2S1_I2S_CKIN     , /**< I2S of SPI1 with external I2S_CKIN pin as clock source */
    RCC_CLK_MUX_I2C1_PCLK         , /**< I2C 1 with APB (PCLK) as clock source */
    RCC_CLK_MUX_I2C1_SYSCLK       , /**< I2C 1 with system clock (SYSCLK) as clock source */
    RCC_CLK_MUX_I2C1_HSIKER       , /**< I2C 1 with HSI kernel clock (HSIKER) as clock source */
    RCC_CLK_MUX_USART1_PCLK       , /**< USART 1 with APB (PCLK) as clock source */
    RCC_CLK_MUX_USART1_SYSCLK     , /**< USART 1 with system clock (SYSCLK) as clock source */
    RCC_CLK_MUX_USART1_HSIKER     , /**< USART 1 with HSI kernel clock (HSIKER) as clock source */
    RCC_CLK_MUX_USART1_LSE        , /**< USART 1 with Low Speed External (LSE) oscillator as clock source */
#if defined(RCC_CCIPR_FDCAN1SEL)
    RCC_CLK_MUX_FDCAN1_PCLK       , /**< FDCAN 1 with APB (PCLK) as clock source */
    RCC_CLK_MUX_FDCAN1_HSIKER     , /**< FDCAN 1 with HSI kernel clock (HSIKER) as clock source */
    RCC_CLK_MUX_FDCAN1_HSE        , /**< FDCAN 1 with High Speed External oscillator (HSE) as clock source */
#endif /* RCC_CCIPR_FDCAN1SEL */
#if defined(RCC_CCIPR2_USBSEL)
    RCC_CLK_MUX_USB_HSIUSB48      , /**< USB with 48MHz USB High Speed Internal oscillator (HSIUSB48) as clock source */
    RCC_CLK_MUX_USB_HSE           , /**< USB with High Speed External oscillator (HSE) as clock source */
#endif /* RCC_CCIPR2_USBSEL */
    /*-------------------------------- Analog --------------------------------*/
    RCC_CLK_MUX_ADC_SYSCLK        , /**< ADC with system clock (SYSCLK) as asynchronous kernel clock */
    RCC_CLK_MUX_ADC_HSIKER        , /**< ADC with HSI kernel clock (HSIKER) as asynchronous kernel clock */
    RCC_CLK_MUX_LIST_CNT
}   rcc_ClkMuxId_t;

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

rcc_RequestState_t          Rcc_ClkMux_Init             ( void );
void                        Rcc_ClkMux_Deinit           ( void );

rcc_RequestState_t          Rcc_ClkMux_Set_ClkActive    ( rcc_ClkMuxId_t clkMuxId  );
rcc_RequestState_t          Rcc_ClkMux_Set_ClkInactive  ( rcc_ClkMuxId_t clkMuxId  );
rcc_RequestState_t          Rcc_ClkMux_Get_ClkSrc       ( rcc_ClkMuxId_t clkMuxIdIn, rcc_ClkMuxId_t * const clkMuxId );

#ifdef __cplusplus
}
#endif

#endif /* RCC_CLKMUX_RCC_CLKMUX_H */
