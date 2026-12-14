/**
 * \author Mr.Nobody
 * \file Rcc_ClkSrc.c
 * \ingroup Rcc
 * \brief Rcc module ClkSrc component functionality.
 *
 * Handles oscillators of STM32C0 family:
 * - HSE      - High Speed External oscillator (crystal or external clock signal)
 * - HSI      - 48 MHz High Speed Internal RC oscillator (HSI48) with outputs
 *              HSISYS (HSIDIV, system clock) and HSIKER (HSIKERDIV, kernels)
 * - HSIUSB48 - 48 MHz USB High Speed Internal RC oscillator (STM32C071 only)
 * - LSE      - 32.768 kHz Low Speed External oscillator (RTC domain, CSR1)
 * - LSI      - 32 kHz Low Speed Internal RC oscillator (CSR2)
 *
 * \note LSE (crystal start-up time in order of seconds) is only switched on,
 *       its ready flag is never waited for - \ref Rcc_ClkSrc_Get_LseState
 *       reports the readiness.
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_ClkSrc.h"                     /* Self include                   */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Rcc_Reg.h"                        /* Registers operations include   */
#include "Stm32_rcc.h"                      /* RCC module RAL layer           */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Fixed divider of HSE clock for RTC */
#define RCC_RTC_HSE_DIV                 ( 32u )

/** Smallest HSI kernel clock divider (HSIKERDIV field value 0) */
#define RCC_HSIKER_DIV_MIN              ( 1u )

/** Largest HSI kernel clock divider (HSIKERDIV field value 7) */
#define RCC_HSIKER_DIV_MAX              ( 8u )

/** Count of HSISYS dividers (HSIDIV field values 0 - 7) */
#define RCC_HSIDIV_CNT                  ( 8u )

/** HSISYS divider of HSIDIV field value 0 - divider of field value n is 2^n (RM0490 RCC_CR HSIDIV) */
#define RCC_HSIDIV_MIN                  ( 1u )

/* ============================== TYPEDEFS ================================== */

/* ======================== FORWARD DECLARATIONS ============================ */

static rcc_RequestState_t Rcc_ClkSrc_Get_OscState( rcc_RegId_t                 regId,
                                                   uint32_t                    onMask,
                                                   uint32_t                    readyMask,
                                                   rcc_FunctionState_t * const retState );

/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/** Frequency of the HSE oscillator configured by \ref Rcc_ClkSrc_Set_HseClk */
static rcc_FreqHz_t                 rcc_HseFreqHz = 0u;

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes module Rcc_ClkSrc
 */
void Rcc_ClkSrc_Init( void )
{
    return;
}


/**
 * \brief De-initializes module Rcc_ClkSrc
 */
void Rcc_ClkSrc_Deinit( void )
{
    return;
}


/**
 * \brief Main task of module Rcc_ClkSrc
 */
void Rcc_ClkSrc_Task( void )
{
    return;
}

/*------------------------ Clock sources configuration -----------------------*/

/**
 * \brief Activates High Speed External oscillator (HSE)
 *
 * HSE is de-activated first (bypass bit can be changed only while HSE is off),
 * then configured as crystal or external clock signal and activated.
 *
 * \param hseType [in]: HSE type, \ref RCC_HSE_TYPE_NONE keeps HSE de-activated
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HseActive( rcc_HseType_t hseType )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    /* HSE must be inactive before configuration */
    returnState = Rcc_ClkSrc_Set_HseInactive();

    if( RCC_REQUEST_OK == returnState )
    {
        if( RCC_HSE_TYPE_SIG_IN == hseType )
        {
            /* External clock signal - oscillator bypassed */
            Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_HSEBYP );
        }
        else if( RCC_HSE_TYPE_CRYSTAL == hseType )
        {
            Rcc_Reset_RegBit( RCC_REG_CR, RCC_CR_HSEBYP );
        }
        else
        {
            /* HSE is not used */
        }

        if( ( RCC_HSE_TYPE_CRYSTAL == hseType ) ||
            ( RCC_HSE_TYPE_SIG_IN  == hseType )    )
        {
            Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_HSEON );

            returnState = Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSERDY, RCC_CR_HSERDY );
        }
        else if( RCC_HSE_TYPE_NONE == hseType )
        {
            returnState = RCC_REQUEST_OK;
        }
        else
        {
            /* Unsupported HSE type */
            returnState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        /* HSE de-activation was not successful. */
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief De-activates High Speed External oscillator (HSE)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HseInactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_CR, RCC_CR_HSEON );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSERDY, 0u ) );
}


