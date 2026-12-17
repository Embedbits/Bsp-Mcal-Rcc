/**
 * \author Mr.Nobody
 * \file Rcc_Pll.h
 * \ingroup Rcc
 * \brief Reset & Clock Control (RCC) module Phase Locked Loop (PLL) handler
 *        functionality.
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_Pll.h"                        /* Self include                   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Rcc_Reg.h"                        /* Registry operations include    */
#include "Rcc_ClkSrc.h"                     /* Clock sources functionality    */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Maximal wait time for configuration request confirmation */
#define RCC_PLL_TIMEOUT_RAW             ( 0x84FCB )

/** Minimal value of internal PLL frequency in Hz (Actually 120 MHz) */
#define RCC_PLL_INT_FREQUENCY_MIN       ( 128000000u )
/** Maximal value of internal PLL frequency in Hz (Actually 560 MHz) */
#define RCC_PLL_INT_FREQUENCY_MAX       ( 560000000u )

/** PLL reference frequency (after DIVM) - minimum of range 1 (1 - 2 MHz) */
#define RCC_PLL_REF_FREQ_MIN_HZ         ( 1000000u )
/** PLL reference frequency - maximum of range 1 (1 - 2 MHz) */
#define RCC_PLL_REF_RANGE1_MAX_HZ       ( 2000000u )
/** PLL reference frequency - maximum of range 2 (2 - 4 MHz) */
#define RCC_PLL_REF_RANGE2_MAX_HZ       ( 4000000u )
/** PLL reference frequency - maximum of range 3 (4 - 8 MHz) */
#define RCC_PLL_REF_RANGE3_MAX_HZ       ( 8000000u )
/** PLL reference frequency - maximum of range 4 (8 - 16 MHz) */
#define RCC_PLL_REF_RANGE4_MAX_HZ       ( 16000000u )

/** Medium VCO range (PLLxVCOSEL = 1, reference 1 - 2 MHz) minimum frequency (DS14258 Table 49) */
#define RCC_PLL_VCO_MEDIUM_MIN_HZ       ( 150000000u )
/** Medium VCO range (PLLxVCOSEL = 1, reference 1 - 2 MHz) maximum frequency (DS14258 Table 49) */
#define RCC_PLL_VCO_MEDIUM_MAX_HZ       ( 420000000u )
/** Wide VCO range (PLLxVCOSEL = 0, reference 2 - 16 MHz) minimum frequency (RM0481 PLLxVCOSEL, DS14258 Table 48) */
#define RCC_PLL_VCO_WIDE_MIN_HZ         ( 128000000u )
/** Wide VCO range (PLLxVCOSEL = 0, reference 2 - 16 MHz) maximum frequency (RM0481 PLLxVCOSEL, DS14258 Table 48) */
#define RCC_PLL_VCO_WIDE_MAX_HZ         ( 560000000u )

/** DIVM value 0 is handled as divider 1 */
#define RCC_PLL_M_DIV_MIN               ( 1u )

/** PLLxN register holds multiplication factor decremented by 1 */
#define RCC_PLL_N_REG_OFFSET            ( 1u )

/** PLLxP / PLLxQ / PLLxR registers hold output divider decremented by 1 */
#define RCC_PLL_OUT_DIV_REG_OFFSET      ( 1u )

/* ============================== TYPEDEFS ================================== */

typedef struct
{
    rcc_PllId_t       PllId;             /**< Phase Locked Loop (PLL) ID                     */

    rcc_RegId_t       StateRegId;        /**< PLL activation state register ID               */
    volatile uint32_t StateMask;         /**< PLL activation state mask                      */

    rcc_RegId_t       ClkSrcRegId;       /**< PLL clock source register ID                   */
    volatile uint32_t ClkSrcMask;        /**< PLL clock source mask                          */

    rcc_RegId_t       RdyFlagRegId;      /**< PLL ready flag register ID                     */
    volatile uint32_t RdyFlagMask;       /**< PLL ready flag mask                            */

    rcc_RegId_t       VcoRangeRegId;     /** VCO frequency range configuration register ID   */
    volatile uint32_t VcoRangeMask;      /** VCO frequency range configuration mask          */

    rcc_RegId_t       FreqInRangeRegId;  /** Input frequency range configuration register ID */
    volatile uint32_t FreqInRangeMask;   /** Input frequency range configuration mask        */

    /* ------------------- Input divider M configuration -------------------- */

    rcc_RegId_t       MDivRegId;         /**< PLL M divider register ID                      */
    volatile uint32_t MDivMask;          /**< PLL M divider mask                             */

    rcc_PllMDivider_t MDivStepsize;      /**< PLL M divider step size                        */
    rcc_PllMDivider_t MDivMaxValue;      /**< PLL M divider maximal value                    */
    rcc_PllMDivider_t MDivMinValue;      /**< PLL M divider minimal value                    */

    /* ----------------- Internal multiplier N configuration ---------------- */

    rcc_RegId_t       NMultRegId;        /**< PLL N multiplier register ID                   */
    volatile uint32_t NMultMask;         /**< PLL N multiplier mask                          */

    rcc_PllNMult_t    NMultStepsize;     /**< PLL N multiplier step size                     */
    rcc_PllNMult_t    NMultMaxValue;     /**< PLL N multiplier maximal value                 */
    rcc_PllNMult_t    NMultMinValue;     /**< PLL N multiplier minimal value                 */

    /* ----------------------- Output P configuration ----------------------- */

    rcc_RegId_t       OutPStateRegId;    /** PLL output P activation state register ID       */
    volatile uint32_t OutPStateMask;     /** PLL output P activation state mask              */

    rcc_RegId_t       OutPConfRegId;     /**< PLL output P configuration register ID         */
    volatile uint32_t OutPConfMask;      /**< PLL output P configuration mask                */

    rcc_PllPDivider_t OutPDivStepsize;   /**< PLL Q divider step size                        */
    rcc_PllPDivider_t OutPDivMaxValue;   /**< PLL Q divider maximal value                    */
    rcc_PllPDivider_t OutPDivMinValue;   /**< PLL Q divider minimal value                    */

    /* ----------------------- Output Q configuration ----------------------- */

    rcc_RegId_t       OutQStateRegId;    /** PLL output Q activation state register ID       */
    volatile uint32_t OutQStateMask;     /** PLL output Q activation state mask              */

    rcc_RegId_t       OutQConfRegId;     /** PLL output Q configuration register ID          */
    volatile uint32_t OutQConfMask;      /** PLL output Q configuration mask                 */

    rcc_PllQDivider_t OutQDivStepsize;   /**< PLL Q divider step size                        */
    rcc_PllQDivider_t OutQDivMaxValue;   /**< PLL Q divider maximal value                    */
    rcc_PllQDivider_t OutQDivMinValue;   /**< PLL Q divider minimal value                    */

    /* ----------------------- Output R configuration ----------------------- */

    rcc_RegId_t       OutRStateRegId;    /** PLL output R activation state register ID       */
    volatile uint32_t OutRStateMask;     /** PLL output R activation state mask              */

    rcc_RegId_t       OutRConfRegId;     /** PLL output R configuration register ID          */
    volatile uint32_t OutRConfMask;      /** PLL output R configuration mask                 */

    rcc_PllRDivider_t OutRDivStepsize;   /**< PLL R divider step size                        */
    rcc_PllRDivider_t OutRDivMaxValue;   /**< PLL R divider maximal value                    */
    rcc_PllRDivider_t OutRDivMinValue;   /**< PLL R divider minimal value                    */

}   rcc_PllConfig_t;

