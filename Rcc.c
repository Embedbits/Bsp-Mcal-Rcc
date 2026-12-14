/**
 * \author Mr.Nobody
 * \file Rcc.c
 * \ingroup Rcc
 * \brief Reset and Clock Control (RCC) module common functionality
 *
 * \note  Exception of MCAL layering rule: FLASH (latency, prefetch, instruction
 *        cache) has no MCAL module for the clock configuration. Its
 *        configuration is part of the clock configuration sequence, therefore
 *        RCC accesses its register directly (\ref Rcc_Init,
 *        \ref Rcc_Set_FlashLatency, \ref Rcc_Set_FlashPrefetchActive).
 *
 * \note  STM32C0 family (RM0490 Rev 6 chapter 6):
 *        - no PLL - every PLL function returns \ref RCC_REQUEST_ERROR,
 *        - no voltage scaling - \ref Rcc_Set_PwrRange returns \ref RCC_REQUEST_ERROR,
 *        - maximal SYSCLK / HCLK / PCLK frequency 48 MHz,
 *        - kernel clock of an external source (I2S_CKIN of I2S1) is not known
 *          by the module (\ref Rcc_Get_PeriphClk returns error).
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
#include "Stm32_rcc.h"                      /* RCC RAL functionality          */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Value of major version of SW module */
#define RCC_MAJOR_VERSION                       ( 1u )
/** Value of minor version of SW module */
#define RCC_MINOR_VERSION                       ( 0u )
/** Value of patch version of SW module */
#define RCC_PATCH_VERSION                       ( 0u )

/** Value of mask meaning "function is not supported by the peripheral block" */
#define RCC_UNSUPPORTED_FUNCTION                ( 0u )

/** Bit position meaning "function is not supported by the peripheral block" */
#define RCC_BIT_POS_NONE                        ( 0xFFu )

/** Mask of all reset source flags in RCC control / status register 2 (CSR2) */
#define RCC_CSR_RESET_SRC_MASK                  ( RCC_CSR2_PINRSTF  | RCC_CSR2_PWRRSTF  | RCC_CSR2_SFTRSTF  | RCC_CSR2_IWDGRSTF | \
                                                  RCC_CSR2_WWDGRSTF | RCC_CSR2_LPWRRSTF | RCC_CSR2_OBLRSTF )

/** Value of CSR register bits in cleared state */
#define RCC_CSR_BITS_CLEARED                    ( 0u )

/** Default HSE frequency used by \ref Rcc_Get_DefaultConfig (HSE is not used by default) */
#define RCC_DEFAULT_HSE_FREQ_HZ                 ( 8000000u )

/** Default HSISYS divider - SYSCLK 48 MHz */
#define RCC_DEFAULT_HSISYS_DIV                  ( 1u )

/** Default HSIKER divider - reset value, HSIKER 16 MHz */
#define RCC_DEFAULT_HSIKER_DIV                  ( 3u )

/** Default SysTick interval in ms */
#define RCC_DEFAULT_SYSTICK_INTERVAL_MS         ( 1u )

/** Default clock output divider (not divided) */
#define RCC_DEFAULT_CLK_OUT_DIV                 ( 1u )

/** HSISYS divider after reset (RM0490 RCC_CR HSIDIV reset value) */
#define RCC_HSIDIV_RESET                        ( 4u )

/** System clock after reset - HSISYS 12 MHz (HSI48 / 4), updated by \ref Rcc_Init */
#define RCC_SYSCLK_RESET_FREQ_HZ                ( HSI_VALUE / RCC_HSIDIV_RESET )

/** Count of milliseconds in one second */
#define RCC_MS_IN_SECOND                        ( 1000u )

/** Odd factor of \ref RCC_MS_IN_SECOND (1000 = 125 * 2^3) - 32-bit SysTick interval calculation */
#define RCC_MS_IN_SECOND_ODD                    ( 125u )

/** Power of two factor of \ref RCC_MS_IN_SECOND as shift (1000 = 125 * 2^3) */
#define RCC_MS_IN_SECOND_SHIFT                  ( 3u )

/** Minimum SysTick ticks count per interval (reload register value 1) */
#define RCC_SYSTICK_TICKS_MIN                   ( 2u )

/** Maximum SysTick ticks count per interval (24-bit reload register + 1) */
#define RCC_SYSTICK_TICKS_MAX                   ( SysTick_LOAD_RELOAD_Msk + 1u )

/** SysTick reload register holds ticks count decremented by 1 */
#define RCC_SYSTICK_RELOAD_OFFSET               ( 1u )

/** Maximal system clock (SYSCLK, HCLK, PCLK) frequency */
#define RCC_SYSCLK_MAX_HZ                       ( 48000000u )

/** HCLK frequency above which one flash wait state is required (RM0490 Table 14) */
#define RCC_FLASH_0WS_MAX_HZ                    ( 24000000u )

/** Flash latency used while the clock tree is changed (safe for every frequency) */
#define RCC_FLASH_LATENCY_TRANSITION            ( RCC_FLASH_LATENCY_1_WS )

/** System clock divider value of \ref RCC_SYS_DIVIDER_1 (SYSDIV field 0 = divide by 1) */
#define RCC_SYSDIV_OFFSET                       ( 1u )

/* ============================== TYPEDEFS ================================== */

/** \brief Register banks - groups of enable / sleep / reset registers */
typedef enum
{
    RCC_REG_BANK_IOP = 0u,  /**< I/O port registers                            */
    RCC_REG_BANK_AHB,       /**< AHB peripherals registers                     */
    RCC_REG_BANK_APB1,      /**< APB peripherals registers 1                   */
    RCC_REG_BANK_APB2,      /**< APB peripherals registers 2                   */
    RCC_REG_BANK_RTC,       /**< RTC domain control register (RTC enable)      */
    RCC_REG_BANK_CNT        /**< Count of register banks                       */
}   rcc_RegBankId_t;


/** \brief Control functions of a peripheral block - registers of a register bank */
typedef enum
{
    RCC_BLOCK_CTRL_ENABLE = 0u, /**< Clock enable (xxxENR)                   */
    RCC_BLOCK_CTRL_SLEEP      , /**< Clock enable in sleep mode (xxxSMENR)   */
    RCC_BLOCK_CTRL_RESET      , /**< Reset (xxxRSTR)                         */
    RCC_BLOCK_CTRL_CNT          /**< Count of the control functions          */
}   rcc_BlockCtrl_t;


/**
 * \brief Peripheral block configuration structure (indexed by \ref rcc_BlockList_t)
 *
 * Position \ref RCC_BIT_POS_NONE marks control function not available for the
 * peripheral block.
 */
typedef struct
{
    rcc_RegBankId_t RegBankId;                    /**< Register bank ID                              */
    rcc_BitPos_t    BitPos[ RCC_BLOCK_CTRL_CNT ]; /**< Bit of the block in the registers of the bank */
}   rcc_BlockConfigStruct_t;


/**
 * \brief Clock tree configuration structure (indexed by \ref rcc_PeriphId_t)
 */
typedef struct
{
    rcc_ClkSrcId_t  ClkSrcId;    /**< Clock source ID.                      */
    rcc_BlockList_t BlockId;     /**< Peripheral block ID                   */
    rcc_ClkMuxId_t  ClkMuxId;    /**< Peripheral ID with clock multiplexer. */
}   rcc_PeriphConfigStruct_t;


/** \brief Register bank configuration structure (indexed by \ref rcc_RegBankId_t) */
typedef struct
{
    rcc_RegId_t     RegId[ RCC_BLOCK_CTRL_CNT ]; /**< Registers of the control functions (CNT - none) */
}   rcc_RegBankConfigStruct_t;


/** \brief Callback returning frequency of a clock source */
typedef rcc_RequestState_t (*rcc_ClkSrcCallback_t)( rcc_FreqHz_t * const clkFreq );


/** \brief Callback of an oscillator request (activation / deactivation) */
typedef rcc_RequestState_t (*rcc_OscCallback_t)( void );


/** \brief Callback reading the state of an oscillator */
typedef rcc_RequestState_t (*rcc_OscStateCallback_t)( rcc_FunctionState_t * const oscState );

/* ======================== FORWARD DECLARATIONS ============================ */

static rcc_RequestState_t  Rcc_Get_ExpectedSysClkFrequency( rcc_ConfigStruct_t * const clockConfig,
                                                            rcc_FreqHz_t * const       sysClk );
static rcc_RequestState_t  Rcc_Set_ClkSrcOscActive( rcc_ClkSrcId_t clkSrcId );
static rcc_RequestState_t  Rcc_Set_SysClkSrcOscActive( rcc_SystemClkSrc_t systemClkSource );
static rcc_FunctionState_t Rcc_Get_ClkMuxShared( rcc_PeriphId_t periphId );
static uint32_t            Rcc_Get_BlockCtrlMask( rcc_PeriphId_t        periphId,
                                                  rcc_BlockCtrl_t       blockCtrl,
                                                  rcc_RegId_t * const   regId );
static rcc_RequestState_t  Rcc_Set_BlockCtrl( rcc_PeriphId_t      periphId,
                                              rcc_BlockCtrl_t     blockCtrl,
                                              rcc_FunctionState_t ctrlState,
                                              rcc_RequestState_t  unsupportedState );
static rcc_RequestState_t  Rcc_Get_BlockCtrl( rcc_PeriphId_t              periphId,
                                              rcc_BlockCtrl_t             blockCtrl,
                                              rcc_FunctionState_t * const funcState,
                                              rcc_FunctionState_t         unsupportedState );

/* =============================== MACROS =================================== */

/** Mask of the bit on the position */
#define RCC_BIT_MASK( bitPos )                  ( 1u << ( bitPos ) )

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/* --------------------- Multipliers/Dividers arrays -------------------------*/

/* Definition of the CMSIS variables (system_stm32c0xx.h) - the CMSIS system
 * source file is not part of the build. */