/**
 * \brief Reads state of High Speed External oscillator (HSE)
 *
 * \param retState [out]: Active when HSE is switched on and ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HseState( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CR, RCC_CR_HSEON, RCC_CR_HSERDY, retState ) );
}


/**
 * \brief Stores frequency of the High Speed External oscillator (HSE)
 *
 * \param clkFreq [in]: HSE frequency, 0 is rejected
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HseClk( rcc_FreqHz_t clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( 0u != clkFreq )
    {
        rcc_HseFreqHz = clkFreq;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads frequency of the High Speed External oscillator (HSE)
 *
 * \param clkFreq [out]: HSE frequency, 0 when not configured
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HseClk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkFreq )
    {
        *clkFreq = rcc_HseFreqHz;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Sets HSE divider for RTC (fixed value 32 on STM32C0)
 *
 * \param hseDiv [in]: Divider value, only 32 is accepted
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HseRtcDiv( rcc_Rtc_HseDiv_t hseDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_RTC_HSE_DIV == hseDiv )
    {
        /* Fixed divider - nothing to configure */
        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Checks that the HSE clock for RTC (HSE / 32) is available
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HseRtcActive( void )
{
    rcc_FreqHz_t rtcClk = 0u;

    return ( Rcc_ClkSrc_Get_HseRtcClk( &rtcClk ) );
}


/**
 * \brief Reads HSE divider for RTC (fixed value 32 on STM32C0)
 *
 * \param hseDiv [out]: Divider value
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HseRtcDiv( rcc_Rtc_HseDiv_t * const hseDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != hseDiv )
    {
        *hseDiv = (rcc_Rtc_HseDiv_t)RCC_RTC_HSE_DIV;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads frequency of the HSE clock for RTC (HSE / 32)
 *
 * \param clkFreq [out]: Frequency of HSE / 32
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also when HSE
 *         frequency is not configured).
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HseRtcClk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkFreq )
    {
        *clkFreq = rcc_HseFreqHz / RCC_RTC_HSE_DIV;

        if( 0u != *clkFreq )
        {
            returnState = RCC_REQUEST_OK;
        }
        else
        {
            /* HSE frequency is not configured */
            returnState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Activates 48 MHz High Speed Internal oscillator (HSI48)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiActive( void )
{
    Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_HSION );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY ) );
}


/**
 * \brief De-activates 48 MHz High Speed Internal oscillator (HSI48)
 *
 * \note Hardware keeps HSI48 running while it drives the system clock or while
 *       HSIKERON is set - the request fails in that case (ready flag stays set).
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiInactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_CR, RCC_CR_HSION );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSIRDY, 0u ) );
}


/**
 * \brief Reads state of 48 MHz High Speed Internal oscillator (HSI48)
 *
 * \param retState [out]: Active when HSION is set and HSI48 is ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiState( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CR, RCC_CR_HSION, RCC_CR_HSIRDY, retState ) );
}


/**
 * \brief Reads frequency of 48 MHz High Speed Internal oscillator (HSI48, not divided)
 *
 * \param clkFreq [out]: HSI48 frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiClk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkFreq )
    {
        *clkFreq = HSI_VALUE;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Sets HSISYS divider (HSIDIV) - system clock output of HSI48
 *
 * \param oscDiv [in]: Divider value 1, 2, 4, 8, 16, 32, 64 or 128
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiDiv( rcc_OscDiv_t oscDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    for( uint32_t fieldVal = 0u; RCC_HSIDIV_CNT > fieldVal; fieldVal++ )
    {
        if( oscDiv == ( RCC_HSIDIV_MIN << fieldVal ) )
        {
            const uint32_t regVal = fieldVal << RCC_CR_HSIDIV_Pos;

            Rcc_Set_RegVal( RCC_REG_CR, RCC_CR_HSIDIV, regVal );

            const uint32_t readVal = Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_HSIDIV );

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
            /* Not the requested divider */
        }
    }

    return ( returnState );
}


