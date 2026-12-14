/**
 * \author Mr.Nobody
 * \file Rcc_ClkMux.c
 * \ingroup Rcc
 * \brief Rcc module ClkMux component functionality.
 *
 * The ClkMux component controls the peripheral kernel clock multiplexers
 * (clock source selection fields in the RCC CSR1, CCIPR and CCIPR2 registers). All
 * MCU specific knowledge is stored in the constant array rcc_ClkMuxConfig[];
 * the functions only look up a record and read or write the register field
 * described by that record.
 *
 * \par Structure of rcc_ClkMuxConfig[]
 * One record (rcc_ClkMuxConfigStruct_t), indexed by rcc_ClkMuxId_t
 * (Rcc_ClkMux.h), describes one selectable clock source of one clock
 * multiplexer:
 * - BlockId         - Peripheral block clocked through this multiplexer
 *                     (rcc_BlockList_t, Rcc.h).
 * - ClkMuxRegId     - RCC register containing the multiplexer field.
 * - ClkSrcPos       - Position of the multiplexer field in that register.
 * - ClkSrcMask      - Not shifted mask of the multiplexer field.
 * - ClkSrcVal       - Not shifted field value selecting this clock source.
 * - DefaultClkMuxId - Record holding the default (reset) selection of this
 *                     multiplexer.
 * The field items are filled by \ref RCC_CLK_MUX_FIELD from the CMSIS field
 * mask and the CMSIS value of the selection, so the value always belongs to the
 * field.
 *
 * Records belonging to one multiplexer form a group. They share the same
 * BlockId, ClkMuxRegId, field and DefaultClkMuxId and differ only in the
 * field value. Every group is wrapped in the same
 * "#if defined(<RCC enable bit>)" guard as the matching enumerators in
 * rcc_ClkMuxId_t and rcc_BlockList_t, so that the array always matches the
 * selected MCU.
 *
 * \par Rules for adding or changing records
 * - The records are indexed by rcc_ClkMuxId_t (designated initializers) and a
 *   _Static_assert verifies that the array has RCC_CLK_MUX_LIST_CNT records.
 * - DefaultClkMuxId must point to the first record of the group for the given
 *   BlockId (e.g. all RCC_CLK_MUX_RTC_xxx records point to
 *   RCC_CLK_MUX_RTC_NONE). The first record of the group must therefore
 *   describe the reset value of the multiplexer field.
 *   Rcc_ClkMux_Set_ClkActive() changes the multiplexer only if the field
 *   currently holds the value of the default record (i.e. the peripheral was
 *   released first) and Rcc_ClkMux_Set_ClkInactive() writes this value back.
 *
 * \note RTC multiplexer (RTCSEL) can be written only once after RTC domain
 *       reset (or LSE failure detection). Rcc_ClkMux_Set_ClkInactive() can not
 *       return it to default value - error is returned.
 *
 * \par Relation to other arrays of the Rcc module
 * - rcc_ConfigStruct[] (Rcc.c), indexed by rcc_PeriphId_t, is the entry point
 *   of the module. Each record binds a peripheral / clock source pair to its
 *   ClkMuxId (RCC_CLK_MUX_LIST_CNT if the peripheral has no multiplexer),
 *   BlockId and ClkSrcId. The BlockId stored in rcc_ClkMuxConfig[] must be
 *   equal to the BlockId of the rcc_ConfigStruct[] records which reference
 *   the same ClkMuxId.
 * - rcc_PeriphBlockConfig[] (Rcc.c), indexed by rcc_BlockList_t, provides
 *   the register bank and the enable / low power / reset bit positions of the
 *   peripheral block.
 * - rcc_RegBankConfig[] (Rcc.c) provides the enable, sleep and reset
 *   registers of the register bank (bus or RTC domain).
 * - rcc_PeriphClkSrcConfig[] (Rcc.c), indexed by rcc_ClkSrcId_t, provides the
 *   callbacks returning the frequency of the selected clock source.
 *
 */
