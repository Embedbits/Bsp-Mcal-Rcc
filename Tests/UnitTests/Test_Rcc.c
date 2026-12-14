/**
 * \author Mr.Nobody
 * \file Test_Rcc.c
 * \ingroup Rcc
 * \brief Unit tests of Reset and Clock Control (RCC) module - STM32C0.
 *
 * All components of the module (Rcc, Rcc_Reg, Rcc_ClkSrc, Rcc_Pll, Rcc_ClkBus,
 * Rcc_ClkMux, Rcc_ClkOut) are compiled unchanged with real LL drivers. RCC,
 * FLASH and SysTick registers are emulated by RegMem (host memory at MCU
 * addresses), GPIO module (clock output pins) is mocked by CMock.
 *
 * \note Emulated registers are plain memory. Ready flags (HSIRDY, LSIRDY, ...)
 *       and system clock switch status (SWS) are not updated by writes. Tests
 *       either preset the state the module waits for, or start HW model
 *       (\ref Ut_Rcc_HwModel) emulating the HW reaction in background thread.
 *       Tests without preset / model check the timeout branches.
 * \note Registers start at 0 after RegMem_Reset(), not at HW reset values:
 *       HSIDIV 0 means HSISYS = HSI48 / 1 (48 MHz), SWS 0 means HSISYS
 *       (valid source), HSIKERDIV 0 means HSIKER = HSI48 / 1.
 * \note Every test runs as separate process (CTest), static state of the
 *       module (HSE frequency, SystemCoreClock) does not depend on other tests.
 */
/* ============================= INCLUDES =================================== */
#include <stdbool.h>                        /* Atomic builtins arguments      */
#include <string.h>                         /* memset                         */
#include "unity.h"                          /* Unity testing framework        */
#include "RegMem.h"                         /* Register memory emulation      */
#include "Rcc_Port.h"                       /* Module under test              */
#include "Rcc_ClkSrc.h"                     /* Oscillators component          */
#include "Rcc_ClkBus.h"                     /* Bus clock component            */
#include "Rcc_ClkMux.h"                     /* Clock multiplexer component    */
#include "Rcc_ClkOut.h"                     /* Clock output component         */
#include "Rcc_Pll.h"                        /* PLL component                  */
#include "Rcc_Reg.h"                        /* Register access component      */
#include "MockGpio_Port.h"                  /* GPIO module mock               */
/* ============================= TYPEDEFS =================================== */

/** Register bits controlled by RCC for one peripheral */
typedef struct
{
    rcc_PeriphId_t      PeriphId;           /**< Peripheral identification      */
    volatile uint32_t * EnableReg;          /**< Clock enable register          */
    uint32_t            EnableMask;         /**< Clock enable bit               */
    volatile uint32_t * ResetReg;           /**< Reset register                 */
    uint32_t            ResetMask;          /**< Reset bit                      */
    volatile uint32_t * SleepReg;           /**< Clock enable in sleep register */
    uint32_t            SleepMask;          /**< Clock enable in sleep bit      */
}   utRcc_PeriphRegs_t;

/* ======================= FORWARD DECLARATIONS ============================= */

static void Ut_Rcc_HwModel              ( void );
static void Ut_Rcc_HwModel_Update       ( volatile uint32_t * const reg, uint32_t mask, uint32_t value );
static void Ut_Rcc_Start_HwModel        ( void );
static void Ut_Rcc_Check_OtherRegsClear ( volatile uint32_t * const * regList,
                                          uint32_t                     regCnt,
                                          volatile uint32_t * const    usedReg );

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** HSI48 frequency */
#define TEST_RCC_HSI_FREQ_HZ                ( 48000000u )

/** HSE frequency of tests - 8 MHz crystal */
#define TEST_RCC_HSE_FREQ_HZ                ( 8000000u )

/** HSE frequency above the maximal system clock */
#define TEST_RCC_HSE_TOO_HIGH_HZ            ( 50000000u )

/** LSI frequency */
#define TEST_RCC_LSI_FREQ_HZ                ( 32000u )

/** LSE frequency */
#define TEST_RCC_LSE_FREQ_HZ                ( 32768u )

/** HSIKER divider of the default configuration (reset value) */
#define TEST_RCC_HSIKER_DEFAULT_DIV         ( 3u )

/** Count of milliseconds in one second */
#define TEST_RCC_MS_IN_SECOND               ( 1000u )

/** SysTick control register value after SysTick_Config() (HCLK, interrupt, enabled) */
#define TEST_RCC_SYSTICK_CTRL_ACTIVE        ( SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk )

/** Ready flags of RCC_CR emulated by HW model */
#if defined(RCC_CR_HSIUSB48RDY)
#define TEST_RCC_CR_RDY_MASK                ( RCC_CR_HSIRDY | RCC_CR_HSERDY | RCC_CR_HSIUSB48RDY )
#else
#define TEST_RCC_CR_RDY_MASK                ( RCC_CR_HSIRDY | RCC_CR_HSERDY )
#endif /* RCC_CR_HSIUSB48RDY */

/** All reset source flags of RCC_CSR2 */
#define TEST_RCC_CSR_RESET_FLAGS            ( RCC_CSR2_PINRSTF  | RCC_CSR2_PWRRSTF  | RCC_CSR2_SFTRSTF  | RCC_CSR2_IWDGRSTF | \
                                              RCC_CSR2_WWDGRSTF | RCC_CSR2_LPWRRSTF | RCC_CSR2_OBLRSTF )

/* ============================== MACROS ==================================== */

/** Count of items of an array */
#define TEST_RCC_ARRAY_CNT( array )         ( sizeof( array ) / sizeof( ( array )[ 0u ] ) )

/* ========================== LOCAL VARIABLES =============================== */

/** HW model emulates HSE which does not start (crystal missing) */
static volatile bool     utRcc_HseFails = false;

/** Peripherals of every register bank (enable, reset and sleep bits) */
static const utRcc_PeriphRegs_t utRcc_PeriphRegs[] =
{
    { RCC_PERIPH_GPIOA,         &RCC->IOPENR,  RCC_IOPENR_GPIOAEN,    &RCC->IOPRSTR,  RCC_IOPRSTR_GPIOARST,    &RCC->IOPSMENR,  RCC_IOPSMENR_GPIOASMEN    },
    { RCC_PERIPH_GPIOF,         &RCC->IOPENR,  RCC_IOPENR_GPIOFEN,    &RCC->IOPRSTR,  RCC_IOPRSTR_GPIOFRST,    &RCC->IOPSMENR,  RCC_IOPSMENR_GPIOFSMEN    },
    { RCC_PERIPH_DMA1,          &RCC->AHBENR,  RCC_AHBENR_DMA1EN,     &RCC->AHBRSTR,  RCC_AHBRSTR_DMA1RST,     &RCC->AHBSMENR,  RCC_AHBSMENR_DMA1SMEN     },
    { RCC_PERIPH_CRC,           &RCC->AHBENR,  RCC_AHBENR_CRCEN,      &RCC->AHBRSTR,  RCC_AHBRSTR_CRCRST,      &RCC->AHBSMENR,  RCC_AHBSMENR_CRCSMEN      },
    { RCC_PERIPH_TIM3,          &RCC->APBENR1, RCC_APBENR1_TIM3EN,    &RCC->APBRSTR1, RCC_APBRSTR1_TIM3RST,    &RCC->APBSMENR1, RCC_APBSMENR1_TIM3SMEN    },
    { RCC_PERIPH_USART2,        &RCC->APBENR1, RCC_APBENR1_USART2EN,  &RCC->APBRSTR1, RCC_APBRSTR1_USART2RST,  &RCC->APBSMENR1, RCC_APBSMENR1_USART2SMEN  },
    { RCC_PERIPH_PWR,           &RCC->APBENR1, RCC_APBENR1_PWREN,     &RCC->APBRSTR1, RCC_APBRSTR1_PWRRST,     &RCC->APBSMENR1, RCC_APBSMENR1_PWRSMEN     },
    { RCC_PERIPH_DBGMCU,        &RCC->APBENR1, RCC_APBENR1_DBGEN,     &RCC->APBRSTR1, RCC_APBRSTR1_DBGRST,     &RCC->APBSMENR1, RCC_APBSMENR1_DBGSMEN     },
#if defined(RCC_APBENR1_TIM2EN)
    { RCC_PERIPH_TIM2,          &RCC->APBENR1, RCC_APBENR1_TIM2EN,    &RCC->APBRSTR1, RCC_APBRSTR1_TIM2RST,    &RCC->APBSMENR1, RCC_APBSMENR1_TIM2SMEN    },
#endif /* RCC_APBENR1_TIM2EN */
#if defined(RCC_APBENR1_USART4EN)
    { RCC_PERIPH_USART4,        &RCC->APBENR1, RCC_APBENR1_USART4EN,  &RCC->APBRSTR1, RCC_APBRSTR1_USART4RST,  &RCC->APBSMENR1, RCC_APBSMENR1_USART4SMEN  },
#endif /* RCC_APBENR1_USART4EN */
    { RCC_PERIPH_TIM1,          &RCC->APBENR2, RCC_APBENR2_TIM1EN,    &RCC->APBRSTR2, RCC_APBRSTR2_TIM1RST,    &RCC->APBSMENR2, RCC_APBSMENR2_TIM1SMEN    },
    { RCC_PERIPH_SYSCFG,        &RCC->APBENR2, RCC_APBENR2_SYSCFGEN,  &RCC->APBRSTR2, RCC_APBRSTR2_SYSCFGRST,  &RCC->APBSMENR2, RCC_APBSMENR2_SYSCFGSMEN  },
    { RCC_PERIPH_SPI1,          &RCC->APBENR2, RCC_APBENR2_SPI1EN,    &RCC->APBRSTR2, RCC_APBRSTR2_SPI1RST,    &RCC->APBSMENR2, RCC_APBSMENR2_SPI1SMEN    },
    { RCC_PERIPH_ADC_SYSCLK,    &RCC->APBENR2, RCC_APBENR2_ADCEN,     &RCC->APBRSTR2, RCC_APBRSTR2_ADCRST,     &RCC->APBSMENR2, RCC_APBSMENR2_ADCSMEN     },
};

