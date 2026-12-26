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

#ifdef USE_EXTI

#include "drivers/exti.h"
#include "drivers/io_impl.h"
#include "drivers/nvic.h"
#include "platform/io_hc32.h"

// Pin n of any port drives line n, and IRQ n is assigned to line n
static extiCallbackRec_t *extiHandlers[16];

void EXTIInit(void)
{
    memset(extiHandlers, 0, sizeof(extiHandlers));
}

void EXTIHandlerInit(extiCallbackRec_t *self, extiHandlerCallback *fn)
{
    self->fn = fn;
}

void EXTIConfig(IO_t io, extiCallbackRec_t *cb, int irqPriority, ioConfig_t config, extiTrigger_t trigger)
{
    if (!io) {
        return;
    }
    const int line = IO_GPIOPinIdx(io);

    extiHandlers[line] = cb;
    EXTIDisable(io);
    IOConfigGPIO(io, config);

    // EIRQTRG: 0 falling, 1 rising, 2 both
    static const uint8_t triggers[] = {
        [BETAFLIGHT_EXTI_TRIGGER_RISING] = 1,
        [BETAFLIGHT_EXTI_TRIGGER_FALLING] = 0,
        [BETAFLIGHT_EXTI_TRIGGER_BOTH] = 2,
    };
    INTC->EIRQCR[line] = triggers[trigger];

    INTC->EIFCR = 1U << line;
    hc32IrqAssign((IRQn_Type)(EIRQ0_IRQn + line), INT_SRC_EIRQ0 + line, irqPriority);
}

void EXTIRelease(IO_t io)
{
    if (!io) {
        return;
    }
    EXTIDisable(io);
    extiHandlers[IO_GPIOPinIdx(io)] = NULL;
}

void EXTIEnable(IO_t io)
{
    if (!io) {
        return;
    }
    INTC->EIFCR = 1U << IO_GPIOPinIdx(io);
    *hc32IoPcr(io) |= PCR_INTE;
}

void EXTIDisable(IO_t io)
{
    if (!io) {
        return;
    }
    *hc32IoPcr(io) &= ~PCR_INTE;
    INTC->EIFCR = 1U << IO_GPIOPinIdx(io);
}

FAST_IRQ_HANDLER static void extiIrq(unsigned line)
{
    if (INTC->EIFR & (1U << line)) {
        INTC->EIFCR = 1U << line;
        if (extiHandlers[line]) {
            extiHandlers[line]->fn(extiHandlers[line]);
        }
    }
    __DSB();
}

#define EXTI_IRQ(n) void EIRQ##n##_Handler(void); FAST_IRQ_HANDLER void EIRQ##n##_Handler(void) { extiIrq(n); }
EXTI_IRQ(0)
EXTI_IRQ(1)
EXTI_IRQ(2)
EXTI_IRQ(3)
EXTI_IRQ(4)
EXTI_IRQ(5)
EXTI_IRQ(6)
EXTI_IRQ(7)
EXTI_IRQ(8)
EXTI_IRQ(9)
EXTI_IRQ(10)
EXTI_IRQ(11)
EXTI_IRQ(12)
EXTI_IRQ(13)
EXTI_IRQ(14)
EXTI_IRQ(15)

#endif // USE_EXTI
