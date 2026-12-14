/**
 * \defgroup Rcc Rcc
 * \brief Rcc module
 */

/**
 * \author Mr.Nobody
 * \file Rcc_Types.h
 * \ingroup Rcc
 * \brief Reset and Clock Control (RCC) module global types definition
 *
 * This file contains the types definitions used across the module and are
 * available for other modules through Port file.
 *
 * \note STM32C0 family - availability of peripherals depends on the selected
 *       MCU. Enumerators are guarded by RCC register bit definitions of the
 *       device header (e.g. RCC_APBENR1_TIM2EN), so only items existing on
 *       the selected MCU are available.
 *
 */

#ifndef RCC_RCC_TYPES_H
#define RCC_RCC_TYPES_H
/* ============================== INCLUDES ================================== */
#include "stdint.h"                         /* Module types definition        */
#include "Stm32_rcc.h"                      /* RCC utilities functionality    */
#include "Stm32_system.h"                   /* System utilities functionality */
#include "Stm32_pwr.h"                      /* PWR utilities functionality    */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Null pointer definition */
#define RCC_NULL_PTR                        ( ( void* ) 0u )

/* ========================== EXPORTED MACROS =============================== */

/* ============================== TYPEDEFS ================================== */

/** \brief Type signaling major version of SW module */
typedef uint8_t rcc_MajorVersion_t;


/** \brief Type signaling minor version of SW module */
typedef uint8_t rcc_MinorVersion_t;


/** \brief Type signaling patch version of SW module */
typedef uint8_t rcc_PatchVersion_t;


/** \brief Type signaling actual version of SW module */
typedef struct
{
    rcc_MajorVersion_t Major; /**< Major version */
    rcc_MinorVersion_t Minor; /**< Minor version */
    rcc_PatchVersion_t Patch; /**< Patch version */
}   rcc_ModuleVersion_t;


/** Function status enumeration */
typedef enum
{
    RCC_FUNCTION_INACTIVE = 0u, /**< Function status is inactive */
    RCC_FUNCTION_ACTIVE         /**< Function status is active   */
}   rcc_FunctionState_t;


/** Enumeration used to signal request processing state */
typedef enum
{
    RCC_REQUEST_ERROR = 0u, /**< Processing request failed  */
    RCC_REQUEST_OK          /**< Processing request succeed */
}   rcc_RequestState_t;


/** Flag states enumeration */
typedef enum
{
    RCC_FLAG_INACTIVE = 0u, /**< Inactive flag state */
    RCC_FLAG_ACTIVE         /**< Active flag state   */
}   rcc_FlagState_t;


/** Frequency values type represented in Hz */
typedef uint32_t rcc_FreqHz_t;


/** \brief Type used to signal time values
 *
 * Use this datatype for time values, where the following characteristics
 * are sufficent:
 *  - Range of values : 0 ms to 49 days in mili-seconds [0.001 s]
 *  - Offset          : 0 ms
 *  - Step size       : 1 ms
 */
typedef uint32_t rcc_Time_ms_t;


/** \brief Enumeration of all peripheral IDs with corresponding clock sources.
 *
 * Peripherals with selectable kernel clock (clock multiplexer) have one
 * enumerator per clock source (e.g. \c RCC_PERIPH_USART1_HSIKER), the other
 * peripherals have single enumerator.
 *
 * \note Some peripherals has common clock source. If user tries to change clock
 *       source for this, error will be returned. User has to reset peripheral
 *       clock source and then configure it again.
 * \note HSIKER is the kernel clock output of the 48 MHz HSI oscillator divided
 *       by HSIKERDIV (\ref RCC_OSC_HSIKER).
 * \note The DMA request multiplexer (DMAMUX1) is clocked together with DMA1.
 * \note I2S1 is the I2S mode of SPI1 - the bus clock is enabled by
 *       \ref RCC_PERIPH_SPI1, \c RCC_PERIPH_I2S1_xxx selects the kernel clock only.
 */
