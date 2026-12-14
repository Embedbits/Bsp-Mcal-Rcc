/**
 * \author Mr.Nobody
 * \file Rcc_ClkSrc.h
 * \ingroup Rcc
 * \brief Rcc module ClkSrc component functionality header file.
 */

#ifndef RCC_CLKSRC_RCC_CLKSRC_H
#define RCC_CLKSRC_RCC_CLKSRC_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Rcc_Types.h"                      /* Module types definition        */
/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ============================= TYPEDEFS =================================== */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

rcc_RequestState_t          Rcc_ClkSrc_Set_HseActive    ( rcc_HseType_t hseType );
rcc_RequestState_t          Rcc_ClkSrc_Set_HseInactive  ( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_HseState     ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Set_HseClk       ( rcc_FreqHz_t clkFreq );
rcc_RequestState_t          Rcc_ClkSrc_Get_HseClk       ( rcc_FreqHz_t * const clkFreq );

rcc_RequestState_t          Rcc_ClkSrc_Set_HseRtcDiv    ( rcc_Rtc_HseDiv_t hseDiv );
rcc_RequestState_t          Rcc_ClkSrc_Set_HseRtcActive ( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_HseRtcDiv    ( rcc_Rtc_HseDiv_t * const hseDiv );
rcc_RequestState_t          Rcc_ClkSrc_Get_HseRtcClk    ( rcc_FreqHz_t * const clkFreq );

rcc_RequestState_t          Rcc_ClkSrc_Set_HsiActive    ( void );
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiInactive  ( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiState     ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiClk       ( rcc_FreqHz_t * const clkFreq );
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiDiv       ( rcc_OscDiv_t oscDiv );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiDiv       ( rcc_OscDiv_t * const oscDiv );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiSysClk    ( rcc_FreqHz_t * const clkFreq );

rcc_RequestState_t          Rcc_ClkSrc_Set_HsiKerActive ( void );
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiKerInactive( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiKerState  ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiKerDiv    ( rcc_OscDiv_t oscDiv );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiKerDiv    ( rcc_OscDiv_t * const oscDiv );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiKerClk    ( rcc_FreqHz_t * const clkFreq );

#if defined(RCC_CR_HSIUSB48ON)
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiUsb48Active  ( void );
rcc_RequestState_t          Rcc_ClkSrc_Set_HsiUsb48Inactive( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiUsb48State   ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Get_HsiUsb48Clk     ( rcc_FreqHz_t * const clkFreq );
#endif /* RCC_CR_HSIUSB48ON */

/*----------------------- Low Speed Clock configuration ----------------------*/

rcc_RequestState_t          Rcc_ClkSrc_Set_LseType      ( rcc_LseType_t lseType );
rcc_RequestState_t          Rcc_ClkSrc_Set_LseActive    ( void );
rcc_RequestState_t          Rcc_ClkSrc_Set_LseInactive  ( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_LseState     ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Get_LseClk       ( rcc_FreqHz_t * const lseClk );

rcc_RequestState_t          Rcc_ClkSrc_Set_LsiActive    ( void );
rcc_RequestState_t          Rcc_ClkSrc_Set_LsiInactive  ( void );
rcc_RequestState_t          Rcc_ClkSrc_Get_LsiState     ( rcc_FunctionState_t * const retState );
rcc_RequestState_t          Rcc_ClkSrc_Get_LsiClk       ( rcc_FreqHz_t * const lsiClk );

#ifdef __cplusplus
}
#endif

#endif /* RCC_CLKSRC_RCC_CLKSRC_H */
