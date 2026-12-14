/**
 * \author Mr.Nobody
 * \file Rcc_ClkOut.c
 * \ingroup Rcc
 * \brief Rcc module ClkOut component functionality.
 *
 * STM32C0 family clock outputs (pins present on every package of the family):
 * - MCO  (PA8, AF0)    - SYSCLK, HSI48, HSE, LSI, LSE or HSIUSB48 (STM32C071),
 *                        divider 1, 2, 4 ... 128 (STM32C011 / C031) or 1, 2,
 *                        4 ... 1024 (other devices) (RCC_CFGR MCOSEL, MCOPRE)
 * - MCO2 (PA10, AF3)   - same sources and dividers as MCO (RCC_CFGR MCO2SEL,
 *                        MCO2PRE)
 * - LSCO (PA2, analog) - LSI or LSE, no divider (RCC_CSR1 LSCOEN, LSCOSEL,
 *                        RTC domain)
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_ClkOut.h"                     /* Self include                   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Rcc_Reg.h"                        /* Registers operations include   */
#include "Rcc.h"                            /* Module common header file      */
#include "Gpio_Port.h"                      /* GPIO functionality include     */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Smallest clock output divider (not divided) */
#define RCC_CLK_OUT_DIV_MIN                 ( 1u )

/** Largest MCOPRE / MCO2PRE field value (/1024 with MCOPRE[3], /128 without) */
#if defined(RCC_CFGR_MCOPRE_3)
#define RCC_CLK_OUT_MCO_PRE_MAX             ( 10u )
#else
#define RCC_CLK_OUT_MCO_PRE_MAX             ( 7u )
#endif /* RCC_CFGR_MCOPRE_3 */

/** Not shifted value of the clock output source field meaning "no clock" (every output) */
#define RCC_CLK_OUT_SRC_NONE                ( 0u )

/* ============================== TYPEDEFS ================================== */

/** \brief Configuration of one clock output */
typedef struct
{
    rcc_RegId_t        SrcRegId;   /**< Register of the source multiplexer field             */
    rcc_BitPos_t       SrcPos;     /**< Source multiplexer field position                     */
    rcc_FieldVal_t     SrcMask;    /**< Source multiplexer field mask, not shifted (with enable) */
    rcc_BitPos_t       PrePos;     /**< Prescaler field position                              */
    rcc_FieldVal_t     PreMask;    /**< Prescaler field mask, not shifted (0 - no prescaler)  */
    gpio_PortId_t      PortId;     /**< Output pin port                                       */
    gpio_PinId_t       PinId;      /**< Output pin                                            */
    gpio_PinMode_t     PinMode;    /**< Output pin mode (alternate function / analog)         */
    gpio_AltFunction_t PinAltFunc; /**< Alternate function of the output pin                  */
}   rcc_ClkOutConfig_t;


/** \brief Multiplexer value of one clock output source (indexed by \ref rcc_ClkOut_Source_t) */
typedef struct
{
    rcc_ClkOut_Id_t     OutId;     /**< Clock output of the source                    */
    rcc_FieldVal_t      SrcVal;    /**< Multiplexer field value of the source (not shifted) */
}   rcc_ClkOutSrcConfig_t;

/* ======================== FORWARD DECLARATIONS ============================ */

/* =============================== MACROS =================================== */

