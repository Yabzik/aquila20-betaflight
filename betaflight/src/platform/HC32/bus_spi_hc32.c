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
 * SPI master, polled. DMA is not implemented yet.
 */

#include <stdbool.h>
#include <stdint.h>

#include "platform.h"

#ifdef USE_SPI

#include "common/maths.h"
#include "common/utils.h"

#include "drivers/bus.h"
#include "drivers/bus_spi.h"
#include "drivers/bus_spi_impl.h"
#include "drivers/io.h"
#include "drivers/io_def.h"
#include "drivers/system.h"

#include "pg/bus_spi.h"

#define SPI_CR1_SPIMDS      (1U << 0)   // 3 wires, chip select is a GPIO
#define SPI_CR1_MSTR        (1U << 3)
#define SPI_CR1_SPE         (1U << 6)
#define SPI_SR_OVRERF       (1U << 0)
#define SPI_SR_RDFF         (1U << 7)
#define SPI_CFG2_MODE3      3U
#define SPI_CFG2_MBR_SHIFT  2
#define SPI_CFG2_DSIZE_8    (4U << 8)

// Pin functions. The combinations are the ones the board uses, the chip can route SPI to other pins too.
const spiHardware_t spiHardware[] = {
    {
        .device = SPIDEV_1,
        .reg = (spiResource_t *)SPI1,
        .sckPins = { { DEFIO_TAG_E(PA5), 0x2B } },
        .misoPins = { { DEFIO_TAG_E(PA6), 0x29 } },
        .mosiPins = { { DEFIO_TAG_E(PA7), 0x28 } },
    },
    {
        .device = SPIDEV_2,
        .reg = NULL,
    },
    {
        .device = SPIDEV_3,
        .reg = (spiResource_t *)SPI3,
        .sckPins = { { DEFIO_TAG_E(PB7), 0x2B } },
        .misoPins = { { DEFIO_TAG_E(PB3), 0x29 } },
        .mosiPins = { { DEFIO_TAG_E(PB6), 0x28 } },
    },
    {
        .device = SPIDEV_4,
        .reg = (spiResource_t *)SPI4,
        .sckPins = { { DEFIO_TAG_E(PB13), 0x2F } },
        .misoPins = { { DEFIO_TAG_E(PB14), 0x2D } },
        .mosiPins = { { DEFIO_TAG_E(PB15), 0x2C } },
    },
};

static const uint32_t spiClockGate[SPIDEV_COUNT] = { FCG1_SPI1, FCG1_SPI2, FCG1_SPI3, FCG1_SPI4 };

void spiPinConfigure(const struct spiPinConfig_s *pConfig)
{
    for (size_t i = 0; i < ARRAYLEN(spiHardware); i++) {
        const spiHardware_t *hw = &spiHardware[i];
        if (!hw->reg) {
            continue;
        }

        const spiDevice_e device = hw->device;
        spiDevice_t *pDev = &spiDevice[device];

        for (int pin = 0; pin < MAX_SPI_PIN_SEL; pin++) {
            if (pConfig[device].ioTagSck == hw->sckPins[pin].pin) {
                pDev->sck = hw->sckPins[pin].pin;
                pDev->sckAF = hw->sckPins[pin].af;
            }
            if (pConfig[device].ioTagMiso == hw->misoPins[pin].pin) {
                pDev->miso = hw->misoPins[pin].pin;
                pDev->misoAF = hw->misoPins[pin].af;
            }
            if (pConfig[device].ioTagMosi == hw->mosiPins[pin].pin) {
                pDev->mosi = hw->mosiPins[pin].pin;
                pDev->mosiAF = hw->mosiPins[pin].af;
            }
        }

        if (pDev->sck && pDev->miso && pDev->mosi) {
            pDev->dev = hw->reg;
            pDev->leadingEdge = false;
        }
    }
}

// The SPI block must be disabled while CFG2 changes
static void spiConfigure(SPI_TypeDef *spi, uint16_t divisor, bool leadingEdge)
{
    const uint32_t mbr = llog2(constrain(divisor, 2, 256)) - 1;

    spi->CR1 = SPI_CR1_SPIMDS | SPI_CR1_MSTR;
    spi->CFG2 = SPI_CFG2_DSIZE_8 | (mbr << SPI_CFG2_MBR_SHIFT) | (leadingEdge ? 0 : SPI_CFG2_MODE3);
    spi->CR1 = SPI_CR1_SPIMDS | SPI_CR1_MSTR | SPI_CR1_SPE;
    (void)spi->CR1;
}

