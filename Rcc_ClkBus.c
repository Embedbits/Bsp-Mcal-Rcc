/**
 * \author Mr.Nobody
 * \file Rcc_ClkBus.c
 * \ingroup Rcc
 * \brief Rcc module ClkBus component functionality.
 *
 * STM32C0 family clock buses:
 * - SYSCLK  - system clock multiplexer (HSISYS, HSE, HSIUSB48, LSI, LSE)
 *             divided by SYSDIV (STM32C051 / C071 / C091 / C092)
 * - HCLK    - AHB clock (processor, memories, DMA), AHB prescaler
 * - PCLK    - APB clock, APB prescaler
 * - TIMPCLK - timer clock, PCLK x1 (APB prescaler 1) or x2
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_ClkBus.h"                     /* Self include                   */
#include "Rcc_ClkSrc.h"                     /* Clock source module            */
#include "Rcc_Reg.h"                        /* Registers operations include   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Maximal count of iterations waiting for clock switch confirmation */
#define RCC_CLKBUS_TIMEOUT_RAW              ( 0x84FCB )

/** Timer clock multiplier when APB prescaler is not 1 */
#define RCC_CLKBUS_TIM_CLK_MULT             ( 2u )

/** System clock divider value of \ref RCC_SYS_DIVIDER_1 (SYSDIV field 0 = divide by 1) */
#define RCC_CLKBUS_SYSDIV_OFFSET            ( 1u )

/* ============================== TYPEDEFS ================================== */

/* ======================== FORWARD DECLARATIONS ============================ */

static rcc_FreqHz_t       Rcc_ClkBus_Get_TimClk     ( rcc_FreqHz_t hClk, rcc_FreqHz_t pClk );

/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/** SW field values of the system clock sources */
static const uint32_t rcc_ClkBus_SysClkSwLut[ RCC_SYSTEM_CLOCK_SOURCE_CNT ] =
{
    [RCC_SYSTEM_CLOCK_SOURCE_HSI]      = LL_RCC_SYS_CLKSOURCE_HSI,
    [RCC_SYSTEM_CLOCK_SOURCE_HSE]      = LL_RCC_SYS_CLKSOURCE_HSE,
#if defined(RCC_CR_HSIUSB48ON)
    [RCC_SYSTEM_CLOCK_SOURCE_HSIUSB48] = LL_RCC_SYS_CLKSOURCE_HSIUSB48,
#endif /* RCC_CR_HSIUSB48ON */
    [RCC_SYSTEM_CLOCK_SOURCE_LSI]      = LL_RCC_SYS_CLKSOURCE_LSI,
    [RCC_SYSTEM_CLOCK_SOURCE_LSE]      = LL_RCC_SYS_CLKSOURCE_LSE,
};

/** SWS field values of the system clock sources */
static const uint32_t rcc_ClkBus_SysClkSwsLut[ RCC_SYSTEM_CLOCK_SOURCE_CNT ] =
{
    [RCC_SYSTEM_CLOCK_SOURCE_HSI]      = LL_RCC_SYS_CLKSOURCE_STATUS_HSI,
    [RCC_SYSTEM_CLOCK_SOURCE_HSE]      = LL_RCC_SYS_CLKSOURCE_STATUS_HSE,
#if defined(RCC_CR_HSIUSB48ON)
    [RCC_SYSTEM_CLOCK_SOURCE_HSIUSB48] = LL_RCC_SYS_CLKSOURCE_STATUS_HSIUSB48,
#endif /* RCC_CR_HSIUSB48ON */
    [RCC_SYSTEM_CLOCK_SOURCE_LSI]      = LL_RCC_SYS_CLKSOURCE_STATUS_LSI,
    [RCC_SYSTEM_CLOCK_SOURCE_LSE]      = LL_RCC_SYS_CLKSOURCE_STATUS_LSE,
};

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes module Rcc_ClkBus
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK.
 */
rcc_RequestState_t Rcc_ClkBus_Init( void )
{
    rcc_RequestState_t returnState = RCC_REQUEST_OK;

    return ( returnState );
}


/**
 * \brief De-initializes module Rcc_ClkBus
 */
void Rcc_ClkBus_Deinit( void )
{
    return;
}


/**
 * \brief Main task of module Rcc_ClkBus
 */
void Rcc_ClkBus_Task( void )
{
    return;
}


/**
 * \brief Switches the system clock source
 *
 * The source must be running, the switch is confirmed by the SWS field.
 *
 * \param systemClkSource [in]: Required system clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Set_SysClkSource( rcc_SystemClkSrc_t systemClkSource )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_SYSTEM_CLOCK_SOURCE_CNT > systemClkSource )
    {
        LL_RCC_SetSysClkSource( rcc_ClkBus_SysClkSwLut[ systemClkSource ] );

        for( uint32_t iterationCnt = 0u; RCC_CLKBUS_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t swsVal = LL_RCC_GetSysClkSource();

            if( rcc_ClkBus_SysClkSwsLut[ systemClkSource ] == swsVal )
            {
                returnState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Clock source has not yet been changed, keep return state as error */
                returnState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads the system clock source (SWS field)
 *
 * \param systemClkSource [out]: Actual system clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also for reserved value).
 */
