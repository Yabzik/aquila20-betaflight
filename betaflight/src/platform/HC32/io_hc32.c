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

#include "platform.h"

#include "drivers/io.h"
#include "drivers/io_impl.h"
#include "platform/io_hc32.h"

#include "common/utils.h"

static const uint16_t ioDefUsedMask[DEFIO_PORT_USED_COUNT] = { DEFIO_PORT_USED_LIST };
static const uint8_t ioDefUsedOffset[DEFIO_PORT_USED_COUNT] = { DEFIO_PORT_OFFSET_LIST };

// Betaflight port index to hardware port index. Ports F and G do not exist.
static unsigned hwPort(unsigned port)
{
    return port >= 5 ? 5 : port;
}

static GPIO_TypeDef *ioGpio(IO_t io)
{
    return (GPIO_TypeDef *)IO_Rec(io)->gpio;
}

static unsigned ioHwPort(IO_t io)
{
    return ((uintptr_t)ioGpio(io) - GPIO_PORT_BASE) / GPIO_PORT_STRIDE;
}

void IOInitGlobal(void)
{
    ioRec_t *ioRec = ioRecs;

    for (unsigned port = 0; port < ARRAYLEN(ioDefUsedMask); port++) {
        for (unsigned pin = 0; pin < 16; pin++) {
            if (ioDefUsedMask[port] & (1 << pin)) {
                ioRec->gpio = (gpioResource_t *)(GPIO_PORT_BASE + hwPort(port) * GPIO_PORT_STRIDE);
                ioRec->pin = 1 << pin;
                ioRec++;
            }
        }
    }
}

IO_t IOGetByTag(ioTag_t tag)
{
    const int portIdx = DEFIO_TAG_GPIOID(tag);
    const int pinIdx = DEFIO_TAG_PIN(tag);

    if (portIdx < 0 || portIdx >= DEFIO_PORT_USED_COUNT) {
        return NULL;
    }
    if (!(ioDefUsedMask[portIdx] & (1 << pinIdx))) {
        return NULL;
    }
    const int offset = popcount(((1 << pinIdx) - 1) & ioDefUsedMask[portIdx]);
    return ioRecs + offset + ioDefUsedOffset[portIdx];
}

int IO_GPIOPortIdx(IO_t io)
{
    if (!io) {
        return -1;
    }
    const unsigned port = ioHwPort(io);
    return port == 5 ? 7 : port;    // port H
}

int IO_GPIO_PortSource(IO_t io)
{
    return IO_GPIOPortIdx(io);
}

// zero based pin index
int IO_GPIOPinIdx(IO_t io)
{
    if (!io) {
        return -1;
    }
    return 31 - __builtin_clz(IO_Pin(io));
}

int IO_GPIO_PinSource(IO_t io)
{
    return IO_GPIOPinIdx(io);
}

uint32_t IO_EXTI_Line(IO_t io)
{
    return io ? IO_Pin(io) : 0;
}

bool IORead(IO_t io)
{
    return io && (ioGpio(io)->PIDR & IO_Pin(io));
}

void IOWrite(IO_t io, bool hi)
{
    if (hi) {
        IOHi(io);
    } else {
        IOLo(io);
    }
}

FAST_CODE void IOHi(IO_t io)
{
    if (io) {
        ioGpio(io)->POSR = IO_Pin(io);
    }
}

FAST_CODE void IOLo(IO_t io)
{
    if (io) {
        ioGpio(io)->PORR = IO_Pin(io);
    }
}

void IOToggle(IO_t io)
{
    if (io) {
        ioGpio(io)->POTR = IO_Pin(io);
    }
}

__IO uint16_t *hc32IoPcr(IO_t io)
{
    return &HC32_PCR(ioHwPort(io), IO_GPIOPinIdx(io));
}

void IOConfigGPIOAF(IO_t io, ioConfig_t cfg, uint8_t af)
{
    if (!io) {
        return;
    }

    __IO uint16_t *pcr = hc32IoPcr(io);
    uint16_t value = *pcr & PCR_POUT;   // keep the output latch, callers set the level first
    if (cfg & HC32_IOCFG_OUT) {
        value |= PCR_POUTE;
    }
    if (cfg & HC32_IOCFG_OD) {
        value |= PCR_NOD;
    }
    if (cfg & HC32_IOCFG_PU) {
        value |= PCR_PUU;
    }
    if (cfg & HC32_IOCFG_FAST) {
        value |= PCR_DRV_HIGH;
    }
    HC32_PFSR(ioHwPort(io), IO_GPIOPinIdx(io)) = af;
    *pcr = value;
}

void IOConfigGPIO(IO_t io, ioConfig_t cfg)
{
    IOConfigGPIOAF(io, cfg, 0);
}

void hc32IoConfigAnalog(IO_t io)
{
    if (io) {
        IOConfigGPIOAF(io, IOCFG_IN_FLOATING, 0);
        *hc32IoPcr(io) = PCR_DDIS;
    }
}