typedef enum rcc_PeriphId_t
{
    /*------------------------------ System core -----------------------------*/
    RCC_PERIPH_FLASH          = 0u, /**< Flash memory interface clock enable */

    RCC_PERIPH_SYSCFG             , /**< System configuration controller clock enable */
    RCC_PERIPH_PWR                , /**< Power interface clock enable */
    RCC_PERIPH_DBGMCU             , /**< Debug support (DBGMCU) clock enable */

    RCC_PERIPH_SYSTICK            , /**< System Tick timer clocked by processor clock (HCLK), no clock enable */

    RCC_PERIPH_IWDG               , /**< Independent watchdog clocked by Low Speed Internal (LSI) oscillator, no clock enable */

    RCC_PERIPH_RTC_HSE_DIV32      , /**< Real Time Clock active with High Speed External oscillator (HSE) divided by 32 used as clock source */
    RCC_PERIPH_RTC_LSE            , /**< Real Time Clock active with Low Speed External (LSE) used as clock source */
    RCC_PERIPH_RTC_LSI            , /**< Real Time Clock active with Low Speed Internal (LSI) used as clock source */

    RCC_PERIPH_RTCAPB             , /**< Real Time Clock APB interface clock enable */

    RCC_PERIPH_SRAM               , /**< SRAM (clock control in sleep / stop mode only) */

    RCC_PERIPH_DMA1               , /**< DMA1 and DMA request multiplexer (DMAMUX1) clock enable */

    RCC_PERIPH_WWDG               , /**< Window watchdog clock enable */

#if defined(RCC_APBENR1_CRSEN)
    RCC_PERIPH_CRS                , /**< Clock Recovery System (CRS) clock enable */
#endif /* RCC_APBENR1_CRSEN */

    RCC_PERIPH_GPIOA              , /**< IO port A Clock Enable */
    RCC_PERIPH_GPIOB              , /**< IO port B Clock Enable */
    RCC_PERIPH_GPIOC              , /**< IO port C Clock Enable */
#if defined(RCC_IOPENR_GPIODEN)
    RCC_PERIPH_GPIOD              , /**< IO port D Clock Enable */
#endif /* RCC_IOPENR_GPIODEN */
    RCC_PERIPH_GPIOF              , /**< IO port F Clock Enable */

    /*-------------------------------- Timers --------------------------------*/

    RCC_PERIPH_TIM1               , /**< TIM1 Clock Enable */
#if defined(RCC_APBENR1_TIM2EN)
    RCC_PERIPH_TIM2               , /**< TIM2 Clock Enable */
#endif /* RCC_APBENR1_TIM2EN */
    RCC_PERIPH_TIM3               , /**< TIM3 Clock Enable */
    RCC_PERIPH_TIM14              , /**< TIM14 Clock Enable */
#if defined(RCC_APBENR2_TIM15EN)
    RCC_PERIPH_TIM15              , /**< TIM15 Clock Enable */
#endif /* RCC_APBENR2_TIM15EN */
    RCC_PERIPH_TIM16              , /**< TIM16 Clock Enable */
    RCC_PERIPH_TIM17              , /**< TIM17 Clock Enable */

    /*----------------------------- Connectivity -----------------------------*/

    RCC_PERIPH_SPI1               , /**< SPI 1 / I2S 1 Clock Enable (APB clock, I2S kernel clock by RCC_PERIPH_I2S1_xxx) */
#if defined(RCC_APBENR1_SPI2EN)
    RCC_PERIPH_SPI2               , /**< SPI 2 Clock Enable (APB clock) */
#endif /* RCC_APBENR1_SPI2EN */

    RCC_PERIPH_I2S1_SYSCLK        , /**< I2S kernel clock of SPI1 - system clock (SYSCLK), no clock enable */
    RCC_PERIPH_I2S1_HSIKER        , /**< I2S kernel clock of SPI1 - HSI kernel clock (HSIKER), no clock enable */
    RCC_PERIPH_I2S1_I2S_CKIN      , /**< I2S kernel clock of SPI1 - external I2S_CKIN pin, no clock enable */

    RCC_PERIPH_I2C1_PCLK          , /**< I2C 1 clock enable with APB (PCLK) as clock source */
    RCC_PERIPH_I2C1_SYSCLK        , /**< I2C 1 clock enable with system clock (SYSCLK) as clock source */
    RCC_PERIPH_I2C1_HSIKER        , /**< I2C 1 clock enable with HSI kernel clock (HSIKER) as clock source */
#if defined(RCC_APBENR1_I2C2EN)
    RCC_PERIPH_I2C2               , /**< I2C 2 clock enable (APB clock) */
#endif /* RCC_APBENR1_I2C2EN */

    RCC_PERIPH_USART1_PCLK        , /**< USART 1 clock enable with APB (PCLK) as clock source */
    RCC_PERIPH_USART1_SYSCLK      , /**< USART 1 clock enable with system clock (SYSCLK) as clock source */
    RCC_PERIPH_USART1_HSIKER      , /**< USART 1 clock enable with HSI kernel clock (HSIKER) as clock source */
    RCC_PERIPH_USART1_LSE         , /**< USART 1 clock enable with Low Speed External (LSE) oscillator as clock source */
    RCC_PERIPH_USART2             , /**< USART 2 clock enable (APB clock) */
#if defined(RCC_APBENR1_USART3EN)
    RCC_PERIPH_USART3             , /**< USART 3 clock enable (APB clock) */
#endif /* RCC_APBENR1_USART3EN */
#if defined(RCC_APBENR1_USART4EN)
    RCC_PERIPH_USART4             , /**< USART 4 clock enable (APB clock) */
#endif /* RCC_APBENR1_USART4EN */

#if defined(RCC_APBENR1_FDCAN1EN)
    RCC_PERIPH_FDCAN1_PCLK        , /**< FDCAN 1 clock enable with APB (PCLK) as clock source */
    RCC_PERIPH_FDCAN1_HSIKER      , /**< FDCAN 1 clock enable with HSI kernel clock (HSIKER) as clock source */
    RCC_PERIPH_FDCAN1_HSE         , /**< FDCAN 1 clock enable with High Speed External oscillator (HSE) as clock source */
#endif /* RCC_APBENR1_FDCAN1EN */

#if defined(RCC_APBENR1_USBEN)
    RCC_PERIPH_USB_HSIUSB48       , /**< USB clock enable with 48MHz USB High Speed Internal oscillator (HSIUSB48) as clock source */
    RCC_PERIPH_USB_HSE            , /**< USB clock enable with High Speed External oscillator (HSE) as clock source */
#endif /* RCC_APBENR1_USBEN */

    /*-------------------------------- Analog --------------------------------*/

    RCC_PERIPH_ADC_SYSCLK         , /**< ADC clock enable with system clock (SYSCLK) as asynchronous kernel clock */
    RCC_PERIPH_ADC_HSIKER         , /**< ADC clock enable with HSI kernel clock (HSIKER) as asynchronous kernel clock */

    /*------------------------------- Computing ------------------------------*/

    RCC_PERIPH_CRC                , /**< CRC Clock Enable */

    RCC_PERIPH_ID_CNT
}   rcc_PeriphId_t;