/* ============================== INCLUDES ================================== */
#include "Rcc_ClkMux.h"                     /* Self include                   */
#include "Rcc_Port.h"                       /* Own port file include          */
#include "Rcc_Types.h"                      /* Module types definitions       */
#include "Rcc_Reg.h"                        /* Registry operations include    */
#include "Rcc.h"                            /* Module common header file      */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/* ============================== TYPEDEFS ================================== */

/**
 * \brief Clock multiplexer selection configuration structure
 */
typedef struct
{
    rcc_BlockList_t         BlockId;          /**< Peripheral block ID                  */
    rcc_RegId_t             ClkMuxRegId;      /**< Clock MUX register ID.               */
    rcc_BitPos_t            ClkSrcPos;        /**< Clock MUX field position.            */
    rcc_FieldVal_t          ClkSrcMask;       /**< Clock MUX field mask (not shifted).  */
    rcc_FieldVal_t          ClkSrcVal;        /**< Clock MUX value (not shifted).       */
    rcc_ClkMuxId_t          DefaultClkMuxId;  /**< Peripheral default configuration     */
}   rcc_ClkMuxConfigStruct_t;

/* ======================== FORWARD DECLARATIONS ============================ */

static uint32_t Rcc_ClkMux_Get_FieldMask( rcc_ClkMuxId_t clkMuxId );
static uint32_t Rcc_ClkMux_Get_FieldVal( rcc_ClkMuxId_t clkMuxId );

/* =============================== MACROS =================================== */

/** Field items of a record: CMSIS field mask name and CMSIS value (shifted) of the selection */
#define RCC_CLK_MUX_FIELD( fieldName, fieldVal )    .ClkSrcPos  = ( fieldName##_Pos ),                       \
                                                    .ClkSrcMask = ( fieldName##_Msk >> fieldName##_Pos ),     \
                                                    .ClkSrcVal  = ( ( fieldVal ) >> fieldName##_Pos )

/* ========================== EXPORTED VARIABLES ============================ */

/* =========================== LOCAL VARIABLES ============================== */

/** \brief Configuration array of MCU peripherals with available clock MUX. */
static const rcc_ClkMuxConfigStruct_t   rcc_ClkMuxConfig[ ] =
{
    /*----------------------------- System core ------------------------------*/
  [RCC_CLK_MUX_RTC_NONE      ] = { .BlockId = RCC_BLOCK_RTC   , .ClkMuxRegId = RCC_REG_CSR1  , RCC_CLK_MUX_FIELD( RCC_CSR1_RTCSEL    , 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_RTC_NONE     },
  [RCC_CLK_MUX_RTC_LSE       ] = { .BlockId = RCC_BLOCK_RTC   , .ClkMuxRegId = RCC_REG_CSR1  , RCC_CLK_MUX_FIELD( RCC_CSR1_RTCSEL    , RCC_CSR1_RTCSEL_0     ), .DefaultClkMuxId = RCC_CLK_MUX_RTC_NONE     },
  [RCC_CLK_MUX_RTC_LSI       ] = { .BlockId = RCC_BLOCK_RTC   , .ClkMuxRegId = RCC_REG_CSR1  , RCC_CLK_MUX_FIELD( RCC_CSR1_RTCSEL    , RCC_CSR1_RTCSEL_1     ), .DefaultClkMuxId = RCC_CLK_MUX_RTC_NONE     },
  [RCC_CLK_MUX_RTC_HSE_DIV32 ] = { .BlockId = RCC_BLOCK_RTC   , .ClkMuxRegId = RCC_REG_CSR1  , RCC_CLK_MUX_FIELD( RCC_CSR1_RTCSEL    , RCC_CSR1_RTCSEL       ), .DefaultClkMuxId = RCC_CLK_MUX_RTC_NONE     },

    /*----------------------------- Connectivity -----------------------------*/
  [RCC_CLK_MUX_I2S1_SYSCLK   ] = { .BlockId = RCC_BLOCK_I2S1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2S1SEL  , 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_I2S1_SYSCLK  },
  [RCC_CLK_MUX_I2S1_HSIKER   ] = { .BlockId = RCC_BLOCK_I2S1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2S1SEL  , RCC_CCIPR_I2S1SEL_1   ), .DefaultClkMuxId = RCC_CLK_MUX_I2S1_SYSCLK  },
  [RCC_CLK_MUX_I2S1_I2S_CKIN ] = { .BlockId = RCC_BLOCK_I2S1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2S1SEL  , RCC_CCIPR_I2S1SEL     ), .DefaultClkMuxId = RCC_CLK_MUX_I2S1_SYSCLK  },
  [RCC_CLK_MUX_I2C1_PCLK     ] = { .BlockId = RCC_BLOCK_I2C1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2C1SEL  , 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_I2C1_PCLK    },
  [RCC_CLK_MUX_I2C1_SYSCLK   ] = { .BlockId = RCC_BLOCK_I2C1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2C1SEL  , RCC_CCIPR_I2C1SEL_0   ), .DefaultClkMuxId = RCC_CLK_MUX_I2C1_PCLK    },
  [RCC_CLK_MUX_I2C1_HSIKER   ] = { .BlockId = RCC_BLOCK_I2C1  , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_I2C1SEL  , RCC_CCIPR_I2C1SEL_1   ), .DefaultClkMuxId = RCC_CLK_MUX_I2C1_PCLK    },
  [RCC_CLK_MUX_USART1_PCLK   ] = { .BlockId = RCC_BLOCK_USART1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_USART1SEL, 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_USART1_PCLK  },
  [RCC_CLK_MUX_USART1_SYSCLK ] = { .BlockId = RCC_BLOCK_USART1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_USART1SEL, RCC_CCIPR_USART1SEL_0 ), .DefaultClkMuxId = RCC_CLK_MUX_USART1_PCLK  },
  [RCC_CLK_MUX_USART1_HSIKER ] = { .BlockId = RCC_BLOCK_USART1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_USART1SEL, RCC_CCIPR_USART1SEL_1 ), .DefaultClkMuxId = RCC_CLK_MUX_USART1_PCLK  },
  [RCC_CLK_MUX_USART1_LSE    ] = { .BlockId = RCC_BLOCK_USART1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_USART1SEL, RCC_CCIPR_USART1SEL   ), .DefaultClkMuxId = RCC_CLK_MUX_USART1_PCLK  },