/** Clock enable registers of all register banks */
static volatile uint32_t * const utRcc_EnableRegs[] =
{
    &RCC->IOPENR, &RCC->AHBENR, &RCC->APBENR1, &RCC->APBENR2, &RCC->CSR1
};

/** Reset registers of all register banks */
static volatile uint32_t * const utRcc_ResetRegs[] =
{
    &RCC->IOPRSTR, &RCC->AHBRSTR, &RCC->APBRSTR1, &RCC->APBRSTR2
};

/** Clock enable in sleep mode registers of all register banks */
static volatile uint32_t * const utRcc_SleepRegs[] =
{
    &RCC->IOPSMENR, &RCC->AHBSMENR, &RCC->APBSMENR1, &RCC->APBSMENR2
};

/** Expected configuration of MCO pin PA8 (alternate function 0) */
static const gpio_Config_t utRcc_McoPin =
{
    .PortId         = GPIO_PORT_A,
    .PinId          = GPIO_PIN_ID_8,
    .PinMode        = GPIO_PIN_MODE_ALTERNATE,
    .PinPull        = GPIO_PIN_PULL_NONE,
    .PinSpeed       = GPIO_PIN_SPEED_VERY_HIGH,
    .PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL,
    .PinAltFunction = GPIO_ALT_FUNC_0,
    .PinActiveLevel = GPIO_PIN_LEVEL_HIGH
};

/** Expected configuration of MCO2 pin PA10 (alternate function 3) */
static const gpio_Config_t utRcc_Mco2Pin =
{
    .PortId         = GPIO_PORT_A,
    .PinId          = GPIO_PIN_ID_10,
    .PinMode        = GPIO_PIN_MODE_ALTERNATE,
    .PinPull        = GPIO_PIN_PULL_NONE,
    .PinSpeed       = GPIO_PIN_SPEED_VERY_HIGH,
    .PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL,
    .PinAltFunction = GPIO_ALT_FUNC_3,
    .PinActiveLevel = GPIO_PIN_LEVEL_HIGH
};

/** Expected configuration of LSCO pin PA2 (analog mode) */
static const gpio_Config_t utRcc_LscoPin =
{
    .PortId         = GPIO_PORT_A,
    .PinId          = GPIO_PIN_ID_2,
    .PinMode        = GPIO_PIN_MODE_ANALOG,
    .PinPull        = GPIO_PIN_PULL_NONE,
    .PinSpeed       = GPIO_PIN_SPEED_VERY_HIGH,
    .PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL,
    .PinAltFunction = GPIO_ALT_FUNC_0,
    .PinActiveLevel = GPIO_PIN_LEVEL_HIGH
};

/* ============================ TEST FIXTURE ================================ */

void setUp( void )
{
    utRcc_HseFails = false;

    /* Stops HW model of previous test and clears all registers */
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );
}


void tearDown( void )
{
    /* Mocks are verified by generated runner */
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelInactive() );
}

/* ========================== MODULE VERSION ================================ */

/**
 * \brief   Rcc_Get_ModuleVersion() returns version 1.0.0.
 */
void Ut_Rcc_Get_ModuleVersion_ReturnsVersion( void )
{
    rcc_ModuleVersion_t version = Rcc_Get_ModuleVersion();

    TEST_ASSERT_EQUAL_UINT8( 1u, version.Major );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Minor );
    TEST_ASSERT_EQUAL_UINT8( 0u, version.Patch );
}


/**
 * \brief   Rcc_Deinit() and Rcc_Task() do not touch the hardware.
 *
 * \par Expected results
 * - RCC_CR, RCC_CFGR and RCC_CSR1 stay 0.
 */
void Ut_Rcc_Deinit_Task_NoRegisterAccess( void )
{
    Rcc_Deinit( RCC_NULL_PTR );
    Rcc_Task();

    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CFGR );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CSR1 );
}

/* ========================= DEFAULT CONFIGURATION ========================== */

/**
 * \brief   Rcc_Get_DefaultConfig() fills configuration of 48 MHz from HSISYS.
 *
 * \par Expected results
 * - HSE and LSE not used, system clock HSI (HSISYS / 1), SYSDIV 1.
 * - HSIKER divider 3, AHB / 1, APB / 1, SysTick 1 ms, CSS off.
 * - Clock outputs not used (source NONE, divider 1).
 */
void Ut_Rcc_Get_DefaultConfig_FillsHsi48MHz( void )
{
    rcc_ConfigStruct_t config;

    (void)memset( &config, 0xA5, sizeof( config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    TEST_ASSERT_EQUAL( RCC_HSE_TYPE_NONE,           config.HseClockType );
    TEST_ASSERT_EQUAL( RCC_LSE_TYPE_NONE,           config.LseClockType );
    TEST_ASSERT_EQUAL_UINT32( 1u,                   config.HsisysDivider );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSIKER_DEFAULT_DIV, config.HsikerDivider );
    TEST_ASSERT_EQUAL( RCC_SYSTEM_CLOCK_SOURCE_HSI, config.SystemClockSource );
    TEST_ASSERT_EQUAL( RCC_SYS_DIVIDER_1,           config.SysDivider );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE,       config.CssEnable );
    TEST_ASSERT_EQUAL( RCC_AHB_DIVIDER_1,           config.AhbDivider );
    TEST_ASSERT_EQUAL( RCC_APB_DIVIDER_1,           config.ApbDivider );
    TEST_ASSERT_EQUAL_UINT32( 1u,                   config.SysTickInterval );
    TEST_ASSERT_EQUAL( RCC_FLASH_LATENCY_0_WS,      config.FlashLatency );

    for( uint32_t outId = 0u; (uint32_t)RCC_CLK_OUT_CNT > outId; outId++ )
    {
        TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_NONE, config.McoConfig[ outId ].ClockSource );
        TEST_ASSERT_EQUAL_UINT32( 1u,           config.McoConfig[ outId ].ClockDivider );
    }
}


/**
 * \brief   Rcc_Get_DefaultConfig() rejects RCC_NULL_PTR pointer.
 */
void Ut_Rcc_Get_DefaultConfig_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_DefaultConfig( RCC_NULL_PTR ) );
}

/* ============================ INITIALIZATION ============================== */

/**
 * \brief   Rcc_Init() rejects RCC_NULL_PTR configuration.
 */
void Ut_Rcc_Init_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( RCC_NULL_PTR ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->APBENR1 );
}


/**
 * \brief   Rcc_Init() with default configuration sets 48 MHz from HSISYS.
 *
 * \par Expected results
 * - PWR and SYSCFG clocks, flash prefetch, instruction cache, 1 wait state.
 * - HSION set, SW / SWS HSISYS, HSIDIV 1, HSIKERDIV 3, SYSDIV 1.
 * - SysTick reload 48000 - 1, SystemCoreClock 48 MHz.
 */
