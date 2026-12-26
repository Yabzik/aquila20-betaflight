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

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "platform.h"

#include "build/debug.h"

#include "common/utils.h"

#include "drivers/nvic.h"
#include "drivers/persistent.h"
#include "drivers/system.h"

#define CMU_BASE            0x40054000U
#define CMU_SCFGR           HC32_REG32(CMU_BASE + 0x20)
#define CMU_USBCKCFGR       HC32_REG8(CMU_BASE + 0x24)
#define CMU_CKSWR           HC32_REG8(CMU_BASE + 0x26)
#define CMU_PLLCR           HC32_REG8(CMU_BASE + 0x2A)
#define CMU_UPLLCR          HC32_REG8(CMU_BASE + 0x2E)
#define CMU_XTALCR          HC32_REG8(CMU_BASE + 0x32)
#define CMU_OSCSTBSR        HC32_REG8(CMU_BASE + 0x3C)
#define CMU_XTALSTBCR       HC32_REG8(CMU_BASE + 0xA2)
#define CMU_PLLCFGR         HC32_REG32(CMU_BASE + 0x100)
#define CMU_UPLLCFGR        HC32_REG32(CMU_BASE + 0x104)
#define CMU_XTALCFGR        HC32_REG8(CMU_BASE + 0x410)
#define PWC_PWRC2           HC32_REG8(0x40054402)
#define PWC_MDSWCR          HC32_REG8(0x4005440F)
#define PWC_FPRC            HC32_REG16(0x400543FE)
#define SRAMC_WTCR          HC32_REG32(0x40050800)
#define SRAMC_WTPR          HC32_REG32(0x40050804)

#define CKSW_MPLL           5
#define OSC_XTAL_READY      (1U << 3)
#define OSC_MPLL_READY      (1U << 5)
#define OSC_UPLL_READY      (1U << 6)

uint32_t SystemCoreClock = 200000000;

void RCC_GetClocksFreq(RCC_ClocksTypeDef *clocks)
{
    clocks->SYSCLK_Frequency = SystemCoreClock;
}

static void spin(volatile uint32_t n)
{
    while (n--);
}

void hc32IrqAssign(IRQn_Type irqn, uint32_t source, uint32_t priority)
{
    NVIC_DisableIRQ(irqn);
    INTC->SEL[irqn] = source;
    NVIC_ClearPendingIRQ(irqn);
    NVIC_SetPriority(irqn, priority >> (8 - __NVIC_PRIO_BITS));
    NVIC_EnableIRQ(irqn);
}

// Drop everything a previous stage (the bootloader) may have left running
static void interruptsReset(void)
{
    SysTick->CTRL = 0;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk | SCB_ICSR_PENDSVCLR_Msk;
    for (unsigned i = 0; i < 5; i++) {
        NVIC->ICER[i] = 0xFFFFFFFF;
    }
    for (unsigned i = 0; i < ARRAYLEN(INTC->SEL); i++) {
        INTC->SEL[i] = INT_SRC_NONE;
    }
    for (unsigned i = 0; i < 5; i++) {
        NVIC->ICPR[i] = 0xFFFFFFFF;
    }
}

// 8 MHz crystal, 200 MHz core, PCLK1 and PCLK4 100 MHz, PCLK2 and PCLK3 50 MHz, 48 MHz for USB
static void clockInit(void)
{
    PWC_FPRC = 0xA503;          // unlock clock and power registers
    EFM->FAPRT = 0x0123;        // unlock flash interface registers
    EFM->FAPRT = 0x3210;

    if ((CMU_CKSWR & 7) != CKSW_MPLL) {
        CMU_SCFGR = 0x00112210;
        CMU_XTALSTBCR = 5;
        CMU_XTALCFGR = 0xB0;
        CMU_XTALCR = 0;
        while (!(CMU_OSCSTBSR & OSC_XTAL_READY));
        CMU_PLLCFGR = 0x11103100;
        CMU_PLLCR = 0;
        while (!(CMU_OSCSTBSR & OSC_MPLL_READY));

        SRAMC_WTPR = 0x77;
        SRAMC_WTCR = 0x11001111;
        SRAMC_WTPR = 0x76;
        EFM->FRMC = 0x50;       // 5 wait states

        // high speed, high performance core voltage
        PWC_PWRC2 = (PWC_PWRC2 & 0xC0) | 0x0F;
        PWC_MDSWCR = 0x10;
        spin(4000);

        // The reference manual wants the peripheral clocks off while the system clock changes by this much
        const uint32_t fcg0 = PWC_FCG0, fcg1 = PWC_FCG1, fcg2 = PWC_FCG2, fcg3 = PWC_FCG3;
        PWC_FCG0 = 0xFFFFFA0E;
        PWC_FCG1 = 0xFFFFFFFF;
        PWC_FCG2 = 0xFFFFFFFF;
        PWC_FCG3 = 0xFFFFFFFF;
        spin(1000);
        CMU_CKSWR = CKSW_MPLL;
        spin(2000);
        PWC_FCG0 = fcg0;
        PWC_FCG1 = fcg1;
        PWC_FCG2 = fcg2;
        PWC_FCG3 = fcg3;
    }

    if (CMU_UPLLCR & 1) {
        CMU_UPLLCFGR = 0x66605301;
        CMU_UPLLCR = 0;
    }
    while (!(CMU_OSCSTBSR & OSC_UPLL_READY));
    CMU_USBCKCFGR = 0xB0;

    EFM->FRMC = 0x50 | EFM_FRMC_CRST;
    EFM->FRMC = 0x50 | EFM_FRMC_CACHE;
    EFM->FAPRT = 0;             // lock flash registers again
}

