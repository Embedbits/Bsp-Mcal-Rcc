/**
 * \author Mr.Nobody
 * \file Rcc_Pll.c
 * \ingroup Rcc
 * \brief Reset & Clock Control (RCC) module Phase Locked Loop (PLL) handler
 *        functionality.
 *
 * STM32C0 family has no PLL. The PLL interface is kept (common interface of
 * the Rcc module of all families) and every PLL function returns
 * \ref RCC_REQUEST_ERROR without a register access.
 *
 * The component also handles the RTC clock multiplexer (RCC_CSR1 RTCSEL, RTC
 * domain) as on the other families.
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_Pll.h"                        /* Self include                   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Rcc_Reg.h"                        /* Registry operations include    */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/* ============================== TYPEDEFS ================================== */

/* ======================== FORWARD DECLARATIONS ============================ */

/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/** \brief RTCSEL values of RTC clock sources, indexed by \ref rcc_Rtc_ClkSource_t */
static const uint32_t rcc_Pll_RtcClkSrcLut[ RCC_RTC_CLK_SOURCE_CNT ] =
{
    [RCC_RTC_CLK_SOURCE_HSE_DIV] = LL_RCC_RTC_CLKSOURCE_HSE_DIV32,
    [RCC_RTC_CLK_SOURCE_LSE]     = LL_RCC_RTC_CLKSOURCE_LSE,
    [RCC_RTC_CLK_SOURCE_LSI]     = LL_RCC_RTC_CLKSOURCE_LSI,
};

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes Phase Locked Loop (PLL) handler module.
 *
 * \return Returns \ref RCC_REQUEST_OK - no PLL, nothing to check.
 */
rcc_RequestState_t Rcc_Pll_Init( void )
{
    return ( RCC_REQUEST_OK );
}


/**
 * \brief De-initializes Phase Locked Loop (PLL) handler module.
 *
 * \return Returns \ref RCC_REQUEST_OK - no PLL, nothing to release.
 */
rcc_RequestState_t Rcc_Pll_Deinit( void )
{
    return ( RCC_REQUEST_OK );
}


/**
 * \brief Main task of Phase Locked Loop (PLL) handler module.
 */
void Rcc_Pll_Task( void )
{
    return;
}


/**
 * \brief Configures the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId        [in]: PLL identification (unused)
 * \param configStruct [in]: PLL configuration (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_Config( rcc_PllId_t pllId, rcc_PllConfigStruct_t * const configStruct )
{
    (void)pllId;
    (void)configStruct;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL VCO frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification (unused)
 * \param pllClk [out]: Frequency (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_InternalClk( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    (void)pllId;
    (void)pllClk;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Activates the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId [in]: PLL identification (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_Active( rcc_PllId_t pllId )
{
    (void)pllId;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief De-activates the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId [in]: PLL identification (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_Inactive( rcc_PllId_t pllId )
{
    (void)pllId;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL state - not supported (no PLL on STM32C0).
 *
 * \param pllId [in]:  PLL identification (unused)
 * \param state [out]: PLL state (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_State( rcc_PllId_t pllId, rcc_FunctionState_t * const state )
{
    (void)pllId;
    (void)state;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Selects the PLL source - not supported (no PLL on STM32C0).
 *
 * \param pllId     [in]: PLL identification (unused)
 * \param clkSource [in]: PLL source (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_Source( rcc_PllId_t pllId, rcc_PllClkSrc_t clkSource )
{
    (void)pllId;
    (void)clkSource;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL source - not supported (no PLL on STM32C0).
 *
 * \param pllId     [in]:  PLL identification (unused)
 * \param clkSource [out]: PLL source (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_Source( rcc_PllId_t pllId, rcc_PllClkSrc_t * const clkSource )
{
    (void)pllId;
    (void)clkSource;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Sets the PLL output P divider - not supported (no PLL on STM32C0).
 *
 * \param pllId   [in]: PLL identification (unused)
 * \param divider [in]: Divider (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_OutP( rcc_PllId_t pllId, rcc_PllPDivider_t divider )
{
    (void)pllId;
    (void)divider;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL output P frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification (unused)
 * \param pllClk [out]: Frequency (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutP( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    (void)pllId;
    (void)pllClk;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Sets the PLL output Q divider - not supported (no PLL on STM32C0).
 *
 * \param pllId   [in]: PLL identification (unused)
 * \param divider [in]: Divider (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_OutQ( rcc_PllId_t pllId, rcc_PllQDivider_t divider )
{
    (void)pllId;
    (void)divider;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL output Q frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification (unused)
 * \param pllClk [out]: Frequency (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutQ( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    (void)pllId;
    (void)pllClk;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Sets the PLL output R divider - not supported (no PLL on STM32C0).
 *
 * \param pllId   [in]: PLL identification (unused)
 * \param divider [in]: Divider (unused)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_OutR( rcc_PllId_t pllId, rcc_PllRDivider_t divider )
{
    (void)pllId;
    (void)divider;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Reads the PLL output R frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification (unused)
 * \param pllClk [out]: Frequency (not written)
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutR( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    (void)pllId;
    (void)pllClk;

    return ( RCC_REQUEST_ERROR );
}

/*----------------------- Low Speed Clock configuration ----------------------*/

/**
 * \brief Selects the RTC clock source (RCC_CSR1 RTCSEL)
 *
 * RTCSEL can be written only once after RTC domain reset - selection of
 * another source than the actual one is rejected.
 *
 * \param clkSource [in]: RTC clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Set_RtcClkSource( rcc_Rtc_ClkSource_t clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_RTC_CLK_SOURCE_CNT > clkSource )
    {
        const uint32_t llClkSource  = rcc_Pll_RtcClkSrcLut[ clkSource ];
        const uint32_t actualSource = Rcc_Get_RegVal( RCC_REG_CSR1, RCC_CSR1_RTCSEL );

        if( llClkSource == actualSource )
        {
            /* Clock source already selected */
            retState = RCC_REQUEST_OK;
        }
        else if( LL_RCC_RTC_CLKSOURCE_NONE == actualSource )
        {
            Rcc_Set_RegVal( RCC_REG_CSR1, RCC_CSR1_RTCSEL, llClkSource );

            retState = Rcc_Wait_RegVal( RCC_REG_CSR1, RCC_CSR1_RTCSEL, llClkSource );
        }
        else
        {
            /* Other clock source already selected - RTC domain reset required */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the RTC clock source (RCC_CSR1 RTCSEL)
 *
 * \param clkSource [out]: RTC clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also when no source
 *         is selected).
 */
rcc_RequestState_t Rcc_Pll_Get_RtcClkSource( rcc_Rtc_ClkSource_t * const clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkSource )
    {
        const uint32_t llClkSource = Rcc_Get_RegVal( RCC_REG_CSR1, RCC_CSR1_RTCSEL );

        /* RTCSEL = 0 (no clock) has no source identification - error is returned */
        for( rcc_Rtc_ClkSource_t srcIdx = RCC_RTC_CLK_SOURCE_HSE_DIV; RCC_RTC_CLK_SOURCE_CNT > srcIdx; srcIdx++ )
        {
            if( rcc_Pll_RtcClkSrcLut[ srcIdx ] == llClkSource )
            {
                *clkSource = srcIdx;
                retState   = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Continue with next source */
            }
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
