/**
 * \author Mr.Nobody
 * \file Rcc_Reg.c
 * \ingroup Rcc
 * \brief Rcc module Reg component functionality.
 *
 * \note STM32C0 has no backup domain write protection - RTC domain register
 *       RCC_CSR1 (LSE, RTC, LSCO) is written directly.
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_Reg.h"                        /* Self include                   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
/* ============================== TYPEDEFS ================================== */

/* ======================== FORWARD DECLARATIONS ============================ */

static volatile uint32_t * Rcc_Get_RegAddr( rcc_RegId_t regId );

/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Maximal wait time for configuration request confirmation */
#define RCC_REG_TIMEOUT_RAW                 ( 0x84FCB )

/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes module Rcc_Reg
 */
void Rcc_Reg_Init( void )
{
    return;
}


/**
 * \brief De-initializes module Rcc_Reg
 *
 * This function shall call every necessary sub-module de-initialization function
 * and free all the resources allocated by the module. In case of failure, the
 * function shall handle it by itself and shall not be transferred to AppMain
 * layer.
 */
void Rcc_Reg_Deinit( void )
{
    return;
}


/**
 * \brief Main task of module Rcc_Reg
 *
 * This function shall be called in the main loop of the application or the task
 * scheduler. It shall be called periodically, depending on the module's
 * requirements.
 */
void Rcc_Reg_Task( void )
{
    return;
}


/**
 * \brief Sets the register bit with given mask.
 *
 * \param regId   [in]: RCC register ID
 * \param bitMask [in]: Mask to apply to the register
 */
void Rcc_Set_RegBit( rcc_RegId_t regId, uint32_t bitMask )
{
    if( RCC_REG_CNT > regId )
    {
        *Rcc_Get_RegAddr( regId ) |= bitMask;
    }
    else
    {
        /* Unknown register */
    }
}


/**
 * \brief Resets the register bit with given mask.
 *
 * \param regId   [in]: RCC register ID
 * \param bitMask [in]: Mask to apply to the register
 */
void Rcc_Reset_RegBit( rcc_RegId_t regId, uint32_t bitMask )
{
    if( RCC_REG_CNT > regId )
    {
        *Rcc_Get_RegAddr( regId ) &= ~bitMask;
    }
    else
    {
        /* Unknown register */
    }
}


/**
 * \brief Reads the register bits with given mask.
 *
 * \param regId   [in]: RCC register ID
 * \param bitMask [in]: Mask to apply to the register
 *
 * \return Masked register value, 0 for unknown register
 */
uint32_t Rcc_Get_RegBit( rcc_RegId_t regId, uint32_t bitMask )
{
    return ( Rcc_Get_RegVal( regId, bitMask ) );
}


/**
 * \brief Sets the register value with given mask.
 *
 * \param regId    [in]: RCC register ID
 * \param regMask  [in]: Mask of the modified bits
 * \param regValue [in]: Value of the modified bits
 */
void Rcc_Set_RegVal( rcc_RegId_t regId, uint32_t regMask, uint32_t regValue )
{
    if( RCC_REG_CNT > regId )
    {
        volatile uint32_t * const regAddr = Rcc_Get_RegAddr( regId );

        /* Set the register value with mask */
        *regAddr = ( ( *regAddr & ~regMask ) | ( regValue & regMask ) );
    }
    else
    {
        /* Unknown register */
    }
}


/**
 * \brief Reads the register value with given mask.
 *
 * \param regId   [in]: RCC register ID
 * \param regMask [in]: Mask of the read bits
 *
 * \return Masked register value, 0 for unknown register
 */
uint32_t Rcc_Get_RegVal( rcc_RegId_t regId, uint32_t regMask )
{
    uint32_t regValue = 0u;

    if( RCC_REG_CNT > regId )
    {
        /* Get the register value with mask */
        regValue = ( *Rcc_Get_RegAddr( regId ) & regMask );
    }
    else
    {
        /* Unknown register */
    }

    return ( regValue );
}


/**
 * \brief Waits until the masked register value reaches the expected value
 *
 * \param regId       [in]: RCC register ID
 * \param regMask     [in]: Mask of the checked bits
 * \param expectedVal [in]: Expected value of the masked bits
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK when the
 *         value is reached, \ref RCC_REQUEST_ERROR after the timeout.
 */
rcc_RequestState_t Rcc_Wait_RegVal( rcc_RegId_t regId, uint32_t regMask, uint32_t expectedVal )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    for( uint32_t iterationCnt = 0u; RCC_REG_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        const uint32_t regVal = Rcc_Get_RegVal( regId, regMask );

        if( expectedVal == regVal )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Register has not reached expected value yet, keep return state as error */
            retState = RCC_REQUEST_ERROR;
        }
    }

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief Address of the register
 *
 * \param regId [in]: Valid RCC register ID (offset in the RCC registers or
 *                    \ref RCC_REG_FLASH_ACR)
 *
 * \return Address of the register
 */
static volatile uint32_t * Rcc_Get_RegAddr( rcc_RegId_t regId )
{
    volatile uint32_t * regAddr = &( FLASH->ACR );

    if( RCC_REG_FLASH_ACR != regId )
    {
        regAddr = (volatile uint32_t *)( (uintptr_t)RCC + (uintptr_t)regId );
    }
    else
    {
        /* Flash access control register is not part of RCC */
    }

    return ( regAddr );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