void Ut_Rcc_Init_DefaultConfig_Hsi48MHz( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_BITS_HIGH( RCC_APBENR1_PWREN,    RCC->APBENR1 );
    TEST_ASSERT_BITS_HIGH( RCC_APBENR2_SYSCFGEN, RCC->APBENR2 );

    TEST_ASSERT_BITS_HIGH( FLASH_ACR_PRFTEN | FLASH_ACR_ICEN, FLASH->ACR );
    TEST_ASSERT_EQUAL_HEX32( FLASH_ACR_LATENCY_0, FLASH->ACR & FLASH_ACR_LATENCY );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSION, RCC->CR );
    TEST_ASSERT_BITS_LOW( RCC_CR_HSEON | RCC_CR_CSSON, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CR & RCC_CR_HSIDIV );
    TEST_ASSERT_EQUAL_HEX32( ( TEST_RCC_HSIKER_DEFAULT_DIV - 1u ) << RCC_CR_HSIKERDIV_Pos, RCC->CR & RCC_CR_HSIKERDIV );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CFGR & ( RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CSR1 );

    TEST_ASSERT_EQUAL_UINT32( ( TEST_RCC_HSI_FREQ_HZ / TEST_RCC_MS_IN_SECOND ) - 1u, SysTick->LOAD );
    TEST_ASSERT_EQUAL_HEX32( TEST_RCC_SYSTICK_CTRL_ACTIVE, SysTick->CTRL );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, SystemCoreClock );
}


/**
 * \brief   Rcc_Init() fails when HSI48 does not become ready.
 *
 * \details No HW model - HSIRDY is never set.
 *
 * \par Expected results
 * - RCC_REQUEST_ERROR, system clock source is not switched (SW stays 0),
 *   SystemCoreClock is not updated.
 */
void Ut_Rcc_Init_HsiNotReady_ReturnsError( void )
{
    rcc_ConfigStruct_t config;
    const uint32_t     coreClk = SystemCoreClock;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSION, RCC->CR );
    TEST_ASSERT_EQUAL_UINT32( coreClk, SystemCoreClock );
    TEST_ASSERT_EQUAL_HEX32( 0u, SysTick->CTRL );
}


/**
 * \brief   Rcc_Init() with 8 MHz HSE crystal as system clock.
 *
 * \par Expected results
 * - HSEON set, HSEBYP clear, CSSON set (CSS requested), SW / SWS HSE.
 * - Flash latency 0 wait states, SysTick reload 8000 - 1, SystemCoreClock 8 MHz.
 */
void Ut_Rcc_Init_HseCrystal_8MHz( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HseClockType      = RCC_HSE_TYPE_CRYSTAL;
    config.HseFrequencyHz    = TEST_RCC_HSE_FREQ_HZ;
    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSE;
    config.CssEnable         = RCC_FUNCTION_ACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSEON | RCC_CR_CSSON, RCC->CR );
    TEST_ASSERT_BITS_LOW( RCC_CR_HSEBYP, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYS_CLKSOURCE_HSE, RCC->CFGR & RCC_CFGR_SW );
    TEST_ASSERT_EQUAL_HEX32( 0u, FLASH->ACR & FLASH_ACR_LATENCY );
    TEST_ASSERT_EQUAL_UINT32( ( TEST_RCC_HSE_FREQ_HZ / TEST_RCC_MS_IN_SECOND ) - 1u, SysTick->LOAD );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSE_FREQ_HZ, SystemCoreClock );
}


/**
 * \brief   Rcc_Init() with HSE external clock signal (bypass).
 *
 * \par Expected results
 * - HSEON and HSEBYP set, CSS not set (not requested).
 */
void Ut_Rcc_Init_HseBypass_SetsBypass( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HseClockType      = RCC_HSE_TYPE_SIG_IN;
    config.HseFrequencyHz    = TEST_RCC_HSE_FREQ_HZ;
    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSEON | RCC_CR_HSEBYP, RCC->CR );
    TEST_ASSERT_BITS_LOW( RCC_CR_CSSON, RCC->CR );
}


/**
 * \brief   Rcc_Init() fails when HSE crystal does not start.
 *
 * \par Expected results
 * - RCC_REQUEST_ERROR, system clock stays HSISYS.
 */
void Ut_Rcc_Init_HseFails_ReturnsError( void )
{
    rcc_ConfigStruct_t config;

    utRcc_HseFails = true;
    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HseClockType      = RCC_HSE_TYPE_CRYSTAL;
    config.HseFrequencyHz    = TEST_RCC_HSE_FREQ_HZ;
    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYS_CLKSOURCE_HSI, RCC->CFGR & RCC_CFGR_SW );
}


/**
 * \brief   Rcc_Init() rejects system clock above 48 MHz.
 *
 * \details HSE 50 MHz as system clock source.
 *
 * \par Expected results
 * - RCC_REQUEST_ERROR, system clock source stays HSISYS.
 */
void Ut_Rcc_Init_SysClkAbove48MHz_ReturnsError( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HseClockType      = RCC_HSE_TYPE_SIG_IN;
    config.HseFrequencyHz    = TEST_RCC_HSE_TOO_HIGH_HZ;
    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYS_CLKSOURCE_HSI, RCC->CFGR & RCC_CFGR_SW );
}


/**
 * \brief   Rcc_Init() with HSISYS divider 4 gives 12 MHz and 0 wait states.
 *
 * \par Expected results
 * - HSIDIV field 2 (divide by 4), flash latency 0, SystemCoreClock 12 MHz.
 */
void Ut_Rcc_Init_HsiSysDiv4_12MHz( void )
{
    rcc_ConfigStruct_t config;
    const uint32_t     hsiDiv = 4u;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HsisysDivider = hsiDiv;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_HSI_DIV_4, RCC->CR & RCC_CR_HSIDIV );
    TEST_ASSERT_EQUAL_HEX32( 0u, FLASH->ACR & FLASH_ACR_LATENCY );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / hsiDiv, SystemCoreClock );
}


/**
 * \brief   Rcc_Init() rejects HSISYS divider which is not a power of two.
 */
void Ut_Rcc_Init_HsiSysDivInvalid_ReturnsError( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HsisysDivider = 3u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );
}


/**
 * \brief   Rcc_Init() rejects HSIKER divider outside 1 - 8.
 */
void Ut_Rcc_Init_HsiKerDivInvalid_ReturnsError( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.HsikerDivider = 9u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );
}


/**
 * \brief   Rcc_Init() with system clock divider 2 (SYSDIV).
 *
 * \par Expected results
 * - Devices with SYSDIV: SYSDIV field 1, SystemCoreClock 24 MHz, 0 wait states.
 * - Devices without SYSDIV (STM32C011 / C031): RCC_REQUEST_ERROR.
 */
void Ut_Rcc_Init_SysDiv2( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.SysDivider = RCC_SYS_DIVIDER_2;

#if defined(RCC_CR_SYSDIV)
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYSCLK_DIV_2, RCC->CR & RCC_CR_SYSDIV );
    TEST_ASSERT_EQUAL_HEX32( 0u, FLASH->ACR & FLASH_ACR_LATENCY );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 2u, SystemCoreClock );
#else
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );
#endif /* RCC_CR_SYSDIV */
}


/**
 * \brief   Rcc_Init() with LSE crystal switches LSE on without waiting.
 *
 * \details No LSERDY emulation is needed - the module does not wait for it.
 *
 * \par Expected results
 * - LSEON set, LSEBYP clear.
 */
void Ut_Rcc_Init_LseCrystal_SwitchedOn( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.LseClockType = RCC_LSE_TYPE_CRYSTAL;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_BITS_HIGH( RCC_CSR1_LSEON, RCC->CSR1 );
    TEST_ASSERT_BITS_LOW( RCC_CSR1_LSEBYP, RCC->CSR1 );
}


/**
 * \brief   Rcc_Init() with a clock output configures the output and its pin.
 *
 * \par Expected results
 * - MCOSEL SYSCLK, MCOPRE /2, PA8 configured as AF0.
 */
void Ut_Rcc_Init_ClockOutput_Configured( void )
{
    rcc_ConfigStruct_t config;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    config.McoConfig[ RCC_CLK_OUT_MCO1 ].ClockSource  = RCC_CLK_SOURCE_MCO1_SYSCLK;
    config.McoConfig[ RCC_CLK_OUT_MCO1 ].ClockDivider = 2u;

    Gpio_Init_ExpectAndReturn( (gpio_Config_t *)&utRcc_McoPin, GPIO_REQUEST_OK );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_MCO1SOURCE_SYSCLK | LL_RCC_MCO1_DIV_2, RCC->CFGR & ( RCC_CFGR_MCOSEL | RCC_CFGR_MCOPRE ) );
}

/* ======================= PERIPHERAL CLOCK CONTROL ========================= */

/**
 * \brief   Rcc_Set_PeriphActive() / Inactive() control the enable bit of every register bank.
 *
 * \par Expected results
 * - Enable bit set / cleared, no other enable register written,
 *   Rcc_Get_PeriphState() follows the bit.
 */
void Ut_Rcc_Set_PeriphActive_Inactive_AllBanks( void )
{
    for( uint32_t idx = 0u; TEST_RCC_ARRAY_CNT( utRcc_PeriphRegs ) > idx; idx++ )
    {
        const utRcc_PeriphRegs_t * const periph = &utRcc_PeriphRegs[ idx ];
        rcc_FunctionState_t              state  = RCC_FUNCTION_ACTIVE;

        TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( periph->EnableMask, *periph->EnableReg );
        Ut_Rcc_Check_OtherRegsClear( utRcc_EnableRegs, TEST_RCC_ARRAY_CNT( utRcc_EnableRegs ), periph->EnableReg );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphInactive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( 0u, *periph->EnableReg );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
    }
}