/* ======================== FORWARD DECLARATIONS ============================ */

static rcc_RequestState_t Rcc_Pll_Get_OutClk( rcc_PllId_t          pllId,
                                              rcc_RegId_t          confRegId,
                                              uint32_t             confMask,
                                              uint32_t             confPos,
                                              rcc_RegId_t          stateRegId,
                                              uint32_t             stateMask,
                                              rcc_FreqHz_t * const pllClk );

/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */


/* ------------------------- Peripherals arrays ----------------------------- */

/** \brief Phase Locked Loop's (PLL) configuration registry structure */
static const rcc_PllConfig_t            rcc_Pll_Config[] =
{
  {
    .PllId             = RCC_PLL_1,

    .StateRegId        = RCC_REG_CR,
    .StateMask         = RCC_CR_PLL1ON,

    .ClkSrcRegId       = RCC_REG_PLL1CFGR,
    .ClkSrcMask        = RCC_PLL1CFGR_PLL1SRC,

    .RdyFlagRegId      = RCC_REG_CR,
    .RdyFlagMask       = RCC_CR_PLL1RDY,

    .VcoRangeRegId     = RCC_REG_PLL1CFGR,
    .VcoRangeMask      = RCC_PLL1CFGR_PLL1VCOSEL,

    .FreqInRangeRegId  = RCC_REG_PLL1CFGR,
    .FreqInRangeMask   = RCC_PLL1CFGR_PLL1RGE,

    /* ------------------- Input divider M configuration -------------------- */

    .MDivRegId         = RCC_REG_PLL1CFGR,
    .MDivMask          = RCC_PLL1CFGR_PLL1M,

    .MDivStepsize      = 1u,  /**< PLL 1 input divider value step size. */
    .MDivMinValue      = 1u,  /**< PLL 1 input divider minimum value.   */
    .MDivMaxValue      = 63u, /**< PLL 1 input divider maximum value.   */

    /* ----------------- Internal multiplier N configuration ---------------- */

    .NMultRegId        = RCC_REG_PLL1DIVR,
    .NMultMask         = RCC_PLL1DIVR_PLL1N,

    .NMultStepsize     = 1u,   /**< PLL 1 internal multiplier value step size. */
    .NMultMinValue     = 4u,   /**< PLL 1 internal multiplier minimum value.   */
    .NMultMaxValue     = 512u, /**< PLL 1 internal multiplier maximum value.   */

    /* ----------------------- Output P configuration ----------------------- */

    .OutPStateRegId    = RCC_REG_PLL1CFGR,
    .OutPStateMask     = RCC_PLL1CFGR_PLL1PEN,

    .OutPConfRegId     = RCC_REG_PLL1DIVR,
    .OutPConfMask      = RCC_PLL1DIVR_PLL1P,

    .OutPDivStepsize   = 2u,   /**< PLL 1 Output P value step size. */
    .OutPDivMinValue   = 2u,   /**< PLL 1 Output P minimum value.   */
    .OutPDivMaxValue   = 128u, /**< PLL 1 Output P maximum value.   */

    /* ----------------------- Output Q configuration ----------------------- */

    .OutQStateRegId    = RCC_REG_PLL1CFGR,
    .OutQStateMask     = RCC_PLL1CFGR_PLL1QEN,

    .OutQConfRegId     = RCC_REG_PLL1DIVR,
    .OutQConfMask      = RCC_PLL1DIVR_PLL1Q,

    .OutQDivStepsize   = 1u,   /**< PLL 1 Output Q value step size. */
    .OutQDivMinValue   = 1u,   /**< PLL 1 Output Q minimum value.   */
    .OutQDivMaxValue   = 128u, /**< PLL 1 Output Q maximum value.   */

    /* ----------------------- Output R configuration ----------------------- */

    .OutRStateRegId    = RCC_REG_PLL1CFGR,
    .OutRStateMask     = RCC_PLL1CFGR_PLL1REN,

    .OutRConfRegId     = RCC_REG_PLL1DIVR,
    .OutRConfMask      = RCC_PLL1DIVR_PLL1R,

    .OutRDivStepsize   = 1u,   /**< PLL 1 Output R value step size. */
    .OutRDivMinValue   = 1u,   /**< PLL 1 Output R minimum value.   */
    .OutRDivMaxValue   = 128u, /**< PLL 1 Output R maximum value.   */
  },
  {
    .PllId             = RCC_PLL_2,

    .StateRegId        = RCC_REG_CR,
    .StateMask         = RCC_CR_PLL2ON,

    .ClkSrcRegId       = RCC_REG_PLL2CFGR,
    .ClkSrcMask        = RCC_PLL2CFGR_PLL2SRC,

    .RdyFlagRegId      = RCC_REG_CR,
    .RdyFlagMask       = RCC_CR_PLL2RDY,

    .VcoRangeRegId     = RCC_REG_PLL2CFGR,
    .VcoRangeMask      = RCC_PLL2CFGR_PLL2VCOSEL,

    .FreqInRangeRegId  = RCC_REG_PLL2CFGR,
    .FreqInRangeMask   = RCC_PLL2CFGR_PLL2RGE,

    /* ------------------- Input divider M configuration -------------------- */

    .MDivRegId         = RCC_REG_PLL2CFGR,
    .MDivMask          = RCC_PLL2CFGR_PLL2M,

    .MDivStepsize      = 1u,  /**< PLL 2 input divider value step size. */
    .MDivMinValue      = 1u,  /**< PLL 2 input divider minimum value.   */
    .MDivMaxValue      = 63u, /**< PLL 2 input divider maximum value.   */

    /* ----------------- Internal multiplier N configuration ---------------- */

    .NMultRegId        = RCC_REG_PLL2DIVR,
    .NMultMask         = RCC_PLL2DIVR_PLL2N,

    .NMultStepsize     = 1u,   /**< PLL 2 internal multiplier value step size. */
    .NMultMinValue     = 4u,   /**< PLL 2 internal multiplier minimum value.   */
    .NMultMaxValue     = 512u, /**< PLL 2 internal multiplier maximum value.   */

    /* ----------------------- Output P configuration ----------------------- */

    .OutPStateRegId    = RCC_REG_PLL2CFGR,
    .OutPStateMask     = RCC_PLL2CFGR_PLL2PEN,

    .OutPConfRegId     = RCC_REG_PLL2DIVR,
    .OutPConfMask      = RCC_PLL2DIVR_PLL2P,

    .OutPDivStepsize   = 1u,   /**< PLL 2 Output P value step size. */
    .OutPDivMinValue   = 1u,   /**< PLL 2 Output P minimum value.   */
    .OutPDivMaxValue   = 128u, /**< PLL 2 Output P maximum value.   */

    /* ----------------------- Output Q configuration ----------------------- */

    .OutQStateRegId    = RCC_REG_PLL2CFGR,
    .OutQStateMask     = RCC_PLL2CFGR_PLL2QEN,

    .OutQConfRegId     = RCC_REG_PLL2DIVR,
    .OutQConfMask      = RCC_PLL2DIVR_PLL2Q,

    .OutQDivStepsize   = 1u,   /**< PLL 2 Output Q value step size. */
    .OutQDivMinValue   = 1u,   /**< PLL 2 Output Q minimum value.   */
    .OutQDivMaxValue   = 128u, /**< PLL 2 Output Q maximum value.   */

    /* ----------------------- Output R configuration ----------------------- */

    .OutRStateRegId    = RCC_REG_PLL2CFGR,
    .OutRStateMask     = RCC_PLL2CFGR_PLL2REN,

    .OutRConfRegId     = RCC_REG_PLL2DIVR,
    .OutRConfMask      = RCC_PLL2DIVR_PLL2R,

    .OutRDivStepsize   = 1u,   /**< PLL 2 Output R value step size. */
    .OutRDivMinValue   = 1u,   /**< PLL 2 Output R minimum value.   */
    .OutRDivMaxValue   = 128u, /**< PLL 2 Output R maximum value.   */
  },
#if defined(RCC_CR_PLL3ON)
  {
    .PllId             = RCC_PLL_3,

    .StateRegId        = RCC_REG_CR,
    .StateMask         = RCC_CR_PLL3ON,

    .ClkSrcRegId       = RCC_REG_PLL3CFGR,
    .ClkSrcMask        = RCC_PLL3CFGR_PLL3SRC,

    .RdyFlagRegId      = RCC_REG_CR,
    .RdyFlagMask       = RCC_CR_PLL3RDY,

    .VcoRangeRegId     = RCC_REG_PLL3CFGR,
    .VcoRangeMask      = RCC_PLL3CFGR_PLL3VCOSEL,

    .FreqInRangeRegId  = RCC_REG_PLL3CFGR,
    .FreqInRangeMask   = RCC_PLL3CFGR_PLL3RGE,

    /* ------------------- Input divider M configuration -------------------- */

    .MDivRegId         = RCC_REG_PLL3CFGR,
    .MDivMask          = RCC_PLL3CFGR_PLL3M,

    .MDivStepsize      = 1u,  /**< PLL 3 input divider value step size. */
    .MDivMinValue      = 1u,  /**< PLL 3 input divider minimum value.   */
    .MDivMaxValue      = 63u, /**< PLL 3 input divider maximum value.   */

    /* ----------------- Internal multiplier N configuration ---------------- */

    .NMultRegId        = RCC_REG_PLL3DIVR,
    .NMultMask         = RCC_PLL3DIVR_PLL3N,

    .NMultStepsize     = 1u,   /**< PLL 3 internal multiplier value step size. */
    .NMultMinValue     = 4u,   /**< PLL 3 internal multiplier minimum value.   */
    .NMultMaxValue     = 512u, /**< PLL 3 internal multiplier maximum value.   */

    /* ----------------------- Output P configuration ----------------------- */

    .OutPStateRegId    = RCC_REG_PLL3CFGR,
    .OutPStateMask     = RCC_PLL3CFGR_PLL3PEN,

    .OutPConfRegId     = RCC_REG_PLL3DIVR,
    .OutPConfMask      = RCC_PLL3DIVR_PLL3P,

    .OutPDivStepsize   = 1u,   /**< PLL 2 Output P value step size. */
    .OutPDivMinValue   = 1u,   /**< PLL 2 Output P minimum value.   */
    .OutPDivMaxValue   = 128u, /**< PLL 2 Output P maximum value.   */

    /* ----------------------- Output Q configuration ----------------------- */

    .OutQStateRegId    = RCC_REG_PLL3CFGR,
    .OutQStateMask     = RCC_PLL3CFGR_PLL3QEN,

    .OutQConfRegId     = RCC_REG_PLL3DIVR,
    .OutQConfMask      = RCC_PLL3DIVR_PLL3Q,

    .OutQDivStepsize   = 1u,   /**< PLL 2 Output Q value step size. */
    .OutQDivMinValue   = 1u,   /**< PLL 2 Output Q minimum value.   */
    .OutQDivMaxValue   = 128u, /**< PLL 2 Output Q maximum value.   */

    /* ----------------------- Output R configuration ----------------------- */

    .OutRStateRegId    = RCC_REG_PLL3CFGR,
    .OutRStateMask     = RCC_PLL3CFGR_PLL3REN,

    .OutRConfRegId     = RCC_REG_PLL3DIVR,
    .OutRConfMask      = RCC_PLL3DIVR_PLL3R,

    .OutRDivStepsize   = 1u,   /**< PLL 2 Output R value step size. */
    .OutRDivMinValue   = 1u,   /**< PLL 2 Output R minimum value.   */
    .OutRDivMaxValue   = 128u, /**< PLL 2 Output R maximum value.   */
  },
#endif
};

