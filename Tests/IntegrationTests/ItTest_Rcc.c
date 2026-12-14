/**
 * \author Mr.Nobody
 * \file ItTest_Rcc.c
 * \ingroup Rcc
 * \brief Integration tests of Reset and Clock Control (RCC) module on target.
 *
 * Rcc module runs on the MCU (STM32C0) together with real hardware. Tests verify behavior which cannot be verified
 * by unit tests (emulated registers): oscillator start and stop, switching and reconfiguration of the running clock
 * tree (HSISYS divider, system clock divider SYSDIV, LSI as system clock), flash latency of the real HCLK, hardware
 * protection of the clock in use, peripheral reset, real reset source flags and clock output pins.
 *
 * Every test case starts after system reset with the default clock configuration set by StartUp (HSISYS 48 MHz -
 * HSI48 not divided, AHB and APB not divided, flash latency 1 wait state).
 *
 * The tests use no resource of the board: HSE and LSE are not used (STM32C0 has no PLL, the HSE and LSE of the
 * boards are not known yet - their tests and a measurement of HCLK against a crystal reference come with the board
 * configuration). Pins used by the tests:
 * - PC14 - input mode only (never driven), GPIOC registers are reset by the peripheral reset test
 * - PA8 (MCO) - clock output during the test case
 * - PA2 (LSCO) - low speed clock output during the test case (USART2 TX of ST-LINK virtual COM port on the Nucleo
 *   boards - not used by integration testing). LSCO is in the RTC domain - switched off in tearDown().
 *
 * \note RTC clock selection (RTCSEL) is write-once until RTC domain reset, which is not available by public API - it
 *       is tested by unit tests only.
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "IntegrationTesting.h"             /* Integration testing on target  */
#include "Rcc_Port.h"                       /* Module under test              */
#include "Gpio_Port.h"                      /* Pins of clock outputs          */
#include "Nvic_Port.h"                      /* System reset                   */
/* ============================= TYPEDEFS =================================== */

/* ======================= FORWARD DECLARATIONS ============================= */

static void         It_Rcc_Check_BusClocks     ( rcc_FreqHz_t ahbClk, rcc_FreqHz_t apbClk );
static void         It_Rcc_Check_FlashLatency  ( uint32_t expectedLatency );

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** HSI48 frequency - HSISYS of the default configuration (HSIDIV 1) */
#define IT_RCC_HSI_FREQ_HZ                  ( 48000000u )

/** HSIKER frequency of the default configuration (HSIKERDIV 3) */
#define IT_RCC_HSIKER_DEFAULT_HZ            ( 16000000u )

/** HSISYS divider of the reduced system clock (12 MHz - 0 wait states) */
#define IT_RCC_HSISYS_DIV                   ( 4u )

/** HSIKER divider of the divider test (6 MHz) */
#define IT_RCC_HSIKER_DIV                   ( 8u )

/** HSIKER divider out of range (HSIKERDIV 1 - 8) */
#define IT_RCC_HSIKER_DIV_INVALID           ( 9u )

/** MCO divider of the clock output test */
#define IT_RCC_MCO_DIV                      ( 4u )

/** Pin of the peripheral reset test - input mode only, never driven */
#define IT_RCC_RESET_PORT                   ( GPIO_PORT_C )
#define IT_RCC_RESET_PIN                    ( GPIO_PIN_ID_14 )
#define IT_RCC_RESET_PERIPH                 ( RCC_PERIPH_GPIOC )

/** Count of milliseconds in one second */
#define IT_RCC_MS_IN_SECOND                 ( 1000u )

/** Longest SysTick interval at default HCLK (24-bit reload register) */
#define IT_RCC_SYSTICK_MAX_MS_DEFAULT       ( 0x01000000u / ( IT_RCC_HSI_FREQ_HZ / IT_RCC_MS_IN_SECOND ) )

/* ============================== MACROS ==================================== */

/* ========================== LOCAL VARIABLES =============================== */