/*---------------------------- Reset source flags ----------------------------*/

/** \brief List of reset sources stored in RCC control / status register 2 (CSR2)
 *
 * \note BOR flag (PWRRSTF) is set after brown-out reset and after power-on /
 *       power-down reset (POR / PDR). */
typedef enum
{
    RCC_RESET_SRC_PIN   = 0u, /**< Reset from NRST pin or other system reset           */
    RCC_RESET_SRC_BOR       , /**< Brown-out reset (BOR), also set after power-on reset */
    RCC_RESET_SRC_SW        , /**< System reset requested by software                   */
    RCC_RESET_SRC_IWDG      , /**< Independent watchdog reset                           */
    RCC_RESET_SRC_WWDG      , /**< Window watchdog reset                                */
    RCC_RESET_SRC_LPWR      , /**< Illegal Stop / Standby / Shutdown mode entry reset   */
    RCC_RESET_SRC_OBL       , /**< Option byte loader reset                             */
    RCC_RESET_SRC_CNT         /**< Number of reset sources                              */
}   rcc_ResetSrc_t;

/*------------------------ Clock sources configuration -----------------------*/

/** \brief Enumeration of High Speed External (HSE) input configuration
 *
 * \note STM32C0 HSE has one bypass mode for an external clock signal - analog
 *       and digital signal enumerators of STM32H5 interface select the same
 *       bypass mode as \ref RCC_HSE_TYPE_SIG_IN. */