_Static_assert( (sizeof(rcc_Pll_Config) / sizeof(rcc_PllConfig_t)) == RCC_PLL_CNT, "Rcc_Pll: rcc_Pll_Config has incorrect size." );


/** \brief RTCSEL values of RTC clock sources, indexed by \ref rcc_Rtc_ClkSource_t */
static const uint32_t rcc_Pll_RtcClkSrcLut[ RCC_RTC_CLK_SOURCE_CNT ] =
{
    [RCC_RTC_CLK_SOURCE_HSE_DIV] = LL_RCC_RTC_CLKSOURCE_HSE_DIV,
    [RCC_RTC_CLK_SOURCE_LSE]     = LL_RCC_RTC_CLKSOURCE_LSE,
    [RCC_RTC_CLK_SOURCE_LSI]     = LL_RCC_RTC_CLKSOURCE_LSI,
};

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes Phase Locked Loop (PLL) handler module.
 *
 * During initialization process, module checks correctness of Phase Locked
 * Loop (PLL) configuration structure.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Init( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_OK;

    for( rcc_PllId_t pllId = RCC_PLL_1; RCC_PLL_CNT > pllId; pllId++ )
    {
        if( pllId != rcc_Pll_Config[ pllId ].PllId )
        {
            retState = RCC_REQUEST_ERROR;
            break;
        }
        else
        {
            /* No action required */
        }
    }

    return ( retState );
}


