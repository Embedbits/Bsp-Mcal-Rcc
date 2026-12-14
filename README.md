# RCC MCAL Module for STM32C0

This module provides an abstraction layer for the Reset and Clock Control (RCC) peripheral on STM32C0 microcontrollers.  
It is part of the **MCAL (Microcontroller Abstraction Layer)** and allows safe and portable configuration of system clocks, peripheral clocks, low-power states, and reset management.

Supported MCUs: STM32C011, C031, C051, C071, C091, C092 (Cortex-M0+, maximal SYSCLK 48 MHz).
Peripherals and kernel clock sources not present on the selected MCU are excluded at compile time
(enumerators are guarded by RCC register bit definitions of the device header).

---

## Features

- Module initialization and de-initialization
- Peripheral clock enable/disable and state management
- Peripheral reset handling
- Power and sleep state configuration
- Clock sources configuration (HSE, HSI48 with outputs HSISYS / HSIKER, HSIUSB48 on STM32C071, LSE, LSI)
- RTC clock source selection (HSE / 32, LSE, LSI)
- Kernel clock multiplexers (USART1, I2C1, I2S1, ADC, FDCAN1 on STM32C092, USB on STM32C071, RTC)
- System clock divider (SYSDIV on STM32C051 / C071 / C091 / C092) and bus clock dividers (AHB, APB)
- Flash latency, prefetch and instruction cache
- SysTick interval configuration
- Clock outputs MCO (PA8), MCO2 (PA10) and LSCO (PA2)
- Reset source flags
- No PLL and no voltage scaling on STM32C0 - the PLL functions and `Rcc_Set_PwrRange()` of the common
  interface return `RCC_REQUEST_ERROR`

---

## Public API

The public API (`Rcc_Port.h`) is common with other MCU families. Family specific are only the
enumerations and configuration structures (`Rcc_Types.h`).

### Module Management
- `rcc_ModuleVersion_t Rcc_Get_ModuleVersion(void)`
- `rcc_RequestState_t Rcc_Init(rcc_ConfigStruct_t * const clockConfig)`
- `void Rcc_Deinit(rcc_ConfigStruct_t * const clockConfig)`
- `void Rcc_Task(void)`
- `rcc_RequestState_t Rcc_Get_DefaultConfig(rcc_ConfigStruct_t * const clockConfig)`

Default configuration is valid for every STM32C0 MCU: SYSCLK = HCLK = PCLK = 48 MHz from HSISYS
(HSI48 not divided), SYSDIV 1, flash latency 1 wait state (calculated), HSIKER 16 MHz (HSIKERDIV 3,
reset value). HSE, LSE and clock outputs are not used - no external oscillator is started.

`Rcc_Init()` sets the flash latency to 1 wait state (safe for every frequency) and switches the system
clock to HSISYS before HSE is reconfigured. LSE (`LseClockType`) is only switched on - its start-up
is not waited for (`Rcc_Get_OscState()` reports the readiness); a running LSE with the same
configuration is kept. The expected system clock (source / SYSDIV) is checked against 48 MHz. The
flash latency is reduced to the value of the new clock at the end.

### Peripheral Clock Management
- `rcc_RequestState_t Rcc_Set_PeriphActive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Set_PeriphInactive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Get_PeriphState(rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState)`
- `rcc_RequestState_t Rcc_Get_PeriphClk(rcc_PeriphId_t periphId, rcc_FreqHz_t * const periphClk)`
- `rcc_RequestState_t Rcc_Get_PeriphClkSrc(rcc_PeriphId_t periphId, rcc_PeriphId_t * const periphClkSrc)`

Peripherals with a kernel clock multiplexer have one identifier per clock source
(eg. `RCC_PERIPH_USART1_PCLK`, `RCC_PERIPH_USART1_SYSCLK`, `RCC_PERIPH_USART1_HSIKER`,
`RCC_PERIPH_USART1_LSE`). `Rcc_Set_PeriphActive()` selects the source and starts the internal
oscillator of the selected kernel clock if it is not running yet (HSI48 for HSIKER, HSIUSB48, LSI).
External sources (HSE, LSE) are not started automatically. The multiplexer can be changed only while
the peripheral is disabled. `RCC_PERIPH_I2S1_xxx` select the I2S kernel clock of SPI1 (the bus clock is
enabled by `RCC_PERIPH_SPI1`); kernel clock of the external I2S_CKIN pin is not known
(`Rcc_Get_PeriphClk()` returns error). DMAMUX1 is clocked together with DMA1 (`RCC_PERIPH_DMA1`).