typedef enum
{
    RCC_HSE_TYPE_NONE           = 0u,                  /**< No external clock connected to HSE pin              */
    RCC_HSE_TYPE_CRYSTAL            ,                  /**< External crystal/ceramic resonator                  */
    RCC_HSE_TYPE_SIG_IN             ,                  /**< External clock signal (oscillator bypassed)         */
    RCC_HSE_TYPE_SIG_ANALOG_IN  = RCC_HSE_TYPE_SIG_IN, /**< External clock signal (same as RCC_HSE_TYPE_SIG_IN) */
    RCC_HSE_TYPE_SIG_DIGITAL_IN = RCC_HSE_TYPE_SIG_IN, /**< External clock signal (same as RCC_HSE_TYPE_SIG_IN) */
}   rcc_HseType_t;


/** \brief Enumeration of Low Speed External (LSE) input configuration
 *
 * \note STM32C0 LSE has one bypass mode for an external clock signal - analog
 *       and digital signal enumerators of STM32H5 interface select the same
 *       bypass mode as \ref RCC_LSE_TYPE_SIG_IN. */
typedef enum
{
    RCC_LSE_TYPE_NONE           = 0u,                  /**< No external clock connected to LSE pin              */
    RCC_LSE_TYPE_CRYSTAL            ,                  /**< External crystal/ceramic resonator                  */
    RCC_LSE_TYPE_SIG_IN             ,                  /**< External clock signal (oscillator bypassed)         */
    RCC_LSE_TYPE_SIG_ANALOG_IN  = RCC_LSE_TYPE_SIG_IN, /**< External clock signal (same as RCC_LSE_TYPE_SIG_IN) */
    RCC_LSE_TYPE_SIG_DIGITAL_IN = RCC_LSE_TYPE_SIG_IN, /**< External clock signal (same as RCC_LSE_TYPE_SIG_IN) */
}   rcc_LseType_t;


/** \brief List of all available oscillators (except HSE, configured by \ref rcc_ConfigStruct_t)
 *
 * The 48 MHz HSI oscillator (HSI48 in RM0490) has two outputs with own
 * dividers: HSISYS (system clock, \ref RCC_OSC_HSI) and HSIKER (kernel clock
 * of peripherals, \ref RCC_OSC_HSIKER).
 *
 * \note LSE is located in RTC domain (no write protection on STM32C0). */
typedef enum
{
    RCC_OSC_HSI = 0u, /**< 48 MHz High Speed Internal (HSI48) oscillator, system output HSISYS (HSION, HSIDIV 1 - 128)   */
    RCC_OSC_HSIKER,   /**< HSI48 kernel output HSIKER (HSIKERON keeps HSI48 on in Run and Stop, HSIKERDIV 1 - 8)        */
#if defined(RCC_CR_HSIUSB48ON)
    RCC_OSC_HSIUSB48, /**< 48 MHz USB High Speed Internal (HSIUSB48) oscillator (USB, CRS, system clock)                */
#endif /* RCC_CR_HSIUSB48ON */
    RCC_OSC_LSI,      /**< 32 kHz Low Speed Internal (LSI) oscillator.                                                    */
    RCC_OSC_LSE,      /**< 32.768 kHz Low Speed External (LSE) crystal.                                                   */
    RCC_OSC_CNT       /**< Count of available oscillators                                                                 */
}   rcc_OscId_t;