uint32_t       SystemCoreClock    = RCC_SYSCLK_RESET_FREQ_HZ;
const uint32_t AHBPrescTable[16u] = {0UL, 0UL, 0UL, 0UL, 0UL, 0UL, 0UL, 0UL, 1UL, 2UL, 3UL, 4UL, 6UL, 7UL, 8UL, 9UL};
const uint32_t APBPrescTable[8u]  = {0UL, 0UL, 0UL, 0UL, 1UL, 2UL, 3UL, 4UL};

/* ------------------------- Peripherals arrays ----------------------------- */

/** \brief Configuration array of registers used by register banks */
static const rcc_RegBankConfigStruct_t  rcc_RegBankConfig[ RCC_REG_BANK_CNT ] =
{
  [RCC_REG_BANK_IOP ] = { .RegId = { RCC_REG_IOPENR , RCC_REG_IOPSMENR , RCC_REG_IOPRSTR  } },
  [RCC_REG_BANK_AHB ] = { .RegId = { RCC_REG_AHBENR , RCC_REG_AHBSMENR , RCC_REG_AHBRSTR  } },
  [RCC_REG_BANK_APB1] = { .RegId = { RCC_REG_APBENR1, RCC_REG_APBSMENR1, RCC_REG_APBRSTR1 } },
  [RCC_REG_BANK_APB2] = { .RegId = { RCC_REG_APBENR2, RCC_REG_APBSMENR2, RCC_REG_APBRSTR2 } },
  [RCC_REG_BANK_RTC ] = { .RegId = { RCC_REG_CSR1   , RCC_REG_CNT      , RCC_REG_CNT      } },
};


/** \brief Frequency callbacks of the clock sources, indexed by \ref rcc_ClkSrcId_t */
static const rcc_ClkSrcCallback_t rcc_PeriphClkSrcConfig[ RCC_CLK_SRC_CNT ] =
{
  [RCC_CLK_SRC_SYSCLK     ] = Rcc_ClkBus_Get_SysClk,
  [RCC_CLK_SRC_AHBCLK     ] = Rcc_ClkBus_Get_AHBClk,
  [RCC_CLK_SRC_APBCLK     ] = Rcc_ClkBus_Get_APBClk,
  [RCC_CLK_SRC_APBTIMCLK  ] = Rcc_ClkBus_Get_APBTimClk,
  [RCC_CLK_SRC_HSICLK     ] = Rcc_ClkSrc_Get_HsiClk,
  [RCC_CLK_SRC_HSIKERCLK  ] = Rcc_ClkSrc_Get_HsiKerClk,
#if defined(RCC_CR_HSIUSB48ON)
  [RCC_CLK_SRC_HSIUSB48CLK] = Rcc_ClkSrc_Get_HsiUsb48Clk,
#endif /* RCC_CR_HSIUSB48ON */
  [RCC_CLK_SRC_HSECLK     ] = Rcc_ClkSrc_Get_HseClk,
  [RCC_CLK_SRC_HSERTCCLK  ] = Rcc_ClkSrc_Get_HseRtcClk,
  [RCC_CLK_SRC_LSICLK     ] = Rcc_ClkSrc_Get_LsiClk,
  [RCC_CLK_SRC_LSECLK     ] = Rcc_ClkSrc_Get_LseClk,
};


/** \brief Activation requests of the oscillators, indexed by \ref rcc_OscId_t */
static const rcc_OscCallback_t rcc_OscActiveConfig[ RCC_OSC_CNT ] =
{
  [RCC_OSC_HSI     ] = Rcc_ClkSrc_Set_HsiActive,
  [RCC_OSC_HSIKER  ] = Rcc_ClkSrc_Set_HsiKerActive,
#if defined(RCC_CR_HSIUSB48ON)
  [RCC_OSC_HSIUSB48] = Rcc_ClkSrc_Set_HsiUsb48Active,
#endif /* RCC_CR_HSIUSB48ON */
  [RCC_OSC_LSI     ] = Rcc_ClkSrc_Set_LsiActive,
  [RCC_OSC_LSE     ] = Rcc_ClkSrc_Set_LseActive,
};


/** \brief Deactivation requests of the oscillators, indexed by \ref rcc_OscId_t */
static const rcc_OscCallback_t rcc_OscInactiveConfig[ RCC_OSC_CNT ] =
{
  [RCC_OSC_HSI     ] = Rcc_ClkSrc_Set_HsiInactive,
  [RCC_OSC_HSIKER  ] = Rcc_ClkSrc_Set_HsiKerInactive,
#if defined(RCC_CR_HSIUSB48ON)
  [RCC_OSC_HSIUSB48] = Rcc_ClkSrc_Set_HsiUsb48Inactive,
#endif /* RCC_CR_HSIUSB48ON */
  [RCC_OSC_LSI     ] = Rcc_ClkSrc_Set_LsiInactive,
  [RCC_OSC_LSE     ] = Rcc_ClkSrc_Set_LseInactive,
};


/** \brief State requests of the oscillators, indexed by \ref rcc_OscId_t */
static const rcc_OscStateCallback_t rcc_OscStateConfig[ RCC_OSC_CNT ] =
{
  [RCC_OSC_HSI     ] = Rcc_ClkSrc_Get_HsiState,
  [RCC_OSC_HSIKER  ] = Rcc_ClkSrc_Get_HsiKerState,
#if defined(RCC_CR_HSIUSB48ON)
  [RCC_OSC_HSIUSB48] = Rcc_ClkSrc_Get_HsiUsb48State,
#endif /* RCC_CR_HSIUSB48ON */
  [RCC_OSC_LSI     ] = Rcc_ClkSrc_Get_LsiState,
  [RCC_OSC_LSE     ] = Rcc_ClkSrc_Get_LseState,
};


/** \brief Internal oscillator of the clock sources, indexed by \ref rcc_ClkSrcId_t
 *         (\ref RCC_OSC_CNT - bus clock or external source, not started) */
static const rcc_OscId_t rcc_ClkSrcOscConfig[ RCC_CLK_SRC_CNT ] =
{
  [RCC_CLK_SRC_SYSCLK     ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_AHBCLK     ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_APBCLK     ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_APBTIMCLK  ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_HSICLK     ] = RCC_OSC_HSI,
  [RCC_CLK_SRC_HSIKERCLK  ] = RCC_OSC_HSI,
#if defined(RCC_CR_HSIUSB48ON)
  [RCC_CLK_SRC_HSIUSB48CLK] = RCC_OSC_HSIUSB48,
#endif /* RCC_CR_HSIUSB48ON */
  [RCC_CLK_SRC_HSECLK     ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_HSERTCCLK  ] = RCC_OSC_CNT,
  [RCC_CLK_SRC_LSICLK     ] = RCC_OSC_LSI,
  [RCC_CLK_SRC_LSECLK     ] = RCC_OSC_CNT,
};

_Static_assert( ( RCC_MS_IN_SECOND_ODD << RCC_MS_IN_SECOND_SHIFT ) == RCC_MS_IN_SECOND, "Rcc: factors of RCC_MS_IN_SECOND are incorrect." );