/**
 * \brief   Rcc_Set_ResetActive() / Inactive() control the reset bit of every register bank.
 */
void Ut_Rcc_Set_ResetActive_Inactive_AllBanks( void )
{
    for( uint32_t idx = 0u; TEST_RCC_ARRAY_CNT( utRcc_PeriphRegs ) > idx; idx++ )
    {
        const utRcc_PeriphRegs_t * const periph = &utRcc_PeriphRegs[ idx ];
        rcc_FunctionState_t              state  = RCC_FUNCTION_INACTIVE;

        TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetActive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( periph->ResetMask, *periph->ResetReg );
        Ut_Rcc_Check_OtherRegsClear( utRcc_ResetRegs, TEST_RCC_ARRAY_CNT( utRcc_ResetRegs ), periph->ResetReg );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetInactive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( 0u, *periph->ResetReg );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
    }
}


/**
 * \brief   Rcc_Set_SleepActive() / Inactive() control the sleep bit of every register bank.
 */
void Ut_Rcc_Set_SleepActive_Inactive_AllBanks( void )
{
    for( uint32_t idx = 0u; TEST_RCC_ARRAY_CNT( utRcc_PeriphRegs ) > idx; idx++ )
    {
        const utRcc_PeriphRegs_t * const periph = &utRcc_PeriphRegs[ idx ];
        rcc_FunctionState_t              state  = RCC_FUNCTION_ACTIVE;

        TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SleepState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepActive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( periph->SleepMask, *periph->SleepReg );
        Ut_Rcc_Check_OtherRegsClear( utRcc_SleepRegs, TEST_RCC_ARRAY_CNT( utRcc_SleepRegs ), periph->SleepReg );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SleepState( periph->PeriphId, &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepInactive( periph->PeriphId ) );
        TEST_ASSERT_EQUAL_HEX32( 0u, *periph->SleepReg );
    }
}


/**
 * \brief   Peripheral without clock enable (SysTick) is always clocked.
 *
 * \par Expected results
 * - Activation OK without register write, state ACTIVE.
 * - Reset activation is rejected (no reset control), reset release is OK.
 * - Sleep activation OK without register write.
 */
void Ut_Rcc_Periph_NoClockEnable_SysTick( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_SYSTICK ) );
    Ut_Rcc_Check_OtherRegsClear( utRcc_EnableRegs, TEST_RCC_ARRAY_CNT( utRcc_EnableRegs ), RCC_NULL_PTR );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( RCC_PERIPH_SYSTICK, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ResetActive( RCC_PERIPH_SYSTICK ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Set_ResetInactive( RCC_PERIPH_SYSTICK ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepActive( RCC_PERIPH_SYSTICK ) );
    Ut_Rcc_Check_OtherRegsClear( utRcc_SleepRegs, TEST_RCC_ARRAY_CNT( utRcc_SleepRegs ), RCC_NULL_PTR );
}


/**
 * \brief   SRAM has sleep mode control only.
 */
void Ut_Rcc_Periph_Sram_SleepOnly( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_SRAM ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->AHBENR );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepActive( RCC_PERIPH_SRAM ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_AHBSMENR_SRAMSMEN, RCC->AHBSMENR );
}


/**
 * \brief   Invalid peripheral ID and RCC_NULL_PTR pointers are rejected.
 */
void Ut_Rcc_Periph_InvalidParams_ReturnError( void )
{
    rcc_FunctionState_t state  = RCC_FUNCTION_INACTIVE;
    rcc_FreqHz_t        freq   = 0u;
    rcc_PeriphId_t      source = RCC_PERIPH_ID_CNT;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphActive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphInactive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphState( RCC_PERIPH_ID_CNT, &state ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphState( RCC_PERIPH_TIM1, RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClk( RCC_PERIPH_ID_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClk( RCC_PERIPH_TIM1, RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClkSrc( RCC_PERIPH_ID_CNT, &source ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClkSrc( RCC_PERIPH_TIM1, RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ResetActive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ResetInactive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ResetState( RCC_PERIPH_ID_CNT, &state ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ResetState( RCC_PERIPH_TIM1, RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_SleepActive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_SleepInactive( RCC_PERIPH_ID_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_SleepState( RCC_PERIPH_ID_CNT, &state ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_SleepState( RCC_PERIPH_TIM1, RCC_NULL_PTR ) );
}


/**
 * \brief   Enable bit which does not read back gives an error (timeout).
 *
 * \details HW model keeps RCC_APBENR2 at 0.
 */
static void Ut_Rcc_HwModel_EnableStuck( void )
{
    Ut_Rcc_HwModel_Update( &RCC->APBENR2, RCC_APBENR2_TIM1EN, 0u );
}

void Ut_Rcc_Set_PeriphActive_EnableStuck_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( Ut_Rcc_HwModel_EnableStuck ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphActive( RCC_PERIPH_TIM1 ) );
}

/* ========================= KERNEL CLOCK MULTIPLEXERS ====================== */

/**
 * \brief   USART1 with HSIKER kernel clock starts HSI48 and selects the multiplexer.
 *
 * \par Expected results
 * - HSION set, USART1SEL HSIKER, USART1EN set.
 * - Another source is rejected while the multiplexer is not released.
 * - Deactivation returns the multiplexer to PCLK (reset value).
 * - Rcc_Get_PeriphClkSrc() reports the selected source.
 */
void Ut_Rcc_ClkMux_Usart1Hsiker_SelectAndRelease( void )
{
    rcc_PeriphId_t source = RCC_PERIPH_ID_CNT;

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_USART1_HSIKER ) );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSION, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_USART1SEL_1, RCC->CCIPR & RCC_CCIPR_USART1SEL );
    TEST_ASSERT_BITS_HIGH( RCC_APBENR2_USART1EN, RCC->APBENR2 );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClkSrc( RCC_PERIPH_USART1_PCLK, &source ) );
    TEST_ASSERT_EQUAL( RCC_PERIPH_USART1_HSIKER, source );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphActive( RCC_PERIPH_USART1_SYSCLK ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphInactive( RCC_PERIPH_USART1_HSIKER ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CCIPR );
    TEST_ASSERT_BITS_LOW( RCC_APBENR2_USART1EN, RCC->APBENR2 );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_USART1_LSE ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_USART1SEL, RCC->CCIPR & RCC_CCIPR_USART1SEL );
}


/**
 * \brief   Kernel clock multiplexers of I2C1, I2S1 and ADC.
 */
void Ut_Rcc_ClkMux_I2c1I2s1Adc_Fields( void )
{
    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_I2C1_SYSCLK ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_I2C1SEL_0, RCC->CCIPR & RCC_CCIPR_I2C1SEL );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_I2S1_I2S_CKIN ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_I2S1SEL, RCC->CCIPR & RCC_CCIPR_I2S1SEL );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_ADC_HSIKER ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_ADCSEL_1, RCC->CCIPR & RCC_CCIPR_ADCSEL );
    TEST_ASSERT_BITS_HIGH( RCC_APBENR2_ADCEN, RCC->APBENR2 );
}


/**
 * \brief   RTC clock selection is write-once (RTC domain).
 *
 * \par Expected results
 * - RTC_LSE: RTCSEL LSE and RTCEN set in RCC_CSR1.
 * - Another RTC source is rejected, deactivation keeps RTCSEL.
 */
void Ut_Rcc_ClkMux_Rtc_WriteOnce( void )
{
    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_RTC_LSE ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_RTCSEL_0 | RCC_CSR1_RTCEN, RCC->CSR1 & ( RCC_CSR1_RTCSEL | RCC_CSR1_RTCEN ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphActive( RCC_PERIPH_RTC_LSI ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphInactive( RCC_PERIPH_RTC_LSE ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_RTCSEL_0, RCC->CSR1 & ( RCC_CSR1_RTCSEL | RCC_CSR1_RTCEN ) );
}

/**
 * \brief   FDCAN1 kernel clock multiplexer (STM32C092, ignored on the other devices).
 */
void Ut_Rcc_ClkMux_Fdcan1Hse( void )
{
#if defined(RCC_APBENR1_FDCAN1EN)
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_FDCAN1_HSE ) );

    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR_FDCAN1SEL_1, RCC->CCIPR & RCC_CCIPR_FDCAN1SEL );
    TEST_ASSERT_BITS_HIGH( RCC_APBENR1_FDCAN1EN, RCC->APBENR1 );
#else
    TEST_IGNORE_MESSAGE( "FDCAN1 is not present on the device" );
#endif /* RCC_APBENR1_FDCAN1EN */
}


/**
 * \brief   USB with HSIUSB48 starts the oscillator, USB with HSE selects USBSEL
 *          (STM32C071, ignored on the other devices).
 */