/** \brief Oscillator divider value type definition.
 *
 * | Oscillator         | Valid values                         |
 * |--------------------|--------------------------------------|
 * | \ref RCC_OSC_HSI    | 1, 2, 4, 8, 16, 32, 64, 128 (HSIDIV) |
 * | \ref RCC_OSC_HSIKER | 1 - 8 (HSIKERDIV)                    |
 * | other              | 1 (no divider)                       |
 */
typedef uint32_t rcc_OscDiv_t;

/*------------------- Phase Locked Loop's (PLL) configuration ----------------*/

/** \brief Phase Locked Loop identification enumeration
 * \note STM32C0 has no PLL - every PLL function returns \ref RCC_REQUEST_ERROR. */
typedef enum
{
    RCC_PLL_CNT = 0u /**< Count of available PLLs (none on STM32C0) */
}   rcc_PllId_t;


/** \brief Phase Locked Loop (PLL) clock source multiplexer configuration list
 * \note STM32C0 has no PLL. */
typedef enum
{
    RCC_PLL_SRC_NONE = 0u, /**< PLL is inactive              */
    RCC_PLL_SRC_CNT        /**< Count of PLL source options  */
}   rcc_PllClkSrc_t;


/** \brief Phase Locked Loop (PLL) M Divider value (no PLL on STM32C0). */
typedef uint32_t rcc_PllMDivider_t;


/** \brief Phase Locked Loop (PLL) N multiplier value (no PLL on STM32C0). */
typedef uint32_t rcc_PllNMult_t;


/** \brief Phase Locked Loop (PLL) P output divider value (no PLL on STM32C0). */
typedef uint32_t rcc_PllPDivider_t;


/** \brief Phase Locked Loop (PLL) Q output divider value (no PLL on STM32C0). */
typedef uint32_t rcc_PllQDivider_t;


/** \brief Phase Locked Loop (PLL) R output divider value (no PLL on STM32C0). */
typedef uint32_t rcc_PllRDivider_t;

/*--------------- Real Time Clock (RTC) clock source configuration -----------*/

typedef enum
{
    RCC_RTC_CLK_SOURCE_HSE_DIV = 0u, /**< High Speed External (HSE) clock divided by 32 will be used as RTC clock source. */
    RCC_RTC_CLK_SOURCE_LSE,          /**< Low Speed External (LSE) will be used as RTC clock source                      */
    RCC_RTC_CLK_SOURCE_LSI,          /**< Low Speed Internal (LSI) will be used as RTC clock source                      */
    RCC_RTC_CLK_SOURCE_CNT           /**< Count of RTC clock sources                                                     */
}   rcc_Rtc_ClkSource_t;


/**
 * \brief Divider value of HSE clock source for RTC peripheral.
 * \note STM32C0 HSE divider for RTC is fixed - value 32.
 */
typedef uint16_t rcc_Rtc_HseDiv_t;

/*------------------------- Clock outputs configuration ----------------------*/

/**
 * \brief Clock Output identification enumeration.
 */
typedef enum
{
    RCC_CLK_OUT_MCO1 = 0u, /**< Master Clock Output (MCO)      */
    RCC_CLK_OUT_MCO2,      /**< Master Clock Output 2 (MCO2)   */
    RCC_CLK_OUT_LSCO,      /**< Low Speed Clock Output (LSCO)  */
    RCC_CLK_OUT_CNT        /**< Count of Clock Outputs         */
}   rcc_ClkOut_Id_t;


/**
 * \brief Clock Output's source configuration enumeration.
 */