/** \brief Configuration array of MCU peripherals, indexed by \ref rcc_PeriphId_t */
static const rcc_PeriphConfigStruct_t   rcc_ConfigStruct[] =
{
  /*------------------------------ System core -------------------------------*/

  [RCC_PERIPH_FLASH         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_FLASH   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_SYSCFG        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_SYSCFG  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_PWR           ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_PWR     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_DBGMCU        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_DBGMCU  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_SYSTICK       ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_SYSTICK , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_IWDG          ] = { .ClkSrcId = RCC_CLK_SRC_LSICLK     , .BlockId = RCC_BLOCK_IWDG    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_RTC_HSE_DIV32 ] = { .ClkSrcId = RCC_CLK_SRC_HSERTCCLK  , .BlockId = RCC_BLOCK_RTC     , .ClkMuxId = RCC_CLK_MUX_RTC_HSE_DIV32   },
  [RCC_PERIPH_RTC_LSE       ] = { .ClkSrcId = RCC_CLK_SRC_LSECLK     , .BlockId = RCC_BLOCK_RTC     , .ClkMuxId = RCC_CLK_MUX_RTC_LSE         },
  [RCC_PERIPH_RTC_LSI       ] = { .ClkSrcId = RCC_CLK_SRC_LSICLK     , .BlockId = RCC_BLOCK_RTC     , .ClkMuxId = RCC_CLK_MUX_RTC_LSI         },
  [RCC_PERIPH_RTCAPB        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_RTCAPB  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_SRAM          ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_SRAM    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_DMA1          ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_DMA1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_WWDG          ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_WWDG    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_APBENR1_CRSEN)
  [RCC_PERIPH_CRS           ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_CRS     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_CRSEN */
  [RCC_PERIPH_GPIOA         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_GPIOA   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_GPIOB         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_GPIOB   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_GPIOC         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_GPIOC   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_IOPENR_GPIODEN)
  [RCC_PERIPH_GPIOD         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_GPIOD   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_IOPENR_GPIODEN */
  [RCC_PERIPH_GPIOF         ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_GPIOF   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },

  /*--------------------------------- Timers ---------------------------------*/

  [RCC_PERIPH_TIM1          ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_APBENR1_TIM2EN)
  [RCC_PERIPH_TIM2          ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM2    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_TIM2EN */
  [RCC_PERIPH_TIM3          ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM3    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_TIM14         ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM14   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_APBENR2_TIM15EN)
  [RCC_PERIPH_TIM15         ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM15   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR2_TIM15EN */
  [RCC_PERIPH_TIM16         ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM16   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
  [RCC_PERIPH_TIM17         ] = { .ClkSrcId = RCC_CLK_SRC_APBTIMCLK  , .BlockId = RCC_BLOCK_TIM17   , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },

  /*------------------------------ Connectivity ------------------------------*/

  [RCC_PERIPH_SPI1          ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_SPI1    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_APBENR1_SPI2EN)
  [RCC_PERIPH_SPI2          ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_SPI2    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_SPI2EN */
  [RCC_PERIPH_I2S1_SYSCLK   ] = { .ClkSrcId = RCC_CLK_SRC_SYSCLK     , .BlockId = RCC_BLOCK_I2S1    , .ClkMuxId = RCC_CLK_MUX_I2S1_SYSCLK     },
  [RCC_PERIPH_I2S1_HSIKER   ] = { .ClkSrcId = RCC_CLK_SRC_HSIKERCLK  , .BlockId = RCC_BLOCK_I2S1    , .ClkMuxId = RCC_CLK_MUX_I2S1_HSIKER     },
  [RCC_PERIPH_I2S1_I2S_CKIN ] = { .ClkSrcId = RCC_CLK_SRC_CNT        , .BlockId = RCC_BLOCK_I2S1    , .ClkMuxId = RCC_CLK_MUX_I2S1_I2S_CKIN   },
  [RCC_PERIPH_I2C1_PCLK     ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_I2C1    , .ClkMuxId = RCC_CLK_MUX_I2C1_PCLK       },
  [RCC_PERIPH_I2C1_SYSCLK   ] = { .ClkSrcId = RCC_CLK_SRC_SYSCLK     , .BlockId = RCC_BLOCK_I2C1    , .ClkMuxId = RCC_CLK_MUX_I2C1_SYSCLK     },
  [RCC_PERIPH_I2C1_HSIKER   ] = { .ClkSrcId = RCC_CLK_SRC_HSIKERCLK  , .BlockId = RCC_BLOCK_I2C1    , .ClkMuxId = RCC_CLK_MUX_I2C1_HSIKER     },
#if defined(RCC_APBENR1_I2C2EN)
  [RCC_PERIPH_I2C2          ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_I2C2    , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_I2C2EN */
  [RCC_PERIPH_USART1_PCLK   ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_USART1  , .ClkMuxId = RCC_CLK_MUX_USART1_PCLK     },
  [RCC_PERIPH_USART1_SYSCLK ] = { .ClkSrcId = RCC_CLK_SRC_SYSCLK     , .BlockId = RCC_BLOCK_USART1  , .ClkMuxId = RCC_CLK_MUX_USART1_SYSCLK   },
  [RCC_PERIPH_USART1_HSIKER ] = { .ClkSrcId = RCC_CLK_SRC_HSIKERCLK  , .BlockId = RCC_BLOCK_USART1  , .ClkMuxId = RCC_CLK_MUX_USART1_HSIKER   },
  [RCC_PERIPH_USART1_LSE    ] = { .ClkSrcId = RCC_CLK_SRC_LSECLK     , .BlockId = RCC_BLOCK_USART1  , .ClkMuxId = RCC_CLK_MUX_USART1_LSE      },
  [RCC_PERIPH_USART2        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_USART2  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#if defined(RCC_APBENR1_USART3EN)
  [RCC_PERIPH_USART3        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_USART3  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_USART3EN */
#if defined(RCC_APBENR1_USART4EN)
  [RCC_PERIPH_USART4        ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_USART4  , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
#endif /* RCC_APBENR1_USART4EN */
#if defined(RCC_APBENR1_FDCAN1EN)
  [RCC_PERIPH_FDCAN1_PCLK   ] = { .ClkSrcId = RCC_CLK_SRC_APBCLK     , .BlockId = RCC_BLOCK_FDCAN1  , .ClkMuxId = RCC_CLK_MUX_FDCAN1_PCLK     },
  [RCC_PERIPH_FDCAN1_HSIKER ] = { .ClkSrcId = RCC_CLK_SRC_HSIKERCLK  , .BlockId = RCC_BLOCK_FDCAN1  , .ClkMuxId = RCC_CLK_MUX_FDCAN1_HSIKER   },
  [RCC_PERIPH_FDCAN1_HSE    ] = { .ClkSrcId = RCC_CLK_SRC_HSECLK     , .BlockId = RCC_BLOCK_FDCAN1  , .ClkMuxId = RCC_CLK_MUX_FDCAN1_HSE      },
#endif /* RCC_APBENR1_FDCAN1EN */
#if defined(RCC_APBENR1_USBEN)
  [RCC_PERIPH_USB_HSIUSB48  ] = { .ClkSrcId = RCC_CLK_SRC_HSIUSB48CLK, .BlockId = RCC_BLOCK_USB     , .ClkMuxId = RCC_CLK_MUX_USB_HSIUSB48    },
  [RCC_PERIPH_USB_HSE       ] = { .ClkSrcId = RCC_CLK_SRC_HSECLK     , .BlockId = RCC_BLOCK_USB     , .ClkMuxId = RCC_CLK_MUX_USB_HSE         },
#endif /* RCC_APBENR1_USBEN */

  /*--------------------------------- Analog ---------------------------------*/

  [RCC_PERIPH_ADC_SYSCLK    ] = { .ClkSrcId = RCC_CLK_SRC_SYSCLK     , .BlockId = RCC_BLOCK_ADC     , .ClkMuxId = RCC_CLK_MUX_ADC_SYSCLK      },
  [RCC_PERIPH_ADC_HSIKER    ] = { .ClkSrcId = RCC_CLK_SRC_HSIKERCLK  , .BlockId = RCC_BLOCK_ADC     , .ClkMuxId = RCC_CLK_MUX_ADC_HSIKER      },

  /*-------------------------------- Computing -------------------------------*/

  [RCC_PERIPH_CRC           ] = { .ClkSrcId = RCC_CLK_SRC_AHBCLK     , .BlockId = RCC_BLOCK_CRC     , .ClkMuxId = RCC_CLK_MUX_LIST_CNT        },
};

_Static_assert( (sizeof(rcc_ConfigStruct) / sizeof(rcc_PeriphConfigStruct_t)) == RCC_PERIPH_ID_CNT, "Rcc: rcc_ConfigStruct has incorrect size." );


/** \brief Configuration registers of RCC peripheral blocks, indexed by \ref rcc_BlockList_t.
 *
 * Bit positions of the enable, sleep and reset control functions (\ref rcc_BlockCtrl_t).
 */
static const rcc_BlockConfigStruct_t    rcc_PeriphBlockConfig[] =
{
  /*------------------------------ System core -------------------------------*/

  [RCC_BLOCK_FLASH  ] = { .RegBankId = RCC_REG_BANK_AHB , .BitPos = { RCC_AHBENR_FLASHEN_Pos   , RCC_AHBSMENR_FLASHSMEN_Pos  , RCC_AHBRSTR_FLASHRST_Pos   } },
  [RCC_BLOCK_SYSCFG ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_SYSCFGEN_Pos , RCC_APBSMENR2_SYSCFGSMEN_Pos, RCC_APBRSTR2_SYSCFGRST_Pos } },
  [RCC_BLOCK_PWR    ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_PWREN_Pos    , RCC_APBSMENR1_PWRSMEN_Pos   , RCC_APBRSTR1_PWRRST_Pos    } },
  [RCC_BLOCK_DBGMCU ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_DBGEN_Pos    , RCC_APBSMENR1_DBGSMEN_Pos   , RCC_APBRSTR1_DBGRST_Pos    } },
  [RCC_BLOCK_SYSTICK] = { .RegBankId = RCC_REG_BANK_AHB , .BitPos = { RCC_BIT_POS_NONE         , RCC_BIT_POS_NONE            , RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_IWDG   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_BIT_POS_NONE         , RCC_BIT_POS_NONE            , RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_RTC    ] = { .RegBankId = RCC_REG_BANK_RTC , .BitPos = { RCC_CSR1_RTCEN_Pos       , RCC_BIT_POS_NONE            , RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_RTCAPB ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_RTCAPBEN_Pos , RCC_APBSMENR1_RTCAPBSMEN_Pos, RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_SRAM   ] = { .RegBankId = RCC_REG_BANK_AHB , .BitPos = { RCC_BIT_POS_NONE         , RCC_AHBSMENR_SRAMSMEN_Pos   , RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_DMA1   ] = { .RegBankId = RCC_REG_BANK_AHB , .BitPos = { RCC_AHBENR_DMA1EN_Pos    , RCC_AHBSMENR_DMA1SMEN_Pos   , RCC_AHBRSTR_DMA1RST_Pos    } },
  [RCC_BLOCK_WWDG   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_WWDGEN_Pos   , RCC_APBSMENR1_WWDGSMEN_Pos  , RCC_BIT_POS_NONE           } },
#if defined(RCC_APBENR1_CRSEN)
  [RCC_BLOCK_CRS    ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_CRSEN_Pos    , RCC_APBSMENR1_CRSSMEN_Pos   , RCC_APBRSTR1_CRSRST_Pos    } },
#endif /* RCC_APBENR1_CRSEN */
  [RCC_BLOCK_GPIOA  ] = { .RegBankId = RCC_REG_BANK_IOP , .BitPos = { RCC_IOPENR_GPIOAEN_Pos   , RCC_IOPSMENR_GPIOASMEN_Pos  , RCC_IOPRSTR_GPIOARST_Pos   } },
  [RCC_BLOCK_GPIOB  ] = { .RegBankId = RCC_REG_BANK_IOP , .BitPos = { RCC_IOPENR_GPIOBEN_Pos   , RCC_IOPSMENR_GPIOBSMEN_Pos  , RCC_IOPRSTR_GPIOBRST_Pos   } },
  [RCC_BLOCK_GPIOC  ] = { .RegBankId = RCC_REG_BANK_IOP , .BitPos = { RCC_IOPENR_GPIOCEN_Pos   , RCC_IOPSMENR_GPIOCSMEN_Pos  , RCC_IOPRSTR_GPIOCRST_Pos   } },
#if defined(RCC_IOPENR_GPIODEN)
  [RCC_BLOCK_GPIOD  ] = { .RegBankId = RCC_REG_BANK_IOP , .BitPos = { RCC_IOPENR_GPIODEN_Pos   , RCC_IOPSMENR_GPIODSMEN_Pos  , RCC_IOPRSTR_GPIODRST_Pos   } },
#endif /* RCC_IOPENR_GPIODEN */
  [RCC_BLOCK_GPIOF  ] = { .RegBankId = RCC_REG_BANK_IOP , .BitPos = { RCC_IOPENR_GPIOFEN_Pos   , RCC_IOPSMENR_GPIOFSMEN_Pos  , RCC_IOPRSTR_GPIOFRST_Pos   } },

  /*--------------------------------- Timers ---------------------------------*/

  [RCC_BLOCK_TIM1   ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_TIM1EN_Pos   , RCC_APBSMENR2_TIM1SMEN_Pos  , RCC_APBRSTR2_TIM1RST_Pos   } },
#if defined(RCC_APBENR1_TIM2EN)
  [RCC_BLOCK_TIM2   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_TIM2EN_Pos   , RCC_APBSMENR1_TIM2SMEN_Pos  , RCC_APBRSTR1_TIM2RST_Pos   } },
#endif /* RCC_APBENR1_TIM2EN */
  [RCC_BLOCK_TIM3   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_TIM3EN_Pos   , RCC_APBSMENR1_TIM3SMEN_Pos  , RCC_APBRSTR1_TIM3RST_Pos   } },
  [RCC_BLOCK_TIM14  ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_TIM14EN_Pos  , RCC_APBSMENR2_TIM14SMEN_Pos , RCC_APBRSTR2_TIM14RST_Pos  } },
#if defined(RCC_APBENR2_TIM15EN)
  [RCC_BLOCK_TIM15  ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_TIM15EN_Pos  , RCC_APBSMENR2_TIM15SMEN_Pos , RCC_APBRSTR2_TIM15RST_Pos  } },
#endif /* RCC_APBENR2_TIM15EN */
  [RCC_BLOCK_TIM16  ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_TIM16EN_Pos  , RCC_APBSMENR2_TIM16SMEN_Pos , RCC_APBRSTR2_TIM16RST_Pos  } },
  [RCC_BLOCK_TIM17  ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_TIM17EN_Pos  , RCC_APBSMENR2_TIM17SMEN_Pos , RCC_APBRSTR2_TIM17RST_Pos  } },

  /*------------------------------ Connectivity ------------------------------*/

  [RCC_BLOCK_SPI1   ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_SPI1EN_Pos   , RCC_APBSMENR2_SPI1SMEN_Pos  , RCC_APBRSTR2_SPI1RST_Pos   } },
#if defined(RCC_APBENR1_SPI2EN)
  [RCC_BLOCK_SPI2   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_SPI2EN_Pos   , RCC_APBSMENR1_SPI2SMEN_Pos  , RCC_APBRSTR1_SPI2RST_Pos   } },