/* ============================= TEST SETUP ================================= */

void setUp( void )
{
    /* Default clock configuration is set by StartUp after every reset */
}


void tearDown( void )
{
    /* LSCO is in the RTC domain - not reset by system reset. Clock output can not be switched off by public API
     * (source NONE keeps the output unchanged) - LSCO is disabled by LL directly. */
    LL_RCC_LSCO_Disable();
}

/* =============================== TESTS ==================================== */

/*----------------------------- Default clock --------------------------------*/

/**
 * \brief   Default configuration of StartUp runs from HSISYS at 48 MHz.
 *
 * \details Reads state of the clock tree after StartUp.
 *
 * \par Expected results
 * - HSI48 ACTIVE, HSISYS divider 1.
 * - AHB and APB 48 MHz, SysTick interval 1 ms, flash latency 1 wait state.
 */
void It_Rcc_StartUp_DefaultConfig_Hsisys48MHz( void )
{
    rcc_FunctionState_t state    = RCC_FUNCTION_INACTIVE;
    rcc_OscDiv_t        oscDiv   = 0u;
    rcc_Time_ms_t       interval = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSI, &oscDiv ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, oscDiv );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ, IT_RCC_HSI_FREQ_HZ );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SysTickInterval( &interval ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, interval );

    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_1_WS );
}


/**
 * \brief   Kernel clocks of default configuration.
 *
 * \par Expected results
 * - IWDG 32 kHz (LSI), TIM1 48 MHz (TIMPCLK = PCLK, APB not divided), USART1 with PCLK 48 MHz.
 * - USART1 and ADC with HSIKER 16 MHz (HSIKERDIV 3).
 */
void It_Rcc_Get_PeriphClk_DefaultConfig_KernelClocks( void )
{
    rcc_FreqHz_t freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_IWDG, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( LSI_VALUE, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_TIM1, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSI_FREQ_HZ, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART1_PCLK, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSI_FREQ_HZ, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART1_HSIKER, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSIKER_DEFAULT_HZ, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_ADC_HSIKER, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSIKER_DEFAULT_HZ, freq );
}

/*----------------------------- Initialization -------------------------------*/

/**
 * \brief   Rcc_Init() reduces the running system clock by the HSISYS divider.
 *
 * \details HSISYS divider 4 (12 MHz), the other values of the default configuration.
 *
 * \par Expected results
 * - RCC_REQUEST_OK, HSISYS divider 4 read back.
 * - AHB and APB 12 MHz, SysTick interval 1 ms, flash latency lowered to 0 wait states.
 */
void It_Rcc_Init_HsisysDiv4_12MHzZeroWaitStates( void )
{
    rcc_ConfigStruct_t config;
    rcc_OscDiv_t       oscDiv   = 0u;
    rcc_Time_ms_t      interval = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    config.HsisysDivider = IT_RCC_HSISYS_DIV;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSI, &oscDiv ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSISYS_DIV, oscDiv );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ / IT_RCC_HSISYS_DIV, IT_RCC_HSI_FREQ_HZ / IT_RCC_HSISYS_DIV );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SysTickInterval( &interval ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, interval );

    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_0_WS );
}


/**
 * \brief   Rcc_Init() with divided APB doubles the timer kernel clock.
 *
 * \details APB divider 2, the other values of the default configuration.
 *
 * \par Expected results
 * - RCC_REQUEST_OK, AHB 48 MHz, APB 24 MHz.
 * - TIM1 48 MHz (TIMPCLK = 2 x PCLK), USART1 with PCLK 24 MHz.
 */
void It_Rcc_Init_ApbDiv2_TimerClockDoubled( void )
{
    rcc_ConfigStruct_t config;
    rcc_FreqHz_t       freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    config.ApbDivider = RCC_APB_DIVIDER_2;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ, IT_RCC_HSI_FREQ_HZ / 2u );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_TIM1, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSI_FREQ_HZ, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART1_PCLK, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSI_FREQ_HZ / 2u, freq );
}