void Ut_Rcc_ClkMux_Usb( void )
{
#if defined(RCC_APBENR1_USBEN)
    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_USB_HSIUSB48 ) );
    TEST_ASSERT_BITS_HIGH( RCC_CR_HSIUSB48ON, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CCIPR2 );
    TEST_ASSERT_BITS_HIGH( RCC_APBENR1_USBEN, RCC->APBENR1 );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphInactive( RCC_PERIPH_USB_HSIUSB48 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_USB_HSE ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CCIPR2_USBSEL, RCC->CCIPR2 );
#else
    TEST_IGNORE_MESSAGE( "USB is not present on the device" );
#endif /* RCC_APBENR1_USBEN */
}

/* ======================= PERIPHERAL CLOCK FREQUENCY ======================= */

/**
 * \brief   Rcc_Get_PeriphClk() returns frequency of the peripheral clock source.
 *
 * \details Registers at 0: SYSCLK = HSISYS = 48 MHz, AHB / APB not divided.
 *          HSIKERDIV set to 3 through Rcc_Set_OscDiv().
 *
 * \par Expected results
 * - TIM1 48 MHz (APB / 1 - timer clock x1), USART2 48 MHz, I2C1_HSIKER 16 MHz,
 *   USART1_LSE 32768 Hz, IWDG 32 kHz.
 * - APB / 2: USART2 24 MHz, TIM3 48 MHz (timer clock x2).
 * - I2S1_I2S_CKIN external clock - error, frequency 0.
 */
void Ut_Rcc_Get_PeriphClk_Sources( void )
{
    rcc_FreqHz_t freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscDiv( RCC_OSC_HSIKER, TEST_RCC_HSIKER_DEFAULT_DIV ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_TIM1, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART2, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_I2C1_HSIKER, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / TEST_RCC_HSIKER_DEFAULT_DIV, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART1_LSE, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_LSE_FREQ_HZ, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_IWDG, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_LSI_FREQ_HZ, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_APB, RCC_APB_DIVIDER_2 ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART2, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 2u, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_TIM3, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, freq );

    freq = 1u;
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClk( RCC_PERIPH_I2S1_I2S_CKIN, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( 0u, freq );
}


/**
 * \brief   HSE / 32 RTC clock requires a configured HSE frequency.
 */
void Ut_Rcc_Get_PeriphClk_RtcHse( void )
{
    rcc_FreqHz_t freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PeriphClk( RCC_PERIPH_RTC_HSE_DIV32, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PeriphActive( RCC_PERIPH_RTC_HSE_DIV32 ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkSrc_Set_HseClk( TEST_RCC_HSE_FREQ_HZ ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_RTC_HSE_DIV32, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSE_FREQ_HZ / 32u, freq );
}

/* ============================== CLOCK BUSES =============================== */

/**
 * \brief   Bus dividers and frequencies.
 *
 * \par Expected results
 * - AHB / 2: HCLK 24 MHz, PCLK 24 MHz; APB / 4: PCLK 6 MHz.
 * - Dividers read back, invalid bus and RCC_NULL_PTR pointers rejected.
 */
void Ut_Rcc_ClkBus_Dividers_Frequencies( void )
{
    rcc_FreqHz_t    freq    = 0u;
    rcc_ClkBusDiv_t divider = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_AHB, RCC_AHB_DIVIDER_2 ) );
    TEST_ASSERT_EQUAL_HEX32( LL_RCC_HCLK_DIV_2, RCC->CFGR & RCC_CFGR_HPRE );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 2u, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_APB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 2u, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_APB, RCC_APB_DIVIDER_4 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_APB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 8u, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusDivider( RCC_CLK_BUS_AHB, &divider ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_AHB_DIVIDER_2, divider );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusDivider( RCC_CLK_BUS_APB, &divider ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_APB_DIVIDER_4, divider );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_CNT, RCC_AHB_DIVIDER_1 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkBusDivider( RCC_CLK_BUS_CNT, &divider ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkBusDivider( RCC_CLK_BUS_AHB, RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkBusClk( RCC_CLK_BUS_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, RCC_NULL_PTR ) );
}


/**
 * \brief   Divider values outside the prescaler fields are rejected.
 */
void Ut_Rcc_ClkBus_InvalidDivider_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_AHB, RCC_CFGR_SW_0 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkBusDivider( RCC_CLK_BUS_APB, RCC_CFGR_HPRE_0 ) );

    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CFGR );
}


/**
 * \brief   System clock follows SWS (LSI, LSE) and reserved SWS is an error.
 */
void Ut_Rcc_ClkBus_SysClkSource_Status( void )
{
    rcc_FreqHz_t       freq   = 0u;
    rcc_SystemClkSrc_t source = RCC_SYSTEM_CLOCK_SOURCE_CNT;

    RCC->CFGR = LL_RCC_SYS_CLKSOURCE_STATUS_LSI;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Get_SysClkSource( &source ) );
    TEST_ASSERT_EQUAL( RCC_SYSTEM_CLOCK_SOURCE_LSI, source );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_LSI_FREQ_HZ, freq );

    RCC->CFGR = LL_RCC_SYS_CLKSOURCE_STATUS_LSE;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_LSE_FREQ_HZ, freq );

    RCC->CFGR = RCC_CFGR_SWS;
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_SysClkSource( &source ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
}


/**
 * \brief   Switch of the system clock source times out without SWS confirmation.
 */
void Ut_Rcc_ClkBus_SysClkSwitch_Timeout( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Set_SysClkSource( RCC_SYSTEM_CLOCK_SOURCE_LSI ) );
    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYS_CLKSOURCE_LSI, RCC->CFGR & RCC_CFGR_SW );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Set_SysClkSource( RCC_SYSTEM_CLOCK_SOURCE_CNT ) );
}


/**
 * \brief   System clock divider (SYSDIV) divides the system clock.
 *
 * \par Expected results
 * - Devices with SYSDIV: divider 8 gives 6 MHz, divider out of range rejected.
 * - Devices without SYSDIV: only divider 1 accepted, read as 1.
 */
void Ut_Rcc_ClkBus_SysDivider( void )
{
    rcc_FreqHz_t  freq    = 0u;
    rcc_SYS_Div_t divider = RCC_SYS_DIVIDER_CNT;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Set_SysDivider( RCC_SYS_DIVIDER_1 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_SysDivider( RCC_NULL_PTR ) );

#if defined(RCC_CR_SYSDIV)
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Set_SysDivider( RCC_SYS_DIVIDER_8 ) );
    TEST_ASSERT_EQUAL_HEX32( LL_RCC_SYSCLK_DIV_8, RCC->CR & RCC_CR_SYSDIV );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Get_SysDivider( &divider ) );
    TEST_ASSERT_EQUAL( RCC_SYS_DIVIDER_8, divider );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Get_SysClk( &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ / 8u, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Set_SysDivider( RCC_SYS_DIVIDER_CNT ) );
#else
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Set_SysDivider( RCC_SYS_DIVIDER_2 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Get_SysDivider( &divider ) );
    TEST_ASSERT_EQUAL( RCC_SYS_DIVIDER_1, divider );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkBus_Get_SysClk( &freq ) );
    TEST_ASSERT_EQUAL_UINT32( TEST_RCC_HSI_FREQ_HZ, freq );
#endif /* RCC_CR_SYSDIV */
}

/* ============================== OSCILLATORS =============================== */

/**
 * \brief   Internal oscillators are activated and de-activated with ready flag check.
 *
 * \par Expected results
 * - HSI, HSIKER, LSI (and HSIUSB48 on STM32C071) enable bits set, state ACTIVE.
 * - De-activation clears the enable bit, state INACTIVE.
 */
void Ut_Rcc_Osc_InternalActiveInactive( void )
{
    static const rcc_OscId_t oscList[] =
    {
        RCC_OSC_HSI,
        RCC_OSC_HSIKER,
#if defined(RCC_CR_HSIUSB48ON)
        RCC_OSC_HSIUSB48,
#endif /* RCC_CR_HSIUSB48ON */
        RCC_OSC_LSI
    };

    Ut_Rcc_Start_HwModel();

    for( uint32_t idx = 0u; TEST_RCC_ARRAY_CNT( oscList ) > idx; idx++ )
    {
        rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( oscList[ idx ] ) );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( oscList[ idx ], &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscInactive( oscList[ idx ] ) );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( oscList[ idx ], &state ) );
        TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
    }

    TEST_ASSERT_BITS_LOW( RCC_CR_HSION | RCC_CR_HSIKERON, RCC->CR );
    TEST_ASSERT_BITS_LOW( RCC_CSR2_LSION, RCC->CSR2 );
}


/**
 * \brief   Oscillator activation times out without ready flag.
 */