/** Not shifted value of a register field: CMSIS value (shifted) and position of the field */
#define RCC_CLK_OUT_FIELD_VAL( value, fieldPos )    ( ( value ) >> ( fieldPos ) )

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/** \brief Clock outputs configuration */
static const rcc_ClkOutConfig_t rcc_ClkOutConfig[ RCC_CLK_OUT_CNT ] =
{
    [RCC_CLK_OUT_MCO1] = { .SrcRegId   = RCC_REG_CFGR,
                           .SrcPos     = RCC_CFGR_MCOSEL_Pos,
                           .SrcMask    = RCC_CLK_OUT_FIELD_VAL( RCC_CFGR_MCOSEL, RCC_CFGR_MCOSEL_Pos ),
                           .PrePos     = RCC_CFGR_MCOPRE_Pos,
                           .PreMask    = RCC_CLK_OUT_FIELD_VAL( RCC_CFGR_MCOPRE, RCC_CFGR_MCOPRE_Pos ),
                           .PortId     = GPIO_PORT_A,
                           .PinId      = GPIO_PIN_ID_8,
                           .PinMode    = GPIO_PIN_MODE_ALTERNATE,
                           .PinAltFunc = GPIO_ALT_FUNC_0 },
    [RCC_CLK_OUT_MCO2] = { .SrcRegId   = RCC_REG_CFGR,
                           .SrcPos     = RCC_CFGR_MCO2SEL_Pos,
                           .SrcMask    = RCC_CLK_OUT_FIELD_VAL( RCC_CFGR_MCO2SEL, RCC_CFGR_MCO2SEL_Pos ),
                           .PrePos     = RCC_CFGR_MCO2PRE_Pos,
                           .PreMask    = RCC_CLK_OUT_FIELD_VAL( RCC_CFGR_MCO2PRE, RCC_CFGR_MCO2PRE_Pos ),
                           .PortId     = GPIO_PORT_A,
                           .PinId      = GPIO_PIN_ID_10,
                           .PinMode    = GPIO_PIN_MODE_ALTERNATE,
                           .PinAltFunc = GPIO_ALT_FUNC_3 },
    [RCC_CLK_OUT_LSCO] = { .SrcRegId   = RCC_REG_CSR1,
                           .SrcPos     = RCC_CSR1_LSCOEN_Pos,
                           .SrcMask    = RCC_CLK_OUT_FIELD_VAL( RCC_CSR1_LSCOEN | RCC_CSR1_LSCOSEL, RCC_CSR1_LSCOEN_Pos ),
                           .PrePos     = 0u,
                           .PreMask    = 0u,
                           .PortId     = GPIO_PORT_A,
                           .PinId      = GPIO_PIN_ID_2,
                           .PinMode    = GPIO_PIN_MODE_ANALOG,
                           .PinAltFunc = GPIO_ALT_FUNC_0 },
};


/** \brief Sources of the clock outputs (\ref RCC_CLK_SOURCE_NONE - value of every output) */
static const rcc_ClkOutSrcConfig_t rcc_ClkOutSrcConfig[ RCC_CLK_SOURCE_CNT ] =
{
    [RCC_CLK_SOURCE_NONE         ] = { .OutId = RCC_CLK_OUT_CNT , .SrcVal = RCC_CLK_OUT_SRC_NONE                                                               },
    [RCC_CLK_SOURCE_MCO1_SYSCLK  ] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_SYSCLK  , RCC_CFGR_MCOSEL_Pos  )          },
    [RCC_CLK_SOURCE_MCO1_HSI     ] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_HSI     , RCC_CFGR_MCOSEL_Pos  )          },
    [RCC_CLK_SOURCE_MCO1_HSE     ] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_HSE     , RCC_CFGR_MCOSEL_Pos  )          },
    [RCC_CLK_SOURCE_MCO1_LSI     ] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_LSI     , RCC_CFGR_MCOSEL_Pos  )          },
    [RCC_CLK_SOURCE_MCO1_LSE     ] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_LSE     , RCC_CFGR_MCOSEL_Pos  )          },
#if defined(RCC_CFGR_MCOSEL_3)
    [RCC_CLK_SOURCE_MCO1_HSIUSB48] = { .OutId = RCC_CLK_OUT_MCO1, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO1SOURCE_HSIUSB48, RCC_CFGR_MCOSEL_Pos  )          },
#endif /* RCC_CFGR_MCOSEL_3 */
    [RCC_CLK_SOURCE_MCO2_SYSCLK  ] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_SYSCLK  , RCC_CFGR_MCO2SEL_Pos )          },
    [RCC_CLK_SOURCE_MCO2_HSI     ] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_HSI     , RCC_CFGR_MCO2SEL_Pos )          },
    [RCC_CLK_SOURCE_MCO2_HSE     ] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_HSE     , RCC_CFGR_MCO2SEL_Pos )          },
    [RCC_CLK_SOURCE_MCO2_LSI     ] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_LSI     , RCC_CFGR_MCO2SEL_Pos )          },
    [RCC_CLK_SOURCE_MCO2_LSE     ] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_LSE     , RCC_CFGR_MCO2SEL_Pos )          },