typedef enum
{
    RCC_CLK_SOURCE_NONE   = 0u, /**< No clock source selected */

    RCC_CLK_SOURCE_MCO1_SYSCLK   , /**< System clock (SYSCLK) will be used as Master Clock Output (MCO) clock source                    */
    RCC_CLK_SOURCE_MCO1_HSI      , /**< 48MHz High Speed Internal (HSI48) will be used as Master Clock Output (MCO) clock source        */
    RCC_CLK_SOURCE_MCO1_HSE      , /**< High Speed External (HSE) will be used as Master Clock Output (MCO) clock source               */
    RCC_CLK_SOURCE_MCO1_LSI      , /**< Low Speed Internal (LSI) will be used as Master Clock Output (MCO) clock source                */
    RCC_CLK_SOURCE_MCO1_LSE      , /**< Low Speed External (LSE) will be used as Master Clock Output (MCO) clock source                */
#if defined(RCC_CFGR_MCOSEL_3)
    RCC_CLK_SOURCE_MCO1_HSIUSB48 , /**< 48MHz USB High Speed Internal (HSIUSB48) will be used as Master Clock Output (MCO) clock source */
#endif /* RCC_CFGR_MCOSEL_3 */

    RCC_CLK_SOURCE_MCO2_SYSCLK   , /**< System clock (SYSCLK) will be used as Master Clock Output 2 (MCO2) clock source                    */
    RCC_CLK_SOURCE_MCO2_HSI      , /**< 48MHz High Speed Internal (HSI48) will be used as Master Clock Output 2 (MCO2) clock source        */
    RCC_CLK_SOURCE_MCO2_HSE      , /**< High Speed External (HSE) will be used as Master Clock Output 2 (MCO2) clock source               */
    RCC_CLK_SOURCE_MCO2_LSI      , /**< Low Speed Internal (LSI) will be used as Master Clock Output 2 (MCO2) clock source                */
    RCC_CLK_SOURCE_MCO2_LSE      , /**< Low Speed External (LSE) will be used as Master Clock Output 2 (MCO2) clock source                */
#if defined(RCC_CFGR_MCO2SEL_3)
    RCC_CLK_SOURCE_MCO2_HSIUSB48 , /**< 48MHz USB High Speed Internal (HSIUSB48) will be used as Master Clock Output 2 (MCO2) clock source */
#endif /* RCC_CFGR_MCO2SEL_3 */

    RCC_CLK_SOURCE_LSCO_LSI      , /**< Low Speed Internal (LSI) will be used as Low Speed Clock Output (LSCO) clock source */
    RCC_CLK_SOURCE_LSCO_LSE      , /**< Low Speed External (LSE) will be used as Low Speed Clock Output (LSCO) clock source */
    RCC_CLK_SOURCE_CNT             /**< Count of clock output sources                                                       */
}   rcc_ClkOut_Source_t;


/**
 * \brief Master Clock Output (MCO) divider value type.
 *
 * Output clock divider value for Clock Output's.
 * Range of values: 1, 2, 4, ... 128 (MCO, MCO2 on STM32C011 / C031),
 * 1, 2, 4, ... 1024 (MCO, MCO2 on the other devices), 1 (LSCO)
 */
typedef uint32_t rcc_ClkOut_Div_t;

/*-------------------------- Clock buses configuration -----------------------*/

/** \brief List of all available clock buses */
typedef enum
{
    RCC_CLK_BUS_AHB = 0u, /**< Advanced High-performance Bus (HCLK) */
    RCC_CLK_BUS_APB,      /**< Advanced Peripheral Bus (PCLK)       */
    RCC_CLK_BUS_CNT       /**< Count of available clock buses       */
}   rcc_ClkBusId_t;


/** \brief Clock bus divider value type definition.
 * Used for AHB and APB clock bus dividers (all available clock busses in
 * \ref rcc_ClkBusId_t ) */
typedef uint32_t rcc_ClkBusDiv_t;