void Ut_Rcc_Osc_NotReady_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscActive( RCC_OSC_HSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscActive( RCC_OSC_LSI ) );

    TEST_ASSERT_BITS_HIGH( RCC_CR_HSION,   RCC->CR );
    TEST_ASSERT_BITS_HIGH( RCC_CSR2_LSION, RCC->CSR2 );
}


/**
 * \brief   LSE is switched on without waiting for the ready flag.
 *
 * \par Expected results
 * - Activation OK, LSEON set, state INACTIVE until LSERDY is set.
 */
void Ut_Rcc_Osc_Lse_NoWait( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_ACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_LSE ) );
    TEST_ASSERT_BITS_HIGH( RCC_CSR1_LSEON, RCC->CSR1 );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_LSE, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

    RCC->CSR1 |= RCC_CSR1_LSERDY;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_LSE, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );
}


/**
 * \brief   LSE type: running LSE with the same configuration is kept, other
 *          configuration restarts the oscillator.
 *
 * \par Expected results
 * - LSEON | LSERDY preset: crystal request keeps CSR1 unchanged.
 * - Bypass request (with HW model): LSE switched off, LSEBYP set, LSEON not set.
 */
void Ut_Rcc_Osc_LseType_KeepOrReconfigure( void )
{
    RCC->CSR1 = RCC_CSR1_LSEON | RCC_CSR1_LSERDY;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkSrc_Set_LseType( RCC_LSE_TYPE_CRYSTAL ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_LSEON | RCC_CSR1_LSERDY, RCC->CSR1 );

    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkSrc_Set_LseType( RCC_LSE_TYPE_SIG_IN ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_LSEBYP, RCC->CSR1 & ( RCC_CSR1_LSEON | RCC_CSR1_LSEBYP ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkSrc_Set_LseType( RCC_LSE_TYPE_NONE ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_LseType( (rcc_LseType_t)0xFFu ) );
}


/**
 * \brief   Oscillator dividers.
 *
 * \par Expected results
 * - HSI: powers of two 1 - 128 written to HSIDIV, 3 rejected.
 * - HSIKER: 1 - 8 written to HSIKERDIV, 0 and 9 rejected.
 * - LSI / LSE: only 1 accepted, read as 1.
 */
void Ut_Rcc_Osc_Dividers( void )
{
    rcc_OscDiv_t divider = 0u;

    for( uint32_t div = 1u; 128u >= div; div <<= 1u )
    {
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscDiv( RCC_OSC_HSI, div ) );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSI, &divider ) );
        TEST_ASSERT_EQUAL_UINT32( div, divider );
    }

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_HSI, 3u ) );

    for( uint32_t div = 1u; 8u >= div; div++ )
    {
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscDiv( RCC_OSC_HSIKER, div ) );
        TEST_ASSERT_EQUAL_HEX32( ( div - 1u ) << RCC_CR_HSIKERDIV_Pos, RCC->CR & RCC_CR_HSIKERDIV );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSIKER, &divider ) );
        TEST_ASSERT_EQUAL_UINT32( div, divider );
    }

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_HSIKER, 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_HSIKER, 9u ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Set_OscDiv( RCC_OSC_LSI, 1u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_LSE, 2u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Get_OscDiv( RCC_OSC_LSE, &divider ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, divider );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_CNT, 1u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_OscDiv( RCC_OSC_CNT, &divider ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_OscDiv( RCC_OSC_HSI, RCC_NULL_PTR ) );
}


/**
 * \brief   Invalid oscillator ID and RCC_NULL_PTR pointers are rejected.
 */