/**
 * \brief   System clock divider SYSDIV of the MCU.
 *
 * \details System clock divider 2, the other values of the default configuration.
 *
 * \par Expected results
 * - STM32C051 / C071 / C091 / C092 (SYSDIV): RCC_REQUEST_OK, AHB and APB 24 MHz, flash latency 0 wait states.
 * - STM32C011 / C031 (no SYSDIV): RCC_REQUEST_ERROR, AHB and APB stay 48 MHz.
 */
void It_Rcc_Init_SysDiv2_MatchesMcu( void )
{
    rcc_ConfigStruct_t config;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    config.SysDivider = RCC_SYS_DIVIDER_2;

#if defined(RCC_CR_SYSDIV)
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ / 2u, IT_RCC_HSI_FREQ_HZ / 2u );

    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_0_WS );
#else
    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Init( &config ) );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ, IT_RCC_HSI_FREQ_HZ );
#endif /* RCC_CR_SYSDIV */
}


/**
 * \brief   Rcc_Init() switches the system clock to LSI and back to HSISYS.
 *
 * \details LSI as system clock source, then the default configuration again.
 *
 * \par Expected results
 * - LSI: RCC_REQUEST_OK, LSI ACTIVE, AHB and APB 32 kHz, flash latency 0 wait states.
 * - Default: RCC_REQUEST_OK, AHB and APB 48 MHz, flash latency 1 wait state.
 */
void It_Rcc_Init_LsiSysClk_RunsFromLsi( void )
{
    rcc_ConfigStruct_t  config;
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    config.SystemClockSource = RCC_SYSTEM_CLOCK_SOURCE_LSI;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_LSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    It_Rcc_Check_BusClocks( LSI_VALUE, LSI_VALUE );
    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_0_WS );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ, IT_RCC_HSI_FREQ_HZ );
    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_1_WS );
}


/**
 * \brief   Rcc_Init() raises the system clock initialized by previous Rcc_Init().
 *
 * \details HSISYS divider 4 (12 MHz, 0 wait states), then default configuration again.
 *
 * \par Expected results
 * - Both calls RCC_REQUEST_OK, HSISYS divider 1, AHB and APB 48 MHz.
 * - Flash latency raised to 1 wait state (no fault after the switch to 48 MHz).
 */
void It_Rcc_Init_Reinit_ReturnsToDefaultClock( void )
{
    rcc_ConfigStruct_t config;
    rcc_OscDiv_t       oscDiv = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    config.HsisysDivider = IT_RCC_HSISYS_DIV;
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_DefaultConfig( &config ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Init( &config ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSI, &oscDiv ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, oscDiv );

    It_Rcc_Check_BusClocks( IT_RCC_HSI_FREQ_HZ, IT_RCC_HSI_FREQ_HZ );
    It_Rcc_Check_FlashLatency( RCC_FLASH_LATENCY_1_WS );
}

/*--------------------- Hardware protection of clocks in use -----------------*/

/**
 * \brief   HSI48 can not be switched off while it clocks the system.
 *
 * \details Default configuration - HSISYS is the system clock, HSION is kept high by hardware (RM0490 RCC_CR).
 *
 * \par Expected results
 * - Rcc_Set_OscInactive() returns RCC_REQUEST_ERROR (HSIRDY stays set), HSI48 stays ACTIVE.
 */
void It_Rcc_Set_OscInactive_HsiInUse_KeptRunning( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscInactive( RCC_OSC_HSI ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    /* Enable bit cleared by the request is restored */
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_HSI ) );
}

/*-------------------------------- Oscillators -------------------------------*/

/**
 * \brief   LSI is started and stopped.
 *
 * \par Expected results
 * - Activation: RCC_REQUEST_OK, state ACTIVE.
 * - Deactivation: RCC_REQUEST_OK, state INACTIVE.
 */