#if defined(RCC_CCIPR_FDCAN1SEL)
  [RCC_CLK_MUX_FDCAN1_PCLK   ] = { .BlockId = RCC_BLOCK_FDCAN1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_FDCAN1SEL, 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_FDCAN1_PCLK  },
  [RCC_CLK_MUX_FDCAN1_HSIKER ] = { .BlockId = RCC_BLOCK_FDCAN1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_FDCAN1SEL, RCC_CCIPR_FDCAN1SEL_0 ), .DefaultClkMuxId = RCC_CLK_MUX_FDCAN1_PCLK  },
  [RCC_CLK_MUX_FDCAN1_HSE    ] = { .BlockId = RCC_BLOCK_FDCAN1, .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_FDCAN1SEL, RCC_CCIPR_FDCAN1SEL_1 ), .DefaultClkMuxId = RCC_CLK_MUX_FDCAN1_PCLK  },
#endif /* RCC_CCIPR_FDCAN1SEL */
#if defined(RCC_CCIPR2_USBSEL)
  [RCC_CLK_MUX_USB_HSIUSB48  ] = { .BlockId = RCC_BLOCK_USB   , .ClkMuxRegId = RCC_REG_CCIPR2, RCC_CLK_MUX_FIELD( RCC_CCIPR2_USBSEL  , 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_USB_HSIUSB48 },
  [RCC_CLK_MUX_USB_HSE       ] = { .BlockId = RCC_BLOCK_USB   , .ClkMuxRegId = RCC_REG_CCIPR2, RCC_CLK_MUX_FIELD( RCC_CCIPR2_USBSEL  , RCC_CCIPR2_USBSEL     ), .DefaultClkMuxId = RCC_CLK_MUX_USB_HSIUSB48 },
#endif /* RCC_CCIPR2_USBSEL */

    /*-------------------------------- Analog --------------------------------*/
  [RCC_CLK_MUX_ADC_SYSCLK    ] = { .BlockId = RCC_BLOCK_ADC   , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_ADCSEL   , 0u                    ), .DefaultClkMuxId = RCC_CLK_MUX_ADC_SYSCLK   },
  [RCC_CLK_MUX_ADC_HSIKER    ] = { .BlockId = RCC_BLOCK_ADC   , .ClkMuxRegId = RCC_REG_CCIPR , RCC_CLK_MUX_FIELD( RCC_CCIPR_ADCSEL   , RCC_CCIPR_ADCSEL_1    ), .DefaultClkMuxId = RCC_CLK_MUX_ADC_SYSCLK   },
};