#endif /* RCC_APBENR1_SPI2EN */
  [RCC_BLOCK_I2S1   ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_BIT_POS_NONE         , RCC_BIT_POS_NONE            , RCC_BIT_POS_NONE           } },
  [RCC_BLOCK_I2C1   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_I2C1EN_Pos   , RCC_APBSMENR1_I2C1SMEN_Pos  , RCC_APBRSTR1_I2C1RST_Pos   } },
#if defined(RCC_APBENR1_I2C2EN)
  [RCC_BLOCK_I2C2   ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_I2C2EN_Pos   , RCC_APBSMENR1_I2C2SMEN_Pos  , RCC_APBRSTR1_I2C2RST_Pos   } },
#endif /* RCC_APBENR1_I2C2EN */
  [RCC_BLOCK_USART1 ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_USART1EN_Pos , RCC_APBSMENR2_USART1SMEN_Pos, RCC_APBRSTR2_USART1RST_Pos } },
  [RCC_BLOCK_USART2 ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_USART2EN_Pos , RCC_APBSMENR1_USART2SMEN_Pos, RCC_APBRSTR1_USART2RST_Pos } },
#if defined(RCC_APBENR1_USART3EN)
  [RCC_BLOCK_USART3 ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_USART3EN_Pos , RCC_APBSMENR1_USART3SMEN_Pos, RCC_APBRSTR1_USART3RST_Pos } },
#endif /* RCC_APBENR1_USART3EN */
#if defined(RCC_APBENR1_USART4EN)
  [RCC_BLOCK_USART4 ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_USART4EN_Pos , RCC_APBSMENR1_USART4SMEN_Pos, RCC_APBRSTR1_USART4RST_Pos } },
#endif /* RCC_APBENR1_USART4EN */
#if defined(RCC_APBENR1_FDCAN1EN)
  [RCC_BLOCK_FDCAN1 ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_FDCAN1EN_Pos , RCC_APBSMENR1_FDCAN1SMEN_Pos, RCC_APBRSTR1_FDCAN1RST_Pos } },
#endif /* RCC_APBENR1_FDCAN1EN */
#if defined(RCC_APBENR1_USBEN)
  [RCC_BLOCK_USB    ] = { .RegBankId = RCC_REG_BANK_APB1, .BitPos = { RCC_APBENR1_USBEN_Pos    , RCC_APBSMENR1_USBSMEN_Pos   , RCC_APBRSTR1_USBRST_Pos    } },
#endif /* RCC_APBENR1_USBEN */

  /*--------------------------------- Analog ---------------------------------*/

  [RCC_BLOCK_ADC    ] = { .RegBankId = RCC_REG_BANK_APB2, .BitPos = { RCC_APBENR2_ADCEN_Pos    , RCC_APBSMENR2_ADCSMEN_Pos   , RCC_APBRSTR2_ADCRST_Pos    } },

  /*-------------------------------- Computing -------------------------------*/

  [RCC_BLOCK_CRC    ] = { .RegBankId = RCC_REG_BANK_AHB , .BitPos = { RCC_AHBENR_CRCEN_Pos     , RCC_AHBSMENR_CRCSMEN_Pos    , RCC_AHBRSTR_CRCRST_Pos     } },
};

_Static_assert( (sizeof(rcc_PeriphBlockConfig) / sizeof(rcc_BlockConfigStruct_t)) == RCC_BLOCK_LIST_CNT, "Rcc: rcc_PeriphBlockConfig has incorrect size." );

/* --------------------------- Reset source flags --------------------------- */

/** \brief CSR2 register flag masks, indexed by \ref rcc_ResetSrc_t */
static const uint32_t rcc_ResetSrcLut[] =
{
    RCC_CSR2_PINRSTF , /**< \ref RCC_RESET_SRC_PIN  */
    RCC_CSR2_PWRRSTF , /**< \ref RCC_RESET_SRC_BOR  */
    RCC_CSR2_SFTRSTF , /**< \ref RCC_RESET_SRC_SW   */
    RCC_CSR2_IWDGRSTF, /**< \ref RCC_RESET_SRC_IWDG */
    RCC_CSR2_WWDGRSTF, /**< \ref RCC_RESET_SRC_WWDG */
    RCC_CSR2_LPWRRSTF, /**< \ref RCC_RESET_SRC_LPWR */
    RCC_CSR2_OBLRSTF , /**< \ref RCC_RESET_SRC_OBL  */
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

    return ( retVersion );
}