void Ut_Rcc_Osc_InvalidParams_ReturnError( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscActive( RCC_OSC_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscInactive( RCC_OSC_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_OscState( RCC_OSC_CNT, &state ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_OscState( RCC_OSC_LSI, RCC_NULL_PTR ) );
}

/* ================================== PLL =================================== */

/**
 * \brief   Every PLL function returns error (no PLL on STM32C0) without register access.
 */
void Ut_Rcc_Pll_NotSupported_ReturnsError( void )
{
    rcc_PllConfigStruct_t pllConfig = { 0 };
    rcc_FreqHz_t          freq      = 0u;
    rcc_FunctionState_t   state     = RCC_FUNCTION_INACTIVE;
    rcc_PllClkSrc_t       source    = RCC_PLL_SRC_NONE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PllConfig( RCC_PLL_CNT, &pllConfig ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllInternalClk( RCC_PLL_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PllActive( RCC_PLL_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PllInactive( RCC_PLL_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllState( RCC_PLL_CNT, &state ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PllsSource( RCC_PLL_CNT, RCC_PLL_SRC_NONE ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllsSource( RCC_PLL_CNT, &source ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllClk_OutP( RCC_PLL_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllClk_OutQ( RCC_PLL_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_PllClk_OutR( RCC_PLL_CNT, &freq ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Pll_Set_OutP( RCC_PLL_CNT, 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Pll_Set_OutQ( RCC_PLL_CNT, 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Pll_Set_OutR( RCC_PLL_CNT, 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Pll_Deinit() );
    Rcc_Pll_Task();

    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CR );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CFGR );
}

/* ========================== POWER AND FLASH =============================== */

/**
 * \brief   Rcc_Set_PwrRange() returns error (no voltage scaling on STM32C0).
 */
void Ut_Rcc_Set_PwrRange_NotSupported( void )
{
    rcc_ConfigStruct_t config;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PwrRange( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_PwrRange( RCC_NULL_PTR ) );
}


/**
 * \brief   Flash latency follows the expected HCLK (0 WS up to 24 MHz).
 *
 * \par Expected results
 * - 48 MHz: 1 WS; 24 MHz (HSISYS / 2): 0 WS; 24 MHz with forced 1 WS: 1 WS.
 * - HCLK 24 MHz from 48 MHz SYSCLK and AHB / 2: 0 WS.
 * - Above 48 MHz or RCC_NULL_PTR: error.
 */
void Ut_Rcc_Set_FlashLatency_Thresholds( void )
{
    rcc_ConfigStruct_t config;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashLatency( &config ) );
    TEST_ASSERT_EQUAL_HEX32( FLASH_ACR_LATENCY_0, FLASH->ACR & FLASH_ACR_LATENCY );

    config.HsisysDivider = 2u;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashLatency( &config ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, FLASH->ACR & FLASH_ACR_LATENCY );

    config.FlashLatency = RCC_FLASH_LATENCY_1_WS;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashLatency( &config ) );
    TEST_ASSERT_EQUAL_HEX32( FLASH_ACR_LATENCY_0, FLASH->ACR & FLASH_ACR_LATENCY );

    config.HsisysDivider = 1u;
    config.FlashLatency  = RCC_FLASH_LATENCY_0_WS;
    config.AhbDivider    = RCC_AHB_DIVIDER_2;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashLatency( &config ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, FLASH->ACR & FLASH_ACR_LATENCY );

    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_HSE;
    config.HseFrequencyHz    = TEST_RCC_HSE_TOO_HIGH_HZ;
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_FlashLatency( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_FlashLatency( RCC_NULL_PTR ) );
}


/**
 * \brief   Flash prefetch is activated and de-activated.
 */
void Ut_Rcc_FlashPrefetch_ActiveInactive( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashPrefetchActive() );
    TEST_ASSERT_BITS_HIGH( FLASH_ACR_PRFTEN, FLASH->ACR );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_FlashPrefetchInactive() );
    TEST_ASSERT_BITS_LOW( FLASH_ACR_PRFTEN, FLASH->ACR );
}

/* ================================ SYSTICK ================================= */

/**
 * \brief   SysTick interval at 48 MHz HCLK.
 *
 * \par Expected results
 * - 1 ms: reload 48000 - 1, read back 1 ms.
 * - 0 ms and 1000 ms (above 24-bit reload) rejected, RCC_NULL_PTR rejected.
 */
void Ut_Rcc_SysTickInterval_SetGet( void )
{
    rcc_Time_ms_t interval = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SysTickInterval( 1u ) );
    TEST_ASSERT_EQUAL_UINT32( ( TEST_RCC_HSI_FREQ_HZ / TEST_RCC_MS_IN_SECOND ) - 1u, SysTick->LOAD );
    TEST_ASSERT_EQUAL_HEX32( TEST_RCC_SYSTICK_CTRL_ACTIVE, SysTick->CTRL );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SysTickInterval( &interval ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, interval );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_SysTickInterval( 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_SysTickInterval( TEST_RCC_MS_IN_SECOND ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_SysTickInterval( RCC_NULL_PTR ) );
}

/* ================================== RTC =================================== */

/**
 * \brief   RTC clock source is selected once and read back.
 */
void Ut_Rcc_RtcClkSource_SetGet( void )
{
    rcc_Rtc_ClkSource_t source = RCC_RTC_CLK_SOURCE_CNT;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_RtcClkSource( &source ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_RtcClkSource( RCC_RTC_CLK_SOURCE_LSI ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_RTCSEL_1, RCC->CSR1 & RCC_CSR1_RTCSEL );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_RtcClkSource( &source ) );
    TEST_ASSERT_EQUAL( RCC_RTC_CLK_SOURCE_LSI, source );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Set_RtcClkSource( RCC_RTC_CLK_SOURCE_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_RtcClkSource( RCC_RTC_CLK_SOURCE_HSE_DIV ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_RtcClkSource( RCC_RTC_CLK_SOURCE_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_RtcClkSource( RCC_NULL_PTR ) );
}

/* ============================ CLOCK OUTPUTS =============================== */

/**
 * \brief   Clock output sources select the multiplexers and configure the pins.
 *
 * \par Expected results
 * - MCO1 HSE: MCOSEL HSE, PA8 AF0.
 * - MCO2 LSI: MCO2SEL LSI, PA10 AF3.
 * - LSCO LSE: LSCOEN | LSCOSEL, PA2 analog.
 * - Sources read back, NONE keeps registers, foreign source rejected.
 */
void Ut_Rcc_ClkOut_Sources( void )
{
    rcc_ClkOut_Source_t source = RCC_CLK_SOURCE_CNT;

    Gpio_Init_ExpectAndReturn( (gpio_Config_t *)&utRcc_McoPin,  GPIO_REQUEST_OK );
    Gpio_Init_ExpectAndReturn( (gpio_Config_t *)&utRcc_Mco2Pin, GPIO_REQUEST_OK );
    Gpio_Init_ExpectAndReturn( (gpio_Config_t *)&utRcc_LscoPin, GPIO_REQUEST_OK );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutSource( RCC_CLK_OUT_MCO1, RCC_CLK_SOURCE_MCO1_HSE ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutSource( RCC_CLK_OUT_MCO2, RCC_CLK_SOURCE_MCO2_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutSource( RCC_CLK_OUT_LSCO, RCC_CLK_SOURCE_LSCO_LSE ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_MCO1SOURCE_HSE | LL_RCC_MCO2SOURCE_LSI, RCC->CFGR & ( RCC_CFGR_MCOSEL | RCC_CFGR_MCO2SEL ) );
    TEST_ASSERT_EQUAL_HEX32( RCC_CSR1_LSCOEN | RCC_CSR1_LSCOSEL, RCC->CSR1 & ( RCC_CSR1_LSCOEN | RCC_CSR1_LSCOSEL ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_MCO1, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_MCO1_HSE, source );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_MCO2, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_MCO2_LSI, source );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_LSCO, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_LSCO_LSE, source );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Set_ClkOutSource( RCC_CLK_OUT_MCO1, RCC_CLK_SOURCE_NONE ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutSource( RCC_CLK_OUT_MCO1, RCC_CLK_SOURCE_LSCO_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutSource( RCC_CLK_OUT_CNT, RCC_CLK_SOURCE_MCO1_HSE ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkOutSource( RCC_CLK_OUT_CNT, &source ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkOutSource( RCC_CLK_OUT_MCO1, RCC_NULL_PTR ) );

    TEST_ASSERT_EQUAL_HEX32( LL_RCC_MCO1SOURCE_HSE, RCC->CFGR & RCC_CFGR_MCOSEL );
}


/**
 * \brief   Disabled LSCO is reported as NONE regardless of LSCOSEL.
 */
void Ut_Rcc_ClkOut_LscoDisabled_ReportsNone( void )
{
    rcc_ClkOut_Source_t source = RCC_CLK_SOURCE_CNT;

    RCC->CSR1 = RCC_CSR1_LSCOSEL;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_LSCO, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_NONE, source );
}


/**
 * \brief   Clock output dividers.
 *
 * \par Expected results
 * - MCO1 / MCO2: powers of two up to 128 (1024 with MCOPRE[3]) written and read back.
 * - Divider 3 and above the maximum rejected, LSCO accepts only 1.
 */
void Ut_Rcc_ClkOut_Dividers( void )
{
#if defined(RCC_CFGR_MCOPRE_3)
    const uint32_t   maxDiv  = 1024u;
#else
    const uint32_t   maxDiv  = 128u;
#endif /* RCC_CFGR_MCOPRE_3 */
    rcc_ClkOut_Div_t divider = 0u;

    for( uint32_t div = 1u; maxDiv >= div; div <<= 1u )
    {
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_MCO1, div ) );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_MCO1, &divider ) );
        TEST_ASSERT_EQUAL_UINT32( div, divider );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_MCO2, div ) );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_MCO2, &divider ) );
        TEST_ASSERT_EQUAL_UINT32( div, divider );
    }

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_MCO1, 3u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_MCO2, maxDiv << 1u ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Set_ClkOutDivider( RCC_CLK_OUT_LSCO, 1u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_LSCO, 2u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_Get_ClkOutDivider( RCC_CLK_OUT_LSCO, &divider ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, divider );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_CNT, 1u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_CNT, &divider ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_MCO1, RCC_NULL_PTR ) );

#if defined(RCC_CFGR_MCOPRE_3)
    /* MCOPRE 15 is reserved (above /1024) */
    RCC->CFGR = RCC_CFGR_MCOPRE;
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_MCO1, &divider ) );
#endif /* RCC_CFGR_MCOPRE_3 */
}

/* ============================ RESET SOURCES =============================== */

/**
 * \brief   Reset source flags are read from RCC_CSR2 and cleared by RMVF.
 *
 * \par Expected results
 * - Every preset flag reported ACTIVE, the others INACTIVE.
 * - Clear (HW model clears flags while RMVF is set): OK, flags and RMVF cleared.
 */
void Ut_Rcc_ResetSource_GetClear( void )
{
    static const uint32_t flagLut[ RCC_RESET_SRC_CNT ] =
    {
        RCC_CSR2_PINRSTF, RCC_CSR2_PWRRSTF, RCC_CSR2_SFTRSTF, RCC_CSR2_IWDGRSTF,
        RCC_CSR2_WWDGRSTF, RCC_CSR2_LPWRRSTF, RCC_CSR2_OBLRSTF
    };

    for( uint32_t srcIdx = 0u; (uint32_t)RCC_RESET_SRC_CNT > srcIdx; srcIdx++ )
    {
        RCC->CSR2 = flagLut[ srcIdx ];

        for( uint32_t chkIdx = 0u; (uint32_t)RCC_RESET_SRC_CNT > chkIdx; chkIdx++ )
        {
            rcc_FlagState_t flag = RCC_FLAG_INACTIVE;

            TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( (rcc_ResetSrc_t)chkIdx, &flag ) );
            TEST_ASSERT_EQUAL( ( srcIdx == chkIdx ) ? RCC_FLAG_ACTIVE : RCC_FLAG_INACTIVE, flag );
        }
    }

    RCC->CSR2 = TEST_RCC_CSR_RESET_FLAGS;
    Ut_Rcc_Start_HwModel();

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetSourceClear() );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CSR2 & ( TEST_RCC_CSR_RESET_FLAGS | RCC_CSR2_RMVF ) );
}


/**
 * \brief   Reset source clear fails when the flags are not cleared; invalid parameters rejected.
 */
void Ut_Rcc_ResetSource_Errors( void )
{
    rcc_FlagState_t flag = RCC_FLAG_INACTIVE;

    RCC->CSR2 = RCC_CSR2_PINRSTF;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_ResetSourceClear() );
    TEST_ASSERT_BITS_LOW( RCC_CSR2_RMVF, RCC->CSR2 );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ResetSource( RCC_RESET_SRC_CNT, &flag ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Get_ResetSource( RCC_RESET_SRC_PIN, RCC_NULL_PTR ) );
}

/* ========================= INTERNAL COMPONENTS ============================ */

/**
 * \brief   HSE divider for RTC is fixed to 32.
 */
void Ut_Rcc_ClkSrc_HseRtcDiv_Fixed32( void )
{
    rcc_Rtc_HseDiv_t divider = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_ClkSrc_Set_HseRtcDiv( 32u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_HseRtcDiv( 16u ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkSrc_Get_HseRtcDiv( &divider ) );
    TEST_ASSERT_EQUAL_UINT16( 32u, divider );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HseRtcDiv( RCC_NULL_PTR ) );
}


/**
 * \brief   HSE which does not stop (ready flag stays set) blocks the reconfiguration.
 */
void Ut_Rcc_ClkSrc_HseNotStopping_ReturnsError( void )
{
    RCC->CR = RCC_CR_HSERDY;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_HseInactive() );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_HseActive( RCC_HSE_TYPE_CRYSTAL ) );
    TEST_ASSERT_BITS_LOW( RCC_CR_HSEON, RCC->CR );
}


/**
 * \brief   Unsupported HSE type is rejected after HSE de-activation.
 */
void Ut_Rcc_ClkSrc_HseInvalidType_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_HseActive( (rcc_HseType_t)0xFFu ) );
    TEST_ASSERT_BITS_LOW( RCC_CR_HSEON, RCC->CR );
}