void spiInitDevice(spiDevice_e device)
{
    const spiDevice_t *spi = &spiDevice[device];

    if (!spi->dev) {
        return;
    }

    PWC_FCG1 &= ~spiClockGate[device];

    IOInit(IOGetByTag(spi->sck), OWNER_SPI_SCK, RESOURCE_INDEX(device));
    IOInit(IOGetByTag(spi->miso), OWNER_SPI_SDI, RESOURCE_INDEX(device));
    IOInit(IOGetByTag(spi->mosi), OWNER_SPI_SDO, RESOURCE_INDEX(device));

    SPI_TypeDef *regs = (SPI_TypeDef *)spi->dev;
    regs->CFG1 = 0x10;      // reset value: one frame per transfer
    regs->SR &= ~SPI_SR_OVRERF;
    spiConfigure(regs, 256, false);

    IOConfigGPIOAF(IOGetByTag(spi->sck), IOCFG_AF_PP, spi->sckAF);
    IOConfigGPIOAF(IOGetByTag(spi->miso), IOCFG_AF_PP_UP, spi->misoAF);
    IOConfigGPIOAF(IOGetByTag(spi->mosi), IOCFG_AF_PP, spi->mosiAF);
}

void spiInitBusDMA(void)
{
    // No DMA: bus->useDMA stays false
}

void spiInternalResetDescriptors(busDevice_t *bus)
{
    UNUSED(bus);
}

void spiInternalResetStream(dmaChannelDescriptor_t *descriptor)
{
    UNUSED(descriptor);
}

void spiInternalInitStream(const extDevice_t *dev, volatile busSegment_t *segment)
{
    UNUSED(dev);
    UNUSED(segment);
}

void spiInternalStartDMA(const extDevice_t *dev)
{
    UNUSED(dev);
}

void spiInternalStopDMA(const extDevice_t *dev)
{
    UNUSED(dev);
}

void spiInternalAbortDMA(const extDevice_t *dev)
{
    UNUSED(dev);
}

FAST_CODE bool spiInternalReadWriteBufPolled(spiResource_t *instance, const uint8_t *txData, uint8_t *rxData, int len)
{
    SPI_TypeDef *spi = (SPI_TypeDef *)instance;

    while (len-- > 0) {
        spi->DR = txData ? *txData++ : 0xFF;
        // 8 bits at the slowest clock take 21 us, so this only gives up if the block stopped working
        const uint32_t start = getCycleCounter();
        while (!(spi->SR & SPI_SR_RDFF)) {
            if (getCycleCounter() - start > SystemCoreClock / 1000) {
                return false;
            }
        }
        const uint8_t data = spi->DR;
        if (rxData) {
            *rxData++ = data;
        }
    }
    return true;
}

void spiSequenceStart(const extDevice_t *dev)
{
    busDevice_t *bus = dev->bus;

    bus->initSegment = true;

    if (dev->busType_u.spi.speed != bus->busType_u.spi.speed || dev->busType_u.spi.leadingEdge != bus->busType_u.spi.leadingEdge) {
        spiConfigure((SPI_TypeDef *)bus->busType_u.spi.instance, dev->busType_u.spi.speed, dev->busType_u.spi.leadingEdge);
        bus->busType_u.spi.speed = dev->busType_u.spi.speed;
        bus->busType_u.spi.leadingEdge = dev->busType_u.spi.leadingEdge;
    }

    spiProcessSegmentsPolled(dev);
}

// The divisor is a power of two between 2 and 256
uint16_t spiCalculateDivider(uint32_t freq)
{
    uint16_t divisor = 2;

    while (divisor < 256 && HC32_PCLK1_HZ / divisor > freq) {
        divisor <<= 1;
    }
    return divisor;
}

uint32_t spiCalculateClock(uint16_t divisor)
{
    return HC32_PCLK1_HZ / divisor;
}

#endif // USE_SPI