/** \brief System clock source multiplexer configuration list */
typedef enum
{
    RCC_SYSTEM_CLOCK_SOURCE_HSI = 0u, /**< HSISYS (HSI48 divided by HSIDIV) will be used as system clock source */
    RCC_SYSTEM_CLOCK_SOURCE_HSE     , /**< HSE will be used as system clock source                              */
#if defined(RCC_CR_HSIUSB48ON)
    RCC_SYSTEM_CLOCK_SOURCE_HSIUSB48, /**< 48MHz USB HSI (HSIUSB48) will be used as system clock source         */
#endif /* RCC_CR_HSIUSB48ON */
    RCC_SYSTEM_CLOCK_SOURCE_LSI     , /**< LSI will be used as system clock source                              */
    RCC_SYSTEM_CLOCK_SOURCE_LSE     , /**< LSE will be used as system clock source                              */
    RCC_SYSTEM_CLOCK_SOURCE_CNT       /**< Count of available system clock sources                              */
}   rcc_SystemClkSrc_t;


/** \brief Type representing numerical value of system clock divider (SYSDIV).
 * SYSCLK is the selected system clock source divided by this value.
 * \note SYSDIV exists on STM32C051 / C071 / C091 / C092, the other devices
 *       accept only \ref RCC_SYS_DIVIDER_1. */
typedef enum
{
    RCC_SYS_DIVIDER_1 = 0u, /**< System clock source not divided */
    RCC_SYS_DIVIDER_2     , /**< System clock source divided by 2 */
    RCC_SYS_DIVIDER_3     , /**< System clock source divided by 3 */
    RCC_SYS_DIVIDER_4     , /**< System clock source divided by 4 */
    RCC_SYS_DIVIDER_5     , /**< System clock source divided by 5 */
    RCC_SYS_DIVIDER_6     , /**< System clock source divided by 6 */
    RCC_SYS_DIVIDER_7     , /**< System clock source divided by 7 */
    RCC_SYS_DIVIDER_8     , /**< System clock source divided by 8 */
    RCC_SYS_DIVIDER_CNT     /**< Count of system clock dividers   */
}   rcc_SYS_Div_t;


/** \brief Type representing numerical value of AHB divider.
 * The value of AHB is divided from SYSCLK */
typedef enum
{
    RCC_AHB_DIVIDER_1   = LL_RCC_HCLK_DIV_1  ,
    RCC_AHB_DIVIDER_2   = LL_RCC_HCLK_DIV_2  ,
    RCC_AHB_DIVIDER_4   = LL_RCC_HCLK_DIV_4  ,
    RCC_AHB_DIVIDER_8   = LL_RCC_HCLK_DIV_8  ,
    RCC_AHB_DIVIDER_16  = LL_RCC_HCLK_DIV_16 ,
    RCC_AHB_DIVIDER_64  = LL_RCC_HCLK_DIV_64 ,
    RCC_AHB_DIVIDER_128 = LL_RCC_HCLK_DIV_128,
    RCC_AHB_DIVIDER_256 = LL_RCC_HCLK_DIV_256,
    RCC_AHB_DIVIDER_512 = LL_RCC_HCLK_DIV_512
}   rcc_AHB_Div_t;


/** \brief Type representing numerical value of APB divider.
 * The value of APB is divided from HCLK */
typedef enum
{
    RCC_APB_DIVIDER_1  = LL_RCC_APB1_DIV_1 ,
    RCC_APB_DIVIDER_2  = LL_RCC_APB1_DIV_2 ,
    RCC_APB_DIVIDER_4  = LL_RCC_APB1_DIV_4 ,
    RCC_APB_DIVIDER_8  = LL_RCC_APB1_DIV_8 ,
    RCC_APB_DIVIDER_16 = LL_RCC_APB1_DIV_16,
}   rcc_APB_Div_t;

/*------------------------ Flash and power configuration ---------------------*/

/**
 * \brief Defines number of wait states for Flash memory access.
 *
 * Number of wait states is calculated automatically from expected processor
 * clock (HCLK) (RM0490 Table 14 "LATENCY[2:0] setting as function of HCLK
 * frequency"):
 *
 * | Wait states | HCLK       |
 * |-------------|------------|
 * | 0 WS        | <= 24 MHz  |
 * | 1 WS        | <= 48 MHz  |
 *
 * Configured value is used as minimal number of wait states.
 */