/**
 * \brief   Oscillator getters reject RCC_NULL_PTR pointers, HSE frequency 0 is rejected.
 */
void Ut_Rcc_ClkSrc_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Set_HseClk( 0u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HseState( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HseClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HseRtcClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiDiv( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiSysClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiKerDiv( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiKerClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_LseClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_LsiClk( RCC_NULL_PTR ) );
#if defined(RCC_CR_HSIUSB48ON)
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkSrc_Get_HsiUsb48Clk( RCC_NULL_PTR ) );
#endif /* RCC_CR_HSIUSB48ON */
}


/**
 * \brief   Bus component rejects invalid source and RCC_NULL_PTR pointers.
 */
void Ut_Rcc_ClkBus_InvalidParams_ReturnError( void )
{
    rcc_FreqHz_t freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK,    Rcc_ClkBus_Init() );
    Rcc_ClkBus_Deinit();
    Rcc_ClkBus_Task();

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_SysClkSrcFreq( RCC_SYSTEM_CLOCK_SOURCE_CNT, &freq ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_SysClkSource( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_SysClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_AHBDivider( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_APBDivider( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_AHBClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_APBClk( RCC_NULL_PTR ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkBus_Get_APBTimClk( RCC_NULL_PTR ) );
}


/**
 * \brief   Multiplexer component rejects invalid IDs, RCC_NULL_PTR and reserved field values.
 *
 * \details ADCSEL 01 is reserved (RM0490 RCC_CCIPR) - no record matches.
 */
void Ut_Rcc_ClkMux_InvalidParams_ReturnError( void )
{
    rcc_ClkMuxId_t muxId = RCC_CLK_MUX_LIST_CNT;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_ClkMux_Init() );
    Rcc_ClkMux_Deinit();

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Set_ClkActive( RCC_CLK_MUX_LIST_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Set_ClkInactive( RCC_CLK_MUX_LIST_CNT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Get_ClkSrc( RCC_CLK_MUX_LIST_CNT, &muxId ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Get_ClkSrc( RCC_CLK_MUX_ADC_SYSCLK, RCC_NULL_PTR ) );

    RCC->CCIPR = RCC_CCIPR_ADCSEL_0;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Get_ClkSrc( RCC_CLK_MUX_ADC_SYSCLK, &muxId ) );
    TEST_ASSERT_EQUAL( RCC_CLK_MUX_LIST_CNT, muxId );
}


/**
 * \brief   Multiplexer field which does not read back gives an error (timeout).
 *
 * \details HW model keeps RCC_CCIPR at 0.
 */
static void Ut_Rcc_HwModel_CcipStuck( void )
{
    Ut_Rcc_HwModel_Update( &RCC->CCIPR, RCC_CCIPR_I2C1SEL, 0u );
}

void Ut_Rcc_ClkMux_FieldStuck_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( Ut_Rcc_HwModel_CcipStuck ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Set_ClkActive( RCC_CLK_MUX_I2C1_SYSCLK ) );
}


/**
 * \brief   Write-once RTC multiplexer can not be returned to "no clock".
 *
 * \details HW model keeps RTCSEL at LSE (write-once field).
 */
static void Ut_Rcc_HwModel_RtcLocked( void )
{
    Ut_Rcc_HwModel_Update( &RCC->CSR1, RCC_CSR1_RTCSEL, RCC_CSR1_RTCSEL_0 );
}

void Ut_Rcc_ClkMux_RtcInactive_ReturnsError( void )
{
    static const uint32_t rtcLse = RCC_CSR1_RTCSEL_0;

    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( Ut_Rcc_HwModel_RtcLocked ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_ClkMux_Set_ClkInactive( RCC_CLK_MUX_RTC_LSE ) );
    TEST_ASSERT_EQUAL_HEX32( rtcLse, RCC->CSR1 & RCC_CSR1_RTCSEL );
}

/* ============================== REGISTERS ================================= */

/**
 * \brief   Register access with invalid register ID is ignored.
 */
void Ut_Rcc_Reg_InvalidRegister_Ignored( void )
{
    Rcc_Set_RegBit( RCC_REG_CNT, 1u );
    Rcc_Reset_RegBit( RCC_REG_CNT, 1u );
    Rcc_Set_RegVal( RCC_REG_CNT, 1u, 1u );

    TEST_ASSERT_EQUAL_HEX32( 0u, Rcc_Get_RegBit( RCC_REG_CNT, 1u ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, Rcc_Get_RegVal( RCC_REG_CNT, 1u ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, RCC->CR );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/**
 * \brief HW model of RCC (called repeatedly from RegMem model thread).
 *
 * Emulates HW reaction on register writes:
 * - RCC_CR ready flags follow enable bits (HSI48 ready with HSION or
 *   HSIKERON, HSE ready only if \ref utRcc_HseFails is false)
 * - RCC_CFGR SWS follows SW
 * - RCC_CSR1 LSERDY follows LSEON
 * - RCC_CSR2 LSIRDY follows LSION, reset flags are cleared while RMVF is set
 *
 * \note Registers are updated by compare-and-swap - a write of the module
 *       between read and write of the model is never lost.
 */
static void Ut_Rcc_HwModel( void )
{
    const uint32_t cr    = RCC->CR;
    uint32_t       crRdy = 0u;

    if( 0u != ( cr & ( RCC_CR_HSION | RCC_CR_HSIKERON ) ) )
    {
        crRdy |= RCC_CR_HSIRDY;
    }

    if( ( 0u    != ( cr & RCC_CR_HSEON ) ) &&
        ( false == utRcc_HseFails        )    )
    {
        crRdy |= RCC_CR_HSERDY;
    }

#if defined(RCC_CR_HSIUSB48ON)
    if( 0u != ( cr & RCC_CR_HSIUSB48ON ) )
    {
        crRdy |= RCC_CR_HSIUSB48RDY;
    }
#endif /* RCC_CR_HSIUSB48ON */

    Ut_Rcc_HwModel_Update( &RCC->CR, TEST_RCC_CR_RDY_MASK, crRdy );

    const uint32_t cfgr = RCC->CFGR;

    Ut_Rcc_HwModel_Update( &RCC->CFGR, RCC_CFGR_SWS, ( cfgr & RCC_CFGR_SW ) << ( RCC_CFGR_SWS_Pos - RCC_CFGR_SW_Pos ) );

    Ut_Rcc_HwModel_Update( &RCC->CSR1, RCC_CSR1_LSERDY, ( 0u != ( RCC->CSR1 & RCC_CSR1_LSEON ) ) ? RCC_CSR1_LSERDY : 0u );

    const uint32_t csr2     = RCC->CSR2;
    const uint32_t csr2Mask = ( 0u != ( csr2 & RCC_CSR2_RMVF ) ) ? ( RCC_CSR2_LSIRDY | TEST_RCC_CSR_RESET_FLAGS ) : RCC_CSR2_LSIRDY;

    Ut_Rcc_HwModel_Update( &RCC->CSR2, csr2Mask, ( 0u != ( csr2 & RCC_CSR2_LSION ) ) ? RCC_CSR2_LSIRDY : 0u );
}


/**
 * \brief Writes masked field of emulated register if it differs (compare-and-swap).
 *
 * If the module writes the register meanwhile, the update is skipped and done
 * in the next model cycle.
 *
 * \param reg   [in]: Emulated register
 * \param mask  [in]: Mask of the field
 * \param value [in]: Required value of the field
 */
static void Ut_Rcc_HwModel_Update( volatile uint32_t * const reg, uint32_t mask, uint32_t value )
{
    uint32_t oldVal = *reg;

    if( ( oldVal & mask ) != value )
    {
        const uint32_t newVal = ( oldVal & ~mask ) | value;

        (void)__atomic_compare_exchange_n( reg, &oldVal, newVal, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST );
    }
}


/**
 * \brief Starts HW model \ref Ut_Rcc_HwModel (stopped by tearDown / RegMem_Reset).
 */
static void Ut_Rcc_Start_HwModel( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Set_ModelActive( Ut_Rcc_HwModel ) );
}


/**
 * \brief Checks that registers of the list (except the used one) are 0.
 *
 * \param regList [in]: List of registers
 * \param regCnt  [in]: Count of registers in the list
 * \param usedReg [in]: Register written by the test (not checked), RCC_NULL_PTR - all checked
 */
static void Ut_Rcc_Check_OtherRegsClear( volatile uint32_t * const * regList,
                                         uint32_t                     regCnt,
                                         volatile uint32_t * const    usedReg )
{
    for( uint32_t idx = 0u; regCnt > idx; idx++ )
    {
        if( usedReg != regList[ idx ] )
        {
            TEST_ASSERT_EQUAL_HEX32_MESSAGE( 0u, *regList[ idx ], "Register of other peripheral written" );
        }
    }
}