rcc_RequestState_t Rcc_ClkBus_Get_SysClkSource( rcc_SystemClkSrc_t * const systemClkSource )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != systemClkSource )
    {
        const uint32_t regValue = LL_RCC_GetSysClkSource();

        for( rcc_SystemClkSrc_t srcIdx = RCC_SYSTEM_CLOCK_SOURCE_HSI; RCC_SYSTEM_CLOCK_SOURCE_CNT > srcIdx; srcIdx++ )
        {
            if( rcc_ClkBus_SysClkSwsLut[ srcIdx ] == regValue )
            {
                *systemClkSource = srcIdx;
                returnState      = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Reserved value is reported as error */
                returnState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads frequency of a system clock source (before SYSDIV)
 *
 * HSI source is HSISYS (HSI48 divided by the actual HSIDIV).
 *
 * \param systemClkSource [in]:  System clock source
 * \param srcClk          [out]: Frequency of the source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_SysClkSrcFreq( rcc_SystemClkSrc_t systemClkSource, rcc_FreqHz_t * const srcClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_SYSTEM_CLOCK_SOURCE_HSI == systemClkSource )
    {
        retState = Rcc_ClkSrc_Get_HsiSysClk( srcClk );
    }
    else if( RCC_SYSTEM_CLOCK_SOURCE_HSE == systemClkSource )
    {
        retState = Rcc_ClkSrc_Get_HseClk( srcClk );
    }
#if defined(RCC_CR_HSIUSB48ON)
    else if( RCC_SYSTEM_CLOCK_SOURCE_HSIUSB48 == systemClkSource )
    {
        retState = Rcc_ClkSrc_Get_HsiUsb48Clk( srcClk );
    }
#endif /* RCC_CR_HSIUSB48ON */
    else if( RCC_SYSTEM_CLOCK_SOURCE_LSI == systemClkSource )
    {
        retState = Rcc_ClkSrc_Get_LsiClk( srcClk );
    }
    else if( RCC_SYSTEM_CLOCK_SOURCE_LSE == systemClkSource )
    {
        retState = Rcc_ClkSrc_Get_LseClk( srcClk );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads system clock frequency (SYSCLK)
 *
 * \param busClk [out]: SYSCLK frequency (source frequency divided by SYSDIV)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_SysClk( rcc_FreqHz_t * const busClk )
{
    rcc_RequestState_t retState        = RCC_REQUEST_ERROR;
    rcc_SystemClkSrc_t systemClkSource = RCC_SYSTEM_CLOCK_SOURCE_HSI;
    rcc_SYS_Div_t      sysDivider      = RCC_SYS_DIVIDER_1;
    rcc_FreqHz_t       srcClk          = 0u;

    /* Read System Clock Multiplexer settings */
    retState = Rcc_ClkBus_Get_SysClkSource( &systemClkSource );

    if( ( RCC_REQUEST_OK == retState ) &&
        ( RCC_NULL_PTR   != busClk   )    )
    {
        retState = Rcc_ClkBus_Get_SysClkSrcFreq( systemClkSource, &srcClk );

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Get_SysDivider( &sysDivider );
        }
        else
        {
            /* Source frequency is not available */
        }

        if( RCC_REQUEST_OK == retState )
        {
            *busClk = srcClk / ( (uint32_t)sysDivider + RCC_CLKBUS_SYSDIV_OFFSET );
        }
        else
        {
            /* System clock is not available */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets system clock divider (SYSDIV)
 *
 * \param divider [in]: System clock divider, only \ref RCC_SYS_DIVIDER_1 on
 *                      devices without SYSDIV (STM32C011 / C031)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Set_SysDivider( rcc_SYS_Div_t divider )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

#if defined(RCC_CR_SYSDIV)
    if( RCC_SYS_DIVIDER_CNT > divider )
    {
        const uint32_t regVal = (uint32_t)divider << RCC_CR_SYSDIV_Pos;

        Rcc_Set_RegVal( RCC_REG_CR, RCC_CR_SYSDIV, regVal );

        const uint32_t readVal = Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_SYSDIV );

        if( regVal == readVal )
        {
            returnState = RCC_REQUEST_OK;
        }
        else
        {
            /* Divider not written */
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }
#else
    if( RCC_SYS_DIVIDER_1 == divider )
    {
        /* Device has no SYSDIV - system clock is not divided */
        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }
#endif /* RCC_CR_SYSDIV */

    return ( returnState );
}


/**
 * \brief Reads system clock divider (SYSDIV)
 *
 * \param divider [out]: System clock divider
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_SysDivider( rcc_SYS_Div_t * const divider )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != divider )
    {
#if defined(RCC_CR_SYSDIV)
        *divider = (rcc_SYS_Div_t)( Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_SYSDIV ) >> RCC_CR_SYSDIV_Pos );
#else
        *divider = RCC_SYS_DIVIDER_1;
#endif /* RCC_CR_SYSDIV */

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Sets AHB prescaler (HPRE)
 *
 * \param dividerId [in]: AHB divider
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Set_AHBDivider( rcc_AHB_Div_t dividerId )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( 0u == ( (uint32_t)dividerId & ~RCC_CFGR_HPRE ) )
    {
        LL_RCC_SetAHBPrescaler( dividerId );

        for( uint32_t iterationCnt = 0u; RCC_CLKBUS_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t hpreVal = LL_RCC_GetAHBPrescaler();

            if( (uint32_t)dividerId == hpreVal )
            {
                returnState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Register value is not as required, keep return state as error */
                returnState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        /* Value does not belong to AHB prescaler field */
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads AHB prescaler (HPRE)
 *
 * \param dividerId [out]: AHB divider
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_AHBDivider( rcc_AHB_Div_t * const dividerId )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != dividerId )
    {
        *dividerId = (rcc_AHB_Div_t)LL_RCC_GetAHBPrescaler();

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads AHB clock frequency (HCLK)
 *
 * \param busClk [out]: HCLK frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_AHBClk( rcc_FreqHz_t * const busClk )
{
    rcc_RequestState_t retState   = RCC_REQUEST_ERROR;
    rcc_RequestState_t retState2  = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       systemClk  = 0u;
    rcc_AHB_Div_t      ahbDivider = RCC_AHB_DIVIDER_1;

    /* Get system clock frequency */
    retState  = Rcc_ClkBus_Get_SysClk( &systemClk );
    retState2 = Rcc_ClkBus_Get_AHBDivider( &ahbDivider );

    if( ( RCC_REQUEST_OK == retState  ) &&
        ( RCC_NULL_PTR   != busClk    ) &&
        ( RCC_REQUEST_OK == retState2 )    )
    {
        *busClk = __LL_RCC_CALC_HCLK_FREQ( systemClk, ahbDivider );

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets APB prescaler (PPRE)
 *
 * \param dividerId [in]: APB divider
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Set_APBDivider( rcc_APB_Div_t dividerId )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( 0u == ( (uint32_t)dividerId & ~RCC_CFGR_PPRE ) )
    {
        LL_RCC_SetAPB1Prescaler( dividerId );

        for( uint32_t iterationCnt = 0u; RCC_CLKBUS_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t ppreVal = LL_RCC_GetAPB1Prescaler();

            if( (uint32_t)dividerId == ppreVal )
            {
                returnState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Register value is not as required, keep return state as error */
                returnState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        /* Value does not belong to APB prescaler field */
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads APB prescaler (PPRE)
 *
 * \param dividerId [out]: APB divider
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_APBDivider( rcc_APB_Div_t * const dividerId )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != dividerId )
    {
        *dividerId = (rcc_APB_Div_t)LL_RCC_GetAPB1Prescaler();

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads APB clock frequency (PCLK)
 *
 * \param busClk [out]: PCLK frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_APBClk( rcc_FreqHz_t * const busClk )
{
    rcc_RequestState_t retState   = RCC_REQUEST_ERROR;
    rcc_RequestState_t retState2  = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       hClk       = 0u;
    rcc_APB_Div_t      apbDivider = RCC_APB_DIVIDER_1;

    /* Get AHB clock frequency */
    retState  = Rcc_ClkBus_Get_AHBClk( &hClk );
    retState2 = Rcc_ClkBus_Get_APBDivider( &apbDivider );

    if( ( RCC_REQUEST_OK == retState  ) &&
        ( RCC_NULL_PTR   != busClk    ) &&
        ( RCC_REQUEST_OK == retState2 )    )
    {
        *busClk = __LL_RCC_CALC_PCLK1_FREQ( hClk, apbDivider );

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads timer clock frequency (TIMPCLK)
 *
 * \param timClk [out]: TIMPCLK frequency (PCLK x1 for APB prescaler 1, else x2)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkBus_Get_APBTimClk( rcc_FreqHz_t * const timClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       hClk     = 0u;
    rcc_FreqHz_t       pClk     = 0u;

    const rcc_RequestState_t hClkState = Rcc_ClkBus_Get_AHBClk( &hClk );
    const rcc_RequestState_t pClkState = Rcc_ClkBus_Get_APBClk( &pClk );

    if( ( RCC_REQUEST_OK == hClkState ) &&
        ( RCC_REQUEST_OK == pClkState ) &&
        ( RCC_NULL_PTR   != timClk    )    )
    {
        *timClk  = Rcc_ClkBus_Get_TimClk( hClk, pClk );
        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief Calculates timer clock from AHB and APB clock
 *
 * \param hClk [in]: AHB clock frequency
 * \param pClk [in]: APB clock frequency
 *
 * \return Timer clock frequency
 */
static rcc_FreqHz_t Rcc_ClkBus_Get_TimClk( rcc_FreqHz_t hClk, rcc_FreqHz_t pClk )
{
    rcc_FreqHz_t timClk = pClk;

    if( hClk == pClk )
    {
        /* APB prescaler 1 - timer clock is the APB clock */
        timClk = pClk;
    }
    else
    {
        timClk = RCC_CLKBUS_TIM_CLK_MULT * pClk;
    }

    return ( timClk );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