typedef enum
{
    RCC_FLASH_LATENCY_0_WS  = LL_FLASH_LATENCY_0,
    RCC_FLASH_LATENCY_1_WS  = LL_FLASH_LATENCY_1,
}   rcc_FlashLatency_t;

/*--------------------------- Configuration structures -----------------------*/

/** \brief Phase Locked Loop (PLL) Configuration structure type
 * \note STM32C0 has no PLL, the structure is kept for \ref Rcc_Set_PllConfig. */
typedef struct rcc_PllConfigStruct_t
{
    rcc_PllClkSrc_t         PllSource;    /**< Clock source of the PLL */
    rcc_PllMDivider_t       MDivider;     /**< M prescaler             */
    rcc_PllNMult_t          NMultiplier;  /**< N multiplier            */
    rcc_PllPDivider_t       PDivider;     /**< Output P divider        */
    rcc_PllQDivider_t       QDivider;     /**< Output Q divider        */
    rcc_PllRDivider_t       RDivider;     /**< Output R divider        */
}   rcc_PllConfigStruct_t;


/** \brief Clock outputs configuration structure */
typedef struct
{
    rcc_ClkOut_Source_t ClockSource;
    rcc_ClkOut_Div_t    ClockDivider;

}   rcc_ClkOutConfigStruct_t;


/** \brief Reset and Clock Control configuration structure */
typedef struct rcc_ConfigStruct_t
{
    /** Specifies HSE clock type. Ignored if HSE is not used */
    rcc_HseType_t           HseClockType;

    /** Specified frequency of the HSE oscillator (4 - 48 MHz). Ignored if HSE is not used */
    rcc_FreqHz_t            HseFrequencyHz;

    /** Specifies LSE clock type. LSE is activated (not waited for) if not NONE */
    rcc_LseType_t           LseClockType;

    /** HSISYS divider (HSIDIV: 1, 2, 4 ... 128) - system clock output of HSI48 */
    rcc_OscDiv_t            HsisysDivider;

    /** HSIKER divider (HSIKERDIV: 1 - 8) - kernel clock output of HSI48 */
    rcc_OscDiv_t            HsikerDivider;

    /** Specifies clock source of the whole system */
    rcc_SystemClkSrc_t      SystemClockSource;

    /** System clock divider (SYSDIV) - divides the selected system clock source */
    rcc_SYS_Div_t           SysDivider;

    /**
    * \brief Enables or disables Clock Security System (CSS).
    *
    * If the CSS is enabled and a failure of HSE is detected, the HSE is
    * switched off, system clock is switched to HSISYS and NMI is generated.
    *
    * \warning When using the CSS, NMI handler has to handle the HSE failure
    *          (clear CSSF flag). Otherwise the NMI is generated repeatedly.
    * \warning Once enabled, the CSS can't be turned off by software (only by
    *          reset or by HSE de-activation).
    * \note CSS is activated only if HSE is used (HseClockType is not NONE).
    * \note CSS also sends an event to break inputs of TIM1, TIM15, TIM16 and
    *       TIM17 in case of HSE failure.
    */
    rcc_FunctionState_t     CssEnable;

    /** AHB prescaler - divider */
    rcc_AHB_Div_t           AhbDivider;
    /** APB prescaler - divider */
    rcc_APB_Div_t           ApbDivider;

    /** Value of time in ms [0.001s] between SysTicks */
    rcc_Time_ms_t           SysTickInterval;

    /** Minimal Flash latency - number of wait states. Required number of wait
     *  states is calculated automatically, higher value can be forced. */
    rcc_FlashLatency_t      FlashLatency;

    rcc_ClkOutConfigStruct_t McoConfig[ RCC_CLK_OUT_CNT ];

}   rcc_ConfigStruct_t;

/* ========================== EXPORTED VARIABLES ============================ */

/* ========================= EXPORTED FUNCTIONS ============================= */


#endif /* RCC_RCC_TYPES_H */
