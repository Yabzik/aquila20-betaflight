/*
 * This file is part of Betaflight.
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Register definitions for the HC32F460 that this platform uses.
 * Names follow the reference manual. Only the registers needed by the drivers are listed.
 */

#pragma once

#include <stdint.h>

typedef enum {
    NonMaskableInt_IRQn   = -14,
    HardFault_IRQn        = -13,
    MemoryManagement_IRQn = -12,
    BusFault_IRQn         = -11,
    UsageFault_IRQn       = -10,
    SVCall_IRQn           = -5,
    DebugMonitor_IRQn     = -4,
    PendSV_IRQn           = -2,
    SysTick_IRQn          = -1,

    // IRQ 0..31 have no fixed source, INTC->SEL[n] selects one. The assignment below is this platform's choice.
    EIRQ0_IRQn            = 0,      // 0..15: external interrupt lines 0..15
    USBFS_IRQn            = 16,
    USART1_RX_IRQn        = 17,
    USART1_TX_IRQn        = 18,
    USART1_ERR_IRQn       = 19,
    USART3_RX_IRQn        = 20,
    USART3_TX_IRQn        = 21,
    USART3_ERR_IRQn       = 22,
} IRQn_Type;

#define __CM4_REV                 0x0001U
#define __MPU_PRESENT             1U
#define __NVIC_PRIO_BITS          4U
#define __Vendor_SysTickConfig    0U
#define __FPU_PRESENT             1U

#include "core_cm4.h"

// Interrupt sources (values for INTC->SEL)
#define INT_SRC_EIRQ0             0
#define INT_SRC_USBFS_GLB         275
#define INT_SRC_USART1_EI         278
#define INT_SRC_USART1_RI         279
#define INT_SRC_USART1_TI         280
#define INT_SRC_USART3_EI         288
#define INT_SRC_USART3_RI         289
#define INT_SRC_USART3_TI         290
#define INT_SRC_NONE              0x1FF

typedef struct {
    __IO uint32_t NMICR, NMIENR, NMIFR, NMICFR;
    __IO uint32_t EIRQCR[16];
    __IO uint32_t WUPEN, EIFR, EIFCR;
    __IO uint32_t SEL[128];
} INTC_TypeDef;

typedef struct {
    __IO uint32_t FAPRT, FSTP, FRMC, FWMC, FSR, FSCLR, FITE, FSWP, FPMTSW, FPMTEW;
    uint32_t RESERVED[10];
    __I uint32_t UQID[3];
} EFM_TypeDef;

// One GPIO port: data registers only. Pin configuration is in PCR/PFSR, see HC32_PCR.
typedef struct {
    __I uint16_t PIDR;
    uint16_t RESERVED;
    __IO uint16_t PODR, POER, POSR, PORR, POTR;
    uint16_t RESERVED2;
} GPIO_TypeDef;

typedef struct {
    __IO uint32_t DR, CR1;
    uint32_t RESERVED;
    __IO uint32_t CFG1;
    uint32_t RESERVED2;
    __IO uint32_t SR, CFG2;
} SPI_TypeDef;

typedef struct {
    __I uint32_t SR;
    __IO uint16_t TDR;
    __I uint16_t RDR;
    __IO uint32_t BRR, CR1, CR2, CR3, PR;
} USART_TypeDef;

typedef struct {
    __IO uint32_t EN;
    __I uint32_t INTSTAT[2];
    __IO uint32_t INTMASK[2];
    __IO uint32_t INTCLR[2];
    __IO uint32_t CHEN;
    uint32_t RESERVED[8];
    struct {
        __IO uint32_t SAR, DAR, DTCTL, RPT, SNSEQCTL, DNSEQCTL, LLP, CHCTL;
        __I uint32_t MONSAR, MONDAR, MONDTCTL, MONRPT, MONSNSEQCTL, MONDNSEQCTL;
        uint32_t RESERVED[2];
    } CH[4];
} HC32_DMA_TypeDef;

typedef struct {
    __IO uint16_t CNTER;
    uint16_t RESERVED;
    __IO uint16_t PERAR;
    uint16_t RESERVED2[61];
    __IO uint16_t BCSTR;
} HC32_TMRA_TypeDef;

_Static_assert(__builtin_offsetof(HC32_DMA_TypeDef, CH) == 0x40, "DMA layout");
_Static_assert(sizeof(((HC32_DMA_TypeDef *)0)->CH[0]) == 0x40, "DMA channel layout");
_Static_assert(__builtin_offsetof(HC32_TMRA_TypeDef, BCSTR) == 0x80, "Timer A layout");