/**
 * \brief Initializes module Rcc
 *
 * Configuration sequence:
 *  1. PWR and SYSCFG interface clocks, flash prefetch and instruction cache
 *     are activated.
 *  2. System clock is switched to HSISYS and flash latency is set to the value
 *     safe for every frequency (1 wait state).
 *  3. HSE oscillator, CSS and LSE are configured, the oscillator of the
 *     required system clock source is activated.
 *  4. HSISYS and HSIKER dividers, APB divider and system clock divider are
 *     configured, the expected system clock is checked (48 MHz maximum).
 *  5. System clock source and AHB divider are switched, flash latency is
 *     reduced to the required value.
 *  6. SysTick, CMSIS SystemCoreClock and clock outputs are configured.
 *
 * \note LSE is only switched on (\ref Rcc_ClkSrc_Set_LseActive), its start-up
 *       is not waited for. LSE as system clock source requires a running LSE.
 *
 * \param clockConfig [in]: Clock configuration.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Init( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState       = RCC_REQUEST_OK;
    rcc_FreqHz_t       expectedSysClk = 0u;

    if( RCC_NULL_PTR != clockConfig )
    {
        /* Consistency of configuration arrays */
        retState = Rcc_Pll_Init();

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkMux_Init();
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PeriphActive( RCC_PERIPH_PWR );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_PeriphActive( RCC_PERIPH_SYSCFG );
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

        if( RCC_REQUEST_OK == retState )
        {
            /* Flash instruction cache */
            Rcc_Set_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_ICEN );

            /* Latency safe for every frequency while the clock tree changes */
            Rcc_Set_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY, (uint32_t)RCC_FLASH_LATENCY_TRANSITION );

            retState = Rcc_Wait_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY, (uint32_t)RCC_FLASH_LATENCY_TRANSITION );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* HSE can not be switched off while it drives SYSCLK (e.g. after
             * a previous Rcc_Init() call). Move SYSCLK to HSISYS, which is
             * always available, before the oscillators are reconfigured. */
            retState = Rcc_ClkSrc_Set_HsiActive();
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_SysClkSource( RCC_SYSTEM_CLOCK_SOURCE_HSI );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_HseActive( clockConfig->HseClockType );
        }
        else
        {
            /* Previous step failed */
        }

        if( ( RCC_REQUEST_OK    == retState                  ) &&
            ( RCC_HSE_TYPE_NONE != clockConfig->HseClockType )    )
        {
            retState = Rcc_ClkSrc_Set_HseClk( clockConfig->HseFrequencyHz );
        }
        else
        {
            /* Previous step failed or HSE is not used */
        }

        if( RCC_REQUEST_OK == retState )
        {
            if( ( RCC_FUNCTION_ACTIVE == clockConfig->CssEnable    ) &&
                ( RCC_HSE_TYPE_NONE   != clockConfig->HseClockType )    )
            {
                Rcc_Set_RegBit( RCC_REG_CR, RCC_CR_CSSON );
            }
            else
            {
                /* CSS can be disabled only by reset or HSE de-activation */
            }
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_LseType( clockConfig->LseClockType );
        }
        else
        {
            /* Previous step failed */
        }

        if( ( RCC_REQUEST_OK    == retState                  ) &&
            ( RCC_LSE_TYPE_NONE != clockConfig->LseClockType )    )
        {
            retState = Rcc_ClkSrc_Set_LseActive();
        }
        else
        {
            /* Previous step failed or LSE is not used */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Set_SysClkSrcOscActive( clockConfig->SystemClockSource );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkSrc_Set_HsiKerDiv( clockConfig->HsikerDivider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_Get_ExpectedSysClkFrequency( clockConfig, &expectedSysClk );
        }
        else
        {
            /* Previous step failed */
        }

        if( ( RCC_REQUEST_OK    == retState       ) &&
            ( RCC_SYSCLK_MAX_HZ <  expectedSysClk )    )
        {
            /* Required system clock exceeds the maximal frequency */
            retState = RCC_REQUEST_ERROR;
        }
        else
        {
            /* Previous step failed or the required system clock is allowed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* HSISYS divider of the expected frequency (safe with transition latency) */
            retState = Rcc_ClkSrc_Set_HsiDiv( clockConfig->HsisysDivider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_APBDivider( clockConfig->ApbDivider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            retState = Rcc_ClkBus_Set_SysDivider( clockConfig->SysDivider );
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
            retState = Rcc_ClkBus_Set_AHBDivider( clockConfig->AhbDivider );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* Flash latency of the new clock (lowered from transition value) */
            retState = Rcc_Set_FlashLatency( clockConfig );
        }
        else
        {
            /* Previous step failed */
        }

        if( RCC_REQUEST_OK == retState )
        {
            /* SysTick and CMSIS SystemCoreClock depend on processor clock (HCLK) */
            rcc_FreqHz_t hclkFreq = 0u;

            retState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

            if( RCC_REQUEST_OK == retState )
            {
                retState = Rcc_Set_SysTickInterval( clockConfig->SysTickInterval );
            }
            else
            {
                /* Processor clock is not available */
            }

            if( RCC_REQUEST_OK == retState )
            {
                SystemCoreClock = hclkFreq;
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

        for( rcc_ClkOut_Id_t clkOutId = RCC_CLK_OUT_MCO1; RCC_CLK_OUT_CNT > clkOutId; clkOutId++ )
        {
            if( RCC_REQUEST_OK == retState )
            {
                /* Clock output configuration (return states are not needed to be checked) */
                (void)Rcc_Set_ClkOutSource( clkOutId, clockConfig->McoConfig[ clkOutId ].ClockSource );

                (void)Rcc_Set_ClkOutDivider( clkOutId, clockConfig->McoConfig[ clkOutId ].ClockDivider );
            }
            else
            {
                /* Previous step failed, clock output is not configured */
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

    return;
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
 * Default configuration is valid for all MCUs of STM32C0 family:
 * - SYSCLK 48 MHz from HSISYS (HSI48 not divided), SYSDIV 1
 * - AHB / APB 48 MHz, flash latency calculated (1 wait state)
 * - HSIKER 16 MHz (HSIKERDIV 3, reset value)
 * - HSE, LSE and clock outputs are not used (no external oscillator is started)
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
        clockConfig->HseClockType      = RCC_HSE_TYPE_NONE;
        clockConfig->HseFrequencyHz    = RCC_DEFAULT_HSE_FREQ_HZ;
        clockConfig->LseClockType      = RCC_LSE_TYPE_NONE;
        clockConfig->HsisysDivider     = RCC_DEFAULT_HSISYS_DIV;
        clockConfig->HsikerDivider     = RCC_DEFAULT_HSIKER_DIV;
        clockConfig->SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSI;
        clockConfig->SysDivider        = RCC_SYS_DIVIDER_1;
        clockConfig->CssEnable         = RCC_FUNCTION_INACTIVE;
        clockConfig->AhbDivider        = RCC_AHB_DIVIDER_1;
        clockConfig->ApbDivider        = RCC_APB_DIVIDER_1;
        clockConfig->FlashLatency      = RCC_FLASH_LATENCY_0_WS;
        clockConfig->SysTickInterval   = RCC_DEFAULT_SYSTICK_INTERVAL_MS;

        for( rcc_ClkOut_Id_t clkOutId = RCC_CLK_OUT_MCO1; RCC_CLK_OUT_CNT > clkOutId; clkOutId++ )
        {
            clockConfig->McoConfig[ clkOutId ].ClockSource  = RCC_CLK_SOURCE_NONE;
            clockConfig->McoConfig[ clkOutId ].ClockDivider = RCC_DEFAULT_CLK_OUT_DIV;
        }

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
 * (HSI48 for HSIKER, HSIUSB48, LSI) which is not running, the oscillator is
 * started before the clock MUX is switched. External sources (HSE, LSE) are
 * not started.
 *
 * \param periphId (in): ID of required peripheral to activate clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (also when the oscillator can not be started,
 *         peripheral clock is not changed in that case).
 */
rcc_RequestState_t Rcc_Set_PeriphActive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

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
        const rcc_ClkMuxId_t clkMuxId = rcc_ConfigStruct[ periphId ].ClkMuxId;

        if( RCC_CLK_MUX_LIST_CNT > clkMuxId )
        {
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
        /* Peripheral without clock enable is always clocked */
        retState = Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_ENABLE, RCC_FUNCTION_ACTIVE, RCC_REQUEST_OK );
    }
    else
    {
        /* Clock multiplexer could not be configured */
    }

    return ( retState );
}


/**
 * \brief Peripheral clock disable request
 *
 * The clock of the peripheral block is disabled and the kernel clock
 * multiplexer (if any, except the write-once RTC selection) is returned to its
 * default value, so another source can be selected by the next activation.
 *
 * \param periphId (in): ID of required peripheral to deactivate clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_PeriphInactive( rcc_PeriphId_t periphId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        const rcc_BlockList_t blockId    = rcc_ConfigStruct[ periphId ].BlockId;
        const rcc_ClkMuxId_t  clkMuxId   = rcc_ConfigStruct[ periphId ].ClkMuxId;

        retState = Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_ENABLE, RCC_FUNCTION_INACTIVE, RCC_REQUEST_OK );

        /* Peripheral without multiplexer is reported as shared (selection unknown) */
        const rcc_FunctionState_t muxShared = Rcc_Get_ClkMuxShared( periphId );

        if( ( RCC_REQUEST_OK        == retState  ) &&
            ( RCC_CLK_MUX_LIST_CNT  >  clkMuxId  ) &&
            ( RCC_BLOCK_RTC         != blockId   ) &&
            ( RCC_FUNCTION_INACTIVE == muxShared )    )
        {
            /* Kernel clock multiplexer is released for the next activation */
            retState = Rcc_ClkMux_Set_ClkInactive( clkMuxId );
        }
        else
        {
            /* Clock still enabled, no multiplexer, write-once RTC clock selection
               or multiplexer shared with another enabled peripheral block */
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads peripheral clock state
 *
 * \param periphId  (in):  ID of the peripheral
 * \param funcState (out): Active when the clock is enabled (or the peripheral
 *                         has no clock enable)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PeriphState( rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState )
{
    /* Peripheral without clock enable is always clocked */
    return ( Rcc_Get_BlockCtrl( periphId, RCC_BLOCK_CTRL_ENABLE, funcState, RCC_FUNCTION_ACTIVE ) );
}


/**
 * \brief Reads frequency of the peripheral clock source
 *
 * \param periphId  (in):  ID of the peripheral (with the clock source)
 * \param periphClk (out): Frequency of the clock source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (also for external kernel clock I2S_CKIN or
 *         not configured source).
 */
rcc_RequestState_t Rcc_Get_PeriphClk( rcc_PeriphId_t periphId, rcc_FreqHz_t * const periphClk )
{
    rcc_RequestState_t returnState = RCC_REQUEST_ERROR;

    if( ( RCC_PERIPH_ID_CNT >  periphId  ) &&
        ( RCC_NULL_PTR      != periphClk )    )
    {
        const rcc_ClkSrcId_t periphClkSrcId = rcc_ConfigStruct[ periphId ].ClkSrcId;

        if( RCC_CLK_SRC_CNT > periphClkSrcId )
        {
            returnState = rcc_PeriphClkSrcConfig[ periphClkSrcId ]( periphClk );
        }
        else
        {
            *periphClk  = 0u;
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
 * \brief Reads the peripheral ID of the actually selected kernel clock source
 *
 * \param periphId     (in):  ID of the peripheral (any source of the block)
 * \param periphClkSrc (out): Peripheral ID of the selected source
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_PeriphClkSrc( rcc_PeriphId_t periphId, rcc_PeriphId_t * const periphClkSrc )
{
    rcc_RequestState_t returnState     = RCC_REQUEST_ERROR;
    rcc_ClkMuxId_t     clkMuxId        = RCC_CLK_MUX_LIST_CNT;
    rcc_PeriphId_t     foundPeriphId   = RCC_PERIPH_ID_CNT;

    if( ( RCC_PERIPH_ID_CNT >  periphId     ) &&
        ( RCC_NULL_PTR      != periphClkSrc )    )
    {
        const rcc_ClkMuxId_t  periphClkMuxId = rcc_ConfigStruct[ periphId ].ClkMuxId;
        const rcc_BlockList_t blockId        = rcc_ConfigStruct[ periphId ].BlockId;

        if ( RCC_CLK_MUX_LIST_CNT > periphClkMuxId )
        {
            returnState = Rcc_ClkMux_Get_ClkSrc( periphClkMuxId, &clkMuxId );

            if( RCC_REQUEST_OK == returnState )
            {
                /* Search peripheral entry of the same block with currently selected clock multiplexer input */
                for( rcc_PeriphId_t periphSearchId = (rcc_PeriphId_t)0u; ( RCC_PERIPH_ID_CNT  > periphSearchId ) &&
                                                                         ( RCC_PERIPH_ID_CNT == foundPeriphId  );    periphSearchId ++ )
                {
                    if( ( blockId  == rcc_ConfigStruct[ periphSearchId ].BlockId  ) &&
                        ( clkMuxId == rcc_ConfigStruct[ periphSearchId ].ClkMuxId )    )
                    {
                        foundPeriphId = periphSearchId;
                    }
                    else
                    {
                        /* Entry of another block or with another clock source */
                    }
                }

                if( RCC_PERIPH_ID_CNT > foundPeriphId )
                {
                    *periphClkSrc = foundPeriphId;
                }
                else
                {
                    /* Selected source has no peripheral ID (e.g. RTC without clock) */
                    returnState = RCC_REQUEST_ERROR;
                }
            }
            else
            {
                /* Selected clock source could not be read */
            }
        }
        else
        {
            *periphClkSrc = periphId;
            returnState   = RCC_REQUEST_OK;
        }
    }
    else
    {
        returnState = RCC_REQUEST_ERROR;
    }

    return ( returnState );
}


/**
 * \brief Puts the peripheral into reset
 *
 * \param periphId (in): ID of the peripheral
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (also for peripheral without reset control).
 */
rcc_RequestState_t Rcc_Set_ResetActive( rcc_PeriphId_t periphId )
{
    /* Peripheral without reset control can not be reset */
    return ( Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_RESET, RCC_FUNCTION_ACTIVE, RCC_REQUEST_ERROR ) );
}


/**
 * \brief Releases the peripheral from reset
 *
 * \param periphId (in): ID of the peripheral
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ResetInactive( rcc_PeriphId_t periphId )
{
    /* Peripheral without reset control is never in reset */
    return ( Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_RESET, RCC_FUNCTION_INACTIVE, RCC_REQUEST_OK ) );
}


/**
 * \brief Reads the reset state of the peripheral
 *
 * \param periphId  (in):  ID of the peripheral
 * \param funcState (out): Active when the peripheral is held in reset
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ResetState( rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState )
{
    /* Peripheral without reset control is never in reset */
    return ( Rcc_Get_BlockCtrl( periphId, RCC_BLOCK_CTRL_RESET, funcState, RCC_FUNCTION_INACTIVE ) );
}

/*------------------------- Power mode configuration -------------------------*/

/**
 * \brief Enables the peripheral clock in sleep (and stop) mode
 *
 * \param periphId (in): ID of the peripheral
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_SleepActive( rcc_PeriphId_t periphId )
{
    return ( Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_SLEEP, RCC_FUNCTION_ACTIVE, RCC_REQUEST_OK ) );
}


/**
 * \brief Disables the peripheral clock in sleep (and stop) mode
 *
 * \param periphId (in): ID of the peripheral
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_SleepInactive( rcc_PeriphId_t periphId )
{
    return ( Rcc_Set_BlockCtrl( periphId, RCC_BLOCK_CTRL_SLEEP, RCC_FUNCTION_INACTIVE, RCC_REQUEST_OK ) );
}


/**
 * \brief Reads the sleep mode clock state of the peripheral
 *
 * \param periphId  (in):  ID of the peripheral
 * \param funcState (out): Active when the clock is enabled in sleep mode (or
 *                         the peripheral has no sleep mode control)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_SleepState( rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState )
{
    return ( Rcc_Get_BlockCtrl( periphId, RCC_BLOCK_CTRL_SLEEP, funcState, RCC_FUNCTION_ACTIVE ) );
}

/*------------------------- Clock buses configuration ------------------------*/

/**
 * \brief Sets clock bus divider
 *
 * \param clkBusId      (in): Clock bus
 * \param clkBusDivider (in): Divider value (\ref rcc_AHB_Div_t, \ref rcc_APB_Div_t)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkBusDivider( rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t clkBusDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_BUS_APB == clkBusId )
    {
        retState = Rcc_ClkBus_Set_APBDivider( (rcc_APB_Div_t)clkBusDivider );
    }
    else if( RCC_CLK_BUS_AHB == clkBusId )
    {
        retState = Rcc_ClkBus_Set_AHBDivider( (rcc_AHB_Div_t)clkBusDivider );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads clock bus divider
 *
 * \param clkBusId      (in):  Clock bus
 * \param clkBusDivider (out): Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkBusDivider( rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t * const clkBusDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR == clkBusDivider )
    {
        retState = RCC_REQUEST_ERROR;
    }
    else if( RCC_CLK_BUS_APB == clkBusId )
    {
        rcc_APB_Div_t divider = RCC_APB_DIVIDER_1;

        retState       = Rcc_ClkBus_Get_APBDivider( &divider );
        *clkBusDivider = (rcc_ClkBusDiv_t)divider;
    }
    else if( RCC_CLK_BUS_AHB == clkBusId )
    {
        rcc_AHB_Div_t divider = RCC_AHB_DIVIDER_1;

        retState       = Rcc_ClkBus_Get_AHBDivider( &divider );
        *clkBusDivider = (rcc_ClkBusDiv_t)divider;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads clock bus frequency
 *
 * \param clkBusId   (in):  Clock bus
 * \param clkBusFreq (out): Bus frequency
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkBusClk( rcc_ClkBusId_t clkBusId, rcc_FreqHz_t * const clkBusFreq )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_BUS_APB == clkBusId )
    {
        retState = Rcc_ClkBus_Get_APBClk( clkBusFreq );
    }
    else if( RCC_CLK_BUS_AHB == clkBusId )
    {
        retState = Rcc_ClkBus_Get_AHBClk( clkBusFreq );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*------------------ Power range and latency configuration -------------------*/

/**
 * \brief Configures the voltage scaling range - not supported (STM32C0 has no
 *        voltage scaling).
 *
 * \param clockConfig [in]: Clock configuration (unused).
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_PwrRange( rcc_ConfigStruct_t * const clockConfig )
{
    (void)clockConfig;

    return ( RCC_REQUEST_ERROR );
}


/**
 * \brief Sets flash latency of the expected processor clock (HCLK)
 *
 * One wait state is used above 24 MHz HCLK (RM0490 Table 14), higher number
 * of wait states configured by \ref rcc_ConfigStruct_t::FlashLatency is kept.
 *
 * \param clockConfig [in]: Clock configuration.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_FlashLatency( rcc_ConfigStruct_t * const clockConfig )
{
    rcc_RequestState_t retState       = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       expectedSysClk = 0u;

    if( RCC_NULL_PTR != clockConfig )
    {
        retState = Rcc_Get_ExpectedSysClkFrequency( clockConfig, &expectedSysClk );

        if( ( RCC_REQUEST_OK    == retState       ) &&
            ( 0u                <  expectedSysClk ) &&
            ( RCC_SYSCLK_MAX_HZ >= expectedSysClk )    )
        {
            const uint32_t ahbPresc = ( (uint32_t)clockConfig->AhbDivider & RCC_CFGR_HPRE ) >> RCC_CFGR_HPRE_Pos;
            const uint32_t hclkFreq = expectedSysClk >> AHBPrescTable[ ahbPresc ];
            uint32_t       latency  = (uint32_t)RCC_FLASH_LATENCY_0_WS;

            if( RCC_FLASH_0WS_MAX_HZ < hclkFreq )
            {
                latency = (uint32_t)RCC_FLASH_LATENCY_1_WS;
            }
            else
            {
                /* Zero wait states are sufficient */
            }

            if( (uint32_t)clockConfig->FlashLatency > latency )
            {
                /* Higher number of wait states required by user */
                latency = (uint32_t)clockConfig->FlashLatency;
            }
            else
            {
                /* Calculated latency is used */
            }

            Rcc_Set_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY, latency );

            retState = Rcc_Wait_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_LATENCY, latency );
        }
        else
        {
            /* Expected frequency is not available or out of range */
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
 * \brief Activates flash prefetch
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_FlashPrefetchActive( void )
{
    Rcc_Set_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN );

    return ( Rcc_Wait_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN, FLASH_ACR_PRFTEN ) );
}