/**
 * \brief Reads HSISYS divider (HSIDIV)
 *
 * \param oscDiv [out]: Divider value
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiDiv( rcc_OscDiv_t * const oscDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != oscDiv )
    {
        const uint32_t fieldVal = Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_HSIDIV ) >> RCC_CR_HSIDIV_Pos;

        *oscDiv = RCC_HSIDIV_MIN << fieldVal;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads frequency of HSISYS (HSI48 divided by HSIDIV)
 *
 * \param clkFreq [out]: HSISYS frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiSysClk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;
    rcc_OscDiv_t       hsiDiv      = 0u;

    if( RCC_NULL_PTR != clkFreq )
    {
        returnState = Rcc_ClkSrc_Get_HsiDiv( &hsiDiv );

        if( RCC_REQUEST_OK == returnState )
        {
            *clkFreq = HSI_VALUE / hsiDiv;
        }
        else
        {
            /* Divider not available */
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Activates HSI48 for peripheral kernels (HSIKERON)
 *
 * HSI48 is kept running in Run and Stop modes regardless of HSION.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiKerActive( void )
{
    Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_HSIKERON );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY ) );
}


/**
 * \brief De-activates HSI48 always-on request for peripheral kernels (HSIKERON)
 *
 * HSI48 keeps running when HSION is set or HSI48 drives the system clock.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiKerInactive( void )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    Rcc_Reset_RegBit( RCC_REG_CR, RCC_CR_HSIKERON );

    const uint32_t kerOnBit = Rcc_Get_RegBit( RCC_REG_CR, RCC_CR_HSIKERON );

    if( 0u == kerOnBit )
    {
        returnState = RCC_REQUEST_OK;
    }
    else
    {
        /* Request not written */
    }

    return ( returnState );
}


/**
 * \brief Reads state of HSI48 kernel output request (HSIKERON)
 *
 * \param retState [out]: Active when HSIKERON is set and HSI48 is ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiKerState( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CR, RCC_CR_HSIKERON, RCC_CR_HSIRDY, retState ) );
}


/**
 * \brief Sets HSIKER divider (HSIKERDIV) - kernel clock output of HSI48
 *
 * \param oscDiv [in]: Divider value 1 - 8
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiKerDiv( rcc_OscDiv_t oscDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( ( RCC_HSIKER_DIV_MIN <= oscDiv ) &&
        ( RCC_HSIKER_DIV_MAX >= oscDiv )    )
    {
        const uint32_t regVal = ( oscDiv - RCC_HSIKER_DIV_MIN ) << RCC_CR_HSIKERDIV_Pos;

        Rcc_Set_RegVal( RCC_REG_CR, RCC_CR_HSIKERDIV, regVal );

        const uint32_t readVal = Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_HSIKERDIV );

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

    return ( returnState );
}


/**
 * \brief Reads HSIKER divider (HSIKERDIV)
 *
 * \param oscDiv [out]: Divider value
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiKerDiv( rcc_OscDiv_t * const oscDiv )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != oscDiv )
    {
        *oscDiv = ( Rcc_Get_RegVal( RCC_REG_CR, RCC_CR_HSIKERDIV ) >> RCC_CR_HSIKERDIV_Pos ) + RCC_HSIKER_DIV_MIN;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Reads frequency of HSIKER (HSI48 divided by HSIKERDIV)
 *
 * \param clkFreq [out]: HSIKER frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiKerClk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;
    rcc_OscDiv_t       kerDiv      = 0u;

    if( RCC_NULL_PTR != clkFreq )
    {
        returnState = Rcc_ClkSrc_Get_HsiKerDiv( &kerDiv );

        if( RCC_REQUEST_OK == returnState )
        {
            *clkFreq = HSI_VALUE / kerDiv;
        }
        else
        {
            /* Divider not available */
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}