### Peripheral Reset Management
- `rcc_RequestState_t Rcc_Set_ResetActive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Set_ResetInactive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Get_ResetState(rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState)`

WWDG, RTC APB interface and RTC (RTC domain) have no reset control - reset activation returns error.

### Power and Sleep Management
- `rcc_RequestState_t Rcc_Set_SleepActive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Set_SleepInactive(rcc_PeriphId_t periphId)`
- `rcc_RequestState_t Rcc_Get_SleepState(rcc_PeriphId_t periphId, rcc_FunctionState_t * const funcState)`

SRAM has sleep mode clock control only.

### PLL Configuration
- `Rcc_Set_PllConfig()`, `Rcc_Get_PllInternalClk()`, `Rcc_Set_PllActive()`, `Rcc_Set_PllInactive()`,
  `Rcc_Get_PllState()`, `Rcc_Set_PllsSource()`, `Rcc_Get_PllsSource()`, `Rcc_Get_PllClk_OutP()` /
  `OutQ()` / `OutR()`

STM32C0 has no PLL (`RCC_PLL_CNT` is 0) - every PLL function returns `RCC_REQUEST_ERROR` without a
register access.

### Oscillators
- `rcc_RequestState_t Rcc_Set_OscActive(rcc_OscId_t oscId)`
- `rcc_RequestState_t Rcc_Set_OscInactive(rcc_OscId_t oscId)`
- `rcc_RequestState_t Rcc_Get_OscState(rcc_OscId_t oscId, rcc_FunctionState_t * const retState)`
- `rcc_RequestState_t Rcc_Set_OscDiv(rcc_OscId_t oscId, rcc_OscDiv_t oscDiv)`
- `rcc_RequestState_t Rcc_Get_OscDiv(rcc_OscId_t oscId, rcc_OscDiv_t * const oscDiv)`

| Oscillator         | Enable / ready      | Divider                                 |
|--------------------|---------------------|-----------------------------------------|
| `RCC_OSC_HSI`      | HSION / HSIRDY      | HSIDIV 1, 2, 4 ... 128 (HSISYS)         |
| `RCC_OSC_HSIKER`   | HSIKERON / HSIRDY   | HSIKERDIV 1 - 8 (HSIKER)                |
| `RCC_OSC_HSIUSB48` | HSIUSB48ON / RDY    | 1 (STM32C071 only)                      |
| `RCC_OSC_LSI`      | LSION / LSIRDY      | 1                                       |
| `RCC_OSC_LSE`      | LSEON / LSERDY      | 1 (switched on without waiting)         |

HSE is configured by `Rcc_Init()`. The RTC domain (LSE, RTC, LSCO in RCC_CSR1) has no write protection.

### RTC Clock Source
- `rcc_RequestState_t Rcc_Set_RtcClkSource(rcc_Rtc_ClkSource_t clkSource)`
- `rcc_RequestState_t Rcc_Get_RtcClkSource(rcc_Rtc_ClkSource_t * const clkSource)`

RTC clock source can be selected only once after RTC domain reset. HSE is divided by fixed 32.

### Clock Bus Configuration
- `rcc_RequestState_t Rcc_Set_ClkBusDivider(rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t clkBusDivider)`
- `rcc_RequestState_t Rcc_Get_ClkBusDivider(rcc_ClkBusId_t clkBusId, rcc_ClkBusDiv_t * const clkBusDivider)`
- `rcc_RequestState_t Rcc_Get_ClkBusClk(rcc_ClkBusId_t clkBusId, rcc_FreqHz_t * const clkBusFreq)`

Buses: `RCC_CLK_BUS_AHB` (HCLK, prescaler 1 - 512) and `RCC_CLK_BUS_APB` (PCLK, prescaler 1 - 16).
The timer clock TIMPCLK is PCLK for APB prescaler 1, otherwise 2 x PCLK.