void It_Rcc_Set_OscActive_Lsi_StartsAndStops( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_LSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscInactive( RCC_OSC_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_LSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
}


/**
 * \brief   HSIKER (HSIKERON) is switched on and off.
 *
 * \par Expected results
 * - Activation: RCC_REQUEST_OK, state ACTIVE.
 * - Deactivation: RCC_REQUEST_OK, state INACTIVE (HSI48 keeps running for HSISYS).
 */
void It_Rcc_Set_OscActive_HsiKer_StartsAndStops( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_HSIKER ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSIKER, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscInactive( RCC_OSC_HSIKER ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSIKER, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSI, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );
}


/**
 * \brief   HSIUSB48 is started and stopped (MCUs with HSIUSB48 - skipped on the others).
 *
 * \par Expected results
 * - Activation: RCC_REQUEST_OK, state ACTIVE.
 * - Deactivation: RCC_REQUEST_OK, state INACTIVE.
 */
void It_Rcc_Set_OscActive_HsiUsb48_StartsAndStops( void )
{
#if !defined(RCC_CR_HSIUSB48ON)
    TEST_IGNORE_MESSAGE( "MCU without HSIUSB48" );
#else
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_HSIUSB48 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSIUSB48, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscInactive( RCC_OSC_HSIUSB48 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscState( RCC_OSC_HSIUSB48, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
#endif /* RCC_CR_HSIUSB48ON */
}


/**
 * \brief   HSIKER divider changes the kernel clock of the peripherals.
 *
 * \details HSIKER divider 8, then the invalid divider 9.
 *
 * \par Expected results
 * - Divider 8: RCC_REQUEST_OK, divider read back, USART1 with HSIKER 6 MHz.
 * - Divider 9: RCC_REQUEST_ERROR, divider 8 kept.
 */
void It_Rcc_Set_OscDiv_HsiKer_KernelClockDivided( void )
{
    rcc_OscDiv_t oscDiv = 0u;
    rcc_FreqHz_t freq   = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscDiv( RCC_OSC_HSIKER, IT_RCC_HSIKER_DIV ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSIKER, &oscDiv ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSIKER_DIV, oscDiv );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphClk( RCC_PERIPH_USART1_HSIKER, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSI_FREQ_HZ / IT_RCC_HSIKER_DIV, freq );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_OscDiv( RCC_OSC_HSIKER, IT_RCC_HSIKER_DIV_INVALID ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_OscDiv( RCC_OSC_HSIKER, &oscDiv ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_HSIKER_DIV, oscDiv );
}

/*---------------------------- Peripheral control ----------------------------*/

/**
 * \brief   Peripheral clock, reset and sleep control of real registers.
 *
 * \details TIM3 clock is activated / deactivated, reset is activated / deactivated, sleep mode clock is
 *          deactivated / activated.
 *
 * \par Expected results
 * - Every request RCC_REQUEST_OK, states read back as requested.
 */
void It_Rcc_Set_PeriphActive_Tim3_StatesFollowRequests( void )
{
    rcc_FunctionState_t state = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphActive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetActive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetInactive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepInactive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SleepState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SleepActive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SleepState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_PeriphInactive( RCC_PERIPH_TIM3 ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( RCC_PERIPH_TIM3, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_INACTIVE, state );
}


/**
 * \brief   Peripheral reset returns peripheral registers to reset values.
 *
 * \details PC14 is switched to input mode (not driven), then GPIOC is reset by RCC (clock stays enabled).
 *
 * \par Expected results
 * - Before reset: pin mode INPUT.
 * - After reset: pin mode ANALOG (reset value of GPIOC MODER on STM32C0), port clock ACTIVE.
 */
void It_Rcc_Set_ResetActive_GpioPort_RegistersReset( void )
{
    gpio_PinMode_t      pinMode = GPIO_PIN_MODE_ANALOG;
    rcc_FunctionState_t state   = RCC_FUNCTION_INACTIVE;

    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Set_PortActive( IT_RCC_RESET_PORT ) );
    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Set_PinMode( IT_RCC_RESET_PORT, IT_RCC_RESET_PIN, GPIO_PIN_MODE_INPUT ) );
    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Get_PinMode( IT_RCC_RESET_PORT, IT_RCC_RESET_PIN, &pinMode ) );
    TEST_ASSERT_EQUAL( GPIO_PIN_MODE_INPUT, pinMode );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetActive( IT_RCC_RESET_PERIPH ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetInactive( IT_RCC_RESET_PERIPH ) );

    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Get_PinMode( IT_RCC_RESET_PORT, IT_RCC_RESET_PIN, &pinMode ) );
    TEST_ASSERT_EQUAL( GPIO_PIN_MODE_ANALOG, pinMode );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_PeriphState( IT_RCC_RESET_PERIPH, &state ) );
    TEST_ASSERT_EQUAL( RCC_FUNCTION_ACTIVE, state );
}