#if defined(RCC_CR_HSIUSB48ON)

/**
 * \brief Activates 48 MHz USB High Speed Internal oscillator (HSIUSB48)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiUsb48Active( void )
{
    Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_HSIUSB48ON );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSIUSB48RDY, RCC_CR_HSIUSB48RDY ) );
}


/**
 * \brief De-activates 48 MHz USB High Speed Internal oscillator (HSIUSB48)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_HsiUsb48Inactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_CR, RCC_CR_HSIUSB48ON );

    return ( Rcc_Wait_RegVal( RCC_REG_CR, RCC_CR_HSIUSB48RDY, 0u ) );
}


/**
 * \brief Reads state of 48 MHz USB High Speed Internal oscillator (HSIUSB48)
 *
 * \param retState [out]: Active when HSIUSB48 is switched on and ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiUsb48State( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CR, RCC_CR_HSIUSB48ON, RCC_CR_HSIUSB48RDY, retState ) );
}


/**
 * \brief Reads frequency of 48 MHz USB High Speed Internal oscillator (HSIUSB48)
 *
 * \param clkFreq [out]: HSIUSB48 frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_HsiUsb48Clk( rcc_FreqHz_t * const clkFreq )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkFreq )
    {
        *clkFreq = HSI48_VALUE;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}

#endif /* RCC_CR_HSIUSB48ON */

/*----------------------- Low Speed Clock configuration ----------------------*/

/**
 * \brief Configures Low Speed External oscillator (LSE) type
 *
 * A running LSE (LSEON set) with the requested bypass configuration is kept
 * running (RTC domain, no restart of the crystal start-up). Otherwise LSE is
 * switched off and the bypass bit is configured; LSE is not switched on.
 *
 * \param lseType [in]: LSE type, \ref RCC_LSE_TYPE_NONE keeps LSE untouched
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_LseType( rcc_LseType_t lseType )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;
    uint32_t           bypassVal   = 0u;
    const uint32_t     lseOnBit    = Rcc_Get_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEON  );
    const uint32_t     lseBypBit   = Rcc_Get_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEBYP );

    if( RCC_LSE_TYPE_SIG_IN == lseType )
    {
        bypassVal = RCC_CSR1_LSEBYP;
    }
    else
    {
        bypassVal = 0u;
    }

    if( RCC_LSE_TYPE_NONE == lseType )
    {
        returnState = RCC_REQUEST_OK;
    }
    else if( ( RCC_LSE_TYPE_CRYSTAL != lseType ) &&
             ( RCC_LSE_TYPE_SIG_IN  != lseType )    )
    {
        /* Unsupported LSE type */
        returnState = RCC_REQUEST_ERROR;
    }
    else if( ( 0u        != lseOnBit  ) &&
             ( bypassVal == lseBypBit )    )
    {
        /* LSE already running (or starting) with the requested configuration */
        returnState = RCC_REQUEST_OK;
    }
    else
    {
        /* Bypass bit can be written only while LSE is off and not ready */
        returnState = Rcc_ClkSrc_Set_LseInactive();

        if( RCC_REQUEST_OK == returnState )
        {
            Rcc_Set_RegVal( RCC_REG_CSR1, RCC_CSR1_LSEBYP, bypassVal );

            const uint32_t bypReadBit = Rcc_Get_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEBYP );

            if( bypassVal != bypReadBit )
            {
                returnState = RCC_REQUEST_ERROR;
            }
            else
            {
                /* Bypass configured */
            }
        }
        else
        {
            /* LSE can not be switched off */
        }
    }

    return ( returnState );
}