_Static_assert( (sizeof(rcc_ClkMuxConfig) / sizeof(rcc_ClkMuxConfigStruct_t)) == RCC_CLK_MUX_LIST_CNT, "Rcc_ClkMux: rcc_ClkMuxConfig has incorrect size." );

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Initializes peripheral clock multiplexer module.
 *
 * The configuration array is checked at compile time (indexes by designated
 * initializers, field values by \ref RCC_CLK_MUX_FIELD), nothing is checked
 * at run time.
 *
 * \return State of request execution. Returns \ref RCC_REQUEST_OK.
 */
rcc_RequestState_t Rcc_ClkMux_Init( void )
{
    return ( RCC_REQUEST_OK );
}


/**
 * \brief De-initializes peripheral clock multiplexer module.
 */
void Rcc_ClkMux_Deinit( void )
{
    return;
}


/**
 * \brief Main task of peripheral clock multiplexer module.
 */
void Rcc_ClkMux_Task( void )
{
    return;
}


/**
 * \brief Sets the peripheral clock multiplexer to required clock source.
 *
 * \warning To change the clock source of a peripheral, first the peripheral
 * must be disabled by setting the clock multiplexer to its default value.
 * Selection of the already selected clock source is accepted.
 *
 * \param clkMuxId [in]: Peripheral clock source identifier
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_ClkMux_Set_ClkActive( rcc_ClkMuxId_t clkMuxId  )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_MUX_LIST_CNT > clkMuxId )
    {
        const uint32_t    ctrlRegVal        = Rcc_ClkMux_Get_FieldVal( clkMuxId );
        const uint32_t    ctrlRegMask       = Rcc_ClkMux_Get_FieldMask( clkMuxId );
        const rcc_RegId_t ctrlRegId         = rcc_ClkMuxConfig[ clkMuxId ].ClkMuxRegId;
        const uint32_t    defaultCtrlRegVal = Rcc_ClkMux_Get_FieldVal( rcc_ClkMuxConfig[ clkMuxId ].DefaultClkMuxId );

        /* Check if the clock multiplexer is set to default value (or already to required value). */
        const uint32_t actualRegVal = Rcc_Get_RegVal( ctrlRegId, ctrlRegMask );

        if( actualRegVal == ctrlRegVal )
        {
            /* Required clock source is already selected */
            retState = RCC_REQUEST_OK;
        }
        else if( actualRegVal == defaultCtrlRegVal )
        {
            Rcc_Set_RegVal( ctrlRegId, ctrlRegMask, ctrlRegVal );

            retState = Rcc_Wait_RegVal( ctrlRegId, ctrlRegMask, ctrlRegVal );
        }
        else
        {
            /* To configure the clock multiplexer, first set it to default
             * value by disabling peripheral. */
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
 * \brief Sets the peripheral clock multiplexer to default clock source.
 *
 * \param clkMuxId [in]: Peripheral clock source identifier
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error (write-once field RTCSEL keeps the value).
 */
rcc_RequestState_t Rcc_ClkMux_Set_ClkInactive( rcc_ClkMuxId_t clkMuxId  )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( RCC_CLK_MUX_LIST_CNT > clkMuxId )
    {
        const uint32_t    ctrlRegMask       = Rcc_ClkMux_Get_FieldMask( clkMuxId );
        const rcc_RegId_t ctrlRegId         = rcc_ClkMuxConfig[ clkMuxId ].ClkMuxRegId;
        const uint32_t    defaultCtrlRegVal = Rcc_ClkMux_Get_FieldVal( rcc_ClkMuxConfig[ clkMuxId ].DefaultClkMuxId );

        Rcc_Set_RegVal( ctrlRegId, ctrlRegMask, defaultCtrlRegVal );

        retState = Rcc_Wait_RegVal( ctrlRegId, ctrlRegMask, defaultCtrlRegVal );
    }
    else
    {
        retState = RCC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Returns the peripheral clock multiplexer for required clock source.
 *
 * \param clkMuxIdIn [in]: Any clock multiplexer ID of the peripheral (identifies the multiplexer), value from \ref rcc_ClkMuxId_t.
 * \param clkMuxId  [out]: Peripheral clock source identifier
 *
 * \return State of request execution. Returns "OK" if request was success,
 *         otherwise return error.
 */
rcc_RequestState_t Rcc_ClkMux_Get_ClkSrc( rcc_ClkMuxId_t clkMuxIdIn, rcc_ClkMuxId_t * const clkMuxId )
{
    rcc_RequestState_t retState = RCC_REQUEST_ERROR;

    if( ( RCC_NULL_PTR         != clkMuxId   ) &&
        ( RCC_CLK_MUX_LIST_CNT >  clkMuxIdIn )    )
    {
        const rcc_ClkMuxId_t  defaultClkMux = rcc_ClkMuxConfig[ clkMuxIdIn ].DefaultClkMuxId;
        const rcc_BlockList_t blockId       = rcc_ClkMuxConfig[ clkMuxIdIn ].BlockId;

        /* Actual multiplexer value is searched in consecutive entries of the same multiplexer */
        const uint32_t actualRegVal = Rcc_Get_RegVal( rcc_ClkMuxConfig[ clkMuxIdIn ].ClkMuxRegId,
                                                      Rcc_ClkMux_Get_FieldMask( clkMuxIdIn ) );

        *clkMuxId = RCC_CLK_MUX_LIST_CNT;

        for( rcc_ClkMuxId_t muxId = defaultClkMux; ( RCC_CLK_MUX_LIST_CNT > muxId                               ) &&
                                                   ( blockId       == rcc_ClkMuxConfig[ muxId ].BlockId         ) &&
                                                   ( defaultClkMux == rcc_ClkMuxConfig[ muxId ].DefaultClkMuxId );    muxId ++ )
        {
            const uint32_t muxRegVal = Rcc_ClkMux_Get_FieldVal( muxId );

            if( muxRegVal == actualRegVal )
            {
                *clkMuxId = muxId;
                retState  = RCC_REQUEST_OK;
                break;
            }
            else
            {
                /* Continue with next entry of the block */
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
 * \brief Mask of the multiplexer field in its register
 *
 * \param clkMuxId [in]: Valid clock multiplexer ID
 *
 * \return Field mask (shifted)
 */
static uint32_t Rcc_ClkMux_Get_FieldMask( rcc_ClkMuxId_t clkMuxId )
{
    return ( (uint32_t)rcc_ClkMuxConfig[ clkMuxId ].ClkSrcMask << rcc_ClkMuxConfig[ clkMuxId ].ClkSrcPos );
}


/**
 * \brief Register value of the multiplexer field selecting the clock source
 *
 * \param clkMuxId [in]: Valid clock multiplexer ID
 *
 * \return Field value (shifted)
 */
static uint32_t Rcc_ClkMux_Get_FieldVal( rcc_ClkMuxId_t clkMuxId )
{
    return ( (uint32_t)rcc_ClkMuxConfig[ clkMuxId ].ClkSrcVal << rcc_ClkMuxConfig[ clkMuxId ].ClkSrcPos );
}

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