/*------------------------------- Clock outputs ------------------------------*/

/**
 * \brief   MCO outputs HSI48 / 4 on PA8.
 *
 * \par Expected results
 * - RCC_REQUEST_OK, source HSI48 and divider 4 read back.
 * - PA8 in alternate function mode, alternate function 0.
 */
void It_Rcc_Set_ClkOutSource_McoHsi_PinConfigured( void )
{
    rcc_ClkOut_Source_t source  = RCC_CLK_SOURCE_NONE;
    rcc_ClkOut_Div_t    divider = 0u;
    gpio_PinMode_t      pinMode = GPIO_PIN_MODE_INPUT;
    gpio_AltFunction_t  altFunc = GPIO_ALT_FUNC_15;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutSource( RCC_CLK_OUT_MCO1, RCC_CLK_SOURCE_MCO1_HSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutDivider( RCC_CLK_OUT_MCO1, IT_RCC_MCO_DIV ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_MCO1, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_MCO1_HSI, source );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_MCO1, &divider ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_MCO_DIV, divider );

    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Get_PinMode( GPIO_PORT_A, GPIO_PIN_ID_8, &pinMode ) );
    TEST_ASSERT_EQUAL( GPIO_PIN_MODE_ALTERNATE, pinMode );
    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Get_PinAltFunction( GPIO_PORT_A, GPIO_PIN_ID_8, &altFunc ) );
    TEST_ASSERT_EQUAL( GPIO_ALT_FUNC_0, altFunc );
}


/**
 * \brief   LSCO outputs LSI on PA2.
 *
 * \details LSI is started, LSCO source LSI is selected (RTC domain register CSR1). LSCO is switched off by
 *          tearDown().
 *
 * \par Expected results
 * - RCC_REQUEST_OK, source LSI read back (LSCOEN and LSCOSEL written to the RTC domain), divider 1.
 * - PA2 in analog mode.
 */
void It_Rcc_Set_ClkOutSource_LscoLsi_PinConfigured( void )
{
    rcc_ClkOut_Source_t source  = RCC_CLK_SOURCE_NONE;
    rcc_ClkOut_Div_t    divider = 0u;
    gpio_PinMode_t      pinMode = GPIO_PIN_MODE_INPUT;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_OscActive( RCC_OSC_LSI ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ClkOutSource( RCC_CLK_OUT_LSCO, RCC_CLK_SOURCE_LSCO_LSI ) );

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutSource( RCC_CLK_OUT_LSCO, &source ) );
    TEST_ASSERT_EQUAL( RCC_CLK_SOURCE_LSCO_LSI, source );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkOutDivider( RCC_CLK_OUT_LSCO, &divider ) );
    TEST_ASSERT_EQUAL_UINT32( 1u, divider );

    TEST_ASSERT_EQUAL( GPIO_REQUEST_OK, Gpio_Get_PinMode( GPIO_PORT_A, GPIO_PIN_ID_2, &pinMode ) );
    TEST_ASSERT_EQUAL( GPIO_PIN_MODE_ANALOG, pinMode );
}

