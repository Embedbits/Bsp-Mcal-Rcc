/**
 * \author Mr.Nobody
 * \file Rcc.h
 * \ingroup Rcc
 * \brief Reset and Clock Control (RCC) module common functionality
 *
 * \note  Exception of MCAL layering rule: PWR (voltage scaling, UCPD dead
 *        battery, supply validity), FLASH (latency, prefetch) and ICACHE / DCACHE
 *        have no MCAL module. Their configuration is part of the clock configuration
 *        sequence, therefore RCC accesses their LL functions directly
 *        (\ref Rcc_Init, \ref Rcc_Set_PwrRange, \ref Rcc_Set_FlashLatency,
 *        \ref Rcc_Set_FlashPrefetchActive, \ref Rcc_Set_PwrSupplyActive). New accesses
 *        shall be moved into a dedicated MCAL module once it exists. The clock
 *        recovery system (CRS) serves only the HSI48 oscillator and is therefore
 *        a part of the RCC module (\ref Rcc_Set_Hsi48TrimActive).
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc.h"                            /* Self include                   */
#include "Rcc_Pll.h"                        /* PLL config. functionality      */
#include "Rcc_ClkBus.h"                     /* Clock Buses functionality      */
#include "Rcc_ClkMux.h"                     /* Clock MUX functionality        */
#include "Rcc_ClkSrc.h"                     /* Clock source handler include   */
#include "Rcc_ClkOut.h"                     /* Clock output handler include   */
#include "Rcc_Reg.h"                        /* Registers operations include   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Gpio_Port.h"                      /* GPIO module port include       */
#include "Stm32_rcc.h"                      /* RCC RAL functionality          */
#include "Stm32_bus.h"                      /* CLK Buses RAL functionality    */
#include "Stm32_utils.h"                    /* MCU utilities RAL functionality*/
#include "Stm32_icache.h"                   /* Instruction cache functionality*/
#include "Stm32_dcache.h"                   /* Data cache functionality       */
#include "Stm32_crs.h"                      /* Clock recovery system RAL      */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Value of major version of SW module */
#define RCC_MAJOR_VERSION                       ( 1u )
/** Value of minor version of SW module */
#define RCC_MINOR_VERSION                       ( 0u )
/** Value of patch version of SW module */
#define RCC_PATCH_VERSION                       ( 0u )


/* Defines used for FLASH latency according to HCLK Frequency */
#define UTILS_SCALE0_LATENCY0_FREQ     42000000U       /*!< HCLK frequency to set FLASH latency 0 in power scale 0 */
#define UTILS_SCALE0_LATENCY1_FREQ     84000000U       /*!< HCLK frequency to set FLASH latency 1 in power scale 0 */
#define UTILS_SCALE0_LATENCY2_FREQ    126000000U       /*!< HCLK frequency to set FLASH latency 2 in power scale 0 */
#define UTILS_SCALE0_LATENCY3_FREQ    168000000U       /*!< HCLK frequency to set FLASH latency 3 in power scale 0 */
#define UTILS_SCALE0_LATENCY4_FREQ    210000000U       /*!< HCLK frequency to set FLASH latency 4 in power scale 0 */
#define UTILS_SCALE0_LATENCY5_FREQ    250000000U       /*!< HCLK frequency to set FLASH latency 5 in power scale 0 */

#define UTILS_SCALE1_LATENCY0_FREQ     34000000U       /*!< HCLK frequency to set FLASH latency 0 in power scale 1 */
#define UTILS_SCALE1_LATENCY1_FREQ     68000000U       /*!< HCLK frequency to set FLASH latency 1 in power scale 1 */
#define UTILS_SCALE1_LATENCY2_FREQ    102000000U       /*!< HCLK frequency to set FLASH latency 2 in power scale 1 */
#define UTILS_SCALE1_LATENCY3_FREQ    136000000U       /*!< HCLK frequency to set FLASH latency 3 in power scale 1 */
#define UTILS_SCALE1_LATENCY4_FREQ    170000000U       /*!< HCLK frequency to set FLASH latency 4 in power scale 1 */
#define UTILS_SCALE1_LATENCY5_FREQ    200000000U       /*!< HCLK frequency to set FLASH latency 5 in power scale 1 */

#define UTILS_SCALE2_LATENCY0_FREQ     30000000U       /*!< HCLK frequency to set FLASH latency 0 in power scale 2 */
#define UTILS_SCALE2_LATENCY1_FREQ     60000000U       /*!< HCLK frequency to set FLASH latency 1 in power scale 2 */
#define UTILS_SCALE2_LATENCY2_FREQ     90000000U       /*!< HCLK frequency to set FLASH latency 2 in power scale 2 */
#define UTILS_SCALE2_LATENCY3_FREQ    120000000U       /*!< HCLK frequency to set FLASH latency 3 in power scale 2 */
#define UTILS_SCALE2_LATENCY4_FREQ    150000000U       /*!< HCLK frequency to set FLASH latency 4 in power scale 2 */

#define UTILS_SCALE3_LATENCY0_FREQ     20000000U       /*!< HCLK frequency to set FLASH latency 0 in power scale 3 */
#define UTILS_SCALE3_LATENCY1_FREQ     40000000U       /*!< HCLK frequency to set FLASH latency 1 in power scale 3 */
#define UTILS_SCALE3_LATENCY2_FREQ     60000000U       /*!< HCLK frequency to set FLASH latency 2 in power scale 3 */
#define UTILS_SCALE3_LATENCY3_FREQ     80000000U       /*!< HCLK frequency to set FLASH latency 3 in power scale 3 */
#define UTILS_SCALE3_LATENCY4_FREQ    100000000U       /*!< HCLK frequency to set FLASH latency 4 in power scale 3 */

/** Maximal wait time for configuration request confirmation */
#define RCC_TIMEOUT_RAW                         ( 0x84FCB )

/** Default value of HSI trimming */
#define RCC_HSI_DEFAULT_TRIM_VALUE              ( 64u )

/** Threshold frequency of SCLK in Hz, when "boost" mode shall be activated */
#define RCC_PWR_RANGE_THRESHOLD_HZ              ( 80000000u )

/** Threshold frequency of SCLK in Hz, when wait state shall be incremented */
#define RCC_FLASH_WAIT_STATE_THRESHOLD_HZ       ( 16000000u )

/** Flash wait states valid for every SYSCLK frequency and voltage scale (maximum of the recommended wait states),
 *  set before SYSCLK is moved to HSI so the old and the new clock configuration are both served */
#define RCC_FLASH_LATENCY_SWITCH                ( RCC_FLASH_LATENCY_5_WS )

/** ICACHE state returned by LL_ICACHE_IsEnabled() for a disabled cache */
#define RCC_ICACHE_STATE_DISABLED               ( 0u )

/** Flash programming delay (FLASH_ACR.WRHIGHFREQ) for 0 - 1 wait states (RM0481 Table 48) */
#define RCC_FLASH_PROG_DELAY_0_1_WS             ( 0u )

/** Flash programming delay (FLASH_ACR.WRHIGHFREQ) for 2 - 3 wait states (RM0481 Table 48, reset value) */
#define RCC_FLASH_PROG_DELAY_2_3_WS             ( FLASH_ACR_WRHIGHFREQ_0 )

/** Flash programming delay (FLASH_ACR.WRHIGHFREQ) for 4 and more wait states (RM0481 Table 48) */
#define RCC_FLASH_PROG_DELAY_4_5_WS             ( FLASH_ACR_WRHIGHFREQ_1 )

#define RCC_UNSUPPORTED_FUNCTION                ( 0xFF )

/** Mask of all reset source flags in RCC reset status register (RSR) */
#define RCC_RSR_RESET_SRC_MASK                  ( RCC_RSR_PINRSTF  | RCC_RSR_BORRSTF  | RCC_RSR_SFTRSTF | \
                                                  RCC_RSR_IWDGRSTF | RCC_RSR_WWDGRSTF | RCC_RSR_LPWRRSTF )

/** Value of RSR register bits in cleared state */
#define RCC_RSR_BITS_CLEARED                    ( 0u )

#if defined(RCC_BOARD_HSE_TYPE)
/** HSE input type used by \ref Rcc_Get_DefaultConfig - HSE of the board (board define RCC_BOARD_HSE_TYPE,
 *  eg. RCC_HSE_TYPE_CRYSTAL) */
#define RCC_DEFAULT_HSE_TYPE                    ( RCC_BOARD_HSE_TYPE )
#else
/** HSE input type used by \ref Rcc_Get_DefaultConfig - HSE is not started (board without RCC_BOARD_HSE_TYPE) */
#define RCC_DEFAULT_HSE_TYPE                    ( RCC_HSE_TYPE_NONE )
#endif /* RCC_BOARD_HSE_TYPE */

#if defined(RCC_BOARD_HSE_FREQ_HZ)
/** HSE frequency used by \ref Rcc_Get_DefaultConfig - HSE of the board (board define RCC_BOARD_HSE_FREQ_HZ) */
#define RCC_DEFAULT_HSE_FREQ_HZ                 ( RCC_BOARD_HSE_FREQ_HZ )
#else
/** Default HSE frequency used by \ref Rcc_Get_DefaultConfig (ST-LINK MCO of Nucleo boards) */
#define RCC_DEFAULT_HSE_FREQ_HZ                 ( 8000000u )
#endif /* RCC_BOARD_HSE_FREQ_HZ */

#if defined(RCC_BOARD_LSE_TYPE)
/** LSE input type used by \ref Rcc_Get_DefaultConfig - LSE of the board (board define RCC_BOARD_LSE_TYPE,
 *  eg. RCC_LSE_TYPE_CRYSTAL) */
#define RCC_DEFAULT_LSE_TYPE                    ( RCC_BOARD_LSE_TYPE )
#else
/** LSE input type used by \ref Rcc_Get_DefaultConfig - LSE is not started (board without RCC_BOARD_LSE_TYPE) */
#define RCC_DEFAULT_LSE_TYPE                    ( RCC_LSE_TYPE_NONE )
#endif /* RCC_BOARD_LSE_TYPE */

/** Default PLL input divider - HSI 64 MHz (or 32 MHz after reset divider) / 4
 *  gives PLL reference frequency within 1 - 16 MHz input range */
#define RCC_DEFAULT_PLL_M_DIV                   ( 4u )

/** Default PLL multiplier - VCO 320 MHz (160 MHz with 32 MHz HSI) in medium VCO range */
#define RCC_DEFAULT_PLL_N_MULT                  ( 20u )

/** Default PLL output dividers (P, Q, R) */
#define RCC_DEFAULT_PLL_OUT_DIV                 ( 2u )

/** Default SysTick interval in ms */
#define RCC_DEFAULT_SYSTICK_INTERVAL_MS         ( 1u )

/** Default clock output divider (not divided) */
#define RCC_DEFAULT_CLK_OUT_DIV                 ( 1u )

/** System clock after reset - HSI 64 MHz divided by 2 (HSIDIV reset value), updated by \ref Rcc_Init */
#define RCC_SYSCLK_RESET_FREQ_HZ                ( 32000000u )

/** Count of milliseconds in one second */
#define RCC_MS_IN_SECOND                        ( 1000u )

/** Target frequency of the HSI48 oscillator in Hz (clock recovery system) */
#define RCC_HSI48_TARGET_HZ                     ( 48000000u )

/** Frequency of the USB start of frame synchronization signal in Hz */
#define RCC_HSI48_SYNC_USB_SOF_HZ               ( 1000u )

/** Frequency of the LSE synchronization signal in Hz */
#define RCC_HSI48_SYNC_LSE_HZ                   ( 32768u )

/** Minimum SysTick ticks count per interval (reload register value 1) */
#define RCC_SYSTICK_TICKS_MIN                   ( 2u )

/** Maximum SysTick ticks count per interval (24-bit reload register + 1) */
#define RCC_SYSTICK_TICKS_MAX                   ( SysTick_LOAD_RELOAD_Msk + 1u )

/** SysTick reload register holds ticks count decremented by 1 */
#define RCC_SYSTICK_RELOAD_OFFSET               ( 1u )

/** Dividers of the HSI oscillator supported by \ref Rcc_Set_OscDiv */
#define RCC_OSC_DIVIDER_2                   ( 2u )
#define RCC_OSC_DIVIDER_4                   ( 4u )
#define RCC_OSC_DIVIDER_8                   ( 8u )

/* ============================== TYPEDEFS ================================== */

/**
 * \brief Clock tree configuration structure
 */
typedef struct __attribute__((packed))
{
    rcc_BlockList_t BlockId;     /**< Peripheral block ID                    */
    rcc_ClkBusId_t  ClkBusId;    /**< Clock bus ID.                         */
    uint32_t const  StateMask;   /**< Peripheral activation state bit mask.  */
    uint32_t const  LpCtrlMask;  /**< Peripheral Low Power control bit mask. */
    uint32_t const  RstCtrlMask; /**< Peripheral Reset control bit mask.     */
}   rcc_BlockConfigStruct_t;


/**
 * \brief Clock tree configuration structure
 */
typedef struct __attribute__((packed))
{
    rcc_PeriphId_t  PeriphId;    /**< Peripheral ID                         */
    rcc_ClkSrcId_t  ClkSrcId;    /**< Clock source ID.                      */
    rcc_BlockList_t BlockId;     /**< Peripheral block ID                   */
    rcc_ClkMuxId_t  ClkMuxId;    /**< Peripheral ID with clock multiplexer. */
}   rcc_PeriphConfigStruct_t;


/** \brief Peripherals configuration structure */
typedef struct
{
    rcc_ClkBusId_t ClkBusId;    /**< Peripheral interconnection bus ID         */
    rcc_RegId_t    EnableRegId; /**< Peripheral clock enabled register         */
    rcc_RegId_t    SleepRegId;  /**< Peripheral enabled in sleep mode register */
    rcc_RegId_t    ResetRegId;  /**< Reset request register                    */
}   rcc_ClkBusConfigStruct_t;


typedef rcc_RequestState_t (*rcc_ClkSrcCallback_t)( rcc_FreqHz_t * const clkFreq );


typedef struct
{
    rcc_ClkSrcId_t       PeriphClkSrcId; /**< Peripheral clock source ID */
    rcc_ClkSrcCallback_t ClkSrcCallback; /**< Callback function pointer */
}   rcc_ClkSrcConfigStruct_t;


/** Synchronization source of the HSI48 automatic trimming (clock recovery system) */
typedef struct
{
    uint32_t LlSource;  /**< Synchronization source selection (LL_CRS_SYNC_SOURCE_x) */
    uint32_t SyncFreq;  /**< Frequency of the synchronization signal in Hz           */
}   rcc_Hsi48TrimConfigStruct_t;

/* ======================== FORWARD DECLARATIONS ============================ */

static rcc_RequestState_t Rcc_Get_ExpectedSysClkFrequency( rcc_ConfigStruct_t * const clockConfig, rcc_FreqHz_t *sysClk );
static rcc_RequestState_t Rcc_Set_ClkSrcOscActive( rcc_ClkSrcId_t clkSrcId );
static rcc_FunctionState_t Rcc_Get_ClkMuxShared( rcc_PeriphId_t periphId );
static rcc_FunctionState_t Rcc_Get_RtcKernelClkUsed( rcc_PeriphId_t periphId );
static rcc_RequestState_t Rcc_Set_RtcKernelClkState( rcc_FunctionState_t clkState );
static rcc_FunctionState_t Rcc_Get_RtcKernelClkState( void );
static rcc_RequestState_t Rcc_Set_HseCssState( rcc_FunctionState_t cssState, rcc_HseType_t hseType );
static rcc_RequestState_t Rcc_Set_FlashLatencySwitch( void );
static rcc_RequestState_t Rcc_Set_FlashProgDelay( void );
static rcc_RequestState_t Rcc_Set_AhbDivider( rcc_ClkBusDiv_t clkBusDivider );
static rcc_RequestState_t Rcc_Set_FlashLatencyHclk( rcc_FreqHz_t hclkFreq );


static rcc_RequestState_t Rcc_Pll_Get_1_RClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_1_QClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_1_PClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_2_RClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_2_QClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_2_PClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_3_RClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_3_QClk( rcc_FreqHz_t * const clkFreq );
static rcc_RequestState_t Rcc_Pll_Get_3_PClk( rcc_FreqHz_t * const clkFreq );


/* =============================== MACROS =================================== */

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/* --------------------- Multipliers/Dividers arrays -------------------------*/

/* The most disgusting part in whole project. Definition of external variables
 * created by STM!!! Shame on you ST! */
uint32_t      SystemCoreClock    = RCC_SYSCLK_RESET_FREQ_HZ;
const uint8_t AHBPrescTable[16u] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 1U, 2U, 3U, 4U, 6U, 7U, 8U, 9U};
const uint8_t APBPrescTable[8u]  = {0U, 0U, 0U, 0U, 1U, 2U, 3U, 4U};

/* ----------------------- HSI48 trimming sources --------------------------- */

/** \brief Synchronization sources of the HSI48 automatic trimming, indexed by \ref rcc_Hsi48TrimSrc_t */
static const rcc_Hsi48TrimConfigStruct_t rcc_Hsi48TrimLut[ RCC_HSI48_TRIM_SRC_CNT ] =
{
#if defined(USB_DRD_FS)
    [RCC_HSI48_TRIM_SRC_USB_SOF] = { .LlSource = LL_CRS_SYNC_SOURCE_USB    , .SyncFreq = RCC_HSI48_SYNC_USB_SOF_HZ },
#else
    [RCC_HSI48_TRIM_SRC_USB_SOF] = { .LlSource = LL_CRS_SYNC_SOURCE_OTG_FS , .SyncFreq = RCC_HSI48_SYNC_USB_SOF_HZ },
#endif
    [RCC_HSI48_TRIM_SRC_LSE]     = { .LlSource = LL_CRS_SYNC_SOURCE_LSE    , .SyncFreq = RCC_HSI48_SYNC_LSE_HZ     },
};

/* ------------------------- Peripherals arrays ----------------------------- */

/** \brief Configuration array of registers used by peripheral buses */
static const rcc_ClkBusConfigStruct_t  rcc_ClkBusConfigStruct[] =
{
  { .ClkBusId = RCC_CLK_BUS_AHB1  , .EnableRegId = RCC_REG_AHB1ENR , .SleepRegId = RCC_REG_AHB1LPENR , .ResetRegId = RCC_REG_AHB1RSTR  },
  { .ClkBusId = RCC_CLK_BUS_AHB2  , .EnableRegId = RCC_REG_AHB2ENR , .SleepRegId = RCC_REG_AHB2LPENR , .ResetRegId = RCC_REG_AHB2RSTR  },
#if defined(AHB4PERIPH_BASE)
  { .ClkBusId = RCC_CLK_BUS_AHB4  , .EnableRegId = RCC_REG_AHB4ENR , .SleepRegId = RCC_REG_AHB4LPENR , .ResetRegId = RCC_REG_AHB4RSTR  },
#endif
  { .ClkBusId = RCC_CLK_BUS_APB1_1, .EnableRegId = RCC_REG_APB1LENR, .SleepRegId = RCC_REG_APB1LLPENR, .ResetRegId = RCC_REG_APB1LRSTR },
  { .ClkBusId = RCC_CLK_BUS_APB1_2, .EnableRegId = RCC_REG_APB1HENR, .SleepRegId = RCC_REG_APB1HLPENR, .ResetRegId = RCC_REG_APB1HRSTR },
  { .ClkBusId = RCC_CLK_BUS_APB2  , .EnableRegId = RCC_REG_APB2ENR , .SleepRegId = RCC_REG_APB2LPENR , .ResetRegId = RCC_REG_APB2RSTR  },
  { .ClkBusId = RCC_CLK_BUS_APB3  , .EnableRegId = RCC_REG_APB3ENR , .SleepRegId = RCC_REG_APB3LPENR , .ResetRegId = RCC_REG_APB3RSTR  }
};

_Static_assert( (sizeof(rcc_ClkBusConfigStruct) / sizeof(rcc_ClkBusConfigStruct_t)) == RCC_CLK_BUS_CNT, "Rcc: rcc_ClkBusConfigStruct has incorrect size." );


static const rcc_ClkSrcConfigStruct_t rcc_PeriphClkSrcConfig[] =
{
  { .PeriphClkSrcId = RCC_CLK_SRC_SYSCLK   , .ClkSrcCallback = Rcc_ClkBus_Get_SysClk    },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL1RCLK , .ClkSrcCallback = Rcc_Pll_Get_1_RClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL1QCLK , .ClkSrcCallback = Rcc_Pll_Get_1_QClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL1PCLK , .ClkSrcCallback = Rcc_Pll_Get_1_PClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL2RCLK , .ClkSrcCallback = Rcc_Pll_Get_2_RClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL2QCLK , .ClkSrcCallback = Rcc_Pll_Get_2_QClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL2PCLK , .ClkSrcCallback = Rcc_Pll_Get_2_PClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL3RCLK , .ClkSrcCallback = Rcc_Pll_Get_3_RClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL3QCLK , .ClkSrcCallback = Rcc_Pll_Get_3_QClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_PLL3PCLK , .ClkSrcCallback = Rcc_Pll_Get_3_PClk       },
  { .PeriphClkSrcId = RCC_CLK_SRC_AHBCLK   , .ClkSrcCallback = Rcc_ClkBus_Get_AHBClk    },
  { .PeriphClkSrcId = RCC_CLK_SRC_APB1CLK  , .ClkSrcCallback = Rcc_ClkBus_Get_APB1Clk   },
  { .PeriphClkSrcId = RCC_CLK_SRC_APB2CLK  , .ClkSrcCallback = Rcc_ClkBus_Get_APB2Clk   },
  { .PeriphClkSrcId = RCC_CLK_SRC_APB3CLK  , .ClkSrcCallback = Rcc_ClkBus_Get_APB3Clk   },
  { .PeriphClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .ClkSrcCallback = Rcc_ClkBus_Get_APB1TimClk },
  { .PeriphClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .ClkSrcCallback = Rcc_ClkBus_Get_APB2TimClk },
  { .PeriphClkSrcId = RCC_CLK_SRC_HSI64CLK , .ClkSrcCallback = Rcc_ClkSrc_Get_Hsi64Clk  },
  { .PeriphClkSrcId = RCC_CLK_SRC_CSI4CLK  , .ClkSrcCallback = Rcc_ClkSrc_Get_CsiClk    },
  { .PeriphClkSrcId = RCC_CLK_SRC_HSI48CLK , .ClkSrcCallback = Rcc_ClkSrc_Get_Hsi48Clk  },
  { .PeriphClkSrcId = RCC_CLK_SRC_HSECLK   , .ClkSrcCallback = Rcc_ClkSrc_Get_HseClk    },
  { .PeriphClkSrcId = RCC_CLK_SRC_LSICLK   , .ClkSrcCallback = Rcc_ClkSrc_Get_LsiClk    },
  { .PeriphClkSrcId = RCC_CLK_SRC_LSECLK   , .ClkSrcCallback = Rcc_ClkSrc_Get_LseClk    },
};

_Static_assert( (sizeof(rcc_PeriphClkSrcConfig) / sizeof(rcc_ClkSrcConfigStruct_t)) == RCC_CLK_SRC_CNT, "Rcc: rcc_PeriphClkSrcConfig has incorrect size." );