#define INTC                      ((INTC_TypeDef *)0x40051000)
#define EFM                       ((EFM_TypeDef *)0x40010400)
#define SPI1                      ((SPI_TypeDef *)0x4001C000)
#define SPI2                      ((SPI_TypeDef *)0x4001C400)
#define SPI3                      ((SPI_TypeDef *)0x40020000)
#define SPI4                      ((SPI_TypeDef *)0x40020400)
#define USART1                    ((USART_TypeDef *)0x4001D000)
#define USART3                    ((USART_TypeDef *)0x40021000)
#define HC32_TMRA3                ((HC32_TMRA_TypeDef *)0x40015800)
#define HC32_DMA1                 ((HC32_DMA_TypeDef *)0x40053000)

#define HC32_REG8(addr)           (*(__IO uint8_t *)(addr))
#define HC32_REG16(addr)          (*(__IO uint16_t *)(addr))
#define HC32_REG32(addr)          (*(__IO uint32_t *)(addr))

// Flash interface
#define EFM_FRMC_CACHE            (1U << 16)
#define EFM_FRMC_CRST             (1U << 24)
#define EFM_FWMC_PEMODE           (1U << 0)
#define EFM_FWMC_PEMOD_PROGRAM    (1U << 4)
#define EFM_FWMC_PEMOD_ERASE      (4U << 4)
#define EFM_FSR_ERRORS            0x2FU
#define EFM_FSR_OPTEND            (1U << 4)
#define EFM_FSR_RDY               (1U << 8)

// GPIO. Hardware port index: A..E = 0..4, H = 5
#define GPIO_PORT_BASE            0x40053800U
#define GPIO_PORT_STRIDE          0x10U
#define GPIO_PSPCR                HC32_REG16(0x40053BF4)
#define GPIO_PCCR                 HC32_REG16(0x40053BF8)
#define GPIO_PWPR                 HC32_REG16(0x40053BFC)
#define HC32_PCR(port, pin)       HC32_REG16(0x40053C00U + (port) * 0x40U + (pin) * 4U)
#define HC32_PFSR(port, pin)      HC32_REG16(0x40053C02U + (port) * 0x40U + (pin) * 4U)

#define PCR_POUT                  (1U << 0)
#define PCR_POUTE                 (1U << 1)
#define PCR_NOD                   (1U << 2)
#define PCR_DRV_HIGH              (2U << 4)
#define PCR_PUU                   (1U << 6)
#define PCR_INTE                  (1U << 12)
#define PCR_DDIS                  (1U << 15)

// Peripheral clock gates: a cleared bit enables the clock
#define PWC_FCG0                  HC32_REG32(0x40048000)
#define PWC_FCG1                  HC32_REG32(0x40048004)
#define PWC_FCG2                  HC32_REG32(0x40048008)
#define PWC_FCG3                  HC32_REG32(0x4004800C)
#define PWC_FCG0PC                HC32_REG32(0x40048010)    // write protection of FCG0
#define FCG0PC_UNLOCK             0xA5A50001U
#define FCG0PC_LOCK               0xA5A50000U
#define FCG0_DMA1                 (1U << 14)
#define FCG0_AOS                  (1U << 17)
#define FCG2_TMRA3                (1U << 4)
#define FCG1_USBFS                (1U << 8)
#define FCG1_SPI1                 (1U << 16)
#define FCG1_SPI2                 (1U << 17)
#define FCG1_SPI3                 (1U << 18)
#define FCG1_SPI4                 (1U << 19)
#define FCG1_USART1               (1U << 24)
#define FCG1_USART3               (1U << 26)
#define FCG3_ADC1                 (1U << 0)

// DMA
#define DMA_DTCTL(block, count)   ((uint32_t)(block) | ((uint32_t)(count) << 16))
#define DMA_CHCTL_SINC            (1U << 0)
#define DMA_CHCTL_WORD            (2U << 8)
#define AOS_DMA1_TRGSEL(ch)       HC32_REG32(0x40010814U + (ch) * 4U)
#define EVT_TMRA3_OVF             262

// Timer A
#define TMRA_BCSTR_START          (1U << 0)
#define TMRA_BCSTR_UP             (1U << 1)

// Reset cause
#define RMU_RSTF0                 HC32_REG16(0x400540C0)
#define RMU_RSTF0_SWRF            (1U << 8)
#define RMU_RSTF0_CLRF            (1U << 15)

extern uint32_t SystemCoreClock;
#define HC32_PCLK1_HZ             100000000U    // SPI, USART and Timer A clock

void hc32IrqAssign(IRQn_Type irqn, uint32_t source, uint32_t priority);