#if defined(RCC_CFGR_MCO2SEL_3)
    [RCC_CLK_SOURCE_MCO2_HSIUSB48] = { .OutId = RCC_CLK_OUT_MCO2, .SrcVal = RCC_CLK_OUT_FIELD_VAL( LL_RCC_MCO2SOURCE_HSIUSB48, RCC_CFGR_MCO2SEL_Pos )          },
#endif /* RCC_CFGR_MCO2SEL_3 */
    [RCC_CLK_SOURCE_LSCO_LSI     ] = { .OutId = RCC_CLK_OUT_LSCO, .SrcVal = RCC_CLK_OUT_FIELD_VAL( RCC_CSR1_LSCOEN | LL_RCC_LSCO_CLKSOURCE_LSI, RCC_CSR1_LSCOEN_Pos ) },
    [RCC_CLK_SOURCE_LSCO_LSE     ] = { .OutId = RCC_CLK_OUT_LSCO, .SrcVal = RCC_CLK_OUT_FIELD_VAL( RCC_CSR1_LSCOEN | LL_RCC_LSCO_CLKSOURCE_LSE, RCC_CSR1_LSCOEN_Pos ) },
};

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes module Rcc_ClkOut
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK.
 */
rcc_RequestState_t Rcc_ClkOut_Init( void )
{
    rcc_RequestState_t returnState = RCC_REQUEST_OK;

    return ( returnState );
}


/**
 * \brief De-initializes module Rcc_ClkOut
 */
void Rcc_ClkOut_Deinit( void )
{
    return;
}


/**
 * \brief Main task of module Rcc_ClkOut
 */
void Rcc_ClkOut_Task( void )
{
    return;
}

/*----------------------- Clock outputs configuration ------------------------*/

/**
 * \brief Selects source of a clock output and configures its pin
 *
 * \ref RCC_CLK_SOURCE_NONE keeps the output untouched (output not used).
 *
 * \param outId     [in]: Clock output
 * \param clkSource [in]: Source of the clock output
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also when the source
 *         does not belong to the output).
 */