/**
 * \brief De-activates flash prefetch
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_FlashPrefetchInactive( void )
{
    Rcc_Reset_RegBit( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN );

    return ( Rcc_Wait_RegVal( RCC_REG_FLASH_ACR, FLASH_ACR_PRFTEN, 0u ) );
}


/**
 * \brief Configures SysTick interval (SysTick clocked by HCLK)
 *
 * \param sysTickInterval [in]: Interval in ms, 0 is rejected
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
        const uint32_t           hclkKhz  = hclkFreq / RCC_MS_IN_SECOND;
        const uint32_t           hclkRest = hclkFreq % RCC_MS_IN_SECOND;
        uint32_t                 ticksCnt = RCC_SYSTICK_TICKS_MAX + 1u;

        /* ticks = HCLK * interval / 1000 in 32-bit arithmetic (HCLK = kHz * 1000 + rest):
         * kHz * interval + rest * ( interval / 1000 ) + rest * ( interval % 1000 ) / 1000 */
        if( ( 0u                                  < hclkKhz         ) &&
            ( ( RCC_SYSTICK_TICKS_MAX / hclkKhz ) < sysTickInterval )    )
        {
            /* Interval out of SysTick range (product would overflow) */
        }
        else
        {
            ticksCnt = ( hclkKhz  * sysTickInterval ) +
                       ( hclkRest * ( sysTickInterval / RCC_MS_IN_SECOND ) ) +
                       ( ( hclkRest * ( sysTickInterval % RCC_MS_IN_SECOND ) ) / RCC_MS_IN_SECOND );
        }

        if( ( RCC_REQUEST_OK        == clkState ) &&
            ( RCC_SYSTICK_TICKS_MIN <= ticksCnt ) &&
            ( RCC_SYSTICK_TICKS_MAX >= ticksCnt )    )
        {
            const uint32_t configState = SysTick_Config( ticksCnt );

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
 * \brief Reads SysTick interval
 *
 * \param sysTickInterval [out]: Interval in ms
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_SysTickInterval( rcc_Time_ms_t * const sysTickInterval )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_NULL_PTR != sysTickInterval )
    {
        rcc_FreqHz_t             hclkFreq = 0u;
        const rcc_RequestState_t clkState = Rcc_ClkBus_Get_AHBClk( &hclkFreq );

        if( ( RCC_REQUEST_OK == clkState ) &&
            ( 0u             <  hclkFreq )    )
        {
            /* SysTick is clocked by processor clock (HCLK). interval = ticks * 1000 / HCLK in 32-bit
             * arithmetic: ticks * 125 fits (24-bit ticks), the factor 8 is applied to quotient and rest */
            const uint32_t ticksOdd = ( SysTick->LOAD + RCC_SYSTICK_RELOAD_OFFSET ) * RCC_MS_IN_SECOND_ODD;

            *sysTickInterval = ( ( ticksOdd / hclkFreq ) << RCC_MS_IN_SECOND_SHIFT ) +
                               ( ( ( ticksOdd % hclkFreq ) << RCC_MS_IN_SECOND_SHIFT ) / hclkFreq );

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
 * \brief Configures the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId        [in]: PLL identification
 * \param configStruct [in]: PLL configuration
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_PllConfig( rcc_PllId_t pllId, rcc_PllConfigStruct_t * const configStruct )
{
    return ( Rcc_Pll_Set_Config( pllId, configStruct ) );
}


/**
 * \brief Reads the PLL VCO frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification
 * \param pllClk [out]: Frequency
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllInternalClk( rcc_PllId_t pllId, rcc_FreqHz_t * const pllClk )
{
    return ( Rcc_Pll_Get_InternalClk( pllId, pllClk ) );
}


/**
 * \brief Activates the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId [in]: PLL identification
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_PllActive( rcc_PllId_t pllId )
{
    return ( Rcc_Pll_Set_Active( pllId ) );
}


/**
 * \brief De-activates the PLL - not supported (no PLL on STM32C0).
 *
 * \param pllId [in]: PLL identification
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_PllInactive( rcc_PllId_t pllId )
{
    return ( Rcc_Pll_Set_Inactive( pllId ) );
}


/**
 * \brief Reads the PLL state - not supported (no PLL on STM32C0).
 *
 * \param pllId    [in]:  PLL identification
 * \param retState [out]: PLL state
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllState( rcc_PllId_t pllId, rcc_FunctionState_t * const retState )
{
    return ( Rcc_Pll_Get_State( pllId, retState ) );
}


/**
 * \brief Selects the PLL source - not supported (no PLL on STM32C0).
 *
 * \param pllId     [in]: PLL identification
 * \param clkSource [in]: PLL source
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Set_PllsSource( rcc_PllId_t pllId, rcc_PllClkSrc_t clkSource )
{
    return ( Rcc_Pll_Set_Source( pllId, clkSource ) );
}


/**
 * \brief Reads the PLL source - not supported (no PLL on STM32C0).
 *
 * \param pllId     [in]:  PLL identification
 * \param clkSource [out]: PLL source
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllsSource( rcc_PllId_t pllId, rcc_PllClkSrc_t * const clkSource )
{
    return ( Rcc_Pll_Get_Source( pllId, clkSource ) );
}


/**
 * \brief Reads the PLL output P frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification
 * \param pllClk [out]: Frequency
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutP( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutP( pllId, pllClk ) );
}


/**
 * \brief Reads the PLL output Q frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification
 * \param pllClk [out]: Frequency
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutQ( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutQ( pllId, pllClk ) );
}


/**
 * \brief Reads the PLL output R frequency - not supported (no PLL on STM32C0).
 *
 * \param pllId  [in]:  PLL identification
 * \param pllClk [out]: Frequency
 *
 * \return Returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_Get_PllClk_OutR( rcc_PllId_t pllId, rcc_FreqHz_t *pllClk )
{
    return ( Rcc_Pll_Get_Clk_OutR( pllId, pllClk ) );
}

/*----------------------------- Oscillators configuration --------------------*/

/**
 * \brief Activates an oscillator
 *
 * \note LSE is only switched on, its start-up is not waited for.
 *
 * \param oscId [in]: Oscillator
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscActive( rcc_OscId_t oscId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_CNT > oscId )
    {
        retState = rcc_OscActiveConfig[ oscId ]();
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief De-activates an oscillator
 *
 * \param oscId [in]: Oscillator
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscInactive( rcc_OscId_t oscId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_CNT > oscId )
    {
        retState = rcc_OscInactiveConfig[ oscId ]();
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads state of an oscillator
 *
 * \param oscId    [in]:  Oscillator
 * \param retState [out]: Active when the oscillator is switched on and ready
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_OscState( rcc_OscId_t oscId, rcc_FunctionState_t * const retState )
{
    rcc_RequestState_t reqState = RCC_REQUEST_ERROR;

    if( RCC_OSC_CNT > oscId )
    {
        reqState = rcc_OscStateConfig[ oscId ]( retState );
    }
    else
    {
        reqState = RCC_REQUEST_ERROR;
    }

    return ( reqState );
}


/**
 * \brief Sets divider of an oscillator output
 *
 * \ref RCC_OSC_HSI sets HSIDIV (HSISYS: 1, 2, 4 ... 128), \ref RCC_OSC_HSIKER
 * sets HSIKERDIV (1 - 8), the other oscillators accept only 1.
 *
 * \param oscId  [in]: Oscillator
 * \param oscDiv [in]: Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_OscDiv( rcc_OscId_t oscId, rcc_OscDiv_t oscDiv )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI == oscId )
    {
        retState = Rcc_ClkSrc_Set_HsiDiv( oscDiv );
    }
    else if( RCC_OSC_HSIKER == oscId )
    {
        retState = Rcc_ClkSrc_Set_HsiKerDiv( oscDiv );
    }
    else if( ( RCC_OSC_CNT >  oscId  ) &&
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
 * \brief Reads divider of an oscillator output
 *
 * \param oscId  [in]:  Oscillator
 * \param oscDiv [out]: Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_OscDiv( rcc_OscId_t oscId, rcc_OscDiv_t * const oscDiv )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_OSC_HSI == oscId )
    {
        retState = Rcc_ClkSrc_Get_HsiDiv( oscDiv );
    }
    else if( RCC_OSC_HSIKER == oscId )
    {
        retState = Rcc_ClkSrc_Get_HsiKerDiv( oscDiv );
    }
    else if( ( RCC_OSC_CNT  >  oscId  ) &&
             ( RCC_NULL_PTR != oscDiv )    )
    {
        *oscDiv = 1u;

        retState = RCC_REQUEST_OK;
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/*-------------------------- RTC clock configuration -------------------------*/

/**
 * \brief Selects RTC clock source (write-once after RTC domain reset)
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
 * \brief Reads RTC clock source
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

/*----------------------- Clock outputs configuration ------------------------*/

/**
 * \brief Selects source of a clock output
 *
 * \param outId     [in]: Clock output
 * \param clkSource [in]: Source of the clock output
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkOutSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t clkSource )
{
    return ( Rcc_ClkOut_Set_ClockSource( outId, clkSource ) );
}


/**
 * \brief Reads source of a clock output
 *
 * \param outId     [in]:  Clock output
 * \param clkSource [out]: Source of the clock output
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkOutSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t * const clkSource )
{
    return ( Rcc_ClkOut_Get_ClockSource( outId, clkSource ) );
}


/**
 * \brief Sets divider of a clock output
 *
 * \param outId      [in]: Clock output
 * \param clkDivider [in]: Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ClkOutDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t clkDivider )
{
    return ( Rcc_ClkOut_Set_ClockDivider( outId, clkDivider ) );
}


/**
 * \brief Reads divider of a clock output
 *
 * \param outId      [in]:  Clock output
 * \param clkDivider [out]: Divider value
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ClkOutDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t * const clkDivider )
{
    return ( Rcc_ClkOut_Get_ClockDivider( outId, clkDivider ) );
}

/*--------------------------- Reset source flags -----------------------------*/

/**
 * \brief Reads a reset source flag (RCC_CSR2)
 *
 * \param resetSrc  [in]:  Reset source
 * \param flagState [out]: Flag state
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Get_ResetSource( rcc_ResetSrc_t resetSrc, rcc_FlagState_t * const flagState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_RESET_SRC_CNT >  resetSrc  ) &&
        ( RCC_NULL_PTR      != flagState )    )
    {
        const uint32_t regValue = Rcc_Get_RegBit( RCC_REG_CSR2, rcc_ResetSrcLut[ resetSrc ] );

        if( RCC_CSR_BITS_CLEARED != regValue )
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
 * \brief Clears all reset source flags (RCC_CSR2 RMVF)
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_Set_ResetSourceClear( void )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    /* Request removal of all reset source flags */
    Rcc_Set_RegBit( RCC_REG_CSR2, RCC_CSR2_RMVF );

    retState = Rcc_Wait_RegVal( RCC_REG_CSR2, RCC_CSR_RESET_SRC_MASK, RCC_CSR_BITS_CLEARED );

    /* Release remove flag, so next reset sources are latched */
    Rcc_Reset_RegBit( RCC_REG_CSR2, RCC_CSR2_RMVF );

    if( RCC_REQUEST_OK == retState )
    {
        retState = Rcc_Wait_RegVal( RCC_REG_CSR2, RCC_CSR2_RMVF, RCC_CSR_BITS_CLEARED );
    }
    else
    {
        /* Flags were not cleared, error is returned */
    }

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief Starts the internal oscillator of a kernel clock source if needed
 *
 * HSIKER requires running HSI48 (HSION), HSIUSB48 and LSI are started, the
 * HSE / 32 RTC clock requires a configured HSE frequency. External sources and
 * bus clocks are not touched.
 *
 * \param clkSrcId [in]: Clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
static rcc_RequestState_t Rcc_Set_ClkSrcOscActive( rcc_ClkSrcId_t clkSrcId )
{
    rcc_RequestState_t  retState = RCC_REQUEST_OK;
    rcc_OscId_t         oscId    = RCC_OSC_CNT;
    rcc_FunctionState_t oscState = RCC_FUNCTION_INACTIVE;

    if( RCC_CLK_SRC_HSERTCCLK == clkSrcId )
    {
        retState = Rcc_ClkSrc_Set_HseRtcActive();
    }
    else if( RCC_CLK_SRC_CNT > clkSrcId )
    {
        oscId = rcc_ClkSrcOscConfig[ clkSrcId ];
    }
    else
    {
        /* External kernel clock (I2S_CKIN) - no oscillator */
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
 * \brief Starts the oscillator of the required system clock source
 *
 * HSI48 is running already (\ref Rcc_Init), HSE is configured by the HSE type
 * of the configuration, LSE is only switched on.
 *
 * \param systemClkSource [in]: System clock source
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
static rcc_RequestState_t Rcc_Set_SysClkSrcOscActive( rcc_SystemClkSrc_t systemClkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_SYSTEM_CLOCK_SOURCE_HSI == systemClkSource ) ||
        ( RCC_SYSTEM_CLOCK_SOURCE_HSE == systemClkSource )    )
    {
        /* HSI48 is running, HSE is configured by the HSE type of the configuration */
        retState = RCC_REQUEST_OK;
    }
#if defined(RCC_CR_HSIUSB48ON)
    else if( RCC_SYSTEM_CLOCK_SOURCE_HSIUSB48 == systemClkSource )
    {
        retState = Rcc_ClkSrc_Set_HsiUsb48Active();
    }
#endif /* RCC_CR_HSIUSB48ON */
    else if( RCC_SYSTEM_CLOCK_SOURCE_LSI == systemClkSource )
    {
        retState = Rcc_ClkSrc_Set_LsiActive();
    }
    else if( RCC_SYSTEM_CLOCK_SOURCE_LSE == systemClkSource )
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
 * \brief Register and bit mask of a control function of the peripheral block
 *
 * \param periphId  [in]:  Valid ID of the peripheral
 * \param blockCtrl [in]:  Control function (enable, sleep, reset)
 * \param regId     [out]: Register of the control function
 *
 * \return Bit mask of the peripheral block in the register,
 *         \ref RCC_UNSUPPORTED_FUNCTION when the block has no such control function.
 */
static uint32_t Rcc_Get_BlockCtrlMask( rcc_PeriphId_t        periphId,
                                       rcc_BlockCtrl_t       blockCtrl,
                                       rcc_RegId_t * const   regId )
{
    const rcc_BlockConfigStruct_t * const blockConfig = &rcc_PeriphBlockConfig[ rcc_ConfigStruct[ periphId ].BlockId ];
    const rcc_BitPos_t                    bitPos      = blockConfig->BitPos[ blockCtrl ];
    uint32_t                              regMask     = RCC_UNSUPPORTED_FUNCTION;

    *regId = rcc_RegBankConfig[ blockConfig->RegBankId ].RegId[ blockCtrl ];

    if( RCC_BIT_POS_NONE != bitPos )
    {
        regMask = RCC_BIT_MASK( bitPos );
    }
    else
    {
        /* Control function is not supported by the peripheral block */
    }

    return ( regMask );
}


/**
 * \brief Sets or clears the control function bit of the peripheral block
 *
 * The register is read back until the bit reaches the requested state.
 *
 * \param periphId         [in]: ID of the peripheral
 * \param blockCtrl        [in]: Control function (enable, sleep, reset)
 * \param ctrlState        [in]: Active - bit is set, inactive - bit is cleared
 * \param unsupportedState [in]: Returned state when the block has no such control function
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
static rcc_RequestState_t Rcc_Set_BlockCtrl( rcc_PeriphId_t      periphId,
                                             rcc_BlockCtrl_t     blockCtrl,
                                             rcc_FunctionState_t ctrlState,
                                             rcc_RequestState_t  unsupportedState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_PERIPH_ID_CNT > periphId )
    {
        rcc_RegId_t    regId   = RCC_REG_CNT;
        const uint32_t regMask = Rcc_Get_BlockCtrlMask( periphId, blockCtrl, &regId );
        uint32_t       regVal  = 0u;

        if( RCC_FUNCTION_ACTIVE == ctrlState )
        {
            regVal = regMask;
        }
        else
        {
            /* Bit is cleared */
        }

        if( RCC_UNSUPPORTED_FUNCTION != regMask )
        {
            Rcc_Set_RegVal( regId, regMask, regVal );

            retState = Rcc_Wait_RegVal( regId, regMask, regVal );
        }
        else
        {
            retState = unsupportedState;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the state of the control function bit of the peripheral block
 *
 * \param periphId         [in]:  ID of the peripheral
 * \param blockCtrl        [in]:  Control function (enable, sleep, reset)
 * \param funcState        [out]: Active when the bit is set
 * \param unsupportedState [in]:  Returned state when the block has no such control function
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
static rcc_RequestState_t Rcc_Get_BlockCtrl( rcc_PeriphId_t              periphId,
                                             rcc_BlockCtrl_t             blockCtrl,
                                             rcc_FunctionState_t * const funcState,
                                             rcc_FunctionState_t         unsupportedState )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_PERIPH_ID_CNT >  periphId  ) &&
        ( RCC_NULL_PTR      != funcState )    )
    {
        rcc_RegId_t    regId   = RCC_REG_CNT;
        const uint32_t regMask = Rcc_Get_BlockCtrlMask( periphId, blockCtrl, &regId );
        const uint32_t regBits = Rcc_Get_RegBit( regId, regMask );

        if( RCC_UNSUPPORTED_FUNCTION == regMask )
        {
            *funcState = unsupportedState;
        }
        else if( 0u == regBits )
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


/**
 * \brief Checks whether the kernel clock multiplexer of the peripheral is used
 *        by another enabled peripheral block
 *
 * \param periphId [in]: ID of the peripheral
 *
 * \return \ref RCC_FUNCTION_ACTIVE when another enabled block uses the same
 *         selection (or the selection is unknown), otherwise
 *         \ref RCC_FUNCTION_INACTIVE.
 */
static rcc_FunctionState_t Rcc_Get_ClkMuxShared( rcc_PeriphId_t periphId )
{
    rcc_FunctionState_t      sharedState = RCC_FUNCTION_ACTIVE;
    rcc_ClkMuxId_t           ownSelected = RCC_CLK_MUX_LIST_CNT;
    const rcc_BlockList_t    ownBlockId  = rcc_ConfigStruct[ periphId ].BlockId;
    const rcc_RequestState_t ownState    = Rcc_ClkMux_Get_ClkSrc( rcc_ConfigStruct[ periphId ].ClkMuxId, &ownSelected );

    if( RCC_REQUEST_OK == ownState )
    {
        sharedState = RCC_FUNCTION_INACTIVE;

        for( uint32_t rowIdx = 0u; RCC_PERIPH_ID_CNT > rowIdx; rowIdx ++ )
        {
            const rcc_PeriphConfigStruct_t * const row           = &rcc_ConfigStruct[ rowIdx ];
            rcc_ClkMuxId_t                         otherSelected = RCC_CLK_MUX_LIST_CNT;
            rcc_FunctionState_t                    otherState    = RCC_FUNCTION_INACTIVE;
            const rcc_RequestState_t               muxState      = Rcc_ClkMux_Get_ClkSrc( row->ClkMuxId, &otherSelected );
            const rcc_RequestState_t               periphState   = Rcc_Get_PeriphState( (rcc_PeriphId_t)rowIdx, &otherState );

            if( ( ownBlockId           != row->BlockId  ) &&
                ( RCC_CLK_MUX_LIST_CNT >  row->ClkMuxId ) &&
                ( RCC_REQUEST_OK       == muxState      ) &&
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
 * \brief Calculates the system clock frequency of a configuration
 *
 * SYSCLK = frequency of the system clock source / SYSDIV. HSISYS is HSI48
 * divided by the configured HSISYS divider.
 *
 * \param clockConfig [in]:  Clock configuration
 * \param sysClk      [out]: Expected SYSCLK frequency
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also for invalid
 *         dividers or not configured HSE frequency).
 */
static rcc_RequestState_t Rcc_Get_ExpectedSysClkFrequency( rcc_ConfigStruct_t * const clockConfig,
                                                           rcc_FreqHz_t * const       sysClk )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;
    rcc_FreqHz_t       srcClk   = 0u;

    if( ( RCC_NULL_PTR != clockConfig ) &&
        ( RCC_NULL_PTR != sysClk      )    )
    {
        if( RCC_SYSTEM_CLOCK_SOURCE_HSI == clockConfig->SystemClockSource )
        {
            if( ( 0u == clockConfig->HsisysDivider                                           ) ||
                ( 0u != ( clockConfig->HsisysDivider & ( clockConfig->HsisysDivider - 1u ) ) )    )
            {
                /* HSISYS divider is not a power of two */
                retState = RCC_REQUEST_ERROR;
            }
            else
            {
                srcClk   = HSI_VALUE / clockConfig->HsisysDivider;
                retState = RCC_REQUEST_OK;
            }
        }
        else if( RCC_SYSTEM_CLOCK_SOURCE_HSE == clockConfig->SystemClockSource )
        {
            srcClk   = clockConfig->HseFrequencyHz;
            retState = RCC_REQUEST_OK;
        }
        else
        {
            /* Fixed frequency sources (HSIUSB48, LSI, LSE) */
            retState = Rcc_ClkBus_Get_SysClkSrcFreq( clockConfig->SystemClockSource, &srcClk );
        }

        if( ( RCC_REQUEST_OK      == retState                ) &&
            ( RCC_SYS_DIVIDER_CNT >  clockConfig->SysDivider )    )
        {
            *sysClk = srcClk / ( (uint32_t)clockConfig->SysDivider + RCC_SYSDIV_OFFSET );
        }
        else
        {
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