/**
 * \brief Activates Low Speed External oscillator (LSE)
 *
 * LSEON is set and read back, the ready flag is not waited for (crystal
 * start-up time in order of seconds).
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_LseActive( void )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    Rcc_Set_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEON );

    const uint32_t lseOnBit = Rcc_Get_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEON );

    if( 0u != lseOnBit )
    {
        returnState = RCC_REQUEST_OK;
    }
    else
    {
        /* LSE enable not written */
    }

    return ( returnState );
}


/**
 * \brief De-activates Low Speed External oscillator (LSE)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_LseInactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_CSR1, RCC_CSR1_LSEON );

    return ( Rcc_Wait_RegVal( RCC_REG_CSR1, RCC_CSR1_LSERDY, 0u ) );
}


/**
 * \brief Reads state of Low Speed External oscillator (LSE)
 *
 * \param retState [out]: Active when LSE is switched on and ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_LseState( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CSR1, RCC_CSR1_LSEON, RCC_CSR1_LSERDY, retState ) );
}


/**
 * \brief Reads frequency of Low Speed External oscillator (LSE)
 *
 * \param lseClk [out]: LSE frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_LseClk( rcc_FreqHz_t * const lseClk )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != lseClk )
    {
        *lseClk = LSE_VALUE;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Activates Low Speed Internal oscillator (LSI)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_LsiActive( void )
{
    Rcc_Set_RegBit( RCC_REG_CSR2, RCC_CSR2_LSION );

    return ( Rcc_Wait_RegVal( RCC_REG_CSR2, RCC_CSR2_LSIRDY, RCC_CSR2_LSIRDY ) );
}


/**
 * \brief De-activates Low Speed Internal oscillator (LSI)
 *
 * \note LSI stays on while IWDG runs - the request fails in that case.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Set_LsiInactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_CSR2, RCC_CSR2_LSION );

    return ( Rcc_Wait_RegVal( RCC_REG_CSR2, RCC_CSR2_LSIRDY, 0u ) );
}


/**
 * \brief Reads state of Low Speed Internal oscillator (LSI)
 *
 * \param retState [out]: Active when LSI is switched on and ready
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_LsiState( rcc_FunctionState_t * const retState )
{
    return ( Rcc_ClkSrc_Get_OscState( RCC_REG_CSR2, RCC_CSR2_LSION, RCC_CSR2_LSIRDY, retState ) );
}


/**
 * \brief Reads frequency of Low Speed Internal oscillator (LSI)
 *
 * \param lsiClk [out]: LSI frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkSrc_Get_LsiClk( rcc_FreqHz_t * const lsiClk )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != lsiClk )
    {
        *lsiClk = LSI_VALUE;

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief Reads state of an oscillator from its enable and ready bits
 *
 * \param regId     [in]:  Register ID of the enable and ready bits
 * \param onMask    [in]:  Mask of the enable bit
 * \param readyMask [in]:  Mask of the ready flag
 * \param retState  [out]: Active when both bits are set
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
static rcc_RequestState_t Rcc_ClkSrc_Get_OscState( rcc_RegId_t                 regId,
                                                   uint32_t                    onMask,
                                                   uint32_t                    readyMask,
                                                   rcc_FunctionState_t * const retState )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != retState )
    {
        const uint32_t readyState = Rcc_Get_RegBit( regId, readyMask );
        const uint32_t regValue   = Rcc_Get_RegBit( regId, onMask );

        if( ( 0u != readyState ) &&
            ( 0u != regValue   )    )
        {
            *retState = RCC_FUNCTION_ACTIVE;
        }
        else
        {
            *retState = RCC_FUNCTION_INACTIVE;
        }

        returnState = RCC_REQUEST_OK;
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