/*---------------------------------- SysTick ---------------------------------*/

/**
 * \brief   SysTick interval is limited by 24-bit reload at real HCLK.
 *
 * \details HCLK 48 MHz - longest interval is 349 ms.
 *
 * \par Expected results
 * - 349 ms: RCC_REQUEST_OK, interval read back.
 * - 350 ms: RCC_REQUEST_ERROR, previous interval kept.
 */
void It_Rcc_Set_SysTickInterval_MaxAtDefaultClock( void )
{
    rcc_Time_ms_t interval = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_SysTickInterval( IT_RCC_SYSTICK_MAX_MS_DEFAULT ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SysTickInterval( &interval ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_SYSTICK_MAX_MS_DEFAULT, interval );

    TEST_ASSERT_EQUAL( RCC_REQUEST_ERROR, Rcc_Set_SysTickInterval( IT_RCC_SYSTICK_MAX_MS_DEFAULT + 1u ) );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_SysTickInterval( &interval ) );
    TEST_ASSERT_EQUAL_UINT32( IT_RCC_SYSTICK_MAX_MS_DEFAULT, interval );
}

/*------------------------------ Reset source --------------------------------*/

/**
 * \brief   Software reset is reported by reset source flags.
 *
 * \details Stage 0: reset flags are cleared and checked, software system reset is requested. Stage 1 (after the
 *          reset): reset flags are read.
 *
 * \par Expected results
 * - Stage 0: all flags INACTIVE after clear.
 * - Stage 1: software reset flag ACTIVE, brown-out, watchdog, low-power and option byte loader flags INACTIVE.
 */
void It_Rcc_Get_ResetSource_SoftwareReset_SwFlagActive( void )
{
    rcc_FlagState_t flagState = RCC_FLAG_ACTIVE;

    const integrationTesting_Stage_t stage = IntegrationTesting_Get_Stage();

    if( 0u == stage )
    {
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Set_ResetSourceClear() );

        for( uint32_t srcIdx = 0u; (uint32_t)RCC_RESET_SRC_CNT > srcIdx; srcIdx++ )
        {
            TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( (rcc_ResetSrc_t)srcIdx, &flagState ) );
            TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
        }

        IntegrationTesting_Set_ResetExpected();
        Nvic_Set_SystemReset();

        TEST_FAIL_MESSAGE( "Reset did not occur" );
    }
    else
    {
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_SW, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_ACTIVE, flagState );

        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_BOR, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_IWDG, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_WWDG, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_LPWR, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
        TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ResetSource( RCC_RESET_SRC_OBL, &flagState ) );
        TEST_ASSERT_EQUAL( RCC_FLAG_INACTIVE, flagState );
    }
}

/* ========================== LOCAL FUNCTIONS =============================== */

/**
 * \brief Checks frequencies of AHB and APB buses.
 *
 * \param ahbClk [in]: Expected AHB clock in Hz
 * \param apbClk [in]: Expected APB clock in Hz
 */
static void It_Rcc_Check_BusClocks( rcc_FreqHz_t ahbClk, rcc_FreqHz_t apbClk )
{
    rcc_FreqHz_t freq = 0u;

    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_AHB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( ahbClk, freq );
    TEST_ASSERT_EQUAL( RCC_REQUEST_OK, Rcc_Get_ClkBusClk( RCC_CLK_BUS_APB, &freq ) );
    TEST_ASSERT_EQUAL_UINT32( apbClk, freq );
}


/**
 * \brief Checks flash latency of the real flash interface register (FLASH_ACR LATENCY).
 *
 * \param expectedLatency [in]: Expected latency, value from \ref rcc_FlashLatency_t
 */
static void It_Rcc_Check_FlashLatency( uint32_t expectedLatency )
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE( expectedLatency, LL_FLASH_GetLatency(), "Flash latency" );
}