static void gpioInit(void)
{
    GPIO_PWPR = 0xA501;         // keep pin configuration writable
    GPIO_PCCR = 0xC000;         // input read wait for 200 MHz
    GPIO_PSPCR = 3;             // release the JTAG pins, keep SWD
}

/*
 * Update mode of the factory bootloader.
 *
 * It normally needs a button held at power-up. This repeats its start-up calls and continues in its main() right after
 * the button test. The addresses belong to one known bootloader, so it is identified first.
 */
#ifdef HC32_BETAFPV_BOOTLOADER
static bool isKnownBootloader(void)
{
    const __IO uint32_t *vectors = (const __IO uint32_t *)0;
    __asm__ volatile ("" : "+r" (vectors));
    return vectors[0] == 0x1FFFAD08 && vectors[1] == 0x00000295 && vectors[0x48E8 / 4] == 0xF9CEF000;
}

__attribute__((used, noreturn, noinline, naked, section(".boothop"))) static void bootloaderHop(void)
{
    __asm__ volatile (
        "cpsid i                        \n"
        "ldr r0, =0xE000ED08            \n"
        "movs r1, #0                    \n"
        "str r1, [r0]                   \n"
        "ldr r0, =0x1FFFAD08            \n"
        "msr msp, r0                    \n"
        "movw r3, #0x3A69               \n" // its SystemInit, enables the FPU
        "blx r3                         \n"
        "movw r0, #0x701C               \n" // unpack .data
        "ldr r0, [r0]                   \n"
        "movw r1, #0x8000               \n"
        "movt r1, #0x1FFF               \n"
        "mov.w r2, #0x180               \n"
        "movw r3, #0x066D               \n"
        "blx r3                         \n"
        "movw r0, #0x710C               \n" // clear .bss
        "ldr r1, =0x1FFF8180            \n"
        "movw r2, #0x2B88               \n"
        "movw r3, #0x46D3               \n"
        "blx r3                         \n"
        "movw r3, #0x399D               \n" // core clock variable, its delays depend on it
        "blx r3                         \n"
        "sub sp, #0x18                  \n" // the frame main() expects
        "sub.w sp, sp, #0x4C8           \n"
        "movs r0, #0xC7                 \n"
        "movw r3, #0x2BF9               \n"
        "blx r3                         \n"
        "movs r0, #1                    \n"
        "movw r3, #0x1629               \n"
        "blx r3                         \n"
        "cpsie i                        \n"
        "mov.w r0, #1000                \n"
        "movw r3, #0x390D               \n"
        "blx r3                         \n"
        "movw r3, #0x077D               \n"
        "blx r3                         \n"
        "movw r3, #0x48E9               \n"
        "bx r3                          \n"
        ".ltorg                         \n"
    );
}

// The bootloader's RAM overlaps ours, so the hop runs from a spot above it
static void jumpToBootloader(void)
{
    extern uint32_t __boothop_start[], __boothop_end[];
    uint32_t * const target = (uint32_t *)0x20021000;

    __disable_irq();
    for (unsigned i = 0; &__boothop_start[i] < __boothop_end; i++) {
        ((__IO uint32_t *)target)[i] = __boothop_start[i];
    }
    __DSB();
    __ISB();
    ((void (*)(void))((uintptr_t)target | 1))();
    while (1);
}
#endif

static void checkForBootLoaderRequest(void)
{
    if (persistentObjectRead(PERSISTENT_OBJECT_RESET_REASON) != RESET_BOOTLOADER_REQUEST_ROM) {
        return;
    }
    persistentObjectWrite(PERSISTENT_OBJECT_RESET_REASON, RESET_NONE);

#ifdef HC32_BETAFPV_BOOTLOADER
    if (isKnownBootloader()) {
        jumpToBootloader();
    }
#endif
}

void systemReset(void)
{
    __disable_irq();
    NVIC_SystemReset();
}

void systemResetToBootloader(bootloaderRequestType_e requestType)
{
    UNUSED(requestType);
    persistentObjectWrite(PERSISTENT_OBJECT_RESET_REASON, RESET_BOOTLOADER_REQUEST_ROM);
    systemReset();
}

bool isMPUSoftReset(void)
{
    return cachedResetFlags & RMU_RSTF0_SWRF;
}

// First code after reset, called with interrupts masked and before .data and .bss are set up
void SystemInit(void)
{
    SCB->CPACR |= 0xFU << 20;   // enable the FPU
    __DSB();
    __ISB();
    interruptsReset();
    clockInit();
}

void systemInit(void)
{
    persistentObjectInit();
    checkForBootLoaderRequest();

    gpioInit();

    NVIC_SetPriorityGrouping(NVIC_PRIORITY_GROUPING >> 8);

    cachedResetFlags = RMU_RSTF0;
    PWC_FPRC = 0xA503;
    RMU_RSTF0 |= RMU_RSTF0_CLRF;

    cycleCounterInit();
    SysTick_Config(SystemCoreClock / 1000);
    __enable_irq();
}

void debugInit(void)
{
    // PB3 is free for SPI since gpioInit(), nothing to do
}