/**
 * \brief De-initializes Phase Locked Loop (PLL) handler module.
 *
 * De-initialization process disables all Phase Locked Loop (PLL) blocks.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Pll_Deinit( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_OK;

    for( rcc_PllId_t pllId = RCC_PLL_1; RCC_PLL_CNT > pllId; pllId++ )
    {
        retState = Rcc_Pll_Set_Inactive( pllId );

        if( retState != RCC_REQUEST_OK )
        {
            break;
        }
        else
        {
            /* No action required */
        }
    }

    return ( retState );
}


/**
 * \brief Main task of module Rcc_Pll
 *
 * This function shall be called in the main loop of the application or the task
 * scheduler. It shall be called periodically, depending on the module's 
 * requirements.
 */
void Rcc_Pll_Task( void )
{
    return;
}

/*---------------------------- Pll's configuration ---------------------------*/

/**
 * \brief Configuration of main Phase Locked Loop (PLL)
 *
 * User can configure dividers and multipliers of main PLL through PLL
 * configuration structure.
 *
 * \warning User must configure clock source before PLL configuration!
 *
 * \param pllId [in]: Required Phase Locked Loop (PLL) identification.
 * \param configStruct [in]: PLL configuration structure
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_Config( rcc_PllId_t pllId, rcc_PllConfigStruct_t * const configStruct )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_NULL_PTR != configStruct ) &&
        ( RCC_PLL_CNT   >  pllId       )    )
    {
        if( RCC_PLL_SRC_NONE == configStruct->PllSource )
        {
            /* PLL is not used */
            retState = Rcc_Pll_Set_Inactive( pllId );
        }
        else
        {
            /* PLL must be inactive during configuration */
            retState = Rcc_Pll_Set_Inactive( pllId );

            if( RCC_REQUEST_OK == retState )
            {
                retState = Rcc_Pll_Set_Source( pllId, configStruct->PllSource );
            }
            else
            {
                /* Previous step failed */
            }

            /*------------- Configure PLL internal clock ---------------------*/

            if( ( rcc_Pll_Config[ pllId ].MDivMinValue  <= configStruct->MDivider    ) &&
                ( rcc_Pll_Config[ pllId ].MDivMaxValue  >= configStruct->MDivider    ) &&
                ( rcc_Pll_Config[ pllId ].NMultMinValue <= configStruct->NMultiplier ) &&
                ( rcc_Pll_Config[ pllId ].NMultMaxValue >= configStruct->NMultiplier )    )
            {
                /* -------- Configure PLL M divider and N multiplier -------- */

                if( RCC_REQUEST_ERROR != retState )
                {
                    Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].MDivRegId,
                                    rcc_Pll_Config[ pllId ].MDivMask,
                                    configStruct->MDivider << RCC_PLL1CFGR_PLL1M_Pos );

                    Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].NMultRegId,
                                    rcc_Pll_Config[ pllId ].NMultMask,
                                    ( configStruct->NMultiplier - RCC_PLL_N_REG_OFFSET ) << RCC_PLL1DIVR_PLL1N_Pos );
                }
                else
                {
                    /* No action required */
                }

                /* ---------- Configure PLL input frequency range ----------- */

                rcc_FreqHz_t      freqInHz  = 0u;
                rcc_FreqHz_t      refFreqHz = 0u;
                rcc_FreqHz_t      vcoFreqHz = 0u;
                uint32_t          regValue  = 0u;
                rcc_PllMDivider_t inputDiv  = configStruct->MDivider;

                if( RCC_PLL_M_DIV_MIN > inputDiv )
                {
                    inputDiv = RCC_PLL_M_DIV_MIN;
                }
                else
                {
                    /* Input divider is used as configured */
                }

                if( RCC_REQUEST_OK == retState )
                {
                    if( RCC_PLL_SRC_CSI == configStruct->PllSource )
                    {
                        retState = Rcc_ClkSrc_Get_CsiClk( &freqInHz );
                    }
                    else if( RCC_PLL_SRC_HSE == configStruct->PllSource )
                    {
                        retState = Rcc_ClkSrc_Get_HseClk( &freqInHz );
                    }
                    else if( RCC_PLL_SRC_HSI == configStruct->PllSource )
                    {
                        retState = Rcc_ClkSrc_Get_Hsi64Clk( &freqInHz );
                    }
                    else
                    {
                        /* Unsupported PLL source */
                        retState = RCC_REQUEST_ERROR;
                    }
                }
                else
                {
                    /* Error during configuration process */
                }

                /* Input range is defined for reference frequency after DIVM divider */
                refFreqHz = freqInHz / inputDiv;
                vcoFreqHz = refFreqHz * configStruct->NMultiplier;

                if( RCC_REQUEST_OK == retState )
                {
                    if( ( RCC_PLL_REF_FREQ_MIN_HZ   <= refFreqHz ) &&
                        ( RCC_PLL_REF_RANGE1_MAX_HZ >= refFreqHz )    )
                    {
                        regValue = LL_RCC_PLLINPUTRANGE_1_2;
                    }
                    else if( ( RCC_PLL_REF_RANGE1_MAX_HZ <  refFreqHz ) &&
                             ( RCC_PLL_REF_RANGE2_MAX_HZ >= refFreqHz )    )
                    {
                        regValue = LL_RCC_PLLINPUTRANGE_2_4;
                    }
                    else if( ( RCC_PLL_REF_RANGE2_MAX_HZ <  refFreqHz ) &&
                             ( RCC_PLL_REF_RANGE3_MAX_HZ >= refFreqHz )    )
                    {
                        regValue = LL_RCC_PLLINPUTRANGE_4_8;
                    }
                    else if( ( RCC_PLL_REF_RANGE3_MAX_HZ <  refFreqHz ) &&
                             ( RCC_PLL_REF_RANGE4_MAX_HZ >= refFreqHz )    )
                    {
                        regValue = LL_RCC_PLLINPUTRANGE_8_16;
                    }
                    else
                    {
                        /* Reference frequency out of PLL input range */
                        retState = RCC_REQUEST_ERROR;
                    }
                }
                else
                {
                    /* Error during configuration process */
                }

                if( RCC_REQUEST_OK == retState )
                {
                    /* Register helper masks the value only - shift to field position (same for all PLLs) */
                    Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].FreqInRangeRegId,
                                    rcc_Pll_Config[ pllId ].FreqInRangeMask,
                                    regValue << RCC_PLL1CFGR_PLL1RGE_Pos );
                }
                else
                {
                    /* Error during configuration process */
                }

                /* ------------- Configure VCO frequency range -------------- */

                if( RCC_REQUEST_OK == retState )
                {
                    /* VCO range depends on the reference frequency too (DS14258 Tables 48 / 49):
                     * medium VCO needs a 1 - 2 MHz reference, wide VCO a 2 - 16 MHz reference */
                    if( ( RCC_PLL_REF_RANGE1_MAX_HZ >= refFreqHz ) &&
                        ( RCC_PLL_VCO_MEDIUM_MIN_HZ <= vcoFreqHz ) &&
                        ( RCC_PLL_VCO_MEDIUM_MAX_HZ >= vcoFreqHz )    )
                    {
                        regValue = LL_RCC_PLLVCORANGE_MEDIUM;
                    }
                    else if( ( RCC_PLL_REF_RANGE1_MAX_HZ <= refFreqHz ) &&
                             ( RCC_PLL_VCO_WIDE_MIN_HZ   <= vcoFreqHz ) &&
                             ( RCC_PLL_VCO_WIDE_MAX_HZ   >= vcoFreqHz )    )
                    {
                        regValue = LL_RCC_PLLVCORANGE_WIDE;
                    }
                    else
                    {
                        /* VCO frequency out of the VCO range of the reference frequency */
                        retState = RCC_REQUEST_ERROR;
                    }
                }
                else
                {
                    /* Error during configuration process */
                }

                if( RCC_REQUEST_OK == retState )
                {
                    Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].VcoRangeRegId,
                                    rcc_Pll_Config[ pllId ].VcoRangeMask,
                                    regValue << RCC_PLL1CFGR_PLL1VCOSEL_Pos );
                }
                else
                {
                    /* Error during configuration process */
                }
            }
            else
            {
                /* Incorrect PLL internal configuration */
                retState = RCC_REQUEST_ERROR;
            }


            /*-------------------- Configure PLL P output --------------------*/

            if( ( 0u             != configStruct->PDivider ) &&
                ( RCC_REQUEST_OK == retState               )    )
            {
                retState = Rcc_Pll_Set_OutP( pllId, configStruct->PDivider );
            }
            else if( RCC_REQUEST_OK == retState )
            {
                /* PLL output P is not used - disabled (may be enabled by an earlier configuration) */
                Rcc_Reset_RegBit( rcc_Pll_Config[ pllId ].OutPStateRegId, rcc_Pll_Config[ pllId ].OutPStateMask );
            }
            else
            {
                /* Error during configuration process */
            }

            /*-------------------- Configure PLL Q output --------------------*/

            if( ( 0u             != configStruct->QDivider ) &&
                ( RCC_REQUEST_OK == retState               )    )
            {
                retState = Rcc_Pll_Set_OutQ( pllId, configStruct->QDivider );
            }
            else if( RCC_REQUEST_OK == retState )
            {
                /* PLL output Q is not used - disabled (may be enabled by an earlier configuration) */
                Rcc_Reset_RegBit( rcc_Pll_Config[ pllId ].OutQStateRegId, rcc_Pll_Config[ pllId ].OutQStateMask );
            }
            else
            {
                /* Error during configuration process */
            }

            /*-------------------- Configure PLL R output --------------------*/

            if( ( 0u             != configStruct->RDivider ) &&
                ( RCC_REQUEST_OK == retState               )    )
            {
                retState = Rcc_Pll_Set_OutR( pllId, configStruct->RDivider );
            }
            else if( RCC_REQUEST_OK == retState )
            {
                /* PLL output R is not used - disabled (may be enabled by an earlier configuration) */
                Rcc_Reset_RegBit( rcc_Pll_Config[ pllId ].OutRStateRegId, rcc_Pll_Config[ pllId ].OutRStateMask );
            }
            else
            {
                /* Error during configuration process */
            }

            /* ------------- Activate PLL if no error occurred -------------- */

            if( RCC_REQUEST_ERROR != retState )
            {
                /* Activate PLL. This must be the last step! PLL which does not
                 * lock is reported as error. */
                retState = Rcc_Pll_Set_Active( pllId );
            }
            else
            {
                /* Some error occurred during PLL configuration. Do not activate
                 * the PLL. */
            }
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Returns PLL internal frequency
 *
 * \param pllId   [in]: Required Phase Locked Loop (PLL) identification.
 * \param pllClk [out]: Pointer to PLL internal frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_InternalClk( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    rcc_RequestState_t retState     = RCC_REQUEST_ERROR;
    rcc_PllClkSrc_t    pllClkSource = RCC_PLL_SRC_NONE;
    rcc_FreqHz_t       pllIntFreq   = 0u;
    uint32_t           pllNMult     = 0u;
    uint32_t           pllMDiv      = 0u;
    uint32_t           inputClkFreq = 0u;

    retState = Rcc_Pll_Get_Source( pllId, &pllClkSource );

    if( ( RCC_REQUEST_ERROR != retState ) &&
        ( RCC_NULL_PTR      != pllClk   )    )
    {
        if( RCC_PLL_SRC_HSE == pllClkSource )
        {
            retState = Rcc_ClkSrc_Get_HseClk( &inputClkFreq );
        }
        else if( RCC_PLL_SRC_CSI == pllClkSource )
        {
            retState = Rcc_ClkSrc_Get_CsiClk( &inputClkFreq );
        }
        else if( RCC_PLL_SRC_HSI == pllClkSource )
        {
            retState = Rcc_ClkSrc_Get_Hsi64Clk( &inputClkFreq );
        }
        else
        {
            retState     = RCC_REQUEST_ERROR;
            inputClkFreq = 0u;
        }

        uint32_t mDivRegValue  = Rcc_Get_RegVal( rcc_Pll_Config[ pllId ].MDivRegId , rcc_Pll_Config[ pllId ].MDivMask  );
        uint32_t nMultRegValue = Rcc_Get_RegVal( rcc_Pll_Config[ pllId ].NMultRegId, rcc_Pll_Config[ pllId ].NMultMask );

        /* PLLxN register holds multiplier decremented by 1 */
        pllNMult = ( nMultRegValue >> RCC_PLL1DIVR_PLL1N_Pos ) + RCC_PLL_N_REG_OFFSET;
        pllMDiv  = ( mDivRegValue  >> RCC_PLL1CFGR_PLL1M_Pos );


        if( 0u != pllMDiv )
        {
            pllIntFreq = ( ( inputClkFreq / pllMDiv ) * pllNMult );
        }
        else
        {
            pllIntFreq = 0u;
        }

        if( RCC_REQUEST_ERROR != retState )
        {
            *pllClk = pllIntFreq;

            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* PLL source frequency is not available */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Activation of Phase Locked Loop (LSI) block
 *
 * \param pllId [in]: Required Phase Locked Loop (PLL) identification.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_Active( rcc_PllId_t pllId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    uint32_t           regValue    = 0u;

    if( RCC_PLL_CNT > pllId )
    {
        Rcc_Set_RegBit( rcc_Pll_Config[ pllId ].StateRegId, rcc_Pll_Config[ pllId ].StateMask );

        for( uint32_t iterationCnt = 0u; RCC_PLL_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            regValue = Rcc_Get_RegBit( rcc_Pll_Config[ pllId ].StateRegId, rcc_Pll_Config[ pllId ].RdyFlagMask );

            if( 0u != regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Clock source has not yet been changed, keep return state as error */
                retState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief De-activation of Phase Locked Loop (LSI) block
 *
 * \param pllId [in]: Required Phase Locked Loop (PLL) identification.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_Inactive( rcc_PllId_t pllId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    uint32_t           regValue    = 0u;

    if( RCC_PLL_CNT > pllId )
    {
        Rcc_Reset_RegBit( rcc_Pll_Config[ pllId ].StateRegId, rcc_Pll_Config[ pllId ].StateMask );

        for( uint32_t iterationCnt = 0u; RCC_PLL_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            regValue = Rcc_Get_RegBit( rcc_Pll_Config[ pllId ].StateRegId, rcc_Pll_Config[ pllId ].StateMask );

            if( 0u == regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Clock source has not yet been changed, keep return state as error */
                retState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading status of Phase Locked Loop (PLL) block
 *
 * \param pllId  [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param state [out]: Pointer to store actual PLL state. Must not be RCC_NULL_PTR.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_State( rcc_PllId_t pllId, rcc_FunctionState_t * const state )
{
    rcc_RequestState_t retState       = RCC_REQUEST_ERROR;
    uint32_t           readyRegVal    = 0u;
    uint32_t           pllStateRegVal = 0u;

    if( ( RCC_NULL_PTR != state ) &&
        ( RCC_PLL_CNT   > pllId )    )
    {
        readyRegVal = Rcc_Get_RegBit( rcc_Pll_Config[ pllId ].RdyFlagRegId, rcc_Pll_Config[ pllId ].RdyFlagMask );

        pllStateRegVal = Rcc_Get_RegBit( rcc_Pll_Config[ pllId ].StateRegId, rcc_Pll_Config[ pllId ].StateMask );

        if ( ( 0u != readyRegVal    ) &&
             ( 0u != pllStateRegVal )    )
        {
            *state = RCC_FUNCTION_ACTIVE;
        }
        else
        {
            *state = RCC_FUNCTION_INACTIVE;
        }

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Selection of clock source for Phase Locked Loop's multiplexer
 *
 * \param pllId     [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param clkSource [in]: Phase Locked Loop's clock source ID. Can be one of enumeration:
 *  - \ref RCC_PLL_SRC_NONE : PLL is inactive
 *  - \ref RCC_PLL_SRC_CSI  : PLL will be clocked by CSI oscillator
 *  - \ref RCC_PLL_SRC_HSE  : PLL will be clocked by HSE oscillator
 *  - \ref RCC_PLL_SRC_HSI  : PLL will be clocked by HSI oscillator
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_Source( rcc_PllId_t pllId, rcc_PllClkSrc_t clkSource )
{
    rcc_RequestState_t retState  = RCC_REQUEST_ERROR;
    uint32_t           targetRegVal = 0u;

    if( RCC_PLL_CNT > pllId )
    {
        if( RCC_PLL_SRC_CSI == clkSource )
        {
            targetRegVal = LL_RCC_PLL1SOURCE_CSI;

            retState = Rcc_ClkSrc_Set_CsiActive();
        }
        else if( RCC_PLL_SRC_HSE == clkSource )
        {
            targetRegVal = LL_RCC_PLL1SOURCE_HSE;

            retState = RCC_REQUEST_OK;
        }
        else if( RCC_PLL_SRC_HSI  == clkSource )
        {
            targetRegVal = LL_RCC_PLL1SOURCE_HSI;

            retState = Rcc_ClkSrc_Set_Hsi64Active();
        }
        else
        {
            retState = RCC_REQUEST_ERROR;

            targetRegVal = 0u;
        }

        if( RCC_REQUEST_ERROR != retState )
        {
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].ClkSrcRegId,
                            rcc_Pll_Config[ pllId ].ClkSrcMask,
                            targetRegVal );

            for( uint32_t iterationCnt = 0u; RCC_PLL_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                uint32_t regValue = Rcc_Get_RegVal( rcc_Pll_Config[ pllId ].ClkSrcRegId,
                                                    rcc_Pll_Config[ pllId ].ClkSrcMask );

                regValue = ( regValue & RCC_PLL1CFGR_PLL1SRC ) >> RCC_PLL1CFGR_PLL1SRC_Pos;

                if( regValue == targetRegVal )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    /* Clock source has not yet been changed, keep return state as error */
                    retState = RCC_REQUEST_ERROR;
                }
            }
        }
        else
        {
            /* Incorrect clock source was requested */
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Returns clock source selected by Phase Locked Loop (PLL) multiplexer
 *
 * \param pllId      [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param clkSource [out]: Pointer to store actual clock source of PLL, value from \ref rcc_PllClkSrc_t. Must not be RCC_NULL_PTR.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_Source( rcc_PllId_t pllId, rcc_PllClkSrc_t * const clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_NULL_PTR != clkSource ) &&
        ( RCC_PLL_CNT   > pllId     )    )
    {
        uint32_t regValue = Rcc_Get_RegVal( rcc_Pll_Config[ pllId ].ClkSrcRegId,
                                            rcc_Pll_Config[ pllId ].ClkSrcMask );

        regValue = ( regValue & rcc_Pll_Config[ pllId ].ClkSrcMask ) >> RCC_PLL1CFGR_PLL1SRC_Pos;

        if( LL_RCC_PLL1SOURCE_CSI == regValue )
        {
            *clkSource = RCC_PLL_SRC_CSI;
        }
        else if( LL_RCC_PLL1SOURCE_HSI == regValue )
        {
            *clkSource = RCC_PLL_SRC_HSI;
        }
        else if( LL_RCC_PLL1SOURCE_HSE == regValue )
        {
            *clkSource = RCC_PLL_SRC_HSE;
        }
        else
        {
            *clkSource = RCC_PLL_SRC_NONE;
        }

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Phase Locked Loop (PLL) output P divider configuration.
 *
 * \param pllId   [in]: Required Phase Locked Loop (PLL) identification.
 * \param divider [in]: Required PLL output P divider value.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_OutP( rcc_PllId_t pllId, rcc_PllPDivider_t divider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        uint32_t modulo = divider % rcc_Pll_Config[ pllId ].OutPDivStepsize;

        if( ( rcc_Pll_Config[ pllId ].OutPDivMinValue <= divider ) &&
            ( rcc_Pll_Config[ pllId ].OutPDivMaxValue >= divider ) &&
            ( 0u                                        == modulo  )    )
        {
            uint32_t regValue = divider - RCC_PLL_OUT_DIV_REG_OFFSET;

            /* Bit shift "RCC_PLL1DIVR_PLL1P_Pos" is used for all PLL's.
                                 * At least this ST did not screw up. */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutPConfRegId,
                            rcc_Pll_Config[ pllId ].OutPConfMask,
                            regValue << RCC_PLL1DIVR_PLL1P_Pos );

            /* Activate output P */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutPStateRegId,
                            rcc_Pll_Config[ pllId ].OutPStateMask,
                            1u << RCC_PLL1CFGR_PLL1PEN_Pos );

            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* Incorrect PLL output P divider value */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading of output frequency from main PLL from output P
 *
 * \note This function reads real values from registers and calculate real
 *       frequency.
 *
 * \param pllId   [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param pllClk [out]: Pointer to PLL clock output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutP( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        retState = Rcc_Pll_Get_OutClk( pllId,
                                       rcc_Pll_Config[ pllId ].OutPConfRegId,
                                       rcc_Pll_Config[ pllId ].OutPConfMask,
                                       RCC_PLL1DIVR_PLL1P_Pos,
                                       rcc_Pll_Config[ pllId ].OutPStateRegId,
                                       rcc_Pll_Config[ pllId ].OutPStateMask,
                                       pllClk );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Phase Locked Loop (PLL) output Q divider configuration.
 *
 * \param pllId   [in]: Required Phase Locked Loop (PLL) identification.
 * \param divider [in]: Required PLL output Q divider value.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_OutQ( rcc_PllId_t pllId, rcc_PllQDivider_t divider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        uint32_t modulo = divider % rcc_Pll_Config[ pllId ].OutQDivStepsize;

        if( ( rcc_Pll_Config[ pllId ].OutQDivMinValue <= divider ) &&
            ( rcc_Pll_Config[ pllId ].OutQDivMaxValue >= divider ) &&
            ( 0u                                        == modulo  )    )
        {
            uint32_t regValue = divider - RCC_PLL_OUT_DIV_REG_OFFSET;

            /* Bit shift "RCC_PLL1DIVR_PLL1Q_Pos" is used for all PLL's.
                                 * At least this ST did not screw up. */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutQConfRegId,
                            rcc_Pll_Config[ pllId ].OutQConfMask,
                            regValue << RCC_PLL1DIVR_PLL1Q_Pos );

            /* Activate output Q */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutQStateRegId,
                            rcc_Pll_Config[ pllId ].OutQStateMask,
                            1u << RCC_PLL1CFGR_PLL1QEN_Pos );

            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* Incorrect PLL output Q divider value */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading of output frequency from main PLL from output Q
 *
 * \note This function reads real values from registers and calculate real
 *       frequency.
 *
 * \param pllId   [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param pllClk [out]: Pointer to PLL clock output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutQ( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        retState = Rcc_Pll_Get_OutClk( pllId,
                                       rcc_Pll_Config[ pllId ].OutQConfRegId,
                                       rcc_Pll_Config[ pllId ].OutQConfMask,
                                       RCC_PLL1DIVR_PLL1Q_Pos,
                                       rcc_Pll_Config[ pllId ].OutQStateRegId,
                                       rcc_Pll_Config[ pllId ].OutQStateMask,
                                       pllClk );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Phase Locked Loop (PLL) output R divider configuration.
 *
 * \param pllId   [in]: Required Phase Locked Loop (PLL) identification.
 * \param divider [in]: Required PLL output R divider value.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_OutR( rcc_PllId_t pllId, rcc_PllRDivider_t divider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        uint32_t modulo = divider % rcc_Pll_Config[ pllId ].OutRDivStepsize;

        if( ( rcc_Pll_Config[ pllId ].OutRDivMinValue <= divider ) &&
            ( rcc_Pll_Config[ pllId ].OutRDivMaxValue >= divider ) &&
            ( 0u                                        == modulo  )    )
        {
            uint32_t regValue = divider - RCC_PLL_OUT_DIV_REG_OFFSET;

            /* Bit shift "RCC_PLL1DIVR_PLL1P_Pos" is used for all PLL's.
                                 * At least this ST did not screw up. */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutRConfRegId,
                            rcc_Pll_Config[ pllId ].OutRConfMask,
                            regValue << RCC_PLL1DIVR_PLL1R_Pos );

            /* Activate output R */
            Rcc_Set_RegVal( rcc_Pll_Config[ pllId ].OutRStateRegId,
                            rcc_Pll_Config[ pllId ].OutRStateMask,
                            1u << RCC_PLL1CFGR_PLL1REN_Pos );

            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* Incorrect PLL output R divider value */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Incorrect PLL Id */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading of output frequency from main PLL from output R
 *
 * \note This function reads real values from registers and calculate real
 *       frequency.
 *
 * \param pllId   [in]: PLL identification, value from \ref rcc_PllId_t.
 * \param pllClk [out]: Pointer to PLL clock output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_Clk_OutR( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PLL_CNT > pllId )
    {
        retState = Rcc_Pll_Get_OutClk( pllId,
                                       rcc_Pll_Config[ pllId ].OutRConfRegId,
                                       rcc_Pll_Config[ pllId ].OutRConfMask,
                                       RCC_PLL1DIVR_PLL1R_Pos,
                                       rcc_Pll_Config[ pllId ].OutRStateRegId,
                                       rcc_Pll_Config[ pllId ].OutRStateMask,
                                       pllClk );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*----------------------- Low Speed Clock configuration ----------------------*/

/**
 * \brief Selection of clock source for Real Time Clock (RTC) multiplexer
 *
 * \param clkSource [in]: RTC clock source ID
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Set_RtcClkSource( rcc_Rtc_ClkSource_t clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_RTC_CLK_SOURCE_CNT > clkSource )
    {
        const uint32_t llClkSource = rcc_Pll_RtcClkSrcLut[ clkSource ];

        /* RTCSEL is in the write protected backup domain (RCC_BDCR) */
        retState = Rcc_Reg_Set_BkUpAccess();

        if( RCC_REQUEST_OK == retState )
        {
            LL_RCC_SetRTCClockSource( llClkSource );

            for( uint32_t iterationCnt = 0u; RCC_PLL_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                uint32_t registerValue = LL_RCC_GetRTCClockSource();

                if( registerValue == llClkSource )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    /* Clock source has not yet been changed, keep return state as error */
                    retState = RCC_REQUEST_ERROR;
                }
            }
        }
        else
        {
            /* Backup domain write access not released, keep return state as error */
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
 * \brief Selection of clock source for Real Time Clock (RTC) multiplexer
 *
 * \param clkSource [in]: RTC clock source ID
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Pll_Get_RtcClkSource( rcc_Rtc_ClkSource_t * const clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clkSource )
    {
        const uint32_t llClkSource = LL_RCC_GetRTCClockSource();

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

/**
 * \brief Output frequency of a Phase Locked Loop (PLL) output (P, Q, R).
 *
 * \note A stopped PLL or a disabled output has no clock: frequency 0 Hz and the request
 *       succeeds (AB#2234).
 *
 * \param pllId      [in]: PLL identification, value from \ref rcc_PllId_t (checked by the caller).
 * \param confRegId  [in]: Register of the output divider
 * \param confMask   [in]: Mask of the output divider
 * \param confPos    [in]: Position of the output divider
 * \param stateRegId [in]: Register of the output enable bit
 * \param stateMask  [in]: Output enable bit
 * \param pllClk    [out]: Pointer to PLL clock output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_OutClk( rcc_PllId_t          pllId,
                                              rcc_RegId_t          confRegId,
                                              uint32_t             confMask,
                                              uint32_t             confPos,
                                              rcc_RegId_t          stateRegId,
                                              uint32_t             stateMask,
                                              rcc_FreqHz_t * const pllClk )
{
    rcc_RequestState_t  retState   = RCC_REQUEST_ERROR;
    rcc_FunctionState_t pllState   = RCC_FUNCTION_INACTIVE;
    rcc_FreqHz_t        pllIntFreq = 0u;

    if( RCC_NULL_PTR != pllClk )
    {
        retState = Rcc_Pll_Get_State( pllId, &pllState );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    const uint32_t outState = Rcc_Get_RegBit( stateRegId, stateMask );

    if( RCC_REQUEST_OK != retState )
    {
        retState = RCC_REQUEST_ERROR;
    }
    else if( RCC_FUNCTION_ACTIVE != pllState )
    {
        /* PLL stopped - the output has no clock */
        *pllClk = 0u;
    }
    else if( 0u == outState )
    {
        /* Output disabled - no clock */
        *pllClk = 0u;
    }
    else
    {
        retState = Rcc_Pll_Get_InternalClk( pllId, &pllIntFreq );

        /* Output divider register holds the divider decremented by 1 */
        const uint32_t divReg  = Rcc_Get_RegVal( confRegId, confMask );
        const uint32_t divider = ( ( divReg & confMask ) >> confPos ) + RCC_PLL_OUT_DIV_REG_OFFSET;

        if( RCC_REQUEST_OK == retState )
        {
            *pllClk = ( pllIntFreq / divider );
        }
        else
        {
            *pllClk = 0u;
        }
    }

    return ( retState );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