### Flash and System Configuration
- `rcc_RequestState_t Rcc_Set_PwrRange(rcc_ConfigStruct_t * const clockConfig)` - not supported, returns error
- `rcc_RequestState_t Rcc_Set_FlashLatency(rcc_ConfigStruct_t * const clockConfig)`
- `rcc_RequestState_t Rcc_Set_FlashPrefetchActive(void)`
- `rcc_RequestState_t Rcc_Set_FlashPrefetchInactive(void)`
- `rcc_RequestState_t Rcc_Set_SysTickInterval(rcc_Time_ms_t sysTickInterval)`
- `rcc_RequestState_t Rcc_Get_SysTickInterval(rcc_Time_ms_t * const sysTickInterval)`

Flash wait states (RM0490 Table 14): 0 WS up to 24 MHz HCLK, 1 WS up to 48 MHz. The configured
`FlashLatency` is used as minimal value.

### Clock Outputs
- `rcc_RequestState_t Rcc_Set_ClkOutSource(rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t clkSource)`
- `rcc_RequestState_t Rcc_Get_ClkOutSource(rcc_ClkOut_Id_t outId, rcc_ClkOut_Source_t * const clkSource)`
- `rcc_RequestState_t Rcc_Set_ClkOutDivider(rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t clkDivider)`
- `rcc_RequestState_t Rcc_Get_ClkOutDivider(rcc_ClkOut_Id_t outId, rcc_ClkOut_Div_t * const clkDivider)`

MCO (PA8, alternate function 0) and MCO2 (PA10, alternate function 3): SYSCLK, HSI48, HSE, LSI, LSE,
HSIUSB48 (STM32C071), divider 1, 2, 4 ... 128 (STM32C011 / C031) or 1, 2, 4 ... 1024 (other devices).
The pins exist on every package of the family. LSCO (PA2, analog mode): LSI or LSE, no divider. LSCO is
in RTC domain - it keeps running after system reset. `RCC_CLK_SOURCE_NONE` leaves the output unchanged.

### Reset Source Flags
- `rcc_RequestState_t Rcc_Get_ResetSource(rcc_ResetSrc_t resetSrc, rcc_FlagState_t * const flagState)`
- `rcc_RequestState_t Rcc_Set_ResetSourceClear(void)`

Reset sources (RCC_CSR2): NRST pin, BOR / POR (PWRRSTF), software, IWDG, WWDG, low-power, option byte loader.

---

## Tests

- Unit tests (`Tests/UnitTests`) - all components with emulated RCC, FLASH and SysTick registers,
  HW model thread for oscillator ready flags, system clock switch and reset flag clearing, GPIO
  mocked. 62 tests pass on all 12 STM32C0 configurations (line coverage 95 %).
- Integration tests (`Tests/IntegrationTests`) - not run on hardware yet (no STM32C0 board in the
  integration test inventory).

---

## 🛠 CMake Integration

1. Include `Rcc_Lib` in your CMake library.
2. Include `Rcc_Port.h` in your project.
3. Link against the Rcc module implementation files.
4. Configure the module as needed for your hardware.

Dependencies: `Ral_Lib`, `Gpio_Lib` (clock output pins).

---

## License

This project is licensed under the **Creative Commons Attribution–NonCommercial 4.0 International (CC BY-NC 4.0)**.

You are free to use, modify, and share this work for **non-commercial purposes**, provided appropriate credit is given.

See [LICENSE.md](LICENSE.md) for full terms or visit [creativecommons.org/licenses/by-nc/4.0](https://creativecommons.org/licenses/by-nc/4.0/).

---

## Authors

- **Mr.Nobody** — [embedbits.com](https://embedbits.com)

Contributions are welcome! Please open a pull request.

---

## 🌐 Useful Links

- [STM32CubeIDE](https://www.st.com/en/development-tools/stm32cubeide.html)
- [Azure DevOps](https://azure.microsoft.com/en-us/services/devops/)
- [Embedbits Github](https://github.com/Embedbits)
- [CC BY-NC 4.0 License](https://creativecommons.org/licenses/by-nc/4.0/)
