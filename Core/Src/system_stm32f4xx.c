/**
  ******************************************************************************
  * @file    system_stm32f4xx.c
  * @brief   CMSIS Cortex-M4 Device Peripheral Access Layer System Source File
  *          for STM32F4xx devices.
  *
  * This file provides:
  *   - SystemInit()
  *   - SystemCoreClock
  *   - SystemCoreClockUpdate()
  *
  * The device starts from HSI (16 MHz) after reset. SystemInit() leaves the
  * clock on HSI; the application may configure PLL and bus clocks later.
  ******************************************************************************
  */

#include "stm32f4xx.h"

#if !defined(HSE_VALUE)
#define HSE_VALUE    ((uint32_t)8000000U)
#endif

#if !defined(HSI_VALUE)
#define HSI_VALUE    ((uint32_t)16000000U)
#endif

#if !defined(LSI_VALUE)
#define LSI_VALUE    ((uint32_t)32000U)
#endif

#if !defined(LSE_VALUE)
#define LSE_VALUE    ((uint32_t)32768U)
#endif

/* Uncomment and configure these if the vector table must be relocated. */
/* #define USER_VECT_TAB_ADDRESS */
/* #define VECT_TAB_SRAM */

#if defined(USER_VECT_TAB_ADDRESS)
#if defined(VECT_TAB_SRAM)
#define VECT_TAB_BASE_ADDRESS SRAM_BASE
#else
#define VECT_TAB_BASE_ADDRESS FLASH_BASE
#endif
#define VECT_TAB_OFFSET 0x00000000U
#endif

uint32_t SystemCoreClock = HSI_VALUE;

const uint8_t AHBPrescTable[16] =
{
  0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
  1U, 2U, 3U, 4U, 6U, 7U, 8U, 9U
};

const uint8_t APBPrescTable[8] =
{
  0U, 0U, 0U, 0U, 1U, 2U, 3U, 4U
};

/**
  * @brief  Setup the microcontroller system.
  *         Initialize the FPU and vector table location.
  *         The reset clock configuration remains HSI at 16 MHz.
  */
void SystemInit(void)
{
#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
  SCB->CPACR |= ((3UL << (10U * 2U)) | (3UL << (11U * 2U)));
#endif

  /* Reset the RCC clock configuration to the reset state. */
  RCC->CR |= RCC_CR_HSION;
  RCC->CFGR = 0x00000000U;
  RCC->CR &= ~(RCC_CR_HSEON | RCC_CR_CSSON | RCC_CR_PLLON);
  RCC->PLLCFGR = 0x24003010U;
  RCC->CIR = 0x00000000U;

#if defined(USER_VECT_TAB_ADDRESS)
  SCB->VTOR = VECT_TAB_BASE_ADDRESS | VECT_TAB_OFFSET;
#endif
}

/**
  * @brief  Update SystemCoreClock variable according to clock register values.
  *         Supports HSI, HSE and the main PLL clock as SYSCLK source.
  */
void SystemCoreClockUpdate(void)
{
  uint32_t sysclk = 0U;
  uint32_t pllm;
  uint32_t plln;
  uint32_t pllp;
  uint32_t pllsource;
  uint32_t hpre;

  /* Get SYSCLK source */
      switch (RCC->CFGR & RCC_CFGR_SWS)
      {
          case RCC_CFGR_SWS_HSI:
              sysclk = HSI_VALUE;
              break;

          case RCC_CFGR_SWS_HSE:
              sysclk = HSE_VALUE;
              break;

          case RCC_CFGR_SWS_PLL:
              pllm = RCC->PLLCFGR & RCC_PLLCFGR_PLLM;
              plln = (RCC->PLLCFGR & RCC_PLLCFGR_PLLN) >> 6U;
              pllp = (((RCC->PLLCFGR & RCC_PLLCFGR_PLLP) >> 16U) + 1U) * 2U;
              pllsource = RCC->PLLCFGR & RCC_PLLCFGR_PLLSRC;

              if (pllsource == RCC_PLLCFGR_PLLSRC_HSE)
              {
                  sysclk = (HSE_VALUE / pllm) * plln / pllp;
              }
              else
              {
                  sysclk = (HSI_VALUE / pllm) * plln / pllp;
              }
              break;

          default:
              sysclk = HSI_VALUE;
              break;
      }

      /* Apply AHB prescaler */
      hpre = (RCC->CFGR & RCC_CFGR_HPRE) >> 4U;

      SystemCoreClock = sysclk >> AHBPrescTable[hpre];
  }