/** \brief Configuration array of MCU peripherals. */
static const rcc_PeriphConfigStruct_t   rcc_ConfigStruct[] =
{
  { .PeriphId = RCC_PERIPH_FLASH             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_FLASH    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
  { .PeriphId = RCC_PERIPH_SBS               , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_SBS      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },

  { .PeriphId = RCC_PERIPH_SYSTICK_HCLK_DIV8 , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SYSTICK  , .ClkMuxId = RCC_CLK_MUX_SYSTICK_HCLK_DIV8 },
  { .PeriphId = RCC_PERIPH_SYSTICK_LSI       , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_SYSTICK  , .ClkMuxId = RCC_CLK_MUX_SYSTICK_LSI       },
  { .PeriphId = RCC_PERIPH_SYSTICK_LSE       , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_SYSTICK  , .ClkMuxId = RCC_CLK_MUX_SYSTICK_LSE       },

  { .PeriphId = RCC_PERIPH_IWDG              , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_IWDG     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },

  { .PeriphId = RCC_PERIPH_RTC_HSE_DIV32     , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_RTC_HSE_DIV32     },
  { .PeriphId = RCC_PERIPH_RTC_LSE           , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_RTC_LSE           },
  { .PeriphId = RCC_PERIPH_RTC_LSI           , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_RTC_LSI           },
  { .PeriphId = RCC_PERIPH_RTC_APB           , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },

  { .PeriphId = RCC_PERIPH_CRS               , .ClkSrcId = RCC_CLK_SRC_APB2CLK , .BlockId = RCC_BLOCK_CRS      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },

  { .PeriphId = RCC_PERIPH_LPCLK_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_LPCLK_HSI         },
  { .PeriphId = RCC_PERIPH_LPCLK_HSE         , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_LPCLK_HSE         },
  { .PeriphId = RCC_PERIPH_LPCLK_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_RTC      , .ClkMuxId = RCC_CLK_MUX_LPCLK_CSI         },

#if defined(DTS)
  { .PeriphId = RCC_PERIPH_DTS               , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_DTS      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* DTS */

#if defined(DCACHE1)
  { .PeriphId = RCC_PERIPH_DCACHE1           , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_DCACHE1  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* DCACHE1 */

  { .PeriphId = RCC_PERIPH_RAMCFG            , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_RAMCFG   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },

#if defined(RAMCFG_BKPRAM)
  { .PeriphId = RCC_PERIPH_BKPSRAM           , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_BKPSRAM  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_BKPRAM */

#if defined(RAMCFG_SRAM1)
  { .PeriphId = RCC_PERIPH_SRAM1             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SRAM1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_SRAM1 */
#if defined(RAMCFG_SRAM2)
  { .PeriphId = RCC_PERIPH_SRAM2             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SRAM2    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_SRAM2 */
#if defined(RAMCFG_SRAM3)
  { .PeriphId = RCC_PERIPH_SRAM3             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SRAM3    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_SRAM3 */
#if defined(RAMCFG_SRAM4)
  { .PeriphId = RCC_PERIPH_SRAM4             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SRAM4    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_SRAM4 */
#if defined(RAMCFG_SRAM5)
  { .PeriphId = RCC_PERIPH_SRAM5             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SRAM5    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* RAMCFG_SRAM5 */

#if defined(GPDMA1)
  { .PeriphId = RCC_PERIPH_GPDMA1            , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPDMA1   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPDMA1 */
#if defined(GPDMA2)
  { .PeriphId = RCC_PERIPH_GPDMA2            , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPDMA2   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPDMA2 */

#if defined(WWDG)
  { .PeriphId = RCC_PERIPH_WWDG              , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_WWDG     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* WWDG */

#if defined(GPIOA)
  { .PeriphId = RCC_PERIPH_GPIOA             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOA    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOA */
#if defined(GPIOB)
  { .PeriphId = RCC_PERIPH_GPIOB             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOB    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOB */
#if defined(GPIOC)
  { .PeriphId = RCC_PERIPH_GPIOC             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOC    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOC */
#if defined(GPIOD)
  { .PeriphId = RCC_PERIPH_GPIOD             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOD    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOD */
#if defined(GPIOE)
  { .PeriphId = RCC_PERIPH_GPIOE             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOE    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOE */
#if defined(GPIOF)
  { .PeriphId = RCC_PERIPH_GPIOF             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOF    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOF */
#if defined(GPIOG)
  { .PeriphId = RCC_PERIPH_GPIOG             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOG    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOG */
#if defined(GPIOH)
  { .PeriphId = RCC_PERIPH_GPIOH             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOH    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOG */
#if defined(GPIOI)
  { .PeriphId = RCC_PERIPH_GPIOI             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOI    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOG */
#if defined(GPIOJ)
  { .PeriphId = RCC_PERIPH_GPIOJ             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOJ    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOG */
#if defined(GPIOK)
  { .PeriphId = RCC_PERIPH_GPIOK             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GPIOK    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GPIOG */

  /*--------------------------------- Timers ---------------------------------*/

#if defined(TIM1)
  { .PeriphId = RCC_PERIPH_TIM1              , .ClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .BlockId = RCC_BLOCK_TIM1     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM1 */
#if defined(TIM2)
  { .PeriphId = RCC_PERIPH_TIM2              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM2     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM2 */
#if defined(TIM3)
  { .PeriphId = RCC_PERIPH_TIM3              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM3     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM3 */
#if defined(TIM4)
  { .PeriphId = RCC_PERIPH_TIM4              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM4     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM4 */
#if defined(TIM5)
  { .PeriphId = RCC_PERIPH_TIM5              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM5     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM5 */
#if defined(TIM6)
  { .PeriphId = RCC_PERIPH_TIM6              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM6     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM6 */
#if defined(TIM7)
  { .PeriphId = RCC_PERIPH_TIM7              , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM7     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM7 */
#if defined(TIM8)
  { .PeriphId = RCC_PERIPH_TIM8              , .ClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .BlockId = RCC_BLOCK_TIM8     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM8 */
#if defined(TIM12)
  { .PeriphId = RCC_PERIPH_TIM12             , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM12    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM12 */
#if defined(TIM13)
  { .PeriphId = RCC_PERIPH_TIM13             , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM13    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM13 */
#if defined(TIM14)
  { .PeriphId = RCC_PERIPH_TIM14             , .ClkSrcId = RCC_CLK_SRC_APB1TIMCLK, .BlockId = RCC_BLOCK_TIM14    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM14 */
#if defined(TIM15)
  { .PeriphId = RCC_PERIPH_TIM15             , .ClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .BlockId = RCC_BLOCK_TIM15    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM15 */
#if defined(TIM16)
  { .PeriphId = RCC_PERIPH_TIM16             , .ClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .BlockId = RCC_BLOCK_TIM16    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM16 */
#if defined(TIM17)
  { .PeriphId = RCC_PERIPH_TIM17             , .ClkSrcId = RCC_CLK_SRC_APB2TIMCLK, .BlockId = RCC_BLOCK_TIM17    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* TIM17 */


#if defined(LPTIM1)
  { .PeriphId = RCC_PERIPH_LPTIM1_PCLK3      , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_PCLK3      },
  { .PeriphId = RCC_PERIPH_LPTIM1_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_PLL2P      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_LPTIM1_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_PLL3R      },
#endif
  { .PeriphId = RCC_PERIPH_LPTIM1_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM1_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM1_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM1   , .ClkMuxId = RCC_CLK_MUX_LPTIM1_LPCLK      },
#endif /* LPTIM1 */
#if defined(LPTIM2)
  { .PeriphId = RCC_PERIPH_LPTIM2_PCLK1      , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_PCLK1      },
  { .PeriphId = RCC_PERIPH_LPTIM2_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_PLL2P      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_LPTIM2_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_PLL3R      },
#endif
  { .PeriphId = RCC_PERIPH_LPTIM2_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM2_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM2_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM2   , .ClkMuxId = RCC_CLK_MUX_LPTIM2_LPCLK      },
#endif /* LPTIM2 */
#if defined(LPTIM3)
  { .PeriphId = RCC_PERIPH_LPTIM3_PCLK3      , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_PCLK3      },
  { .PeriphId = RCC_PERIPH_LPTIM3_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_PLL2P      },
  { .PeriphId = RCC_PERIPH_LPTIM3_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_PLL3R      },
  { .PeriphId = RCC_PERIPH_LPTIM3_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM3_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM3_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM3   , .ClkMuxId = RCC_CLK_MUX_LPTIM3_LPCLK      },
#endif /* LPTIM3 */
#if defined(LPTIM4)
  { .PeriphId = RCC_PERIPH_LPTIM4_PCLK3      , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_PCLK3      },
  { .PeriphId = RCC_PERIPH_LPTIM4_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_PLL2P      },
  { .PeriphId = RCC_PERIPH_LPTIM4_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_PLL3R      },
  { .PeriphId = RCC_PERIPH_LPTIM4_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM4_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM4_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM4   , .ClkMuxId = RCC_CLK_MUX_LPTIM4_LPCLK      },
#endif /* LPTIM4 */
#if defined(LPTIM5)
  { .PeriphId = RCC_PERIPH_LPTIM5_PCLK3      , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_PCLK3      },
  { .PeriphId = RCC_PERIPH_LPTIM5_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_PLL2P      },
  { .PeriphId = RCC_PERIPH_LPTIM5_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_PLL3R      },
  { .PeriphId = RCC_PERIPH_LPTIM5_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM5_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM5_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM5   , .ClkMuxId = RCC_CLK_MUX_LPTIM5_LPCLK      },
#endif /* LPTIM5 */
#if defined(LPTIM6)
  { .PeriphId = RCC_PERIPH_LPTIM6_PCLK3      , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_PCLK3      },
  { .PeriphId = RCC_PERIPH_LPTIM6_PLL2P      , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_PLL2P      },
  { .PeriphId = RCC_PERIPH_LPTIM6_PLL3R      , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_PLL3R      },
  { .PeriphId = RCC_PERIPH_LPTIM6_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_LSE        },
  { .PeriphId = RCC_PERIPH_LPTIM6_LSI        , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_LSI        },
  { .PeriphId = RCC_PERIPH_LPTIM6_LPCLK      , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_LPTIM6   , .ClkMuxId = RCC_CLK_MUX_LPTIM6_LPCLK      },
#endif /* LPTIM6 */

  /*------------------------------ Connectivity ------------------------------*/

#if defined(SPI1)
  { .PeriphId = RCC_PERIPH_SPI1_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SPI1     , .ClkMuxId = RCC_CLK_MUX_SPI1_PLL1Q        },
  { .PeriphId = RCC_PERIPH_SPI1_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_SPI1     , .ClkMuxId = RCC_CLK_MUX_SPI1_PLL2P        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_SPI1_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_SPI1     , .ClkMuxId = RCC_CLK_MUX_SPI1_PLL3P        },
#endif
  { .PeriphId = RCC_PERIPH_SPI1_PIN          , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI1     , .ClkMuxId = RCC_CLK_MUX_SPI1_PIN          },
  { .PeriphId = RCC_PERIPH_SPI1_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI1     , .ClkMuxId = RCC_CLK_MUX_SPI1_LPCLK        },
#endif /* SPI1 */
#if defined(SPI2)
  { .PeriphId = RCC_PERIPH_SPI2_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SPI2     , .ClkMuxId = RCC_CLK_MUX_SPI2_PLL1Q        },
  { .PeriphId = RCC_PERIPH_SPI2_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_SPI2     , .ClkMuxId = RCC_CLK_MUX_SPI2_PLL2P        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_SPI2_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_SPI2     , .ClkMuxId = RCC_CLK_MUX_SPI2_PLL3P        },
#endif
  { .PeriphId = RCC_PERIPH_SPI2_PIN          , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI2     , .ClkMuxId = RCC_CLK_MUX_SPI2_PIN          },
  { .PeriphId = RCC_PERIPH_SPI2_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI2     , .ClkMuxId = RCC_CLK_MUX_SPI2_LPCLK        },
#endif /* SPI2 */
#if defined(SPI3)
  { .PeriphId = RCC_PERIPH_SPI3_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SPI3     , .ClkMuxId = RCC_CLK_MUX_SPI3_PLL1Q        },
  { .PeriphId = RCC_PERIPH_SPI3_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_SPI3     , .ClkMuxId = RCC_CLK_MUX_SPI3_PLL2P        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_SPI3_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_SPI3     , .ClkMuxId = RCC_CLK_MUX_SPI3_PLL3P        },
#endif
  { .PeriphId = RCC_PERIPH_SPI3_PIN          , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI3     , .ClkMuxId = RCC_CLK_MUX_SPI3_PIN          },
  { .PeriphId = RCC_PERIPH_SPI3_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SPI3     , .ClkMuxId = RCC_CLK_MUX_SPI3_LPCLK        },
#endif /* SPI3 */
#if defined(SPI4)
  { .PeriphId = RCC_PERIPH_SPI4_PCLK2        , .ClkSrcId = RCC_CLK_SRC_APB2CLK , .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_PCLK2        },
  { .PeriphId = RCC_PERIPH_SPI4_PLL2Q        , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_PLL2Q        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_SPI4_PLL3Q        , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_PLL3Q        },
#endif
  { .PeriphId = RCC_PERIPH_SPI4_HSI64        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_HSI64        },
  { .PeriphId = RCC_PERIPH_SPI4_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_CSI          },
  { .PeriphId = RCC_PERIPH_SPI4_HSE          , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_SPI4     , .ClkMuxId = RCC_CLK_MUX_SPI4_HSE          },
#endif /* SPI4 */
#if defined(SPI5)
  { .PeriphId = RCC_PERIPH_SPI5_PCLK3        , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_PCLK3        },
  { .PeriphId = RCC_PERIPH_SPI5_PLL2Q        , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_PLL2Q        },
  { .PeriphId = RCC_PERIPH_SPI5_PLL3Q        , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_PLL3Q        },
  { .PeriphId = RCC_PERIPH_SPI5_HSI64        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_HSI64        },
  { .PeriphId = RCC_PERIPH_SPI5_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_CSI          },
  { .PeriphId = RCC_PERIPH_SPI5_HSE          , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_SPI5     , .ClkMuxId = RCC_CLK_MUX_SPI5_HSE          },
#endif /* SPI5 */
#if defined(SPI6)
  { .PeriphId = RCC_PERIPH_SPI6_PCLK2        , .ClkSrcId = RCC_CLK_SRC_APB2CLK , .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_PCLK2        },
  { .PeriphId = RCC_PERIPH_SPI6_PLL2Q        , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_PLL2Q        },
  { .PeriphId = RCC_PERIPH_SPI6_PLL3Q        , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_PLL3Q        },
  { .PeriphId = RCC_PERIPH_SPI6_HSI64        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_HSI64        },
  { .PeriphId = RCC_PERIPH_SPI6_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_CSI          },
  { .PeriphId = RCC_PERIPH_SPI6_HSE          , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_SPI6     , .ClkMuxId = RCC_CLK_MUX_SPI6_HSE          },
#endif /* SPI6 */


#if defined(I2C1)
  { .PeriphId = RCC_PERIPH_I2C1_PCLK1        , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_I2C1     , .ClkMuxId = RCC_CLK_MUX_I2C1_PCLK1        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_I2C1_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I2C1     , .ClkMuxId = RCC_CLK_MUX_I2C1_PLL3R        },
#else
  { .PeriphId = RCC_PERIPH_I2C1_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_I2C1     , .ClkMuxId = RCC_CLK_MUX_I2C1_PLL2R        },
#endif
  { .PeriphId = RCC_PERIPH_I2C1_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I2C1     , .ClkMuxId = RCC_CLK_MUX_I2C1_HSI64        },
  { .PeriphId = RCC_PERIPH_I2C1_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_I2C1     , .ClkMuxId = RCC_CLK_MUX_I2C1_CSI          },
#endif /* I2C1 */
#if defined(I2C2)
  { .PeriphId = RCC_PERIPH_I2C2_PCLK1        , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_I2C2     , .ClkMuxId = RCC_CLK_MUX_I2C2_PCLK1        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_I2C2_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I2C2     , .ClkMuxId = RCC_CLK_MUX_I2C2_PLL3R        },
#else
  { .PeriphId = RCC_PERIPH_I2C2_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_I2C2     , .ClkMuxId = RCC_CLK_MUX_I2C2_PLL2R        },
#endif
  { .PeriphId = RCC_PERIPH_I2C2_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I2C2     , .ClkMuxId = RCC_CLK_MUX_I2C2_HSI64        },
  { .PeriphId = RCC_PERIPH_I2C2_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_I2C2     , .ClkMuxId = RCC_CLK_MUX_I2C2_CSI          },
#endif /* I2C2 */
#if defined(I2C3)
  { .PeriphId = RCC_PERIPH_I2C3_PCLK3        , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_I2C3     , .ClkMuxId = RCC_CLK_MUX_I2C3_PCLK3        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_I2C3_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I2C3     , .ClkMuxId = RCC_CLK_MUX_I2C3_PLL3R        },
#else
  { .PeriphId = RCC_PERIPH_I2C3_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_I2C3     , .ClkMuxId = RCC_CLK_MUX_I2C3_PLL2R        },
#endif
  { .PeriphId = RCC_PERIPH_I2C3_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I2C3     , .ClkMuxId = RCC_CLK_MUX_I2C3_HSI64        },
  { .PeriphId = RCC_PERIPH_I2C3_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_I2C3     , .ClkMuxId = RCC_CLK_MUX_I2C3_CSI          },
#endif /* I2C3 */
#if defined(I2C4)
  { .PeriphId = RCC_PERIPH_I2C4_PCLK3        , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_I2C4     , .ClkMuxId = RCC_CLK_MUX_I2C4_PCLK3        },
  { .PeriphId = RCC_PERIPH_I2C4_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I2C4     , .ClkMuxId = RCC_CLK_MUX_I2C4_PLL3R        },
  { .PeriphId = RCC_PERIPH_I2C4_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I2C4     , .ClkMuxId = RCC_CLK_MUX_I2C4_HSI64        },
  { .PeriphId = RCC_PERIPH_I2C4_CSI          , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_I2C4     , .ClkMuxId = RCC_CLK_MUX_I2C4_CSI          },
#endif /* I2C4 */

#if defined(I3C1)
  { .PeriphId = RCC_PERIPH_I3C1_PCLK1        , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_I3C1     , .ClkMuxId = RCC_CLK_MUX_I3C1_PCLK1        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_I3C1_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I3C1     , .ClkMuxId = RCC_CLK_MUX_I3C1_PLL3R        },
#else
  { .PeriphId = RCC_PERIPH_I3C1_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_I3C1     , .ClkMuxId = RCC_CLK_MUX_I3C1_PLL2R        },
#endif
  { .PeriphId = RCC_PERIPH_I3C1_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I3C1     , .ClkMuxId = RCC_CLK_MUX_I3C1_HSI64        },
#endif /* I3C1 */
#if defined(I3C2)
  { .PeriphId = RCC_PERIPH_I3C2_PCLK3        , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_I3C2     , .ClkMuxId = RCC_CLK_MUX_I3C2_PCLK3        },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_I3C2_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_I3C2     , .ClkMuxId = RCC_CLK_MUX_I3C2_PLL3R        },
#else
  { .PeriphId = RCC_PERIPH_I3C2_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_I3C2     , .ClkMuxId = RCC_CLK_MUX_I3C2_PLL2R        },
#endif
  { .PeriphId = RCC_PERIPH_I3C2_HSI          , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_I3C2     , .ClkMuxId = RCC_CLK_MUX_I3C2_HSI64        },
#endif /* I3C2 */


#if defined(USART1)
  { .PeriphId = RCC_PERIPH_USART1_PCLK2      , .ClkSrcId = RCC_CLK_SRC_APB2CLK , .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_PCLK2      },
  { .PeriphId = RCC_PERIPH_USART1_PLL2Q      , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_PLL2Q      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART1_PLL3Q      , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_PLL3Q      },
#endif
  { .PeriphId = RCC_PERIPH_USART1_HSI        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_HSI        },
  { .PeriphId = RCC_PERIPH_USART1_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_LSE        },
  { .PeriphId = RCC_PERIPH_USART1_CSI        , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART1   , .ClkMuxId = RCC_CLK_MUX_USART1_CSI        },
#endif /* USART1 */
#if defined(USART2)
  { .PeriphId = RCC_PERIPH_USART2_PCLK1      , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_PCLK1      },
  { .PeriphId = RCC_PERIPH_USART2_PLL2Q      , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_PLL2Q      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART2_PLL3Q      , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_PLL3Q      },
#endif
  { .PeriphId = RCC_PERIPH_USART2_HSI        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_HSI        },
  { .PeriphId = RCC_PERIPH_USART2_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_LSE        },
  { .PeriphId = RCC_PERIPH_USART2_CSI        , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART2   , .ClkMuxId = RCC_CLK_MUX_USART2_CSI        },
#endif /* USART2 */
#if defined(USART3)
  { .PeriphId = RCC_PERIPH_USART3_PCLK1      , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_PCLK1      },
  { .PeriphId = RCC_PERIPH_USART3_PLL2Q      , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_PLL2Q      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART3_PLL3Q      , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_PLL3Q      },
#endif
  { .PeriphId = RCC_PERIPH_USART3_HSI        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_HSI        },
  { .PeriphId = RCC_PERIPH_USART3_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_LSE        },
  { .PeriphId = RCC_PERIPH_USART3_CSI        , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART3   , .ClkMuxId = RCC_CLK_MUX_USART3_CSI        },
#endif /* USART3 */
#if defined(USART6)
  { .PeriphId = RCC_PERIPH_USART6_PCLK1      , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_PCLK1      },
  { .PeriphId = RCC_PERIPH_USART6_PLL2Q      , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_PLL2Q      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART6_PLL3Q      , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_PLL3Q      },
#endif
  { .PeriphId = RCC_PERIPH_USART6_HSI        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_HSI        },
  { .PeriphId = RCC_PERIPH_USART6_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_LSE        },
  { .PeriphId = RCC_PERIPH_USART6_CSI        , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART6   , .ClkMuxId = RCC_CLK_MUX_USART6_CSI        },
#endif /* USART6 */
#if defined(USART10)
  { .PeriphId = RCC_PERIPH_USART10_PCLK1     , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_PCLK1     },
  { .PeriphId = RCC_PERIPH_USART10_PLL2Q     , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_PLL2Q     },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART10_PLL3Q     , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_PLL3Q     },
#endif
  { .PeriphId = RCC_PERIPH_USART10_HSI       , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_HSI       },
  { .PeriphId = RCC_PERIPH_USART10_LSE       , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_LSE       },
  { .PeriphId = RCC_PERIPH_USART10_CSI       , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART10  , .ClkMuxId = RCC_CLK_MUX_USART10_CSI       },
#endif /* USART10 */
#if defined(USART11)
  { .PeriphId = RCC_PERIPH_USART11_PCLK1     , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_PCLK1     },
  { .PeriphId = RCC_PERIPH_USART11_PLL2Q     , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_PLL2Q     },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USART11_PLL3Q     , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_PLL3Q     },
#endif
  { .PeriphId = RCC_PERIPH_USART11_HSI       , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_HSI       },
  { .PeriphId = RCC_PERIPH_USART11_LSE       , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_LSE       },
  { .PeriphId = RCC_PERIPH_USART11_CSI       , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_USART11  , .ClkMuxId = RCC_CLK_MUX_USART11_CSI       },
#endif /* USART11 */

#if defined(UART4)
  { .PeriphId = RCC_PERIPH_UART4_PCLK1       , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_PCLK1       },
  { .PeriphId = RCC_PERIPH_UART4_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_PLL2Q       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART4_PLL3Q       , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_PLL3Q       },
#endif
  { .PeriphId = RCC_PERIPH_UART4_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_HSI         },
  { .PeriphId = RCC_PERIPH_UART4_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_LSE         },
  { .PeriphId = RCC_PERIPH_UART4_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART4    , .ClkMuxId = RCC_CLK_MUX_UART4_CSI         },
#endif /* UART4 */
#if defined(UART5)
  { .PeriphId = RCC_PERIPH_UART5_PCLK1       , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_PCLK1       },
  { .PeriphId = RCC_PERIPH_UART5_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_PLL2Q       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART5_PLL3Q       , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_PLL3Q       },
#endif
  { .PeriphId = RCC_PERIPH_UART5_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_HSI         },
  { .PeriphId = RCC_PERIPH_UART5_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_LSE         },
  { .PeriphId = RCC_PERIPH_UART5_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART5    , .ClkMuxId = RCC_CLK_MUX_UART5_CSI         },
#endif /* USART5 */
#if defined(UART7)
  { .PeriphId = RCC_PERIPH_UART7_PCLK1       , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_PCLK1       },
  { .PeriphId = RCC_PERIPH_UART7_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_PLL2Q       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART7_PLL3Q       , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_PLL3Q       },
#endif
  { .PeriphId = RCC_PERIPH_UART7_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_HSI         },
  { .PeriphId = RCC_PERIPH_UART7_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_LSE         },
  { .PeriphId = RCC_PERIPH_UART7_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART7    , .ClkMuxId = RCC_CLK_MUX_UART7_CSI         },
#endif /* UART7 */
#if defined(UART8)
  { .PeriphId = RCC_PERIPH_UART8_PCLK1       , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_PCLK1       },
  { .PeriphId = RCC_PERIPH_UART8_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_PLL2Q       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART8_PLL3Q       , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_PLL3Q       },
#endif
  { .PeriphId = RCC_PERIPH_UART8_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_HSI         },
  { .PeriphId = RCC_PERIPH_UART8_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_LSE         },
  { .PeriphId = RCC_PERIPH_UART8_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART8    , .ClkMuxId = RCC_CLK_MUX_UART8_CSI         },
#endif /* UART8 */
#if defined(UART9)
  { .PeriphId = RCC_PERIPH_UART9_PCLK1       , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_PCLK1       },
  { .PeriphId = RCC_PERIPH_UART9_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_PLL2Q       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART9_PLL3Q       , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_PLL3Q       },
#endif
  { .PeriphId = RCC_PERIPH_UART9_HSI         , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_HSI         },
  { .PeriphId = RCC_PERIPH_UART9_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_LSE         },
  { .PeriphId = RCC_PERIPH_UART9_CSI         , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART9    , .ClkMuxId = RCC_CLK_MUX_UART9_CSI         },
#endif /* UART9 */
#if defined(UART12)
  { .PeriphId = RCC_PERIPH_UART12_PCLK1      , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_PCLK1      },
  { .PeriphId = RCC_PERIPH_UART12_PLL2Q      , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_PLL2Q      },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_UART12_PLL3Q      , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_PLL3Q      },
#endif
  { .PeriphId = RCC_PERIPH_UART12_HSI        , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_HSI        },
  { .PeriphId = RCC_PERIPH_UART12_LSE        , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_LSE        },
  { .PeriphId = RCC_PERIPH_UART12_CSI        , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_UART12   , .ClkMuxId = RCC_CLK_MUX_UART12_CSI        },
#endif /* UART12 */

#if defined(LPUART1)
  { .PeriphId = RCC_PERIPH_LPUART1_PCLK3     , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_PCLK3     },
  { .PeriphId = RCC_PERIPH_LPUART1_PLL2Q     , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_PLL2Q     },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_LPUART1_PLL3Q     , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_PLL3Q     },
#endif
  { .PeriphId = RCC_PERIPH_LPUART1_HSI       , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_HSI       },
  { .PeriphId = RCC_PERIPH_LPUART1_LSE       , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_LSE       },
  { .PeriphId = RCC_PERIPH_LPUART1_CSI       , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_LPUART1  , .ClkMuxId = RCC_CLK_MUX_LPUART1_CSI       },
#endif /* LPUART1 */

#if defined(FDCAN1)
  { .PeriphId = RCC_PERIPH_FDCAN_PLL1Q       , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_FDCAN    , .ClkMuxId = RCC_CLK_MUX_FDCAN_PLL1Q       },
  { .PeriphId = RCC_PERIPH_FDCAN_PLL2Q       , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_FDCAN    , .ClkMuxId = RCC_CLK_MUX_FDCAN_PLL2Q       },
  { .PeriphId = RCC_PERIPH_FDCAN_HSE         , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_FDCAN    , .ClkMuxId = RCC_CLK_MUX_FDCAN_HSE         },
#endif /* FDCAN1 */

#if defined(SDMMC1)
  { .PeriphId = RCC_PERIPH_SDMMC1_PLL1Q      , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SDMMC1   , .ClkMuxId = RCC_CLK_MUX_SDMMC1_PLL1Q      },
  { .PeriphId = RCC_PERIPH_SDMMC1_PLL2R      , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_SDMMC1   , .ClkMuxId = RCC_CLK_MUX_SDMMC1_PLL2R      },
#endif /* SDMMC1 */
#if defined(SDMMC2)
  { .PeriphId = RCC_PERIPH_SDMMC2_PLL1Q      , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SDMMC2   , .ClkMuxId = RCC_CLK_MUX_SDMMC2_PLL1Q      },
  { .PeriphId = RCC_PERIPH_SDMMC2_PLL2R      , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_SDMMC2   , .ClkMuxId = RCC_CLK_MUX_SDMMC2_PLL2R      },
#endif /* SDMMC2 */

#if defined(FMC_BANK1)
  { .PeriphId = RCC_PERIPH_FMC               , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_FMC      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* FMC_BANK1 */

#if defined(OCTOSPI1)
  { .PeriphId = RCC_PERIPH_OCTOSPI1_HCLK     , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_OCTOSPI1 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI1_HCLK     },
  { .PeriphId = RCC_PERIPH_OCTOSPI1_PLL1Q    , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_OCTOSPI1 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI1_PLL1Q    },
  { .PeriphId = RCC_PERIPH_OCTOSPI1_PLL2R    , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_OCTOSPI1 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI1_PLL2R    },
  { .PeriphId = RCC_PERIPH_OCTOSPI1_LPCLK    , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_OCTOSPI1 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI1_LPCLK    },
#endif /* OCTOSPI1 */
#if defined(OCTOSPI2)
  { .PeriphId = RCC_PERIPH_OCTOSPI2_HCLK     , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_OCTOSPI2 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI2_HCLK     },
  { .PeriphId = RCC_PERIPH_OCTOSPI2_PLL1Q    , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_OCTOSPI2 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI2_PLL1Q    },
  { .PeriphId = RCC_PERIPH_OCTOSPI2_PLL2R    , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_OCTOSPI2 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI2_PLL2R    },
  { .PeriphId = RCC_PERIPH_OCTOSPI2_LPCLK    , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_OCTOSPI2 , .ClkMuxId = RCC_CLK_MUX_OCTOSPI2_LPCLK    },
#endif /* OCTOSPI2 */
#if defined(OCTOSPIM)
  { .PeriphId = RCC_PERIPH_OCTOSPIM          , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_OCTOSPIM , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* OCTOSPIM */

#if defined(USB_DRD_FS)
  { .PeriphId = RCC_PERIPH_USB_PLL1Q         , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_USB      , .ClkMuxId = RCC_CLK_MUX_USB_PLL1Q         },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_USB_PLL3Q         , .ClkSrcId = RCC_CLK_SRC_PLL3QCLK, .BlockId = RCC_BLOCK_USB      , .ClkMuxId = RCC_CLK_MUX_USB_PLL3Q         },
#else
  { .PeriphId = RCC_PERIPH_USB_PLL2Q         , .ClkSrcId = RCC_CLK_SRC_PLL2QCLK, .BlockId = RCC_BLOCK_USB      , .ClkMuxId = RCC_CLK_MUX_USB_PLL2Q         },
#endif
  { .PeriphId = RCC_PERIPH_USB_HSI48         , .ClkSrcId = RCC_CLK_SRC_HSI48CLK, .BlockId = RCC_BLOCK_USB      , .ClkMuxId = RCC_CLK_MUX_USB_HSI48         },
#endif /* USB_OTG_HS */

#if defined(UCPD1)
  { .PeriphId = RCC_PERIPH_UCPD1             , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_UCPD1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* UCPD1 */

#if defined(ETH)
  { .PeriphId = RCC_PERIPH_ETH               , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
  { .PeriphId = RCC_PERIPH_ETH_TX            , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ETH_TX   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
  { .PeriphId = RCC_PERIPH_ETH_RX            , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ETH_RX   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* ETH */

#if defined(RCC_AHB1ENR_ETHCKEN)
  { .PeriphId = RCC_PERIPH_ETH_CLK_HSE       , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_ETH_CLK  , .ClkMuxId = RCC_CLK_MUX_ETH_CLK_HSE       },
  { .PeriphId = RCC_PERIPH_ETH_CLK_PLL1Q     , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ETH_CLK  , .ClkMuxId = RCC_CLK_MUX_ETH_CLK_PLL1Q     },
#endif /* RCC_AHB1ENR_ETHCKEN */

#if defined(RCC_CCIPR5_ETHPTPCLKSEL)
  { .PeriphId = RCC_PERIPH_ETH_PTP_HCLK      , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_PTP_HCLK      },
  { .PeriphId = RCC_PERIPH_ETH_PTP_PLL1R     , .ClkSrcId = RCC_CLK_SRC_PLL1RCLK, .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_PTP_PLL1R     },
  { .PeriphId = RCC_PERIPH_ETH_PTP_PLL1Q     , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_PTP_PLL1Q     },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_ETH_PTP_PLL3P     , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_PTP_PLL3P     },
#endif /* RCC_CR_PLL3ON */
#endif /* RCC_CCIPR5_ETHPTPCLKSEL */

#if defined(RCC_CCIPR5_ETHREFCLKSEL)
  { .PeriphId = RCC_PERIPH_ETH_REF_RMII_PAD  , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_REF_RMII_PAD  },
  { .PeriphId = RCC_PERIPH_ETH_REF_CLK_FB    , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_ETH      , .ClkMuxId = RCC_CLK_MUX_ETH_REF_CLK_FB    },
#endif /* RCC_CCIPR5_ETHREFCLKSEL */

  /*------------------------------- Multimedia -------------------------------*/

#if defined(PSSI) || defined(DCMI)
  { .PeriphId = RCC_PERIPH_DCMI_PSSI         , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_DCMI_PSSI, .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* PSSI OR DCMI */

#if defined(SAI1)
  { .PeriphId = RCC_PERIPH_SAI1_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_SAI1     , .ClkMuxId = RCC_CLK_MUX_SAI1_PLL2P        },
  { .PeriphId = RCC_PERIPH_SAI1_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_SAI1     , .ClkMuxId = RCC_CLK_MUX_SAI1_PLL3P        },
  { .PeriphId = RCC_PERIPH_SAI1_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SAI1     , .ClkMuxId = RCC_CLK_MUX_SAI1_PLL1Q        },
  { .PeriphId = RCC_PERIPH_SAI1_CKIN         , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SAI1     , .ClkMuxId = RCC_CLK_MUX_SAI1_CKIN         },
  { .PeriphId = RCC_PERIPH_SAI1_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SAI1     , .ClkMuxId = RCC_CLK_MUX_SAI1_LPCLK        },
#endif /* SAI1 */
#if defined(SAI2)
  { .PeriphId = RCC_PERIPH_SAI2_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_SAI2     , .ClkMuxId = RCC_CLK_MUX_SAI2_PLL2P        },
  { .PeriphId = RCC_PERIPH_SAI2_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_SAI2     , .ClkMuxId = RCC_CLK_MUX_SAI2_PLL3P        },
  { .PeriphId = RCC_PERIPH_SAI2_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_SAI2     , .ClkMuxId = RCC_CLK_MUX_SAI2_PLL1Q        },
  { .PeriphId = RCC_PERIPH_SAI2_CKIN         , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SAI2     , .ClkMuxId = RCC_CLK_MUX_SAI2_CKIN         },
  { .PeriphId = RCC_PERIPH_SAI2_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_SAI2     , .ClkMuxId = RCC_CLK_MUX_SAI2_LPCLK        },
#endif /* SAI2 */

#if defined(CEC)
  { .PeriphId = RCC_PERIPH_CEC_LSE           , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_CEC      , .ClkMuxId = RCC_CLK_MUX_CEC_LSE           },
  { .PeriphId = RCC_PERIPH_CEC_CSI_DIV       , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_CEC      , .ClkMuxId = RCC_CLK_MUX_CEC_CSI_DIV       },
  { .PeriphId = RCC_PERIPH_CEC_LSI           , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_CEC      , .ClkMuxId = RCC_CLK_MUX_CEC_LSI           },
#endif /* CEC */

#if defined(JPEG)
  { .PeriphId = RCC_PERIPH_JPEG              , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_JPEG     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* JPEG */

#if defined(LTDC)
  /* No extra RCC_CR_PLL3ON guard here: LTDC exists only on H5E4/H5E5/H5F4/H5F5, and all four always have PLL3 */
  { .PeriphId = RCC_PERIPH_LTDC_PLL3R        , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_LTDC     , .ClkMuxId = RCC_CLK_MUX_LTDC_PLL3R        },
  { .PeriphId = RCC_PERIPH_LTDC_PLL2R        , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_LTDC     , .ClkMuxId = RCC_CLK_MUX_LTDC_PLL2R        },
#endif /* LTDC */

#if defined(GFXTIM)
  { .PeriphId = RCC_PERIPH_GFXTIM            , .ClkSrcId = RCC_CLK_SRC_APB2CLK , .BlockId = RCC_BLOCK_GFXTIM   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GFXTIM */

#if defined(ADF1)
  { .PeriphId = RCC_PERIPH_ADF1_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_ADF1     , .ClkMuxId = RCC_CLK_MUX_ADF1_PLL1Q        },
  { .PeriphId = RCC_PERIPH_ADF1_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_ADF1     , .ClkMuxId = RCC_CLK_MUX_ADF1_PLL2P        },
  { .PeriphId = RCC_PERIPH_ADF1_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_ADF1     , .ClkMuxId = RCC_CLK_MUX_ADF1_PLL3P        },
  { .PeriphId = RCC_PERIPH_ADF1_CKIN         , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_ADF1     , .ClkMuxId = RCC_CLK_MUX_ADF1_CKIN         },
  { .PeriphId = RCC_PERIPH_ADF1_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_ADF1     , .ClkMuxId = RCC_CLK_MUX_ADF1_LPCLK        },
#endif /* ADF1 */

#if defined(MDF1)
  { .PeriphId = RCC_PERIPH_MDF1_PLL1Q        , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_MDF1     , .ClkMuxId = RCC_CLK_MUX_MDF1_PLL1Q        },
  { .PeriphId = RCC_PERIPH_MDF1_PLL2P        , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_MDF1     , .ClkMuxId = RCC_CLK_MUX_MDF1_PLL2P        },
  { .PeriphId = RCC_PERIPH_MDF1_PLL3P        , .ClkSrcId = RCC_CLK_SRC_PLL3PCLK, .BlockId = RCC_BLOCK_MDF1     , .ClkMuxId = RCC_CLK_MUX_MDF1_PLL3P        },
  { .PeriphId = RCC_PERIPH_MDF1_CKIN         , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_MDF1     , .ClkMuxId = RCC_CLK_MUX_MDF1_CKIN         },
  { .PeriphId = RCC_PERIPH_MDF1_LPCLK        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_MDF1     , .ClkMuxId = RCC_CLK_MUX_MDF1_LPCLK        },
#endif /* MDF1 */

  /*--------------------------------- Analog ---------------------------------*/

#if defined(VREFBUF)
  { .PeriphId = RCC_PERIPH_VREF              , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_VREF     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* VREFBUF */

#if defined(ADC1) || defined(ADC2)
  { .PeriphId = RCC_PERIPH_ADC_HCLK          , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HCLK      },
  { .PeriphId = RCC_PERIPH_ADC_SYSCLK        , .ClkSrcId = RCC_CLK_SRC_SYSCLK  , .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_SYSCLK    },
  { .PeriphId = RCC_PERIPH_ADC_PLL2R         , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_PLL2R     },
  { .PeriphId = RCC_PERIPH_ADC_HSE           , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HSE       },
  { .PeriphId = RCC_PERIPH_ADC_HSI           , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HSI       },
  { .PeriphId = RCC_PERIPH_ADC_CSI           , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_ADC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_CSI       },
#endif /* ADC1 */

#if defined(DAC1)
  { .PeriphId = RCC_PERIPH_DAC_HCLK          , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HCLK      },
  { .PeriphId = RCC_PERIPH_DAC_SYSCLK        , .ClkSrcId = RCC_CLK_SRC_SYSCLK  , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_SYSCLK    },
  { .PeriphId = RCC_PERIPH_DAC_PLL2R         , .ClkSrcId = RCC_CLK_SRC_PLL2RCLK, .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_PLL2R     },
  { .PeriphId = RCC_PERIPH_DAC_HSE           , .ClkSrcId = RCC_CLK_SRC_HSECLK  , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HSE       },
  { .PeriphId = RCC_PERIPH_DAC_HSI           , .ClkSrcId = RCC_CLK_SRC_HSI64CLK, .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_HSI       },
  { .PeriphId = RCC_PERIPH_DAC_CSI           , .ClkSrcId = RCC_CLK_SRC_CSI4CLK , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_ADC_DAC_CSI       },

  { .PeriphId = RCC_PERIPH_DAC_SAH_LSE       , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_DAC_SAH_LSE       },
  { .PeriphId = RCC_PERIPH_DAC_SAH_LSI       , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_DAC      , .ClkMuxId = RCC_CLK_MUX_DAC_SAH_LSI       },
#endif /* DAC1 */

#if defined(COMP1)
  { .PeriphId = RCC_PERIPH_COMP              , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_COMP     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* COMP1 */

#if defined(OPAMP1)
  { .PeriphId = RCC_PERIPH_OPAMP             , .ClkSrcId = RCC_CLK_SRC_APB1CLK , .BlockId = RCC_BLOCK_OPAMP    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* OPAMP1 */

  /*-------------------------------- Security --------------------------------*/

#if defined(AES)
  { .PeriphId = RCC_PERIPH_AES               , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_AES      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* AES */

#if defined(CCB)
  { .PeriphId = RCC_PERIPH_CCB               , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_CCB      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* CCB */

#if defined(GTZC_TZSC1)
  { .PeriphId = RCC_PERIPH_GTZC1             , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_GTZC1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* GTZC1 */

#if defined(HASH)
  { .PeriphId = RCC_PERIPH_HASH              , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_HASH     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* HASH */

#if defined(OTFDEC1)
  { .PeriphId = RCC_PERIPH_OTFDEC1           , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_OTFDEC1  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* OTFDEC1 */
#if defined(OTFDEC2)
  { .PeriphId = RCC_PERIPH_OTFDEC2           , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_OTFDEC2  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* OTFDEC2 */

#if defined(PKA)
  { .PeriphId = RCC_PERIPH_PKA               , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_PKA      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* PKA */

#if defined(RNG)
  { .PeriphId = RCC_PERIPH_RNG_HSI48         , .ClkSrcId = RCC_CLK_SRC_HSI48CLK, .BlockId = RCC_BLOCK_RNG      , .ClkMuxId = RCC_CLK_MUX_RNG_HSI48         },
  { .PeriphId = RCC_PERIPH_RNG_PLL1Q         , .ClkSrcId = RCC_CLK_SRC_PLL1QCLK, .BlockId = RCC_BLOCK_RNG      , .ClkMuxId = RCC_CLK_MUX_RNG_PLL1Q         },
  { .PeriphId = RCC_PERIPH_RNG_LSE           , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_RNG      , .ClkMuxId = RCC_CLK_MUX_RNG_LSE           },
  { .PeriphId = RCC_PERIPH_RNG_LSI           , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_RNG      , .ClkMuxId = RCC_CLK_MUX_RNG_LSI           },
#endif /* RNG */

#if defined(SAES)
  { .PeriphId = RCC_PERIPH_SAES              , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_SAES     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* SAES */

  /*-------------------------------- Computing -------------------------------*/

#if defined(CORDIC)
  { .PeriphId = RCC_PERIPH_CORDIC            , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_CORDIC   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* CORDIC */

#if defined(CRC)
  { .PeriphId = RCC_PERIPH_CRC               , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_CRC      , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* CRC */

#if defined(FMAC)
  { .PeriphId = RCC_PERIPH_FMAC              , .ClkSrcId = RCC_CLK_SRC_AHBCLK  , .BlockId = RCC_BLOCK_FMAC     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT          },
#endif /* FMAC */

#if defined(PLAY1)
  { .PeriphId = RCC_PERIPH_PLAY1_PCLK3       , .ClkSrcId = RCC_CLK_SRC_APB3CLK , .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_PCLK3       },
  { .PeriphId = RCC_PERIPH_PLAY1_PLL2P       , .ClkSrcId = RCC_CLK_SRC_PLL2PCLK, .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_PLL2P       },
#if defined(RCC_CR_PLL3ON)
  { .PeriphId = RCC_PERIPH_PLAY1_PLL3R       , .ClkSrcId = RCC_CLK_SRC_PLL3RCLK, .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_PLL3R       },
#endif /* RCC_CR_PLL3ON */
  { .PeriphId = RCC_PERIPH_PLAY1_LSE         , .ClkSrcId = RCC_CLK_SRC_LSECLK  , .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_LSE         },
  { .PeriphId = RCC_PERIPH_PLAY1_LSI         , .ClkSrcId = RCC_CLK_SRC_LSICLK  , .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_LSI         },
  { .PeriphId = RCC_PERIPH_PLAY1_CLKP        , .ClkSrcId = RCC_CLK_SRC_CNT     , .BlockId = RCC_BLOCK_PLAY1    , .ClkMuxId = RCC_CLK_MUX_PLAY1_CLKP        },
#endif /* PLAY1 */
};

_Static_assert( (sizeof(rcc_ConfigStruct) / sizeof(rcc_PeriphConfigStruct_t)) == RCC_PERIPH_ID_CNT, "Rcc: rcc_ConfigStruct has incorrect size." );


/** \brief Configuration registers of RCC peripheral blocks.
 *
 * This array is created to reduce size of configuration.
 */
static const rcc_BlockConfigStruct_t    rcc_PeriphBlockConfig[] =
{
  { .BlockId = RCC_BLOCK_FLASH      , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_FLITFEN      , .LpCtrlMask = RCC_AHB1LPENR_FLITFLPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_SBS        , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_SBSEN        , .LpCtrlMask = RCC_APB3LPENR_SBSLPEN        , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_SYSTICK    , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_UNSUPPORTED_FUNCTION , .LpCtrlMask = RCC_UNSUPPORTED_FUNCTION     , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_IWDG       , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_UNSUPPORTED_FUNCTION , .LpCtrlMask = RCC_UNSUPPORTED_FUNCTION     , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_RTC        , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_RTCAPBEN     , .LpCtrlMask = RCC_APB3LPENR_RTCAPBLPEN     , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_CRS        , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_CRSEN       , .LpCtrlMask = RCC_APB1LLPENR_CRSLPEN       , .RstCtrlMask = RCC_APB1LRSTR_CRSRST       },

#if defined(DTS)
  { .BlockId = RCC_BLOCK_DTS        , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_DTSEN       , .LpCtrlMask = RCC_APB1HLPENR_DTSLPEN       , .RstCtrlMask = RCC_APB1HRSTR_DTSRST       },
#endif /* DTS */

#if defined(DCACHE1)
  { .BlockId = RCC_BLOCK_DCACHE1    , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_DCACHE1EN    , .LpCtrlMask = RCC_AHB1LPENR_DCACHE1LPEN    , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* DCACHE1 */

  { .BlockId = RCC_BLOCK_RAMCFG     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_RAMCFGEN     , .LpCtrlMask = RCC_AHB1LPENR_RAMCFGLPEN     , .RstCtrlMask = RCC_AHB1RSTR_RAMCFGRST     },

#if defined(RAMCFG_BKPRAM)
  { .BlockId = RCC_BLOCK_BKPSRAM    , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_BKPRAMEN     , .LpCtrlMask = RCC_AHB1LPENR_BKPRAMLPEN     , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_BKPRAM */

#if defined(RAMCFG_SRAM1)
  { .BlockId = RCC_BLOCK_SRAM1      , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_SRAM1EN      , .LpCtrlMask = RCC_AHB1LPENR_SRAM1LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_SRAM1 */
#if defined(RAMCFG_SRAM2)
  { .BlockId = RCC_BLOCK_SRAM2      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_SRAM2EN      , .LpCtrlMask = RCC_AHB2LPENR_SRAM2LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_SRAM2 */
#if defined(RAMCFG_SRAM3)
  { .BlockId = RCC_BLOCK_SRAM3      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_SRAM3EN      , .LpCtrlMask = RCC_AHB2LPENR_SRAM3LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_SRAM3 */
#if defined(RAMCFG_SRAM4)
  { .BlockId = RCC_BLOCK_SRAM4      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_SRAM4EN      , .LpCtrlMask = RCC_AHB2LPENR_SRAM4LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_SRAM4 */
#if defined(RAMCFG_SRAM5)
  { .BlockId = RCC_BLOCK_SRAM5      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_SRAM5EN      , .LpCtrlMask = RCC_AHB2LPENR_SRAM5LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RAMCFG_SRAM5 */

#if defined(GPDMA1)
  { .BlockId = RCC_BLOCK_GPDMA1     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_GPDMA1EN     , .LpCtrlMask = RCC_AHB1LPENR_GPDMA1LPEN     , .RstCtrlMask = RCC_AHB1RSTR_GPDMA1RST     },
#endif /* GPDMA1 */
#if defined(GPDMA2)
  { .BlockId = RCC_BLOCK_GPDMA2     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_GPDMA2EN     , .LpCtrlMask = RCC_AHB1LPENR_GPDMA2LPEN     , .RstCtrlMask = RCC_AHB1RSTR_GPDMA2RST     },
#endif /* GPDMA2 */

#if defined(WWDG)
  { .BlockId = RCC_BLOCK_WWDG       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_WWDGEN      , .LpCtrlMask = RCC_APB1LLPENR_WWDGLPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* WWDG */

#if defined(GPIOA)
  { .BlockId = RCC_BLOCK_GPIOA      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOAEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOALPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOARST      },
#endif /* GPIOA */
#if defined(GPIOB)
  { .BlockId = RCC_BLOCK_GPIOB      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOBEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOBLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOBRST      },
#endif /* GPIOB */
#if defined(GPIOC)
  { .BlockId = RCC_BLOCK_GPIOC      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOCEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOCLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOCRST      },
#endif /* GPIOC */
#if defined(GPIOD)
  { .BlockId = RCC_BLOCK_GPIOD      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIODEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIODLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIODRST      },
#endif /* GPIOD */
#if defined(GPIOE)
  { .BlockId = RCC_BLOCK_GPIOE      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOEEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOELPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOERST      },
#endif /* GPIOE */
#if defined(GPIOF)
  { .BlockId = RCC_BLOCK_GPIOF      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOFEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOFLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOFRST      },
#endif /* GPIOF */
#if defined(GPIOG)
  { .BlockId = RCC_BLOCK_GPIOG      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOGEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOGLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOGRST      },
#endif /* GPIOG */
#if defined(GPIOH)
  { .BlockId = RCC_BLOCK_GPIOH      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOHEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOHLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOHRST      },
#endif /* GPIOG */
#if defined(GPIOI)
  { .BlockId = RCC_BLOCK_GPIOI      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOIEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOILPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOIRST      },
#endif /* GPIOG */
#if defined(GPIOJ)
  { .BlockId = RCC_BLOCK_GPIOJ      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOJEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOJLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOJRST      },
#endif /* GPIOJ */
#if defined(GPIOK)
  { .BlockId = RCC_BLOCK_GPIOK      , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_GPIOKEN      , .LpCtrlMask = RCC_AHB2LPENR_GPIOKLPEN      , .RstCtrlMask = RCC_AHB2RSTR_GPIOKRST      },
#endif /* GPIOK */

  /*--------------------------------- Timers ---------------------------------*/

#if defined(TIM1)
  { .BlockId = RCC_BLOCK_TIM1       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM1EN       , .LpCtrlMask = RCC_APB2LPENR_TIM1LPEN       , .RstCtrlMask = RCC_APB2RSTR_TIM1RST       },
#endif /* TIM1 */
#if defined(TIM2)
  { .BlockId = RCC_BLOCK_TIM2       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM2EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM2LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM2RST      },
#endif /* TIM2 */
#if defined(TIM3)
  { .BlockId = RCC_BLOCK_TIM3       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM3EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM3LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM3RST      },
#endif /* TIM3 */
#if defined(TIM4)
  { .BlockId = RCC_BLOCK_TIM4       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM4EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM4LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM4RST      },
#endif /* TIM4 */
#if defined(TIM5)
  { .BlockId = RCC_BLOCK_TIM5       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM5EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM5LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM5RST      },
#endif /* TIM5 */
#if defined(TIM6)
  { .BlockId = RCC_BLOCK_TIM6       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM6EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM6LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM6RST      },
#endif /* TIM6 */
#if defined(TIM7)
  { .BlockId = RCC_BLOCK_TIM7       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM7EN      , .LpCtrlMask = RCC_APB1LLPENR_TIM7LPEN      , .RstCtrlMask = RCC_APB1LRSTR_TIM7RST      },
#endif /* TIM7 */
#if defined(TIM8)
  { .BlockId = RCC_BLOCK_TIM8       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM8EN       , .LpCtrlMask = RCC_APB2LPENR_TIM8LPEN       , .RstCtrlMask = RCC_APB2RSTR_TIM8RST       },
#endif /* TIM8 */
#if defined(TIM9)
  { .BlockId = RCC_BLOCK_TIM9       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM9EN       , .LpCtrlMask = RCC_APB2LPENR_TIM9LPEN       , .RstCtrlMask = RCC_APB2RSTR_TIM9RST       },
#endif /* TIM9 */
#if defined(TIM10)
  { .BlockId = RCC_BLOCK_TIM10      , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM10EN      , .LpCtrlMask = RCC_APB2LPENR_TIM10LPEN      , .RstCtrlMask = RCC_APB2RSTR_TIM10RST      },
#endif /* TIM10 */
#if defined(TIM11)
  { .BlockId = RCC_BLOCK_TIM11      , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM11EN      , .LpCtrlMask = RCC_APB2LPENR_TIM11LPEN      , .RstCtrlMask = RCC_APB2RSTR_TIM11RST      },
#endif /* TIM11 */
#if defined(TIM12)
  { .BlockId = RCC_BLOCK_TIM12      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM12EN     , .LpCtrlMask = RCC_APB1LLPENR_TIM12LPEN     , .RstCtrlMask = RCC_APB1LRSTR_TIM12RST     },
#endif /* TIM12 */
#if defined(TIM13)
  { .BlockId = RCC_BLOCK_TIM13      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM13EN     , .LpCtrlMask = RCC_APB1LLPENR_TIM13LPEN     , .RstCtrlMask = RCC_APB1LRSTR_TIM13RST     },
#endif /* TIM13 */
#if defined(TIM14)
  { .BlockId = RCC_BLOCK_TIM14      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_TIM14EN     , .LpCtrlMask = RCC_APB1LLPENR_TIM14LPEN     , .RstCtrlMask = RCC_APB1LRSTR_TIM14RST     },
#endif /* TIM14 */
#if defined(TIM15)
  { .BlockId = RCC_BLOCK_TIM15      , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM15EN      , .LpCtrlMask = RCC_APB2LPENR_TIM15LPEN      , .RstCtrlMask = RCC_APB2RSTR_TIM15RST      },
#endif /* TIM15 */
#if defined(TIM16)
  { .BlockId = RCC_BLOCK_TIM16      , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM16EN      , .LpCtrlMask = RCC_APB2LPENR_TIM16LPEN      , .RstCtrlMask = RCC_APB2RSTR_TIM16RST      },
#endif /* TIM16 */
#if defined(TIM17)
  { .BlockId = RCC_BLOCK_TIM17      , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_TIM17EN      , .LpCtrlMask = RCC_APB2LPENR_TIM17LPEN      , .RstCtrlMask = RCC_APB2RSTR_TIM17RST      },
#endif /* TIM17 */


#if defined(LPTIM1)
  { .BlockId = RCC_BLOCK_LPTIM1     , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPTIM1EN     , .LpCtrlMask = RCC_APB3LPENR_LPTIM1LPEN     , .RstCtrlMask = RCC_APB3RSTR_LPTIM1RST     },
#endif /* LPTIM1 */
#if defined(LPTIM2)
  { .BlockId = RCC_BLOCK_LPTIM2     , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_LPTIM2EN    , .LpCtrlMask = RCC_APB1HLPENR_LPTIM2LPEN    , .RstCtrlMask = RCC_APB1HRSTR_LPTIM2RST    },
#endif /* LPTIM2 */
#if defined(LPTIM3)
  { .BlockId = RCC_BLOCK_LPTIM3     , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPTIM3EN     , .LpCtrlMask = RCC_APB3LPENR_LPTIM3LPEN     , .RstCtrlMask = RCC_APB3RSTR_LPTIM3RST     },
#endif /* LPTIM3 */
#if defined(LPTIM4)
  { .BlockId = RCC_BLOCK_LPTIM4     , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPTIM4EN     , .LpCtrlMask = RCC_APB3LPENR_LPTIM4LPEN     , .RstCtrlMask = RCC_APB3RSTR_LPTIM4RST     },
#endif /* LPTIM4 */
#if defined(LPTIM5)
  { .BlockId = RCC_BLOCK_LPTIM5     , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPTIM5EN     , .LpCtrlMask = RCC_APB3LPENR_LPTIM5LPEN     , .RstCtrlMask = RCC_APB3RSTR_LPTIM5RST     },
#endif /* LPTIM5 */
#if defined(LPTIM6)
  { .BlockId = RCC_BLOCK_LPTIM6     , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPTIM6EN     , .LpCtrlMask = RCC_APB3LPENR_LPTIM6LPEN     , .RstCtrlMask = RCC_APB3RSTR_LPTIM6RST     },
#endif /* LPTIM6 */

  /*------------------------------ Connectivity ------------------------------*/

#if defined(SPI1)
  { .BlockId = RCC_BLOCK_SPI1       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_SPI1EN       , .LpCtrlMask = RCC_APB2LPENR_SPI1LPEN       , .RstCtrlMask = RCC_APB2RSTR_SPI1RST       },
#endif /* SPI1 */
#if defined(SPI2)
  { .BlockId = RCC_BLOCK_SPI2       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_SPI2EN      , .LpCtrlMask = RCC_APB1LLPENR_SPI2LPEN      , .RstCtrlMask = RCC_APB1LRSTR_SPI2RST      },
#endif /* SPI2 */
#if defined(SPI3)
  { .BlockId = RCC_BLOCK_SPI3       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_SPI3EN      , .LpCtrlMask = RCC_APB1LLPENR_SPI3LPEN      , .RstCtrlMask = RCC_APB1LRSTR_SPI3RST      },
#endif /* SPI3 */
#if defined(SPI4)
  { .BlockId = RCC_BLOCK_SPI4       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_SPI4EN       , .LpCtrlMask = RCC_APB2LPENR_SPI4LPEN       , .RstCtrlMask = RCC_APB2RSTR_SPI4RST       },
#endif /* SPI4 */
#if defined(SPI5)
  { .BlockId = RCC_BLOCK_SPI5       , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_SPI5EN       , .LpCtrlMask = RCC_APB3LPENR_SPI5LPEN       , .RstCtrlMask = RCC_APB3RSTR_SPI5RST       },
#endif /* SPI5 */
#if defined(SPI6)
  { .BlockId = RCC_BLOCK_SPI6       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_SPI6EN       , .LpCtrlMask = RCC_APB2LPENR_SPI6LPEN       , .RstCtrlMask = RCC_APB2RSTR_SPI6RST       },
#endif /* SPI6 */


#if defined(I2C1)
  { .BlockId = RCC_BLOCK_I2C1       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_I2C1EN      , .LpCtrlMask = RCC_APB1LLPENR_I2C1LPEN      , .RstCtrlMask = RCC_APB1LRSTR_I2C1RST      },
#endif /* I2C1 */
#if defined(I2C2)
  { .BlockId = RCC_BLOCK_I2C2       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_I2C2EN      , .LpCtrlMask = RCC_APB1LLPENR_I2C2LPEN      , .RstCtrlMask = RCC_APB1LRSTR_I2C2RST      },
#endif /* I2C2 */
#if defined(I2C3)
  { .BlockId = RCC_BLOCK_I2C3       , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_I2C3EN       , .LpCtrlMask = RCC_APB3LPENR_I2C3LPEN       , .RstCtrlMask = RCC_APB3RSTR_I2C3RST       },
#endif /* I2C3 */
#if defined(I2C4)
  { .BlockId = RCC_BLOCK_I2C4       , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_I2C4EN       , .LpCtrlMask = RCC_APB3LPENR_I2C4LPEN       , .RstCtrlMask = RCC_APB3RSTR_I2C4RST       },
#endif /* I2C4 */


#if defined(I3C1)
  { .BlockId = RCC_BLOCK_I3C1       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_I3C1EN      , .LpCtrlMask = RCC_APB1LLPENR_I3C1LPEN      , .RstCtrlMask = RCC_APB1LRSTR_I3C1RST      },
#endif /* I3C1 */
#if defined(I3C2)
  { .BlockId = RCC_BLOCK_I3C2       , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_I3C2EN       , .LpCtrlMask = RCC_APB3LPENR_I3C2LPEN       , .RstCtrlMask = RCC_APB3RSTR_I3C2RST       },
#endif /* I3C2 */


#if defined(USART1)
  { .BlockId = RCC_BLOCK_USART1     , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_USART1EN     , .LpCtrlMask = RCC_APB2LPENR_USART1LPEN     , .RstCtrlMask = RCC_APB2RSTR_USART1RST     },
#endif /* USART1 */
#if defined(USART2)
  { .BlockId = RCC_BLOCK_USART2     , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_USART2EN    , .LpCtrlMask = RCC_APB1LLPENR_USART2LPEN    , .RstCtrlMask = RCC_APB1LRSTR_USART2RST    },
#endif /* USART2 */
#if defined(USART3)
  { .BlockId = RCC_BLOCK_USART3     , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_USART3EN    , .LpCtrlMask = RCC_APB1LLPENR_USART3LPEN    , .RstCtrlMask = RCC_APB1LRSTR_USART3RST    },
#endif /* USART3 */
#if defined(USART6)
  { .BlockId = RCC_BLOCK_USART6     , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_USART6EN    , .LpCtrlMask = RCC_APB1LLPENR_USART6LPEN    , .RstCtrlMask = RCC_APB1LRSTR_USART6RST    },
#endif /* USART6 */
#if defined(USART10)
  { .BlockId = RCC_BLOCK_USART10    , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_USART10EN   , .LpCtrlMask = RCC_APB1LLPENR_USART10LPEN   , .RstCtrlMask = RCC_APB1LRSTR_USART10RST   },
#endif /* USART10 */
#if defined(USART11)
  { .BlockId = RCC_BLOCK_USART11    , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_USART11EN   , .LpCtrlMask = RCC_APB1LLPENR_USART11LPEN   , .RstCtrlMask = RCC_APB1LRSTR_USART11RST   },
#endif /* USART11 */

#if defined(UART4)
  { .BlockId = RCC_BLOCK_UART4      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_UART4EN     , .LpCtrlMask = RCC_APB1LLPENR_UART4LPEN     , .RstCtrlMask = RCC_APB1LRSTR_UART4RST     },
#endif /* UART4 */
#if defined(UART5)
  { .BlockId = RCC_BLOCK_UART5      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_UART5EN     , .LpCtrlMask = RCC_APB1LLPENR_UART5LPEN     , .RstCtrlMask = RCC_APB1LRSTR_UART5RST     },
#endif /* USART5 */
#if defined(UART7)
  { .BlockId = RCC_BLOCK_UART7      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_UART7EN     , .LpCtrlMask = RCC_APB1LLPENR_UART7LPEN     , .RstCtrlMask = RCC_APB1LRSTR_UART7RST     },
#endif /* UART7 */
#if defined(UART8)
  { .BlockId = RCC_BLOCK_UART8      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_UART8EN     , .LpCtrlMask = RCC_APB1LLPENR_UART8LPEN     , .RstCtrlMask = RCC_APB1LRSTR_UART8RST     },
#endif /* UART8 */
#if defined(UART9)
  { .BlockId = RCC_BLOCK_UART9      , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_UART9EN     , .LpCtrlMask = RCC_APB1HLPENR_UART9LPEN     , .RstCtrlMask = RCC_APB1HRSTR_UART9RST     },
#endif /* UART9 */
#if defined(UART12)
  { .BlockId = RCC_BLOCK_UART12     , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_UART12EN    , .LpCtrlMask = RCC_APB1HLPENR_UART12LPEN    , .RstCtrlMask = RCC_APB1HRSTR_UART12RST    },
#endif /* UART12 */

#if defined(LPUART1)
  { .BlockId = RCC_BLOCK_LPUART1    , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_LPUART1EN    , .LpCtrlMask = RCC_APB3LPENR_LPUART1LPEN    , .RstCtrlMask = RCC_APB3RSTR_LPUART1RST    },
#endif /* LPUART1 */

#if defined(FDCAN1)
  { .BlockId = RCC_BLOCK_FDCAN      , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_FDCANEN     , .LpCtrlMask = RCC_APB1HLPENR_FDCANLPEN     , .RstCtrlMask = RCC_APB1HRSTR_FDCANRST     },
#endif /* FDCAN1 */

#if defined(SDMMC1)
  { .BlockId = RCC_BLOCK_SDMMC1     , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_SDMMC1EN     , .LpCtrlMask = RCC_AHB4LPENR_SDMMC1LPEN     , .RstCtrlMask = RCC_AHB4RSTR_SDMMC1RST     },
#endif /* SDMMC1 */
#if defined(SDMMC2)
  { .BlockId = RCC_BLOCK_SDMMC2     , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_SDMMC2EN     , .LpCtrlMask = RCC_AHB4LPENR_SDMMC2LPEN     , .RstCtrlMask = RCC_AHB4RSTR_SDMMC2RST     },
#endif /* SDMMC2 */

#if defined(FMC_BANK1)
  { .BlockId = RCC_BLOCK_FMC        , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_FMCEN        , .LpCtrlMask = RCC_AHB4LPENR_FMCLPEN        , .RstCtrlMask = RCC_AHB4RSTR_FMCRST        },
#endif /* FMC_BANK1 */

#if defined(OCTOSPI1)
  { .BlockId = RCC_BLOCK_OCTOSPI1   , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_OCTOSPI1EN   , .LpCtrlMask = RCC_AHB4LPENR_OCTOSPI1LPEN   , .RstCtrlMask = RCC_AHB4RSTR_OCTOSPI1RST   },
#endif /* OCTOSPI1 */
#if defined(OCTOSPI2)
  { .BlockId = RCC_BLOCK_OCTOSPI2   , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_OCTOSPI2EN   , .LpCtrlMask = RCC_AHB4LPENR_OCTOSPI2LPEN   , .RstCtrlMask = RCC_AHB4RSTR_OCTOSPI2RST   },
#endif /* OCTOSPI2 */
#if defined(OCTOSPIM)
  { .BlockId = RCC_BLOCK_OCTOSPIM   , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_OCTOSPIMEN   , .LpCtrlMask = RCC_AHB4LPENR_OCTOSPIMLPEN   , .RstCtrlMask = RCC_AHB4RSTR_OCTOSPIMRST   },
#endif /* OCTOSPIM */

#if defined(USB_DRD_FS)
  { .BlockId = RCC_BLOCK_USB        , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_USBEN        , .LpCtrlMask = RCC_APB2LPENR_USBLPEN        , .RstCtrlMask = RCC_APB2RSTR_USBRST        },
#endif /* USB_OTG_HS */

#if defined(UCPD1)
  { .BlockId = RCC_BLOCK_UCPD1      , .ClkBusId = RCC_CLK_BUS_APB1_2    , .StateMask = RCC_APB1HENR_UCPD1EN     , .LpCtrlMask = RCC_APB1HLPENR_UCPD1LPEN     , .RstCtrlMask = RCC_APB1HRSTR_UCPD1RST     },
#endif /* UCPD1 */

#if defined(ETH)
  { .BlockId = RCC_BLOCK_ETH        , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_ETHEN        , .LpCtrlMask = RCC_AHB1LPENR_ETHLPEN        , .RstCtrlMask = RCC_AHB1RSTR_ETHRST        },
  { .BlockId = RCC_BLOCK_ETH_TX     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_ETHTXEN      , .LpCtrlMask = RCC_AHB1LPENR_ETHTXLPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
  { .BlockId = RCC_BLOCK_ETH_RX     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_ETHRXEN      , .LpCtrlMask = RCC_AHB1LPENR_ETHRXLPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* ETH */

#if defined(RCC_AHB1ENR_ETHCKEN)
  { .BlockId = RCC_BLOCK_ETH_CLK    , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_ETHCKEN      , .LpCtrlMask = RCC_AHB1LPENR_ETHCKLPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* RCC_AHB1ENR_ETHCKEN */

  /*------------------------------- Multimedia -------------------------------*/

#if defined(PSSI) || defined(DCMI)
  { .BlockId = RCC_BLOCK_DCMI_PSSI  , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_DCMI_PSSIEN  , .LpCtrlMask = RCC_AHB2LPENR_DCMI_PSSILPEN  , .RstCtrlMask = RCC_AHB2RSTR_DCMI_PSSIRST  },
#endif /* PSSI OR DCMI */

#if defined(SAI1)
  { .BlockId = RCC_BLOCK_SAI1       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_SAI1EN       , .LpCtrlMask = RCC_APB2LPENR_SAI1LPEN       , .RstCtrlMask = RCC_APB2RSTR_SAI1RST       },
#endif /* SAI1 */
#if defined(SAI2)
  { .BlockId = RCC_BLOCK_SAI2       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_SAI2EN       , .LpCtrlMask = RCC_APB2LPENR_SAI2LPEN       , .RstCtrlMask = RCC_APB2RSTR_SAI2RST       },
#endif /* SAI2 */

#if defined(CEC)
  { .BlockId = RCC_BLOCK_CEC        , .ClkBusId = RCC_CLK_BUS_APB1_1     , .StateMask = RCC_APB1LENR_CECEN      , .LpCtrlMask = RCC_APB1LLPENR_CECLPEN       , .RstCtrlMask = RCC_APB1LRSTR_CECRST       },
#endif /* CEC */

#if defined(JPEG)
  { .BlockId = RCC_BLOCK_JPEG       , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_JPEGEN       , .LpCtrlMask = RCC_AHB1LPENR_JPEGLPEN       , .RstCtrlMask = RCC_AHB1RSTR_JPEGRST       },
#endif /* JPEG */

#if defined(LTDC)
  { .BlockId = RCC_BLOCK_LTDC       , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_LTDCEN       , .LpCtrlMask = RCC_APB2LPENR_LTDCLPEN       , .RstCtrlMask = RCC_APB2RSTR_LTDCRST       },
#endif /* LTDC */

#if defined(GFXTIM)
  { .BlockId = RCC_BLOCK_GFXTIM     , .ClkBusId = RCC_CLK_BUS_APB2      , .StateMask = RCC_APB2ENR_GFXTIMEN     , .LpCtrlMask = RCC_APB2LPENR_GFXTIMLPEN     , .RstCtrlMask = RCC_APB2RSTR_GFXTIMRST     },
#endif /* GFXTIM */

#if defined(ADF1)
  { .BlockId = RCC_BLOCK_ADF1       , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_ADF1EN       , .LpCtrlMask = RCC_AHB2LPENR_ADF1LPEN       , .RstCtrlMask = RCC_AHB2RSTR_ADF1RST       },
#endif /* ADF1 */

#if defined(MDF1)
  { .BlockId = RCC_BLOCK_MDF1       , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_MDF1EN       , .LpCtrlMask = RCC_AHB1LPENR_MDF1LPEN       , .RstCtrlMask = RCC_AHB1RSTR_MDF1RST       },
#endif /* MDF1 */

  /*--------------------------------- Analog ---------------------------------*/

#if defined(VREFBUF)
  { .BlockId = RCC_BLOCK_VREF       , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = RCC_APB3ENR_VREFEN       , .LpCtrlMask = RCC_APB3LPENR_VREFLPEN       , .RstCtrlMask = RCC_APB3RSTR_VREFRST       },
#endif /* VREFBUF */

#if defined(ADC1) || defined(ADC2)
  { .BlockId = RCC_BLOCK_ADC        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_ADCEN        , .LpCtrlMask = RCC_AHB2LPENR_ADCLPEN        , .RstCtrlMask = RCC_AHB2RSTR_ADCRST        },
#endif /* ADC1 */

#if defined(DAC1)
  { .BlockId = RCC_BLOCK_DAC        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_DAC1EN       , .LpCtrlMask = RCC_AHB2LPENR_DAC1LPEN       , .RstCtrlMask = RCC_AHB2RSTR_DAC1RST       },
#endif /* DAC1 */

#if defined(COMP1)
  { .BlockId = RCC_BLOCK_COMP       , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_COMPEN      , .LpCtrlMask = RCC_APB1LLPENR_COMPLPEN      , .RstCtrlMask = RCC_APB1LRSTR_COMPRST      },
#endif /* COMP1 */

#if defined(OPAMP1)
  { .BlockId = RCC_BLOCK_OPAMP      , .ClkBusId = RCC_CLK_BUS_APB1_1    , .StateMask = RCC_APB1LENR_OPAMPEN     , .LpCtrlMask = RCC_APB1LLPENR_OPAMPLPEN     , .RstCtrlMask = RCC_APB1LRSTR_OPAMPRST     },
#endif /* OPAMP1 */

  /*-------------------------------- Security --------------------------------*/

#if defined(AES)
  { .BlockId = RCC_BLOCK_AES        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_AESEN        , .LpCtrlMask = RCC_AHB2LPENR_AESLPEN        , .RstCtrlMask = RCC_AHB2RSTR_AESRST        },
#endif /* AES */

#if defined(CCB)
  { .BlockId = RCC_BLOCK_CCB        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_CCBEN        , .LpCtrlMask = RCC_AHB2LPENR_CCBLPEN        , .RstCtrlMask = RCC_AHB2RSTR_CCBRST        },
#endif /* CCB */

#if defined(GTZC_TZSC1)
  { .BlockId = RCC_BLOCK_GTZC1      , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_TZSC1EN      , .LpCtrlMask = RCC_AHB1LPENR_TZSC1LPEN      , .RstCtrlMask = RCC_UNSUPPORTED_FUNCTION   },
#endif /* GTZC1 */

#if defined(HASH)
  { .BlockId = RCC_BLOCK_HASH       , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_HASHEN       , .LpCtrlMask = RCC_AHB2LPENR_HASHLPEN       , .RstCtrlMask = RCC_AHB2RSTR_HASHRST       },
#endif /* HASH */

#if defined(OTFDEC1)
  { .BlockId = RCC_BLOCK_OTFDEC1    , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_OTFDEC1EN    , .LpCtrlMask = RCC_AHB4LPENR_OTFDEC1LPEN    , .RstCtrlMask = RCC_AHB4RSTR_OTFDEC1RST    },
#endif /* OTFDEC1 */
#if defined(OTFDEC2)
  { .BlockId = RCC_BLOCK_OTFDEC2    , .ClkBusId = RCC_CLK_BUS_AHB4      , .StateMask = RCC_AHB4ENR_OTFDEC2EN    , .LpCtrlMask = RCC_AHB4LPENR_OTFDEC2LPEN    , .RstCtrlMask = RCC_AHB4RSTR_OTFDEC2RST    },
#endif /* OTFDEC2 */

#if defined(PKA)
  { .BlockId = RCC_BLOCK_PKA        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_PKAEN        , .LpCtrlMask = RCC_AHB2LPENR_PKALPEN        , .RstCtrlMask = RCC_AHB2RSTR_PKARST        },
#endif /* PKA */

#if defined(RNG)
  { .BlockId = RCC_BLOCK_RNG        , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_RNGEN        , .LpCtrlMask = RCC_AHB2LPENR_RNGLPEN        , .RstCtrlMask = RCC_AHB2RSTR_RNGRST        },
#endif /* RNG */

#if defined(SAES)
  { .BlockId = RCC_BLOCK_SAES       , .ClkBusId = RCC_CLK_BUS_AHB2      , .StateMask = RCC_AHB2ENR_SAESEN       , .LpCtrlMask = RCC_AHB2LPENR_SAESLPEN       , .RstCtrlMask = RCC_AHB2RSTR_SAESRST       },
#endif /* SAES */

  /*-------------------------------- Computing -------------------------------*/

#if defined(CORDIC)
  { .BlockId = RCC_BLOCK_CORDIC     , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_CORDICEN     , .LpCtrlMask = RCC_AHB1LPENR_CORDICLPEN     , .RstCtrlMask = RCC_AHB1RSTR_CORDICRST     },
#endif /* CORDIC */

#if defined(CRC)
  { .BlockId = RCC_BLOCK_CRC        , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_CRCEN        , .LpCtrlMask = RCC_AHB1LPENR_CRCLPEN        , .RstCtrlMask = RCC_AHB1RSTR_CRCRST        },
#endif /* CRC */

#if defined(FMAC)
  { .BlockId = RCC_BLOCK_FMAC       , .ClkBusId = RCC_CLK_BUS_AHB1      , .StateMask = RCC_AHB1ENR_FMACEN       , .LpCtrlMask = RCC_AHB1LPENR_FMACLPEN       , .RstCtrlMask = RCC_AHB1RSTR_FMACRST       },
#endif /* FMAC */

#if defined(PLAY1)
  { .BlockId = RCC_BLOCK_PLAY1      , .ClkBusId = RCC_CLK_BUS_APB3      , .StateMask = (RCC_APB3ENR_PLAY1EN | RCC_APB3ENR_PLAY1APBEN) , .LpCtrlMask = RCC_APB3LPENR_PLAY1LPEN      , .RstCtrlMask = RCC_APB3RSTR_PLAY1RST      },
#endif /* PLAY1 */
};

_Static_assert( (sizeof(rcc_PeriphBlockConfig) / sizeof(rcc_BlockConfigStruct_t)) == RCC_BLOCK_LIST_CNT, "Rcc: rcc_PeriphBlockConfig has incorrect size." );

/* --------------------------- Reset source flags --------------------------- */

/** \brief RSR register flag masks, indexed by \ref rcc_ResetSrc_t */
static const uint32_t rcc_ResetSrcLut[] =
{
    RCC_RSR_PINRSTF , /**< \ref RCC_RESET_SRC_PIN  */
    RCC_RSR_BORRSTF , /**< \ref RCC_RESET_SRC_BOR  */
    RCC_RSR_SFTRSTF , /**< \ref RCC_RESET_SRC_SW   */
    RCC_RSR_IWDGRSTF, /**< \ref RCC_RESET_SRC_IWDG */
    RCC_RSR_WWDGRSTF, /**< \ref RCC_RESET_SRC_WWDG */
    RCC_RSR_LPWRRSTF, /**< \ref RCC_RESET_SRC_LPWR */
};

_Static_assert( (sizeof(rcc_ResetSrcLut) / sizeof(uint32_t)) == RCC_RESET_SRC_CNT, "Rcc: rcc_ResetSrcLut has incorrect size." );

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Returns module SW version
 *
 * \return Module SW version
 */
rcc_ModuleVersion_t Rcc_Get_ModuleVersion( void )
{
    rcc_ModuleVersion_t retVersion;

    retVersion.Major = RCC_MAJOR_VERSION;
    retVersion.Minor = RCC_MINOR_VERSION;
    retVersion.Patch = RCC_PATCH_VERSION;

    return (retVersion);
}


/**
 * \brief Initializes module Rcc
 *
 * This function shall call every necessary sub-module initialization function
 * and set up all the necessary resources for the module to work. In case of
 * failure, the function shall handle it by itself and shall not be transferred
 * to AppMain layer.
 *
 * \param clockConfig [in]: Clock configuration.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Init( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState = RCC_REQUEST_OK;

    if( RCC_NULL_PTR != clockConfig )
    {
        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PeriphActive( RCC_PERIPH_FLASH );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PeriphActive( RCC_PERIPH_SBS );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_FlashPrefetchActive();
        }
        else
        {
            /* Previous step failed */
        }

#if defined (PWR_UCPDR_UCPD_DBDIS)
        /* Disable the internal Pull-Up in Dead Battery pins of UCPD peripheral */
        LL_PWR_DisableUCPDDeadBattery();
#endif

        if( RCC_REQUEST_OK == retState )
        {
            /* Flash wait states valid for every clock frequency and voltage scale
             * while the clock configuration is switched (the old clock is still
             * running, e.g. after a previous Rcc_Init() call) */
            retState = Rcc_Set_FlashLatencySwitch();
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* A PLL cannot be deactivated by hardware while it drives SYSCLK
             * (e.g. after a previous Rcc_Init() call). Move SYSCLK to HSI,
             * which is always enabled and ready, before the voltage scale and
             * the flash wait states are lowered to the new configuration and
             * before any PLL is reconfigured below, so Rcc_Pll_Set_Config() can
             * always turn the targeted PLL off first. */
            retState = Rcc_ClkBus_Set_SysClkSource( RCC_SYSTEM_CLOCK_SOURCE_HSI );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PwrRange( clockConfig );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* Rejects a frequency over the limit of the voltage scale before any PLL is started */
            retState = Rcc_Set_FlashLatency( clockConfig );
        }
        else
        {
            /* Previous step failed */
        }

        /* ICACHE 2-way set associative (reset value; the 1-way mode is the low-power option,
         * RM0481 8.4.4). WAYSEL is writable only while the cache is disabled - a repeated
         * Rcc_Init() keeps the running cache as it is. */
        const uint32_t icacheState = LL_ICACHE_IsEnabled();

        if( RCC_ICACHE_STATE_DISABLED == icacheState )
        {
            LL_ICACHE_SetMode( LL_ICACHE_2WAYS );

            LL_ICACHE_Enable();
        }
        else
        {
            /* Running cache is kept */
        }

#if defined (DCACHE1)
        LL_DCACHE_SetReadBurstType( DCACHE1, LL_DCACHE_READ_BURST_INCR );

        LL_DCACHE_Enable( DCACHE1 );
#endif

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_HseActive( clockConfig->HseClockType );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_HseClk( clockConfig->HseFrequencyHz );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* Clock security system supervises HSE from now on (HSE is ready) */
            retState = Rcc_Set_HseCssState( clockConfig->CssEnable, clockConfig->HseClockType );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_LseConfig( clockConfig->LseClockType, clockConfig->LseDrive );
        }
        else
        {
            /* Previous step failed */
        }

        if( ( RCC_REQUEST_OK    == retState                   ) &&
            ( RCC_LSE_TYPE_NONE != clockConfig->LseClockType )    )
        {
            /* LSE is enabled without waiting for the crystal start-up, running LSE with
             * the same configuration is kept (LSE in backup domain runs over resets) */
            retState = Rcc_ClkSrc_Set_LseActive();
        }
        else
        {
            /* Previous step failed or no LSE input connected */
        }

        for( rcc_PllId_t pllId = RCC_PLL_1; RCC_PLL_CNT > pllId; pllId++ )
        {
            if( RCC_REQUEST_OK == retState )
            {
                retState = Rcc_Pll_Set_Config( pllId, &clockConfig->PllConfig[ pllId ] );
            }
            else
            {
                /* Previous step failed */
            }
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_AHBDivider( clockConfig->AhbDivider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_APB1Divider( clockConfig->Apb1Divider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_APB2Divider( clockConfig->Apb2Divider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_APB3Divider( clockConfig->Apb3Divider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_SysClkSource( clockConfig->SystemClockSource );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PeriphActive( RCC_PERIPH_FLASH );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* Flash latency, SysTick and CMSIS SystemCoreClock depend on processor clock (HCLK) */
            rcc_FreqHz_t hclkFreq = 0u;

            retState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

            if( RCC_REQUEST_OK == retState )
            {
                retState = Rcc_Set_FlashLatencyHclk( hclkFreq );

                if( RCC_REQUEST_OK == retState )
                {
                    retState = Rcc_Set_SysTickInterval( clockConfig->SysTickInterval );
                }
                else
                {
                    /* Previous step failed */
                }
            }
            else
            {
                /* Processor clock is not available */
            }

            if( RCC_REQUEST_OK == retState )
            {
                LL_SetSystemCoreClock( hclkFreq );
            }
            else
            {
                /* Error during initialization process */
            }
        }
        else
        {
            /* Previous step failed */
        }

        for( rcc_ClkOut_Id_t clkOutId = 0u; RCC_CLK_OUT_CNT > clkOutId; clkOutId++ )
        {
            if( RCC_REQUEST_OK == retState )
            {
                /* MCO configuration (return states are not needed to be checked) */
                (void)Rcc_Set_ClkOutSource( clkOutId, clockConfig->McoConfig[ clkOutId ].ClockSource );

                (void)Rcc_Set_ClkOutDivider( clkOutId, clockConfig->McoConfig[ clkOutId ].ClockDivider );
            }
            else
            {
                /* Previous step failed */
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
 * \brief Deinitializes module Rcc
 *
 * This function shall call every necessary sub-module deinitialization function
 * and free all the resources allocated by the module. In case of failure, the
 * function shall handle it by itself and shall not be transferred to AppMain
 * layer.
 *
 * \param clockConfig [in]: Clock configuration.
 */
void Rcc_Deinit( rcc_ConfigStruct_t * const clockConfig )
{
    (void) clockConfig;
}


/**
 * \brief Main task of module Rcc
 *
 * This function shall be called in the main loop of the application or the task
 * scheduler. It shall be called periodically, depending on the module's 
 * requirements.
 */
void Rcc_Task( void )
{
    return;
}


/**
 * \brief Clock configuration structure default value initialization
 *
 * The default configuration is valid for every STM32H5 board: system clock from
 * PLL1 clocked by HSI. External oscillators are board specific and an enabled
 * oscillator takes over its pins (RM0481 13.3.12; LSEON of the backup domain is
 * kept over resets), so HSE and LSE are started only for a board which gives
 * them by the board defines RCC_BOARD_HSE_TYPE / RCC_BOARD_HSE_FREQ_HZ and
 * RCC_BOARD_LSE_TYPE (\ref RCC_DEFAULT_HSE_TYPE, \ref RCC_DEFAULT_LSE_TYPE).
 *
 * \param clockConfig [out]: Pointer to clock configuration structure.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_DefaultConfig( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clockConfig )
    {
        clockConfig->HseClockType      = RCC_DEFAULT_HSE_TYPE;
        clockConfig->HseFrequencyHz    = RCC_DEFAULT_HSE_FREQ_HZ;
        clockConfig->LseClockType      = RCC_DEFAULT_LSE_TYPE;
        clockConfig->LseDrive          = RCC_LSE_DRIVE_MEDIUM_LOW;
        clockConfig->SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_PLL;
        clockConfig->CssEnable         = RCC_FUNCTION_INACTIVE;
        clockConfig->AhbDivider        = RCC_AHB_DIVIDER_1;
        clockConfig->Apb1Divider       = RCC_APB1_DIVIDER_1;
        clockConfig->Apb2Divider       = RCC_APB2_DIVIDER_1;
        clockConfig->Apb3Divider       = RCC_APB3_DIVIDER_1;
        clockConfig->FlashLatency      = RCC_FLASH_LATENCY_4_WS;
        clockConfig->VoltageScaling    = RCC_PWR_VOLTAGE_SCALE_0;
        clockConfig->SysTickInterval   = RCC_DEFAULT_SYSTICK_INTERVAL_MS;

        clockConfig->McoConfig[ RCC_CLK_OUT_MCO1 ].ClockSource  = RCC_CLK_SOURCE_NONE;
        clockConfig->McoConfig[ RCC_CLK_OUT_MCO1 ].ClockDivider = RCC_DEFAULT_CLK_OUT_DIV;

        clockConfig->McoConfig[ RCC_CLK_OUT_MCO2 ].ClockSource  = RCC_CLK_SOURCE_NONE;
        clockConfig->McoConfig[ RCC_CLK_OUT_MCO2 ].ClockDivider = RCC_DEFAULT_CLK_OUT_DIV;

        clockConfig->McoConfig[ RCC_CLK_OUT_LSCO ].ClockSource  = RCC_CLK_SOURCE_NONE;
        clockConfig->McoConfig[ RCC_CLK_OUT_LSCO ].ClockDivider = RCC_DEFAULT_CLK_OUT_DIV;


        clockConfig->PllConfig[ RCC_PLL_1 ].PllSource    = RCC_PLL_SRC_HSI;
        clockConfig->PllConfig[ RCC_PLL_1 ].MDivider     = RCC_DEFAULT_PLL_M_DIV;
        clockConfig->PllConfig[ RCC_PLL_1 ].NMultiplier  = RCC_DEFAULT_PLL_N_MULT;
        clockConfig->PllConfig[ RCC_PLL_1 ].PDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_1 ].QDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_1 ].RDivider     = RCC_DEFAULT_PLL_OUT_DIV;

        clockConfig->PllConfig[ RCC_PLL_2 ].PllSource    = RCC_PLL_SRC_HSI;
        clockConfig->PllConfig[ RCC_PLL_2 ].MDivider     = RCC_DEFAULT_PLL_M_DIV;
        clockConfig->PllConfig[ RCC_PLL_2 ].NMultiplier  = RCC_DEFAULT_PLL_N_MULT;
        clockConfig->PllConfig[ RCC_PLL_2 ].PDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_2 ].QDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_2 ].RDivider     = RCC_DEFAULT_PLL_OUT_DIV;

#if defined(RCC_CR_PLL3ON)
        clockConfig->PllConfig[ RCC_PLL_3 ].PllSource    = RCC_PLL_SRC_HSI;
        clockConfig->PllConfig[ RCC_PLL_3 ].MDivider     = RCC_DEFAULT_PLL_M_DIV;
        clockConfig->PllConfig[ RCC_PLL_3 ].NMultiplier  = RCC_DEFAULT_PLL_N_MULT;
        clockConfig->PllConfig[ RCC_PLL_3 ].PDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_3 ].QDivider     = RCC_DEFAULT_PLL_OUT_DIV;
        clockConfig->PllConfig[ RCC_PLL_3 ].RDivider     = RCC_DEFAULT_PLL_OUT_DIV;
#endif
        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*---------------------- Peripheral clock configuration ----------------------*/

/**
 * \brief Peripheral clock enable request
 *
 * User can request activation of clock for required peripheral. If required
 * peripheral is correctly activated, and required peripheral ID is correct,
 * returned state is "OK". Otherwise returns error.
 *
 * The enumeration consist of all possible peripheral clock sources. User can
 * request activation of required peripheral clock source.
 *
 * If the kernel clock source of the peripheral ID is an internal oscillator
 * (HSI64, HSI48, CSI, LSI) which is not running, the oscillator is started
 * before the clock MUX is switched. External sources (HSE, LSE) and PLL outputs
 * are not started.
 *
 * RTC peripheral IDs (RCC_PERIPH_RTC_HSE_DIV32, _LSE, _LSI) enable the RTC interface clock
 * (RCC_APB3ENR.RTCAPBEN) and the RTC / TAMP kernel clock (RCC_BDCR.RTCEN).
 * RCC_PERIPH_RTC_APB enables the RTC / TAMP register interface clock alone: it neither
 * selects the RTC clock (RCC_BDCR.RTCSEL) nor sets RCC_BDCR.RTCEN, so a module which only
 * accesses the registers (TAMP backup registers) can request it.
 *
 * \warning Some peripherals have connected clock source. (e.g. USB and RNG, all
 *          I2S's ...)
 *
 * \param periphId (in): ID of required peripheral to activate clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (also when the oscillator can not be started
 *         or the clock MUX is set to other source, peripheral clock is not
 *         changed in that case).
 */
rcc_RequestState_t Rcc_Set_PeriphActive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        retState = Rcc_Set_ClkSrcOscActive( rcc_ConfigStruct[ periphId ].ClkSrcId );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    if( RCC_REQUEST_OK == retState )
    {
        rcc_ClkMuxId_t clkMuxId = rcc_ConfigStruct[ periphId ].ClkMuxId;

        if( RCC_CLK_MUX_LIST_CNT > clkMuxId )
        {
            /* Multiplexer set to other source is not changed - peripheral clock is not enabled */
            retState = Rcc_ClkMux_Set_ClkActive( clkMuxId );
        }
        else
        {
            /* Peripheral does not support clock multiplexing. */
        }
    }
    else
    {
        /* Oscillator could not be started or incorrect peripheral ID */
    }

    if( RCC_REQUEST_OK == retState )
    {
        retState = RCC_REQUEST_ERROR;

        rcc_BlockList_t blockId  = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId = rcc_PeriphBlockConfig[ blockId ].ClkBusId;

        if( RCC_CLK_BUS_CNT > clkBusId )
        {
            rcc_RegId_t stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].EnableRegId;
            uint32_t    stateMask  = rcc_PeriphBlockConfig[ blockId ].StateMask;

            if( RCC_UNSUPPORTED_FUNCTION != stateMask )
            {
                /* Activate peripheral by setting "1" to corresponding register */
                Rcc_Set_RegBit( stateRegId, stateMask );

                /* Activate peripheral clock */
                for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
                {
                    regValue = Rcc_Get_RegBit( stateRegId, stateMask);

                    if( 0u != ( regValue & stateMask ) )
                    {
                        retState = RCC_REQUEST_OK;
                        break;
                    }
                    else
                    {
                        retState = RCC_REQUEST_ERROR;
                    }
                }
            }
            else
            {
                retState = RCC_REQUEST_OK;
            }
        }
        else
        {
            /* No action required */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    const rcc_FunctionState_t rtcKernelClk = Rcc_Get_RtcKernelClkUsed( periphId );

    if( ( RCC_REQUEST_OK      == retState     ) &&
        ( RCC_FUNCTION_ACTIVE == rtcKernelClk )    )
    {
        /* RTC kernel clock enable (RCC_BDCR.RTCEN) after the RTC clock selection */
        retState = Rcc_Set_RtcKernelClkState( RCC_FUNCTION_ACTIVE );
    }
    else
    {
        /* Previous step failed or peripheral without RTC kernel clock enable */
    }

    return ( retState );
}


/**
 * \brief Peripheral clock disable request
 *
 * User can request de-activation of clock for required peripheral. If required
 * peripheral is correctly de-activated, and required peripheral ID is correct,
 * returned state is "OK". Otherwise returns error. The kernel clock multiplexer of
 * the peripheral is released (default source), so the peripheral can be activated
 * with another kernel clock later. RTC / peripheral clock (CKPER) selection is kept
 * (RTCSEL is write-once until backup domain reset, CKPER is shared) and a multiplexer
 * shared with another enabled peripheral block (ADCDACSEL of ADC and DAC) is kept.
 * RTC peripheral IDs (RCC_PERIPH_RTC_xxx) disable the RTC / TAMP kernel clock
 * (RCC_BDCR.RTCEN) first, the interface clock is disabled only if it succeeded.
 * RCC_PERIPH_RTC_APB disables the RTC / TAMP register interface clock only (shared with
 * the RTC, the RTC kernel clock is not touched).
 *
 * \param periphId (in): ID of required peripheral to de-activate clock source
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PeriphInactive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        stateMask  = rcc_PeriphBlockConfig[ blockId ].StateMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].EnableRegId;

        const rcc_FunctionState_t rtcKernelClk = Rcc_Get_RtcKernelClkUsed( periphId );

        if( RCC_FUNCTION_ACTIVE == rtcKernelClk )
        {
            /* RTC kernel clock disable (RCC_BDCR.RTCEN) before the RTC interface clock */
            retState = Rcc_Set_RtcKernelClkState( RCC_FUNCTION_INACTIVE );
        }
        else
        {
            /* Peripheral without RTC kernel clock enable */
            retState = RCC_REQUEST_OK;
        }

        if( RCC_REQUEST_OK != retState )
        {
            /* RTC kernel clock disable failed, interface clock is kept */
        }
        else if( RCC_UNSUPPORTED_FUNCTION != stateMask )
        {
            Rcc_Reset_RegBit( stateRegId, stateMask );

            for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                regValue = Rcc_Get_RegBit( stateRegId, stateMask);

                if( 0u == regValue )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    retState = RCC_REQUEST_ERROR;
                }
            }
        }
        else
        {
            retState = RCC_REQUEST_OK;
        }

        /* Kernel clock multiplexer back to the default source */
        const rcc_ClkMuxId_t      clkMuxId  = rcc_ConfigStruct[ periphId ].ClkMuxId;
        const rcc_FunctionState_t muxShared = Rcc_Get_ClkMuxShared( periphId );

        if( ( RCC_REQUEST_OK        == retState  ) &&
            ( RCC_CLK_MUX_LIST_CNT  >  clkMuxId  ) &&
            ( RCC_BLOCK_RTC         != blockId   ) &&
            ( RCC_FUNCTION_INACTIVE == muxShared )    )
        {
            retState = Rcc_ClkMux_Set_ClkInactive( clkMuxId );
        }
        else
        {
            /* Clock disable failed, no multiplexer, RTC / CKPER selection or multiplexer
               shared with another enabled peripheral block */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading state of peripheral reset state
 *
 * Peripherals clocks can activated or deactivated. This function can be used
 * by user to read this activation status. RTC peripheral IDs (RCC_PERIPH_RTC_xxx)
 * are reported active only with enabled interface clock (RCC_APB3ENR.RTCAPBEN)
 * and kernel clock (RCC_BDCR.RTCEN).
 *
 * \param periphId   (in): ID of required peripheral to be inactive in low power mode
 * \param funcState (out): State of peripheral activation
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PeriphState( rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( ( RCC_PERIPH_ID_CNT > periphId  ) &&
        ( RCC_NULL_PTR     != funcState )    )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        stateMask  = rcc_PeriphBlockConfig[ blockId ].StateMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].EnableRegId;

        if( RCC_UNSUPPORTED_FUNCTION != stateMask )
        {
            regValue = Rcc_Get_RegBit( stateRegId, stateMask );

            if( 0u == regValue )
            {
                *funcState = RCC_FUNCTION_INACTIVE;
            }
            else
            {
                *funcState = RCC_FUNCTION_ACTIVE;
            }

            retState = RCC_REQUEST_OK;
        }
        else
        {
            *funcState = RCC_FUNCTION_ACTIVE;

            retState = RCC_REQUEST_OK;
        }

        const rcc_FunctionState_t rtcKernelClk = Rcc_Get_RtcKernelClkUsed( periphId );

        if( ( RCC_FUNCTION_ACTIVE == rtcKernelClk ) &&
            ( RCC_FUNCTION_ACTIVE == *funcState   )    )
        {
            /* RTC is active only with enabled interface and kernel clock */
            *funcState = Rcc_Get_RtcKernelClkState();
        }
        else
        {
            /* Peripheral without RTC kernel clock enable or interface clock disabled */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Returns clock frequency for selected peripheral.
 *
 * \param periphId   [in]: ID of required peripheral
 * \param periphClk [out]: Value of frequency for selected peripheral in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error. A PLL output of a stopped PLL or a disabled
 *         output has no clock: OK with frequency 0 Hz.
 */
rcc_RequestState_t Rcc_Get_PeriphClk( rcc_PeriphId_t periphId, rcc_FreqHz_t * const periphClk )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( ( RCC_PERIPH_ID_CNT > periphId  ) &&
        ( RCC_NULL_PTR     != periphClk )    )
    {
        const rcc_ClkSrcId_t periphClkSrcId = rcc_ConfigStruct[ periphId ].ClkSrcId;

        if ( ( RCC_NULL_PTR   != rcc_PeriphClkSrcConfig[ periphClkSrcId ].ClkSrcCallback ) &&
             ( RCC_CLK_SRC_CNT > periphClkSrcId                                          )    )
        {
            returnState = rcc_PeriphClkSrcConfig[ periphClkSrcId ].ClkSrcCallback( periphClk );
        }
        else
        {
            *periphClk = 0u;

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
 * \brief Returns clock source for selected peripheral.
 *
 * For peripherals that can use different clock sources through clock
 * multiplexer, any of enumeration in its range can be used. For example for
 * USART1 can be used any of \c RCC_PERIPH_USART1_PCLK2, \c RCC_PERIPH_USART1_PLL2Q,
 * \c RCC_PERIPH_USART1_HSI, \c RCC_PERIPH_USART1_LSE or \c RCC_PERIPH_USART1_CSI
 * can be used and correct enumeration will be returned.
 *
 * \param periphId      [in]: ID of required peripheral
 * \param periphClkSrc [out]: Pointer to store peripheral ID matching the actually selected clock source. Must not be RCC_NULL_PTR.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PeriphClkSrc( rcc_PeriphId_t periphId, rcc_PeriphId_t * const periphClkSrc )
{
    rcc_RequestState_t returnState     = RCC_REQUEST_ERROR;
    rcc_ClkMuxId_t     clkMuxId        = RCC_CLK_MUX_LIST_CNT;
    rcc_PeriphId_t     foundPeriphId   = RCC_PERIPH_ID_CNT;

    if( ( RCC_PERIPH_ID_CNT > periphId     ) &&
        ( RCC_NULL_PTR     != periphClkSrc )    )
    {
        const rcc_ClkMuxId_t  periphClkMuxId = rcc_ConfigStruct[ periphId ].ClkMuxId;
        const rcc_BlockList_t blockId        = rcc_ConfigStruct[ periphId ].BlockId;

        if ( RCC_CLK_MUX_LIST_CNT > periphClkMuxId )
        {
            returnState = Rcc_ClkMux_Get_ClkSrc( periphClkMuxId, &clkMuxId );

            if( RCC_REQUEST_OK == returnState )
            {
                /* Search peripheral entry of the same block with currently selected clock multiplexer input */
                for( rcc_PeriphId_t periphSearchId = (rcc_PeriphId_t)0u; ( RCC_PERIPH_ID_CNT > periphSearchId ) && ( RCC_PERIPH_ID_CNT == foundPeriphId ); periphSearchId ++ )
                {
                    if( ( blockId  == rcc_ConfigStruct[ periphSearchId ].BlockId  ) &&
                        ( clkMuxId == rcc_ConfigStruct[ periphSearchId ].ClkMuxId )    )
                    {
                        foundPeriphId = periphSearchId;
                    }
                    else
                    {
                        /* No action required */
                    }
                }

                if( RCC_PERIPH_ID_CNT > foundPeriphId )
                {
                    *periphClkSrc = foundPeriphId;
                }
                else
                {
                    returnState = RCC_REQUEST_ERROR;
                }
            }
            else
            {
                /* Previous step failed */
            }
        }
        else
        {
            *periphClkSrc = periphId;

            returnState = RCC_REQUEST_OK;
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Peripheral reset enable request
 *
 * User can request activation of reset for required peripheral. If required
 * peripheral is correctly switched to reset state, and required peripheral ID
 * is correct, returned state is "OK". Otherwise returns error.
 *
 * \param periphId (in): ID of required peripheral to activate reset
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (also for peripheral without reset control,
 *         no register is changed in that case).
 */
rcc_RequestState_t Rcc_Set_ResetActive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( ( RCC_PERIPH_ID_CNT        >  periphId                                                       ) &&
        ( RCC_UNSUPPORTED_FUNCTION != rcc_PeriphBlockConfig[ rcc_ConfigStruct[ periphId ].BlockId ].RstCtrlMask ) )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        resetMask  = rcc_PeriphBlockConfig[ blockId ].RstCtrlMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].ResetRegId;

        Rcc_Set_RegBit( stateRegId, resetMask );

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            regValue = Rcc_Get_RegBit( stateRegId, resetMask);

            if( 0u != regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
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
 * \brief Peripheral reset disable request
 *
 * User can request activation of reset for required peripheral. If required
 * peripheral is correctly switched from reset state, and required peripheral ID
 * is correct, returned state is "OK". Otherwise returns error.
 *
 * \param periphId (in): ID of required peripheral to deactivate reset
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error. Peripheral without reset control is never
 *         in reset - "OK" is returned without register access.
 */
rcc_RequestState_t Rcc_Set_ResetInactive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( ( RCC_PERIPH_ID_CNT        >  periphId                                                       ) &&
        ( RCC_UNSUPPORTED_FUNCTION == rcc_PeriphBlockConfig[ rcc_ConfigStruct[ periphId ].BlockId ].RstCtrlMask ) )
    {
        /* Peripheral without reset control */
        retState = RCC_REQUEST_OK;
    }
    else if( RCC_PERIPH_ID_CNT > periphId )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        resetMask  = rcc_PeriphBlockConfig[ blockId ].RstCtrlMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].ResetRegId;

        Rcc_Reset_RegBit( stateRegId, resetMask );

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            regValue = Rcc_Get_RegBit( stateRegId, resetMask);

            if( 0u == regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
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
 * \brief Reading state of peripheral reset state
 *
 * Peripherals can be reset. This function can be used by user to read this
 * reset status.
 *
 * \param periphId   (in): ID of required peripheral to be inactive in low power mode
 * \param funcState (out): State of peripheral activation
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ResetState( rcc_PeriphId_t periphId, rcc_FunctionState_t *funcState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( ( RCC_PERIPH_ID_CNT > periphId  ) &&
        ( RCC_NULL_PTR     != funcState )    )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        stateMask  = rcc_PeriphBlockConfig[ blockId ].RstCtrlMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].ResetRegId;

        if( RCC_UNSUPPORTED_FUNCTION != stateMask )
        {
            regValue = Rcc_Get_RegBit( stateRegId, stateMask);
        }
        else
        {
            /* Peripheral without reset control is never in reset */
            regValue = 0u;
        }

        if( 0u == regValue )
        {
            *funcState = RCC_FUNCTION_INACTIVE;
        }
        else
        {
            *funcState = RCC_FUNCTION_ACTIVE;
        }

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/*------------------------- Power mode configuration -------------------------*/

/**
 * \brief Enable peripheral in sleep mode
 *
 * User can request peripheral active state in sleep mode.
 * If required peripheral is correctly configured, and required peripheral ID
 * is correct, returned state is "OK". Otherwise returns error.
 *
 * \param periphId (in): ID of required peripheral to be active in low power mode
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_SleepActive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        sleepMask  = rcc_PeriphBlockConfig[ blockId ].LpCtrlMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].SleepRegId;

        if( RCC_UNSUPPORTED_FUNCTION != sleepMask )
        {
            Rcc_Set_RegBit( stateRegId, sleepMask );

            for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                regValue = Rcc_Get_RegBit( stateRegId, sleepMask);

                if( 0u != regValue )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    retState = RCC_REQUEST_ERROR;
                }
            }
        }
        else
        {
            retState = RCC_REQUEST_OK;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Disable peripheral in low power mode
 *
 * User can request peripheral inactive state in sleep mode.
 * If required peripheral is correctly configured, and required peripheral ID
 * is correct, returned state is "OK". Otherwise returns error.
 *
 * \param periphId (in): ID of required peripheral to be inactive in low power mode
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_SleepInactive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState      = RCC_REQUEST_ERROR;
    volatile uint32_t  registerValue = 0u;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        uint32_t        sleepMask  = rcc_PeriphBlockConfig[ blockId ].LpCtrlMask;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].SleepRegId;

        if( RCC_UNSUPPORTED_FUNCTION != sleepMask )
        {
            Rcc_Reset_RegBit( stateRegId, sleepMask );

            for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                registerValue = Rcc_Get_RegBit( stateRegId, sleepMask);

                if( 0u == registerValue )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    retState = RCC_REQUEST_ERROR;
                }
            }
        }
        else
        {
            retState = RCC_REQUEST_OK;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reading state of activation peripheral in sleep mode
 *
 * Peripherals can be configured to be active in sleep mode. This function can
 * be used by user to read this activation status.
 *
 * \param periphId   (in): ID of required peripheral to be inactive in low power mode
 * \param funcState (out): State of peripheral activation
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_SleepState( rcc_PeriphId_t periphId, rcc_FunctionState_t *funcState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    volatile uint32_t  regValue = 0u;

    if( ( RCC_PERIPH_ID_CNT > periphId  ) &&
        ( RCC_NULL_PTR     != funcState )    )
    {
        rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        rcc_ClkBusId_t  clkBusId   = rcc_PeriphBlockConfig[ blockId ].ClkBusId;
        rcc_RegId_t     stateRegId = rcc_ClkBusConfigStruct[ clkBusId ].SleepRegId;
        uint32_t        stateMask  = rcc_PeriphBlockConfig[ blockId ].LpCtrlMask;

        if( RCC_UNSUPPORTED_FUNCTION != stateMask )
        {
            regValue = Rcc_Get_RegBit( stateRegId, stateMask );

            if( 0u == regValue )
            {
                *funcState = RCC_FUNCTION_INACTIVE;
            }
            else
            {
                *funcState = RCC_FUNCTION_ACTIVE;
            }

            retState = RCC_REQUEST_OK;
        }
        else
        {
            *funcState = RCC_FUNCTION_ACTIVE;

            retState = RCC_REQUEST_OK;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*------------------------- Clock buses configuration ------------------------*/

/**
 * \brief Function used for setting clock bus divider
 *
 * User can set required clock bus divider. If required clock bus ID and
 * divider are correct, returned state is "OK". Otherwise returns error.
 *
 * \param clkBusId      [in]: ID of required clock bus
 * \param clkBusDivider [in]: Required clock bus divider
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkBusDivider( rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t clkBusDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_CLK_BUS_AHB1 == clkBusId ) ||
        ( RCC_CLK_BUS_AHB2 == clkBusId )    )
    {
        retState = Rcc_Set_AhbDivider( clkBusDivider );
    }
#if defined(AHB4PERIPH_BASE)
    else if( RCC_CLK_BUS_AHB4 == clkBusId )
    {
        retState = Rcc_Set_AhbDivider( clkBusDivider );
    }
#endif
    else if( ( RCC_CLK_BUS_APB1_1 == clkBusId ) ||
             ( RCC_CLK_BUS_APB1_2 == clkBusId )    )
    {
        retState = Rcc_ClkBus_Set_APB1Divider( clkBusDivider );
    }
    else if( RCC_CLK_BUS_APB2 == clkBusId )
    {
        retState = Rcc_ClkBus_Set_APB2Divider( clkBusDivider );
    }
    else if( RCC_CLK_BUS_APB3 == clkBusId )
    {
        retState = Rcc_ClkBus_Set_APB3Divider( clkBusDivider );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Function used for getting clock bus divider
 *
 * User can get current clock bus divider. If required clock bus ID is correct,
 * returned state is "OK". Otherwise returns error.
 *
 * \param clkBusId      [in]: ID of required clock bus
 * \param clkBusDivider [out]: Current clock bus divider
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkBusDivider( rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t * const clkBusDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_CLK_BUS_AHB1 == clkBusId ) ||
        ( RCC_CLK_BUS_AHB2 == clkBusId )    )
    {
        retState = Rcc_ClkBus_Get_AHBDivider( (rcc_AHB_Div_t*) clkBusDivider );
    }
#if defined(AHB4PERIPH_BASE)
    else if( RCC_CLK_BUS_AHB4 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_AHBDivider( (rcc_AHB_Div_t*) clkBusDivider );
    }
#endif
    else if( ( RCC_CLK_BUS_APB1_1 == clkBusId ) ||
             ( RCC_CLK_BUS_APB1_2 == clkBusId )    )
    {
        retState = Rcc_ClkBus_Get_APB1Divider( (rcc_APB1_Div_t*) clkBusDivider );
    }
    else if( RCC_CLK_BUS_APB2 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_APB2Divider( (rcc_APB2_Div_t*) clkBusDivider );
    }
    else if( RCC_CLK_BUS_APB3 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_APB3Divider( (rcc_APB3_Div_t*) clkBusDivider );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Function used for getting clock bus frequency
 *
 * User can get current clock bus frequency. If required clock bus ID is correct,
 * returned state is "OK". Otherwise returns error.
 *
 * \param clkBusId   [in]: ID of required clock bus
 * \param clkBusFreq [out]: Current clock bus frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkBusClk( rcc_ClkBusId_t clkBusId, rcc_FreqHz_t * const clkBusFreq )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_CLK_BUS_AHB1 == clkBusId ) ||
        ( RCC_CLK_BUS_AHB2 == clkBusId )    )
    {
        retState = Rcc_ClkBus_Get_AHBClk( clkBusFreq );
    }
#if defined(AHB4PERIPH_BASE)
    else if( RCC_CLK_BUS_AHB4 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_AHBClk( clkBusFreq );
    }
#endif
    else if( ( RCC_CLK_BUS_APB1_1 == clkBusId ) ||
             ( RCC_CLK_BUS_APB1_2 == clkBusId )    )
    {
        retState = Rcc_ClkBus_Get_APB1Clk( clkBusFreq );
    }
    else if( RCC_CLK_BUS_APB2 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_APB2Clk( clkBusFreq );
    }
    else if( RCC_CLK_BUS_APB3 == clkBusId )
    {
        retState = Rcc_ClkBus_Get_APB3Clk( clkBusFreq );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*------------------ Power range and latency configuration -------------------*/

/**
 * \brief Function used for power range configuration
 *
 * Power range configuration is dependent on expected core clock (SYSCLK) and
 * must be updated before setting this clock over 80MHz.
 *
 * \cond INTERNAL
 * Recommended number of wait states and programming delay
 *  ===============================================================================================================
 * | Number of wait states | Programming delay |   VOS3 range   |   VOS2 range   |   VOS1 range   |   VOS0 range   |
 * |        (LATENCY)      |    (WRHIGHFREQ)   | 0.95 to 1.05 V | 1.05 to 1.15 V | 1.15 to 1.26 V | 1.30 to 1.40 V |
 * |=======================|===================|================|================|================|================|
 * |          0 WS         |                   | 0 to 20 MHz    | 0 to 30 MHz    | 0 to 34 MHz    | 0 to 42 MHz    |
 * | (1 FLASH clock cycle) |                   |                |                |                |                |
 * |-----------------------|        00         |----------------|----------------|----------------|----------------|
 * |          1 WS         |                   | 20 to 40 MHz   | 30 to 60 MHz   | 34 to 68 MHz   | 42 to 84 MHz   |
 * | (2 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|-------------------|----------------|----------------|----------------|----------------|
 * |          2 WS         |                   | 40 to 60 MHz   | 60 to 90 MHz   | 68 to 102 MHz  | 84 to 126 MHz  |
 * | (2 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|        01         |----------------|----------------|----------------|----------------|
 * |          3 WS         |                   | 60 to 80 MHz   | 90 to 120 MHz  | 102 to 136 MHz | 126 to 168 MHz |
 * | (3 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|-------------------|----------------|----------------|----------------|----------------|
 * |          4 WS         |                   | 80 to 100 MHz  | 120 to 150 MHz | 136 to 170 MHz | 168 to 210 MHz |
 * | (4 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|        10         |----------------|----------------|----------------|----------------|
 * |          5 WS         |                   | N/A            | N/A            | 170 to 200 MHz | 210 to 250 MHz |
 * | (5 FLASH clock cycles)|                   |                |                |                |                |
 *  ===============================================================================================================
 * \endcond
 *
* \param clockConfig [in]: Configuration structure
* \return State of request execution. Returns "OK" if request was success,
*         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PwrRange( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != clockConfig )
    {
        LL_PWR_SetRegulVoltageScaling( clockConfig->VoltageScaling );

        /* Requested scale is written and regulator reached it (VOSRDY) */
        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t voltageScalingRegValue = LL_PWR_GetRegulVoltageScaling();
            const uint32_t voltageReadyFlag       = LL_PWR_IsActiveFlag_VOS();

            if( ( clockConfig->VoltageScaling == voltageScalingRegValue ) &&
                ( 0u                          != voltageReadyFlag       )    )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Voltage scaling has not been reached yet, keep return state as error */
                retState = RCC_REQUEST_ERROR;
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
 * \brief Function used to flash wait states ("delay") configuration.
 *
 * The flash wait state is dependent on expected core frequency (SYSCLK). The
 * purpose of this functionality is to delay between accessing FLASH memory.
 * The programming delay (WRHIGHFREQ) of the wait states is set with them.
 * The range of wait states can be seen below:
 *
 * \cond INTERNAL
 * Recommended number of wait states and programming delay
 *  ===============================================================================================================
 * | Number of wait states | Programming delay |   VOS3 range   |   VOS2 range   |   VOS1 range   |   VOS0 range   |
 * |        (LATENCY)      |    (WRHIGHFREQ)   | 0.95 to 1.05 V | 1.05 to 1.15 V | 1.15 to 1.26 V | 1.30 to 1.40 V |
 * |=======================|===================|================|================|================|================|
 * |          0 WS         |                   | 0 to 20 MHz    | 0 to 30 MHz    | 0 to 34 MHz    | 0 to 42 MHz    |
 * | (1 FLASH clock cycle) |                   |                |                |                |                |
 * |-----------------------|        00         |----------------|----------------|----------------|----------------|
 * |          1 WS         |                   | 20 to 40 MHz   | 30 to 60 MHz   | 34 to 68 MHz   | 42 to 84 MHz   |
 * | (2 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|-------------------|----------------|----------------|----------------|----------------|
 * |          2 WS         |                   | 40 to 60 MHz   | 60 to 90 MHz   | 68 to 102 MHz  | 84 to 126 MHz  |
 * | (2 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|        01         |----------------|----------------|----------------|----------------|
 * |          3 WS         |                   | 60 to 80 MHz   | 90 to 120 MHz  | 102 to 136 MHz | 126 to 168 MHz |
 * | (3 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|-------------------|----------------|----------------|----------------|----------------|
 * |          4 WS         |                   | 80 to 100 MHz  | 120 to 150 MHz | 136 to 170 MHz | 168 to 210 MHz |
 * | (4 FLASH clock cycles)|                   |                |                |                |                |
 * |-----------------------|        10         |----------------|----------------|----------------|----------------|
 * |          5 WS         |                   | N/A            | N/A            | 170 to 200 MHz | 210 to 250 MHz |
 * | (5 FLASH clock cycles)|                   |                |                |                |                |
 *  ===============================================================================================================
 * \endcond
 *
 * \param clockConfig [in]: Configuration structure
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_FlashLatency( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState       = RCC_REQUEST_OK;
    rcc_FreqHz_t       expectedSysClk = 0u;

    retState = Rcc_Get_ExpectedSysClkFrequency( clockConfig, &expectedSysClk );

    uint32_t latency = LL_FLASH_LATENCY_0;  /* default value 0WS */

    /* Frequency cannot be equal to 0 */
    if( ( 0u           == expectedSysClk ) ||
        ( RCC_NULL_PTR == clockConfig    )    )
    {
        retState = RCC_REQUEST_ERROR;
    }
    else
    {
        const uint32_t voltageScaling = LL_PWR_GetRegulVoltageScaling();

        if( LL_PWR_REGU_VOLTAGE_SCALE0 == voltageScaling )
        {
            if (expectedSysClk <= UTILS_SCALE0_LATENCY0_FREQ)
            {
                /* 0 < HCLK <= 42 => 0WS (1 CPU cycles) : Do nothing, keep latency to default  LL_FLASH_LATENCY_0 */
            }
            else if ((expectedSysClk <= UTILS_SCALE0_LATENCY1_FREQ))
            {
                /* 42 < HCLK <=84  => 1WS (2 CPU cycles) */
                latency = LL_FLASH_LATENCY_1;
            }
            else if (expectedSysClk <= UTILS_SCALE0_LATENCY2_FREQ)
            {
                /* 84 < HCLK <= 126 => 2WS (3 CPU cycles) */
                latency = LL_FLASH_LATENCY_2;
            }
            else if (expectedSysClk <= UTILS_SCALE0_LATENCY3_FREQ)
            {
                /* 126 < HCLK <= 168 => 3WS (4 CPU cycles) */
                latency = LL_FLASH_LATENCY_3;
            }
            else if (expectedSysClk <= UTILS_SCALE0_LATENCY4_FREQ)
            {
                /* 168 < HCLK <= 210 => 4WS (5 CPU cycles) */
                latency = LL_FLASH_LATENCY_4;
            }
            else if (expectedSysClk <= UTILS_SCALE0_LATENCY5_FREQ)
            {
                /* 210 < HCLK <= 250 => 5WS (6 CPU cycles) */
                latency = LL_FLASH_LATENCY_5;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
            }
        }
        else if( LL_PWR_REGU_VOLTAGE_SCALE1 == voltageScaling )
        {
            if (expectedSysClk <= UTILS_SCALE1_LATENCY0_FREQ)
            {
                /* 0 < HCLK <= 34 => 0WS (1 CPU cycles) : Do nothing, keep latency to default  LL_FLASH_LATENCY_0 */
            }
            else if (expectedSysClk <= UTILS_SCALE1_LATENCY1_FREQ)
            {
                /* 34 < HCLK <=68  => 1WS (2 CPU cycles) */
                latency = LL_FLASH_LATENCY_1;
            }
            else if (expectedSysClk <= UTILS_SCALE1_LATENCY2_FREQ)
            {
                /* 68 < HCLK <= 102 => 2WS (3 CPU cycles) */
                latency = LL_FLASH_LATENCY_2;
            }
            else if (expectedSysClk <= UTILS_SCALE1_LATENCY3_FREQ)
            {
                /* 102 < HCLK <= 136 => 3WS (4 CPU cycles) */
                latency = LL_FLASH_LATENCY_3;
            }
            else if (expectedSysClk <= UTILS_SCALE1_LATENCY4_FREQ)
            {
                /* 136 < HCLK <= 170 => 4WS (5 CPU cycles) */
                latency = LL_FLASH_LATENCY_4;
            }
            else if (expectedSysClk <= UTILS_SCALE1_LATENCY5_FREQ)
            {
                /* 170 < HCLK <= 200 => 5WS (6 CPU cycles) */
                latency = LL_FLASH_LATENCY_5;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
            }
        }
        else if( LL_PWR_REGU_VOLTAGE_SCALE2 == voltageScaling )
        {
            if (expectedSysClk <= UTILS_SCALE2_LATENCY0_FREQ)
            {
                /* 0 < HCLK <= 30 => 0WS (1 CPU cycles) : Do nothing, keep latency to default  LL_FLASH_LATENCY_0 */
            }
            else if (expectedSysClk <= UTILS_SCALE2_LATENCY1_FREQ)
            {
                /* 30 < HCLK <= 60 => 1WS (2 CPU cycles) */
                latency = LL_FLASH_LATENCY_1;
            }
            else if (expectedSysClk <= UTILS_SCALE2_LATENCY2_FREQ)
            {
                /* 60 < HCLK <= 90 => 2WS (3 CPU cycles) */
                latency = LL_FLASH_LATENCY_2;
            }
            else if (expectedSysClk <= UTILS_SCALE2_LATENCY3_FREQ)
            {
                /* 90 < HCLK <= 120 => 3WS (4 CPU cycles) */
                latency = LL_FLASH_LATENCY_3;
            }
            else if (expectedSysClk <= UTILS_SCALE2_LATENCY4_FREQ)
            {
                /* 120 < HCLK <= 150 => 4WS (5 CPU cycles) */
                latency = LL_FLASH_LATENCY_4;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
            }
        }
        else /* Voltage Scale 3 */
        {
            if (expectedSysClk  <= UTILS_SCALE3_LATENCY0_FREQ)
            {
                /* 0 < HCLK <= 20 => 0WS (1 CPU cycles) : Do nothing, keep latency to default  LL_FLASH_LATENCY_0 */
            }
            else if (expectedSysClk <= UTILS_SCALE3_LATENCY1_FREQ)
            {
                /* 20 < HCLK <= 40 => 1WS (2 CPU cycles) */
                latency = LL_FLASH_LATENCY_1;
            }
            else if (expectedSysClk <= UTILS_SCALE3_LATENCY2_FREQ)
            {
                /* 40 < HCLK <= 60 => 2WS (3 CPU cycles) */
                latency = LL_FLASH_LATENCY_2;
            }
            else if (expectedSysClk <= UTILS_SCALE3_LATENCY3_FREQ)
            {
                /* 60 < HCLK <= 80 => 3WS (4 CPU cycles) */
                latency = LL_FLASH_LATENCY_3;
            }
            else if (expectedSysClk <= UTILS_SCALE3_LATENCY4_FREQ)
            {
                /* 80 < HCLK <= 100 => 4WS (5 CPU cycles) */
                latency = LL_FLASH_LATENCY_4;
            }
            else
            {
                retState = RCC_REQUEST_ERROR;
            }
        }
    }

    if( RCC_REQUEST_ERROR != retState )
    {
        LL_FLASH_SetLatency( latency );

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            uint32_t regValue = LL_FLASH_GetLatency();

            if( latency == regValue )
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

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_FlashProgDelay();
        }
        else
        {
            /* Wait states not applied */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Raises the flash wait states to the value valid for every clock frequency and voltage scale.
 *
 * Used before SYSCLK is moved to HSI by \ref Rcc_Init, so the flash is read with
 * enough wait states by the old clock, by the transition and by the new clock.
 * Higher actual wait states are kept.
 *
 * \return State of request execution. Returns "OK" if the wait states are valid
 *         for the transition, otherwise return error.
 */
static rcc_RequestState_t Rcc_Set_FlashLatencySwitch( void )
{
    rcc_RequestState_t retState      = RCC_REQUEST_OK;
    const uint32_t     actualLatency = Rcc_Get_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY_Msk );

    if( RCC_FLASH_LATENCY_SWITCH > actualLatency )
    {
        Rcc_Set_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY_Msk, RCC_FLASH_LATENCY_SWITCH );

        retState = RCC_REQUEST_ERROR;

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t regValue = Rcc_Get_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY_Msk );

            if( RCC_FLASH_LATENCY_SWITCH == regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Latency has not yet been applied, keep return state as error */
            }
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_FlashProgDelay();
        }
        else
        {
            /* Wait states not applied */
        }
    }
    else
    {
        /* Actual wait states are valid for every clock */
    }

    return ( retState );
}


/**
 * \brief Sets the flash wait states and the programming delay for a processor clock (HCLK).
 *
 * The wait states are selected from HCLK and the actual voltage scale by LL_SetFlashLatency(), which
 * reads the value back. The programming delay follows the wait states.
 *
 * \param hclkFreq [in]: Processor clock (HCLK) frequency in Hz the flash has to be read with
 *
 * \return State of request execution. Returns "OK" if the wait states and the programming delay are
 *         applied, otherwise return error.
 */
static rcc_RequestState_t Rcc_Set_FlashLatencyHclk( rcc_FreqHz_t hclkFreq )
{
    rcc_RequestState_t retState     = RCC_REQUEST_ERROR;
    const ErrorStatus  latencyState = LL_SetFlashLatency( hclkFreq );

    if( SUCCESS == latencyState )
    {
        /* Programming delay for the wait states set by LL_SetFlashLatency() */
        retState = Rcc_Set_FlashProgDelay();
    }
    else
    {
        /* Flash latency configuration failed */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures AHB divider, keeps flash wait states, SystemCoreClock and SysTick interval consistent.
 *
 * HCLK changes with the AHB divider. When HCLK grows, the flash wait states (and the programming delay)
 * for the new HCLK are set before the divider is written; when HCLK falls, they are lowered after the
 * divider is written. If the divider write fails after the wait states were raised, the higher wait
 * states are kept (safe for the unchanged HCLK). After the divider is applied SystemCoreClock is
 * refreshed and the SysTick interval, if SysTick is running, is configured again for the new HCLK.
 * When the divider is not applied or HCLK is not available, SystemCoreClock and SysTick stay unchanged.
 *
 * \param clkBusDivider [in]: Required AHB divider
 *
 * \return State of request execution. Returns "OK" if the divider was applied and the dependent
 *         settings were updated, otherwise return error.
 */
static rcc_RequestState_t Rcc_Set_AhbDivider( rcc_ClkBusDiv_t clkBusDivider )
{
    rcc_RequestState_t retState        = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       sysClkFreq      = 0u;
    rcc_FreqHz_t       oldHclkFreq     = 0u;
    rcc_Time_ms_t      sysTickInterval = 0u;

    const rcc_RequestState_t sysClkState   = Rcc_ClkBus_Get_SysClk( &sysClkFreq );
    const rcc_RequestState_t oldHclkState  = Rcc_ClkBus_Get_AHBClk( &oldHclkFreq );
    const rcc_RequestState_t intervalState = Rcc_Get_SysTickInterval( &sysTickInterval );
    const uint32_t           sysTickEnable = SysTick->CTRL & SysTick_CTRL_ENABLE_Msk;

    if( ( RCC_REQUEST_OK == sysClkState  ) &&
        ( RCC_REQUEST_OK == oldHclkState )    )
    {
        const rcc_FreqHz_t newHclkFreq = __LL_RCC_CALC_HCLK_FREQ( sysClkFreq, clkBusDivider );

        retState = RCC_REQUEST_OK;

        if( newHclkFreq > oldHclkFreq )
        {
            /* Faster flash access first, so the flash is never read too fast */
            retState = Rcc_Set_FlashLatencyHclk( newHclkFreq );
        }
        else
        {
            /* HCLK is not raised - wait states are not raised */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* If this write fails after the wait states were raised, the higher wait states stay (safe) */
            retState = Rcc_ClkBus_Set_AHBDivider( clkBusDivider );
        }
        else
        {
            /* Wait states not raised - divider not written */
        }

        if( ( RCC_REQUEST_OK == retState ) &&
            ( newHclkFreq     < oldHclkFreq ) )
        {
            /* Slower flash access only after HCLK fell; failure keeps the higher wait states (safe) */
            retState = Rcc_Set_FlashLatencyHclk( newHclkFreq );
        }
        else
        {
            /* HCLK is not lowered or the divider is not applied */
        }

        if( RCC_REQUEST_OK == retState )
        {
            rcc_FreqHz_t             hclkFreq = 0u;
            const rcc_RequestState_t clkState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

            if( RCC_REQUEST_OK == clkState )
            {
                LL_SetSystemCoreClock( hclkFreq );
            }
            else
            {
                /* Processor clock is not available - SystemCoreClock not changed */
                retState = RCC_REQUEST_ERROR;
            }

            if( ( RCC_REQUEST_OK == retState     ) &&
                ( 0u             != sysTickEnable ) &&
                ( RCC_REQUEST_OK == intervalState ) &&
                ( 0u              < sysTickInterval ) )
            {
                /* SysTick runs from HCLK - same interval needs a new reload value */
                retState = Rcc_Set_SysTickInterval( sysTickInterval );
            }
            else
            {
                /* SysTick is not configured (or HCLK unknown) - left alone */
            }
        }
        else
        {
            /* Divider or wait states not applied - dependent settings are not refreshed */
        }
    }
    else
    {
        /* HCLK is not known - wait states for the new HCLK cannot be selected, divider not written */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the flash programming delay (FLASH_ACR.WRHIGHFREQ) for the actual flash wait states.
 *
 * RM0481 Table 48: 0 - 1 wait states -> 00, 2 - 3 wait states -> 01, 4 - 5 wait states -> 10
 * in all voltage scaling ranges (the reset value 01 is too short above 168 MHz in VOS0). The
 * delay is used by flash program and erase operations, read accesses use LATENCY. Called
 * whenever Rcc writes the wait states.
 *
 * \return State of request execution. Returns "OK" if the delay is applied, otherwise
 *         return error.
 */
static rcc_RequestState_t Rcc_Set_FlashProgDelay( void )
{
    rcc_RequestState_t retState  = RCC_REQUEST_ERROR;
    const uint32_t     latency   = Rcc_Get_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY_Msk );
    uint32_t           progDelay = RCC_FLASH_PROG_DELAY_0_1_WS;

    if( RCC_FLASH_LATENCY_4_WS <= latency )
    {
        progDelay = RCC_FLASH_PROG_DELAY_4_5_WS;
    }
    else if( RCC_FLASH_LATENCY_2_WS <= latency )
    {
        progDelay = RCC_FLASH_PROG_DELAY_2_3_WS;
    }
    else
    {
        /* 0 - 1 wait states: shortest programming delay */
    }

    Rcc_Set_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_WRHIGHFREQ_Msk, progDelay );

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        const uint32_t regValue = Rcc_Get_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_WRHIGHFREQ_Msk );

        if( progDelay == regValue )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Programming delay has not yet been applied, keep return state as error */
        }
    }

    return ( retState );
}


/**
 * \brief Function used to flash prefetch buffer activation.
 *
 * Flash prefetch buffer is used to increase performance of FLASH memory access.
 * It is recommended to activate this feature if SYSCLK is higher than 80MHz.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_FlashPrefetchActive( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    Rcc_Set_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN_Msk );

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        const uint32_t prefetchState = Rcc_Get_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN_Msk );

        if( 0u != prefetchState )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Prefetch buffer has not yet been activated, keep return state as error */
            retState = RCC_REQUEST_ERROR;
        }
    }

    return (retState);
}


/**
 * \brief Function used to flash prefetch buffer de-activation.
 *
 * Flash prefetch buffer is used to increase performance of FLASH memory access.
 * It is recommended to activate this feature if SYSCLK is higher than 80MHz.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_FlashPrefetchInactive( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    Rcc_Reset_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN_Msk );

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        const uint32_t prefetchState = Rcc_Get_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN_Msk );

        if( 0u == prefetchState )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Prefetch buffer has not yet been activated, keep return state as error */
            retState = RCC_REQUEST_ERROR;
        }
    }

    return (retState);
}


/**
 * \brief Configures the interval between SysTick's in ms [0.001s]
 *
 * SysTick is configured by CMSIS SysTick_Config, which selects the processor
 * clock (HCLK) as SysTick clock source. Reload value is calculated from actual
 * HCLK frequency and must fit the 24-bit reload register.
 *
 * \param sysTickInterval [in]: Interval value between ticks in ms [0.001s], greater than 0
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_SysTickInterval( rcc_Time_ms_t sysTickInterval )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( 0u < sysTickInterval )
    {
        rcc_FreqHz_t             hclkFreq = 0u;
        const rcc_RequestState_t clkState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );
        const uint64_t           ticksCnt = ( (uint64_t)hclkFreq * sysTickInterval ) / RCC_MS_IN_SECOND;

        if( ( RCC_REQUEST_OK        == clkState ) &&
            ( RCC_SYSTICK_TICKS_MIN <= ticksCnt ) &&
            ( RCC_SYSTICK_TICKS_MAX >= ticksCnt )    )
        {
            const uint32_t configState = SysTick_Config( (uint32_t)ticksCnt );

            if( 0u == configState )
            {
                retState = RCC_REQUEST_OK;
            }
            else
            {
                /* Reload value rejected by SysTick */
                retState = RCC_REQUEST_ERROR;
            }
        }
        else
        {
            /* Clock not available or interval out of SysTick range */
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
 * \brief Returns the interval between SysTick's in ms [0.001s]
 *
 * \param sysTickInterval [out]: Pointer to value between ticks in ms [0.001s]
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_SysTickInterval( rcc_Time_ms_t * const sysTickInterval )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != sysTickInterval )
    {
        rcc_FreqHz_t             hclkFreq = 0u;
        const rcc_RequestState_t clkState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

        if( ( RCC_REQUEST_OK == clkState ) &&
            ( 0u              < hclkFreq )    )
        {
            /* SysTick is clocked by processor clock (HCLK) */
            const uint64_t ticksCnt = (uint64_t)SysTick->LOAD + RCC_SYSTICK_RELOAD_OFFSET;

            *sysTickInterval = (rcc_Time_ms_t)( ( ticksCnt * RCC_MS_IN_SECOND ) / hclkFreq );

            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* Clock is not available */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*------------------- Phase Locked Loop's (PLL) configuration ----------------*/

/**
 * \brief Configures Phase Locked Loop (source, dividers, multiplier, outputs) and activates it.
 *
 * \param pllId        [in]: Phase Locked Loop identification
 * \param configStruct [in]: Phase Locked Loop configuration
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PllConfig( rcc_PllId_t pllId, rcc_PllConfigStruct_t * const configStruct )
{
    return ( Rcc_Pll_Set_Config( pllId, configStruct ) );
}


/**
 * \brief Reads Phase Locked Loop internal (VCO) clock frequency.
 *
 * \param pllId   [in]: Phase Locked Loop identification
 * \param pllClk [out]: Internal clock frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PllInternalClk( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    return ( Rcc_Pll_Get_InternalClk( pllId, pllClk ) );
}


/**
 * \brief Activates Phase Locked Loop.
 *
 * \param pllId [in]: Phase Locked Loop identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PllActive( rcc_PllId_t pllId )
{
    return ( Rcc_Pll_Set_Active( pllId ) );
}


/**
 * \brief Deactivates Phase Locked Loop.
 *
 * \param pllId [in]: Phase Locked Loop identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PllInactive( rcc_PllId_t pllId )
{
    return ( Rcc_Pll_Set_Inactive( pllId ) );
}


/**
 * \brief Reads Phase Locked Loop activation state.
 *
 * \param pllId     [in]: Phase Locked Loop identification
 * \param retState [out]: Activation state
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PllState( rcc_PllId_t pllId, rcc_FunctionState_t * const retState )
{
    return ( Rcc_Pll_Get_State( pllId, retState ) );
}


/**
 * \brief Selects Phase Locked Loop clock source.
 *
 * \param pllId     [in]: Phase Locked Loop identification
 * \param clkSource [in]: Clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PllsSource( rcc_PllId_t pllId, rcc_PllClkSrc_t clkSource )
{
    return ( Rcc_Pll_Set_Source( pllId, clkSource ) );
}


/**
 * \brief Reads Phase Locked Loop clock source.
 *
 * \param pllId      [in]: Phase Locked Loop identification
 * \param clkSource [out]: Clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PllsSource( rcc_PllId_t pllId, rcc_PllClkSrc_t * const clkSource )
{
    return ( Rcc_Pll_Get_Source( pllId, clkSource ) );
}


/**
 * \brief Reads Phase Locked Loop P output clock frequency.
 *
 * \param pllId   [in]: Phase Locked Loop identification
 * \param pllClk [out]: P output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error. A stopped PLL or a disabled output has no
 *         clock: OK with frequency 0 Hz.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutP( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutP( pllId, pllClk ) );
}


/**
 * \brief Reads Phase Locked Loop Q output clock frequency.
 *
 * \param pllId   [in]: Phase Locked Loop identification
 * \param pllClk [out]: Q output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error. A stopped PLL or a disabled output has no
 *         clock: OK with frequency 0 Hz.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutQ( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutQ( pllId, pllClk ) );
}


/**
 * \brief Reads Phase Locked Loop R output clock frequency.
 *
 * \param pllId   [in]: Phase Locked Loop identification
 * \param pllClk [out]: R output frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error. A stopped PLL or a disabled output has no
 *         clock: OK with frequency 0 Hz.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutR( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutR( pllId, pllClk ) );
}

/*----------------------- Internal oscillators configuration -----------------*/

/**
 * \brief Activates oscillator.
 *
 * LSE is activated with the input type and driving capability of Rcc_Init()
 * configuration (\ref rcc_ConfigStruct_t::LseClockType, \ref rcc_ConfigStruct_t::LseDrive),
 * enabled LSE with the same configuration is kept (LSE is located in backup domain).
 * LSE start-up is not awaited - ready state is reported by Rcc_Get_OscState().
 *
 * \param oscId [in]: Oscillator identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscActive( rcc_OscId_t oscId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI64 == oscId )
    {
        retState = Rcc_ClkSrc_Set_Hsi64Active();
    }
    else if( RCC_OSC_HSI48 == oscId )
    {
        retState = Rcc_ClkSrc_Set_Hsi48Active();
    }
    else if( RCC_OSC_CSI == oscId )
    {
        retState = Rcc_ClkSrc_Set_CsiActive();
    }
    else if( RCC_OSC_LSI == oscId )
    {
        retState = Rcc_ClkSrc_Set_LsiActive();
    }
    else if( RCC_OSC_LSE == oscId )
    {
        retState = Rcc_ClkSrc_Set_LseActive();
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Deactivates oscillator.
 *
 * \warning Oscillator used as system clock, PLL source or RTC clock must not be deactivated.
 *
 * \param oscId [in]: Oscillator identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscInactive( rcc_OscId_t oscId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI64 == oscId )
    {
        retState = Rcc_ClkSrc_Set_Hsi64Inactive();
    }
    else if( RCC_OSC_HSI48 == oscId )
    {
        retState = Rcc_ClkSrc_Set_Hsi48Inactive();
    }
    else if( RCC_OSC_CSI == oscId )
    {
        retState = Rcc_ClkSrc_Set_CsiInactive();
    }
    else if( RCC_OSC_LSI == oscId )
    {
        retState = Rcc_ClkSrc_Set_LsiInactive();
    }
    else if( RCC_OSC_LSE == oscId )
    {
        retState = Rcc_ClkSrc_Set_LseInactive();
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads activation state of oscillator.
 *
 * \param oscId     [in]: Oscillator identification
 * \param retState [out]: Activation state (oscillator ready)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_OscState( rcc_OscId_t oscId, rcc_FunctionState_t * const retState )
{
    rcc_RequestState_t reqState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI64 == oscId )
    {
        reqState = Rcc_ClkSrc_Get_Hsi64State( retState );
    }
    else if( RCC_OSC_HSI48 == oscId )
    {
        reqState = Rcc_ClkSrc_Get_Hsi48State( retState );
    }
    else if( RCC_OSC_CSI == oscId )
    {
        reqState = Rcc_ClkSrc_Get_CsiState( retState );
    }
    else if( RCC_OSC_LSI == oscId )
    {
        reqState = Rcc_ClkSrc_Get_LsiState( retState );
    }
    else if( RCC_OSC_LSE == oscId )
    {
        reqState = Rcc_ClkSrc_Get_LseState( retState );
    }
    else
    {
        reqState = RCC_REQUEST_ERROR;
    }

    return ( reqState );
}


/**
 * \brief Configures divider of internal oscillator output.
 *
 * Only HSI64 has an output divider (1, 2, 4 or 8). Other oscillators accept divider 1 only.
 *
 * \warning HSI64 divider changes the frequency of all clocks derived from HSI (system clock,
 *          PLL input, peripheral kernel clocks). SystemCoreClock is updated, peripherals
 *          (SysTick, timers, communication) have to be reconfigured.
 *
 * \param oscId  [in]: Internal oscillator identification
 * \param oscDiv [in]: Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscDiv( rcc_OscId_t oscId, rcc_OscDiv_t oscDiv )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI64 == oscId )
    {
        uint32_t llDivider = LL_RCC_HSI_DIV_1;

        retState = RCC_REQUEST_OK;

        if( 1u == oscDiv )
        {
            llDivider = LL_RCC_HSI_DIV_1;
        }
        else if( RCC_OSC_DIVIDER_2 == oscDiv )
        {
            llDivider = LL_RCC_HSI_DIV_2;
        }
        else if( RCC_OSC_DIVIDER_4 == oscDiv )
        {
            llDivider = LL_RCC_HSI_DIV_4;
        }
        else if( RCC_OSC_DIVIDER_8 == oscDiv )
        {
            llDivider = LL_RCC_HSI_DIV_8;
        }
        else
        {
            retState  = RCC_REQUEST_ERROR;
        }

        if( RCC_REQUEST_OK == retState )
        {
            rcc_FreqHz_t hclkFreq = 0u;

            LL_RCC_HSI_SetDivider( llDivider );

            retState = RCC_REQUEST_ERROR;

            for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                const uint32_t actualDivider = LL_RCC_HSI_GetDivider();
                const uint32_t dividerReady  = LL_RCC_HSI_IsDividerReady();

                if( ( llDivider == actualDivider ) &&
                    ( 0u        != dividerReady  )    )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    /* Divider not applied yet */
                }
            }

            const rcc_RequestState_t clkState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

            if( ( RCC_REQUEST_OK == retState ) &&
                ( RCC_REQUEST_OK == clkState )    )
            {
                LL_SetSystemCoreClock( hclkFreq );
            }
            else
            {
                /* Divider not applied - system clock not changed */
            }
        }
        else
        {
            /* Unsupported divider value */
        }
    }
    else if( ( RCC_OSC_CNT > oscId ) &&
             ( 1u          == oscDiv )    )
    {
        /* Oscillator without divider */
        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads divider of internal oscillator output.
 *
 * \param oscId   [in]: Internal oscillator identification
 * \param oscDiv [out]: Divider value (1 for oscillators without divider)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_OscDiv( rcc_OscId_t oscId, rcc_OscDiv_t * const oscDiv )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_OSC_CNT   > oscId  ) &&
        ( RCC_NULL_PTR != oscDiv )    )
    {
        if( RCC_OSC_HSI64 == oscId )
        {
            *oscDiv = (rcc_OscDiv_t)( 1u << ( LL_RCC_HSI_GetDivider() >> RCC_CR_HSIDIV_Pos ) );
        }
        else
        {
            *oscDiv = 1u;
        }

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*---------------------------- Power supply validity -------------------------*/

/**
 * \brief Validates a power supply (software confirms that the supply is present).
 *
 * The isolated supply domain (VDDUSB of the USB peripheral, PWR_USBSCR.USB33SV) is
 * electrically and logically connected to the core after the validation. The supply
 * shall be validated only if it is present on the supply pin.
 *
 * \note  Supplies are available only on the devices with the isolated domain - STM32H503
 *        has no VDDUSB isolation (\ref RCC_PWR_SUPPLY_VDDUSB is not defined, error is returned).
 *
 * \param supplyId [in]: Supply identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PwrSupplyActive( rcc_PwrSupplyId_t supplyId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

#if defined(PWR_USBSCR_USB33SV)
    if( RCC_PWR_SUPPLY_VDDUSB == supplyId )
    {
        LL_PWR_EnableVddUSB();

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t supplyState = LL_PWR_IsEnabledVddUSB();

            if( 0u != supplyState )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Supply validity bit not set yet */
            }
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }
#else
    /* No supply with software validation on this device */
    (void)supplyId;
#endif

    return ( retState );
}


/**
 * \brief Invalidates a power supply (isolates the supply domain).
 *
 * \param supplyId [in]: Supply identification
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PwrSupplyInactive( rcc_PwrSupplyId_t supplyId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

#if defined(PWR_USBSCR_USB33SV)
    if( RCC_PWR_SUPPLY_VDDUSB == supplyId )
    {
        LL_PWR_DisableVddUSB();

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            const uint32_t supplyState = LL_PWR_IsEnabledVddUSB();

            if( 0u == supplyState )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Supply validity bit not cleared yet */
            }
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }
#else
    /* No supply with software validation on this device */
    (void)supplyId;
#endif

    return ( retState );
}


/**
 * \brief Reads validity state of a power supply.
 *
 * \param supplyId  [in]: Supply identification
 * \param retState [out]: Validity state (active - supply is validated)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PwrSupplyState( rcc_PwrSupplyId_t supplyId, rcc_FunctionState_t * const retState )
{
    rcc_RequestState_t reqState = RCC_REQUEST_ERROR;

#if defined(PWR_USBSCR_USB33SV)
    if( ( RCC_PWR_SUPPLY_VDDUSB == supplyId ) &&
        ( RCC_NULL_PTR          != retState )    )
    {
        const uint32_t supplyState = LL_PWR_IsEnabledVddUSB();

        if( 0u != supplyState )
        {
            *retState = RCC_FUNCTION_ACTIVE;
        }
        else
        {
            *retState = RCC_FUNCTION_INACTIVE;
        }

        reqState = RCC_REQUEST_OK;
    }
    else
    {
        reqState = RCC_REQUEST_ERROR;
    }
#else
    /* No supply with software validation on this device */
    (void)supplyId;
    (void)retState;
#endif

    return ( reqState );
}

/*------------------------ HSI48 automatic trimming (CRS) --------------------*/

/**
 * \brief Activates automatic trimming of the HSI48 oscillator by the clock recovery system (CRS).
 *
 * The CRS counts the HSI48 periods between two synchronization events, compares the count
 * with the expected one (48 MHz) and trims the oscillator, so the clock keeps the accuracy
 * required by USB (+-0.25 %). The CRS clock and the HSI48 oscillator are activated, the
 * synchronization is configured for the target frequency 48 MHz (reload value, frequency error
 * limit, no synchronization divider, rising edge, middle of the trimming range as the start
 * value) and the automatic trimming with the frequency error counter is started.
 *
 * \note  \ref RCC_HSI48_TRIM_SRC_USB_SOF requires the USB controller to receive the start of
 *        frame (the device connected to a host). The trimming does not change the oscillator
 *        until the first synchronization event arrives.
 *
 * \param trimSource [in]: Synchronization source (USB start of frame, LSE)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_Hsi48TrimActive( rcc_Hsi48TrimSrc_t trimSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_HSI48_TRIM_SRC_CNT > trimSource )
    {
        const uint32_t llSource    = rcc_Hsi48TrimLut[ trimSource ].LlSource;
        const uint32_t reloadValue = ( RCC_HSI48_TARGET_HZ / rcc_Hsi48TrimLut[ trimSource ].SyncFreq ) - 1u;

        /* The clock recovery system and the trimmed oscillator have to run */
        retState = Rcc_Set_PeriphActive( RCC_PERIPH_CRS );

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_OscActive( RCC_OSC_HSI48 );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* Configuration is written with the trimming stopped */
            LL_CRS_DisableAutoTrimming();
            LL_CRS_DisableFreqErrorCounter();

            LL_CRS_SetSyncDivider( LL_CRS_SYNC_DIV_1 );
            LL_CRS_SetSyncSignalSource( llSource );
            LL_CRS_SetSyncPolarity( LL_CRS_SYNC_POLARITY_RISING );
            LL_CRS_SetReloadCounter( reloadValue );
            LL_CRS_SetFreqErrorLimit( LL_CRS_ERRORLIMIT_DEFAULT );
            LL_CRS_SetHSI48SmoothTrimming( LL_CRS_HSI48CALIBRATION_DEFAULT );

            LL_CRS_EnableAutoTrimming();
            LL_CRS_EnableFreqErrorCounter();

            retState = RCC_REQUEST_ERROR;

            for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
            {
                const uint32_t sourceValue  = LL_CRS_GetSyncSignalSource();
                const uint32_t reloadRead   = LL_CRS_GetReloadCounter();
                const uint32_t autoTrimOn   = LL_CRS_IsEnabledAutoTrimming();
                const uint32_t errCounterOn = LL_CRS_IsEnabledFreqErrorCounter();

                if( ( llSource    == sourceValue  ) &&
                    ( reloadValue == reloadRead   ) &&
                    ( 0u          != autoTrimOn   ) &&
                    ( 0u          != errCounterOn )    )
                {
                    retState = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    /* Configuration not applied yet */
                }
            }
        }
        else
        {
            /* CRS clock or HSI48 oscillator could not be started */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Deactivates automatic trimming of the HSI48 oscillator and the CRS clock.
 *
 * The oscillator keeps the last trim value.
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_Hsi48TrimInactive( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    LL_CRS_DisableAutoTrimming();
    LL_CRS_DisableFreqErrorCounter();

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        const uint32_t autoTrimOn   = LL_CRS_IsEnabledAutoTrimming();
        const uint32_t errCounterOn = LL_CRS_IsEnabledFreqErrorCounter();

        if( ( 0u == autoTrimOn   ) &&
            ( 0u == errCounterOn )    )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Trimming not stopped yet */
        }
    }

    if( RCC_REQUEST_OK == retState )
    {
        retState = Rcc_Set_PeriphInactive( RCC_PERIPH_CRS );
    }
    else
    {
        /* Trimming could not be stopped - CRS clock is kept */
    }

    return ( retState );
}


/**
 * \brief Reads state of the automatic trimming of the HSI48 oscillator.
 *
 * \param retState [out]: Active if the CRS clock is enabled and both the automatic trimming and
 *                        the frequency error counter are enabled
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_Hsi48TrimState( rcc_FunctionState_t * const retState )
{
    rcc_RequestState_t reqState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != retState )
    {
        rcc_FunctionState_t crsClockState = RCC_FUNCTION_INACTIVE;

        reqState = Rcc_Get_PeriphState( RCC_PERIPH_CRS, &crsClockState );

        *retState = RCC_FUNCTION_INACTIVE;

        if( ( RCC_REQUEST_OK      == reqState      ) &&
            ( RCC_FUNCTION_ACTIVE == crsClockState )    )
        {
            const uint32_t autoTrimOn   = LL_CRS_IsEnabledAutoTrimming();
            const uint32_t errCounterOn = LL_CRS_IsEnabledFreqErrorCounter();

            if( ( 0u != autoTrimOn   ) &&
                ( 0u != errCounterOn )    )
            {
                *retState = RCC_FUNCTION_ACTIVE;
            }
            else
            {
                /* Trimming not running */
            }
        }
        else
        {
            /* CRS is not clocked - trimming can not run */
        }
    }
    else
    {
        reqState = RCC_REQUEST_ERROR;
    }

    return ( reqState );
}

/*-------------------------- RTC clock configuration -------------------------*/

/**
 * \brief Selects Real Time Clock (RTC) clock source.
 *
 * \param clkSource [in]: RTC clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_RtcClkSource( rcc_Rtc_ClkSource_t clkSource )
{
    return ( Rcc_Pll_Set_RtcClkSource( clkSource ) );
}


/**
 * \brief Reads Real Time Clock (RTC) clock source.
 *
 * \param clkSource [out]: RTC clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_RtcClkSource( rcc_Rtc_ClkSource_t * const clkSource )
{
    return ( Rcc_Pll_Get_RtcClkSource( clkSource ) );
}


/**
 * \brief Resets the backup domain: RCC_BDCR.VSWRST is set and cleared (the backup domain write protection
 *        is released by the register write function).
 *
 * The LSE oscillator, the RTC, the TAMP backup registers, the backup SRAM and RCC_BDCR return to their
 * reset values (RM0481 / RM0492 "Backup domain reset"): the RTC clock source (RCC_BDCR.RTCSEL, written
 * once per backup domain life) can be selected again, the RTC kernel clock and the LSE are stopped.
 *
 * \warning The hardware also erases the SRAM2 at the backup domain reset (RM0492 "SRAM2 ... erased by
 *          hardware in case of a Backup domain reset"). With the stack in the SRAM2 (the default linker
 *          script of STM32H503 places the stack at the end of the RAM = end of the SRAM2) the return
 *          addresses are lost and the clear of VSWRST is never reached: the reset stays pending and is
 *          repeated at every later release of the backup domain write access. The request is therefore
 *          refused when the stack of the caller lies in the SRAM2. Data of the application in the SRAM2
 *          are lost by the reset.
 *
 * \return State of request execution. Returns "OK" if RCC_BDCR.VSWRST read back set and then cleared,
 *         otherwise returns error (also when the stack lies in the SRAM2, nothing is written then).
 */
rcc_RequestState_t Rcc_Set_BackupDomainReset( void )
{
    rcc_RequestState_t retState     = RCC_REQUEST_ERROR;
    uint32_t           resetSet     = 0u;
    uint32_t           resetCleared = RCC_BDCR_VSWRST;
    volatile uint32_t  stackMarker  = 0u;
    const uintptr_t    stackAddr    = (uintptr_t)&stackMarker;

    if( ( SRAM2_BASE                  <= stackAddr ) &&
        ( ( SRAM2_BASE + SRAM2_SIZE ) >  stackAddr )    )
    {
        /* The stack lies in the SRAM2, which the backup domain reset erases: refused */
        retState = RCC_REQUEST_ERROR;
    }
    else
    {
        Rcc_Set_RegBit( RCC_REG_BDCR, RCC_BDCR_VSWRST );
        resetSet = Rcc_Get_RegBit( RCC_REG_BDCR, RCC_BDCR_VSWRST );

        Rcc_Reset_RegBit( RCC_REG_BDCR, RCC_BDCR_VSWRST );
        resetCleared = Rcc_Get_RegBit( RCC_REG_BDCR, RCC_BDCR_VSWRST );

        if( ( RCC_BDCR_VSWRST == resetSet     ) &&
            ( 0u              == resetCleared )    )
        {
            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* The reset bit did not follow the writes, the backup domain stays write protected */
            retState = RCC_REQUEST_ERROR;
        }
    }

    return ( retState );
}


/*----------------------- Clock outputs configuration ------------------------*/

/**
 * \brief Function used to set clock output signal source.
 *
 * \param outId     [in]: Clock output identification
 * \param clkSource [in]: Clock output signal source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkOutSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t clkSource )
{
    return Rcc_ClkOut_Set_ClockSource( outId, clkSource );
}


/**
 * \brief Function used to get clock output signal source.
 *
 * \param outId      [in]: Clock output identification
 * \param clkSource [out]: Pointer to MCO clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkOutSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t * const clkSource )
{
    return Rcc_ClkOut_Get_ClockSource( outId, clkSource );
}


/**
 * \brief Function used to set clock output divider.
 *
 * \param outId      [in]: Clock output identification
 * \param clkDivider [in]: Clock output divider
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkOutDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t clkDivider )
{
    return Rcc_ClkOut_Set_ClockDivider( outId, clkDivider );
}


/**
 * \brief Function used to get MCO clock divider.
 *
 * \param outId      [in] : Clock output identification
 * \param clkDivider [out]: Pointer to MCO clock divider
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkOutDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t * const clkDivider )
{
    return Rcc_ClkOut_Get_ClockDivider( outId, clkDivider );
}

/*--------------------------- Reset source flags -----------------------------*/

/**
 * \brief Returns state of required reset source flag.
 *
 * \note  Several flags can be active at once (e.g. NRST pin flag is set
 *        together with any internal reset source). Flags are kept until
 *        \ref Rcc_Set_ResetSourceClear is called or power-on reset occurs.
 *
 * \param resetSrc   [in]: Reset source identification, value from \ref rcc_ResetSrc_t
 * \param flagState [out]: Pointer to store reset source flag state. Must not be RCC_NULL_PTR.
 *
 * \return Function processing state. Returns \ref RCC_REQUEST_OK if request
 *         was processed without problems. Otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_ResetSource( rcc_ResetSrc_t resetSrc, rcc_FlagState_t * const flagState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    uint32_t           regValue = RCC_RSR_BITS_CLEARED;

    if( ( RCC_RESET_SRC_CNT > resetSrc  ) &&
        ( RCC_NULL_PTR     != flagState )    )
    {
        regValue = Rcc_Get_RegBit( RCC_REG_RSR, rcc_ResetSrcLut[ resetSrc ] );

        if( RCC_RSR_BITS_CLEARED != regValue )
        {
            *flagState = RCC_FLAG_ACTIVE;
        }
        else
        {
            *flagState = RCC_FLAG_INACTIVE;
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
 * \brief Clears all reset source flags.
 *
 * \note  Remove flag (RMVF) is set to clear the flags and cleared back
 *        afterwards so the following reset sources are latched again.
 *        Both writes are verified by read-back.
 *
 * \return Function processing state. Returns \ref RCC_REQUEST_OK if request
 *         was processed without problems. Otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_ResetSourceClear( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    uint32_t           regValue = RCC_RSR_BITS_CLEARED;

    /* Request removal of all reset source flags */
    Rcc_Set_RegVal( RCC_REG_RSR, RCC_RSR_RMVF, RCC_RSR_RMVF );

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        regValue = Rcc_Get_RegBit( RCC_REG_RSR, RCC_RSR_RESET_SRC_MASK );

        if( RCC_RSR_BITS_CLEARED == regValue )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            /* Flags have not been cleared yet */
            retState = RCC_REQUEST_ERROR;
        }
    }

    /* Release remove flag, so next reset sources are latched */
    Rcc_Set_RegVal( RCC_REG_RSR, RCC_RSR_RMVF, RCC_RSR_BITS_CLEARED );

    if( RCC_REQUEST_OK == retState )
    {
        retState = RCC_REQUEST_ERROR;

        for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
        {
            regValue = Rcc_Get_RegBit( RCC_REG_RSR, RCC_RSR_RMVF );

            if( RCC_RSR_BITS_CLEARED == regValue )
            {
                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Remove flag has not been released yet */
                retState = RCC_REQUEST_ERROR;
            }
        }
    }
    else
    {
        /* Flags were not cleared, error is returned */
    }

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief Starts internal oscillator used as peripheral kernel clock source.
 *
 * Clock sources HSI64, HSI48, CSI and LSI are mapped to internal oscillators,
 * oscillator which is not running is activated. Other clock sources (buses,
 * PLL outputs, HSE, LSE) are not handled.
 *
 * \param clkSrcId [in]: Kernel clock source of the peripheral
 *
 * \return Returns "OK" if the clock source is not an internal oscillator or the
 *         oscillator is running. Otherwise returns error.
 */
static rcc_RequestState_t Rcc_Set_ClkSrcOscActive( rcc_ClkSrcId_t clkSrcId )
{
    rcc_RequestState_t  retState = RCC_REQUEST_OK;
    rcc_OscId_t         oscId    = RCC_OSC_CNT;
    rcc_FunctionState_t oscState = RCC_FUNCTION_INACTIVE;

    if( RCC_CLK_SRC_HSI64CLK == clkSrcId )
    {
        oscId = RCC_OSC_HSI64;
    }
    else if( RCC_CLK_SRC_HSI48CLK == clkSrcId )
    {
        oscId = RCC_OSC_HSI48;
    }
    else if( RCC_CLK_SRC_CSI4CLK == clkSrcId )
    {
        oscId = RCC_OSC_CSI;
    }
    else if( RCC_CLK_SRC_LSICLK == clkSrcId )
    {
        oscId = RCC_OSC_LSI;
    }
    else
    {
        oscId = RCC_OSC_CNT;
    }

    if( RCC_OSC_CNT > oscId )
    {
        retState = Rcc_Get_OscState( oscId, &oscState );

        if( ( RCC_REQUEST_OK        == retState ) &&
            ( RCC_FUNCTION_INACTIVE == oscState )    )
        {
            retState = Rcc_Set_OscActive( oscId );
        }
        else
        {
            /* Oscillator is already running or state read failed */
        }
    }
    else
    {
        /* Clock source is not an internal oscillator */
    }

    return ( retState );
}


/**
 * \brief Checks if the kernel clock multiplexer of the peripheral is shared with another
 *        enabled peripheral block (e.g. ADCDACSEL of ADC and DAC).
 *
 * Records of one multiplexer field report the same selected record by
 * Rcc_ClkMux_Get_ClkSrc(), records of other blocks with the same selected record use the
 * same field.
 *
 * \param periphId [in]: ID of the peripheral (valid, with clock multiplexer)
 *
 * \return Returns RCC_FUNCTION_ACTIVE if another enabled peripheral block uses the same
 *         multiplexer field (or the selection can not be read). Otherwise returns
 *         RCC_FUNCTION_INACTIVE.
 */
static rcc_FunctionState_t Rcc_Get_ClkMuxShared( rcc_PeriphId_t periphId )
{
    rcc_FunctionState_t   sharedState = RCC_FUNCTION_ACTIVE;
    rcc_ClkMuxId_t        ownSelected = RCC_CLK_MUX_LIST_CNT;
    const rcc_BlockList_t ownBlockId  = rcc_ConfigStruct[ periphId ].BlockId;

    const rcc_RequestState_t muxState = Rcc_ClkMux_Get_ClkSrc( rcc_ConfigStruct[ periphId ].ClkMuxId, &ownSelected );

    if( RCC_REQUEST_OK == muxState )
    {
        sharedState = RCC_FUNCTION_INACTIVE;

        for( uint32_t rowIdx = 0u; RCC_PERIPH_ID_CNT > rowIdx; rowIdx ++ )
        {
            const rcc_PeriphConfigStruct_t * const row           = &rcc_ConfigStruct[ rowIdx ];
            rcc_ClkMuxId_t                         otherSelected = RCC_CLK_MUX_LIST_CNT;
            rcc_FunctionState_t                    otherState    = RCC_FUNCTION_INACTIVE;
            const rcc_RequestState_t               otherMuxState = Rcc_ClkMux_Get_ClkSrc( row->ClkMuxId, &otherSelected );
            const rcc_RequestState_t               periphState   = Rcc_Get_PeriphState( (rcc_PeriphId_t)rowIdx, &otherState );

            if( ( ownBlockId           != row->BlockId  ) &&
                ( RCC_CLK_MUX_LIST_CNT >  row->ClkMuxId ) &&
                ( RCC_REQUEST_OK       == otherMuxState ) &&
                ( ownSelected          == otherSelected ) &&
                ( RCC_REQUEST_OK       == periphState   ) &&
                ( RCC_FUNCTION_ACTIVE  == otherState    )    )
            {
                sharedState = RCC_FUNCTION_ACTIVE;
                break;
            }
            else
            {
                /* Record of the own block, other field or disabled block */
            }
        }
    }
    else
    {
        /* Selection unknown - multiplexer is kept */
    }

    return ( sharedState );
}


/**
 * \brief Checks if the peripheral uses the RTC / TAMP kernel clock enable (RCC_BDCR.RTCEN).
 *
 * Only RTC peripheral IDs (RCC_PERIPH_RTC_xxx) control the RTC kernel clock. Other
 * peripherals of the RTC block (CKPER selection RCC_PERIPH_LPCLK_xxx) do not.
 *
 * \param periphId [in]: ID of the peripheral
 *
 * \return Returns RCC_FUNCTION_ACTIVE for RTC peripheral IDs, otherwise returns
 *         RCC_FUNCTION_INACTIVE.
 */
static rcc_FunctionState_t Rcc_Get_RtcKernelClkUsed( rcc_PeriphId_t periphId )
{
    rcc_FunctionState_t usedState = RCC_FUNCTION_INACTIVE;

    if( ( RCC_PERIPH_RTC_HSE_DIV32 == periphId ) ||
        ( RCC_PERIPH_RTC_LSE       == periphId ) ||
        ( RCC_PERIPH_RTC_LSI       == periphId )    )
    {
        usedState = RCC_FUNCTION_ACTIVE;
    }
    else
    {
        /* Peripheral without RTC kernel clock enable */
    }

    return ( usedState );
}


/**
 * \brief Enables or disables the RTC / TAMP kernel clock (RCC_BDCR.RTCEN).
 *
 * RCC_BDCR is in the write protected backup domain, the write access is released by
 * the register write function. Written value is verified by read-back.
 *
 * \param clkState [in]: Required state of the RTC kernel clock
 *
 * \return Returns "OK" if RCC_BDCR.RTCEN reached the required state, otherwise
 *         returns error.
 */
static rcc_RequestState_t Rcc_Set_RtcKernelClkState( rcc_FunctionState_t clkState )
{
    rcc_RequestState_t retState      = RCC_REQUEST_ERROR;
    uint32_t           requiredValue = 0u;
    volatile uint32_t  regValue      = 0u;

    if( RCC_FUNCTION_ACTIVE == clkState )
    {
        Rcc_Set_RegBit( RCC_REG_BDCR, RCC_BDCR_RTCEN );
        requiredValue = RCC_BDCR_RTCEN;
    }
    else
    {
        Rcc_Reset_RegBit( RCC_REG_BDCR, RCC_BDCR_RTCEN );
        requiredValue = 0u;
    }

    for( uint32_t iterationCnt = 0u; RCC_TIMEOUT_RAW > iterationCnt; iterationCnt ++ )
    {
        regValue = Rcc_Get_RegBit( RCC_REG_BDCR, RCC_BDCR_RTCEN );

        if( requiredValue == regValue )
        {
            retState = RCC_REQUEST_OK;
            break;
        }
        else
        {
            retState = RCC_REQUEST_ERROR;
        }
    }

    return ( retState );
}


/**
 * \brief Reads the state of the RTC / TAMP kernel clock (RCC_BDCR.RTCEN).
 *
 * \return Returns RCC_FUNCTION_ACTIVE if RCC_BDCR.RTCEN is set, otherwise returns
 *         RCC_FUNCTION_INACTIVE.
 */
static rcc_FunctionState_t Rcc_Get_RtcKernelClkState( void )
{
    rcc_FunctionState_t clkState = RCC_FUNCTION_INACTIVE;
    const uint32_t      regValue = Rcc_Get_RegBit( RCC_REG_BDCR, RCC_BDCR_RTCEN );

    if( 0u == regValue )
    {
        clkState = RCC_FUNCTION_INACTIVE;
    }
    else
    {
        clkState = RCC_FUNCTION_ACTIVE;
    }

    return ( clkState );
}


/**
 * \brief Enables the clock security system (CSS) of HSE (RCC_CR.HSECSSON).
 *
 * The CSS supervises HSE, required CSS without HSE is rejected. HSECSSON is "set only",
 * CSS enabled by a previous configuration is disabled by a system reset or Standby mode
 * only. The clock detector runs while HSE is enabled and ready - HSE stopped by software
 * (repeated Rcc_Init()) disables the detector and is not detected as a failure (RM0481
 * 11.4.10, RM0492 10.4.10, RM0517 11.4.10). Written value is verified by read-back.
 *
 * \param cssState [in]: Required state of the clock security system
 * \param hseType  [in]: Configured HSE input type
 *
 * \return Returns "OK" if the CSS is enabled as required or it is not required,
 *         otherwise returns error.
 */
static rcc_RequestState_t Rcc_Set_HseCssState( rcc_FunctionState_t cssState, rcc_HseType_t hseType )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    uint32_t           regValue = 0u;

    if( RCC_FUNCTION_ACTIVE == cssState )
    {
        if( RCC_HSE_TYPE_NONE != hseType )
        {
            LL_RCC_HSE_EnableCSS();

            regValue = Rcc_Get_RegBit( RCC_REG_CR, RCC_CR_HSECSSON );

            if( 0u != regValue )
            {
                retState = RCC_REQUEST_OK;
            }
            else
            {
                /* Clock security system was not enabled */
                retState = RCC_REQUEST_ERROR;
            }
        }
        else
        {
            /* Clock security system needs HSE */
            retState = RCC_REQUEST_ERROR;
        }
    }
    else if( RCC_FUNCTION_INACTIVE == cssState )
    {
        /* Clock security system is not required (can be disabled by reset only) */
        retState = RCC_REQUEST_OK;
    }
    else
    {
        /* Invalid state of the clock security system */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Function used to wrap PLL1 clock output R frequency
 *
 * \param clkFreq [out]: Pointer to PLL1 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_1_RClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutR( RCC_PLL_1, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL1 clock output Q frequency
 *
 * \param clkFreq [out]: Pointer to PLL1 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_1_QClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutQ( RCC_PLL_1, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL1 clock output P frequency
 *
 * \param clkFreq [out]: Pointer to PLL1 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_1_PClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutP( RCC_PLL_1, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL2 clock output R frequency
 *
 * \param clkFreq [out]: Pointer to PLL2 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_2_RClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutR( RCC_PLL_2, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL2 clock output Q frequency
 *
 * \param clkFreq [out]: Pointer to PLL2 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_2_QClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutQ( RCC_PLL_2, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL2 clock output P frequency
 *
 * \param clkFreq [out]: Pointer to PLL2 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_2_PClk( rcc_FreqHz_t * const clkFreq )
{
    return ( Rcc_Pll_Get_Clk_OutP( RCC_PLL_2, clkFreq ) );
}


/**
 * \brief Function used to wrap PLL3 clock output R frequency
 *
 * \param clkFreq [out]: Pointer to PLL3 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_3_RClk( rcc_FreqHz_t * const clkFreq )
{
#if defined(RCC_CR_PLL3ON)
    return ( Rcc_Pll_Get_Clk_OutR( RCC_PLL_3, clkFreq ) );
#else
    (void) clkFreq;
    return RCC_REQUEST_ERROR;
#endif
}


/**
 * \brief Function used to wrap PLL3 clock output Q frequency
 *
 * \param clkFreq [out]: Pointer to PLL3 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_3_QClk( rcc_FreqHz_t * const clkFreq )
{
#if defined(RCC_CR_PLL3ON)
    return ( Rcc_Pll_Get_Clk_OutQ( RCC_PLL_3, clkFreq ) );
#else
    (void) clkFreq;
    return RCC_REQUEST_ERROR;
#endif
}


/**
 * \brief Function used to wrap PLL3 clock output P frequency
 *
 * \param clkFreq [out]: Pointer to PLL3 clock frequency in Hz
 * \return State of request execution. Returns "OK" if request was success,
 *        otherwise return error.
 */
static rcc_RequestState_t Rcc_Pll_Get_3_PClk( rcc_FreqHz_t * const clkFreq )
{
#if defined(RCC_CR_PLL3ON)
    return ( Rcc_Pll_Get_Clk_OutP( RCC_PLL_3, clkFreq ) );
#else
    (void) clkFreq;
    return RCC_REQUEST_ERROR;
#endif
}


/**
 * \brief Function used for system clock calculation from configuration setting
 *
 * This Function don't use register as reference for calculation of system
 * frequency. Instead of that, use configuration from configuration structure.
 *
 * \param clockConfig [in]: Configuration structure
 * \param sysClk [out]: Pointer to bus clock frequency in Hz
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
static rcc_RequestState_t Rcc_Get_ExpectedSysClkFrequency( rcc_ConfigStruct_t * const clockConfig, rcc_FreqHz_t *sysClk )
{
    rcc_RequestState_t retState   = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       pllSrcFreq = 0u;

    if( ( RCC_NULL_PTR != clockConfig ) &&
        ( RCC_NULL_PTR != sysClk      )    )
    {
        if( RCC_SYSTEM_CLOCK_SOURCE_PLL == clockConfig->SystemClockSource )
        {
            if( RCC_PLL_SRC_HSI == clockConfig->PllConfig[ RCC_PLL_1 ].PllSource )
            {
                retState = Rcc_ClkSrc_Get_Hsi64Clk( &pllSrcFreq );
            }
            else if( RCC_PLL_SRC_HSE == clockConfig->PllConfig[ RCC_PLL_1 ].PllSource )
            {
                pllSrcFreq = clockConfig->HseFrequencyHz;
                retState = RCC_REQUEST_OK;
            }
            else
            {
                /* Invalid option */
                retState = RCC_REQUEST_ERROR;
            }

            if( RCC_REQUEST_ERROR != retState )
            {
                 *sysClk = __LL_RCC_CALC_PLL1CLK_P_FREQ( pllSrcFreq,
                                                         clockConfig->PllConfig[ RCC_PLL_1 ].MDivider,
                                                         clockConfig->PllConfig[ RCC_PLL_1 ].NMultiplier,
                                                         clockConfig->PllConfig[ RCC_PLL_1 ].PDivider );
            }
            else
            {
                /* Reached error state */
            }

        }
        else if( RCC_SYSTEM_CLOCK_SOURCE_HSI == clockConfig->SystemClockSource )
        {
            retState = Rcc_ClkSrc_Get_Hsi64Clk( sysClk );
        }
        else if( RCC_SYSTEM_CLOCK_SOURCE_HSE == clockConfig->SystemClockSource )
        {
            *sysClk  = clockConfig->HseFrequencyHz;
            retState = RCC_REQUEST_OK;
        }
        else
        {
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {

    }

    return ( retState );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
