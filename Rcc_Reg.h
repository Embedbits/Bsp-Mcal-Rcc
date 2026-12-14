/**
 * \author Mr.Nobody
 * \file Rcc_Reg.h
 * \ingroup Rcc
 * \brief Rcc module common functionality header file.
 *
 * This component contains functionality for register operations.
 *
 */

#ifndef RCC_REG_RCC_REG_H
#define RCC_REG_RCC_REG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include <stddef.h>                         /* offsetof                       */
#include "Rcc_Types.h"                      /* Module types definition        */
/* ============================= TYPEDEFS =================================== */

/** \brief List of RCC registers (and registers of other peripherals used by
 *         the clock configuration sequence)
 *
 * The ID of an RCC register is its offset in the RCC register block, the
 * register address is calculated (no address table in flash).
 */
typedef enum
{
    RCC_REG_CR         = offsetof( RCC_TypeDef, CR        ), /**< RCC clock control register                                 */
    RCC_REG_ICSCR      = offsetof( RCC_TypeDef, ICSCR     ), /**< RCC internal clock sources calibration register            */
    RCC_REG_CFGR       = offsetof( RCC_TypeDef, CFGR      ), /**< RCC clock configuration register                           */
#if defined(RCC_CRRCR_HSIUSB48CAL)
    RCC_REG_CRRCR      = offsetof( RCC_TypeDef, CRRCR     ), /**< RCC clock recovery RC register (HSIUSB48 calibration)      */
#endif /* RCC_CRRCR_HSIUSB48CAL */
    RCC_REG_CIER       = offsetof( RCC_TypeDef, CIER      ), /**< RCC clock interrupt enable register                        */
    RCC_REG_CIFR       = offsetof( RCC_TypeDef, CIFR      ), /**< RCC clock interrupt flag register                          */
    RCC_REG_CICR       = offsetof( RCC_TypeDef, CICR      ), /**< RCC clock interrupt clear register                         */
    RCC_REG_IOPRSTR    = offsetof( RCC_TypeDef, IOPRSTR   ), /**< RCC I/O port reset register                                */
    RCC_REG_AHBRSTR    = offsetof( RCC_TypeDef, AHBRSTR   ), /**< RCC AHB peripheral reset register                          */
    RCC_REG_APBRSTR1   = offsetof( RCC_TypeDef, APBRSTR1  ), /**< RCC APB peripheral reset register 1                        */
    RCC_REG_APBRSTR2   = offsetof( RCC_TypeDef, APBRSTR2  ), /**< RCC APB peripheral reset register 2                        */
    RCC_REG_IOPENR     = offsetof( RCC_TypeDef, IOPENR    ), /**< RCC I/O port clock enable register                         */
    RCC_REG_AHBENR     = offsetof( RCC_TypeDef, AHBENR    ), /**< RCC AHB peripheral clock enable register                   */
    RCC_REG_APBENR1    = offsetof( RCC_TypeDef, APBENR1   ), /**< RCC APB peripheral clock enable register 1                 */
    RCC_REG_APBENR2    = offsetof( RCC_TypeDef, APBENR2   ), /**< RCC APB peripheral clock enable register 2                 */
    RCC_REG_IOPSMENR   = offsetof( RCC_TypeDef, IOPSMENR  ), /**< RCC I/O port clock enable in sleep mode                    */
    RCC_REG_AHBSMENR   = offsetof( RCC_TypeDef, AHBSMENR  ), /**< RCC AHB peripheral clock enable in sleep / stop mode       */
    RCC_REG_APBSMENR1  = offsetof( RCC_TypeDef, APBSMENR1 ), /**< RCC APB peripheral clock enable in sleep / stop mode 1     */
    RCC_REG_APBSMENR2  = offsetof( RCC_TypeDef, APBSMENR2 ), /**< RCC APB peripheral clock enable in sleep / stop mode 2     */
    RCC_REG_CCIPR      = offsetof( RCC_TypeDef, CCIPR     ), /**< RCC peripherals independent clock configuration register   */
#if defined(RCC_CCIPR2_USBSEL)
    RCC_REG_CCIPR2     = offsetof( RCC_TypeDef, CCIPR2    ), /**< RCC peripherals independent clock configuration register 2 */
#endif /* RCC_CCIPR2_USBSEL */
    RCC_REG_CSR1       = offsetof( RCC_TypeDef, CSR1      ), /**< RCC control / status register 1 (RTC domain: LSE, RTC, LSCO) */
    RCC_REG_CSR2       = offsetof( RCC_TypeDef, CSR2      ), /**< RCC control / status register 2 (LSI, reset flags)         */
    RCC_REG_FLASH_ACR  = sizeof( RCC_TypeDef ),              /**< Flash access control register (outside of RCC)           */
    RCC_REG_CNT                                              /**< First invalid register ID                                */
}   rcc_RegId_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

void                        Rcc_Set_RegBit              ( rcc_RegId_t regId, uint32_t bitMask );
void                        Rcc_Reset_RegBit            ( rcc_RegId_t regId, uint32_t bitMask );
uint32_t                    Rcc_Get_RegBit              ( rcc_RegId_t regId, uint32_t bitMask );

void                        Rcc_Set_RegVal              ( rcc_RegId_t regId, uint32_t regMask, uint32_t regValue );
uint32_t                    Rcc_Get_RegVal              ( rcc_RegId_t regId, uint32_t regMask );

rcc_RequestState_t          Rcc_Wait_RegVal             ( rcc_RegId_t regId, uint32_t regMask, uint32_t expectedVal );

#ifdef __cplusplus
}
#endif

#endif /* RCC_REG_RCC_REG_H */