rcc_RequestState_t Rcc_ClkOut_Set_ClockSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_OUT_CNT <= outId )
    {
        /* Incorrect output ID */
        retState = RCC_REQUEST_ERROR;
    }
    else if( RCC_CLK_SOURCE_NONE == clkSource )
    {
        /* Clock output is not used */
        retState = RCC_REQUEST_OK;
    }
    else if( ( RCC_CLK_SOURCE_CNT >  clkSource                              ) &&
             ( outId              == rcc_ClkOutSrcConfig[ clkSource ].OutId )    )
    {
        const rcc_ClkOutConfig_t * const outConfig = &rcc_ClkOutConfig[ outId ];
        gpio_Config_t                    gpioConfig;

        Rcc_Set_RegVal( outConfig->SrcRegId,
                        (uint32_t)outConfig->SrcMask << outConfig->SrcPos,
                        (uint32_t)rcc_ClkOutSrcConfig[ clkSource ].SrcVal << outConfig->SrcPos );

        gpioConfig.PortId           = outConfig->PortId;
        gpioConfig.PinId            = outConfig->PinId;
        gpioConfig.PinMode          = outConfig->PinMode;
        gpioConfig.PinPull          = GPIO_PIN_PULL_NONE;
        gpioConfig.PinSpeed         = GPIO_PIN_SPEED_VERY_HIGH;
        gpioConfig.PinOutType       = GPIO_PIN_OUTPUT_PUSHPULL;
        gpioConfig.PinAltFunction   = outConfig->PinAltFunc;
        gpioConfig.PinActiveLevel   = GPIO_PIN_LEVEL_HIGH;

        (void)Gpio_Init( &gpioConfig );

        retState = RCC_REQUEST_OK;
    }
    else
    {
        /* Source does not belong to the clock output - nothing is changed */
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads source of a clock output
 *
 * \param outId     [in]:  Clock output
 * \param clkSource [out]: Source of the clock output (\ref RCC_CLK_SOURCE_NONE when disabled)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkOut_Get_ClockSource( rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t * const clkSource )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_CLK_OUT_CNT >  outId     ) &&
        ( RCC_NULL_PTR    != clkSource )    )
    {
        const rcc_ClkOutConfig_t * const outConfig = &rcc_ClkOutConfig[ outId ];
        uint32_t                         regValue  = Rcc_Get_RegVal( outConfig->SrcRegId,
                                                                     (uint32_t)outConfig->SrcMask << outConfig->SrcPos );

        if( ( RCC_CLK_OUT_LSCO == outId                          ) &&
            ( 0u               == ( regValue & RCC_CSR1_LSCOEN ) )    )
        {
            /* Disabled LSCO - source selection is not relevant */
            regValue = RCC_CLK_OUT_SRC_NONE;
        }
        else
        {
            /* Selection is used as read */
            regValue = regValue >> outConfig->SrcPos;
        }

        if( RCC_CLK_OUT_SRC_NONE == regValue )
        {
            *clkSource = RCC_CLK_SOURCE_NONE;
            retState   = RCC_REQUEST_OK;
        }
        else
        {
            for( rcc_ClkOut_Source_t srcIdx = RCC_CLK_SOURCE_NONE; RCC_CLK_SOURCE_CNT > srcIdx; srcIdx++ )
            {
                if( ( outId    == rcc_ClkOutSrcConfig[ srcIdx ].OutId  ) &&
                    ( regValue == rcc_ClkOutSrcConfig[ srcIdx ].SrcVal )    )
                {
                    *clkSource = srcIdx;
                    retState   = RCC_REQUEST_OK;
                    break;
                }
                else
                {
                    /* Continue with next record */
                }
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
 * \brief Sets divider of a clock output
 *
 * \param outId      [in]: Clock output
 * \param clkDivider [in]: Divider - power of two up to 128 / 1024 (MCO, MCO2), 1 (LSCO)
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR.
 */
rcc_RequestState_t Rcc_ClkOut_Set_ClockDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t clkDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_OUT_CNT <= outId )
    {
        retState = RCC_REQUEST_ERROR;
    }
    else if( 0u == rcc_ClkOutConfig[ outId ].PreMask )
    {
        /* Output without divider - only "not divided" is accepted */
        if( RCC_CLK_OUT_DIV_MIN == clkDivider )
        {
            retState = RCC_REQUEST_OK;
        }
        else
        {
            retState = RCC_REQUEST_ERROR;
        }
    }
    else
    {
        const rcc_BitPos_t prePos = rcc_ClkOutConfig[ outId ].PrePos;

        /* MCOPRE / MCO2PRE: n - divided by 2^n */
        for( uint32_t preVal = 0u; RCC_CLK_OUT_MCO_PRE_MAX >= preVal; preVal++ )
        {
            if( ( RCC_CLK_OUT_DIV_MIN << preVal ) == clkDivider )
            {
                Rcc_Set_RegVal( RCC_REG_CFGR,
                                (uint32_t)rcc_ClkOutConfig[ outId ].PreMask << prePos,
                                preVal << prePos );

                retState = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Divider not supported yet, keep error */
                retState = RCC_REQUEST_ERROR;
            }
        }
    }

    return ( retState );
}


/**
 * \brief Reads divider of a clock output
 *
 * \param outId      [in]:  Clock output
 * \param clkDivider [out]: Divider value
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK if request was
 *         success, otherwise returns \ref RCC_REQUEST_ERROR (also for reserved value).
 */
rcc_RequestState_t Rcc_ClkOut_Get_ClockDivider( rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t * const clkDivider )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_NULL_PTR    != clkDivider ) &&
        ( RCC_CLK_OUT_CNT >  outId      )    )
    {
        if( 0u == rcc_ClkOutConfig[ outId ].PreMask )
        {
            /* Output without divider */
            *clkDivider = RCC_CLK_OUT_DIV_MIN;

            retState = RCC_REQUEST_OK;
        }
        else
        {
            const rcc_BitPos_t prePos  = rcc_ClkOutConfig[ outId ].PrePos;
            const uint32_t     preMask = (uint32_t)rcc_ClkOutConfig[ outId ].PreMask << prePos;
            const uint32_t     preVal  = Rcc_Get_RegVal( RCC_REG_CFGR, preMask ) >> prePos;

            if( RCC_CLK_OUT_MCO_PRE_MAX >= preVal )
            {
                *clkDivider = RCC_CLK_OUT_DIV_MIN << preVal;

                retState = RCC_REQUEST_OK;
            }
            else
            {
                /* Reserved prescaler value */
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

/* =========================== LOCAL FUNCTIONS ============================== */

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
