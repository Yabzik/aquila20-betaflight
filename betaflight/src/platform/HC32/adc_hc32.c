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
 * ADC1, one software-started scan at a time
 */

#include <stdbool.h>
#include <stdint.h>

#include "platform.h"

#ifdef USE_ADC

#include "common/utils.h"

#include "drivers/adc.h"
#include "drivers/io.h"
#include "drivers/io_impl.h"
#include "platform/io_hc32.h"

#include "pg/adc.h"

#define ADC1_BASE       0x40040000U
#define ADC_STR         HC32_REG8(ADC1_BASE + 0x00)
#define ADC_CR0         HC32_REG16(ADC1_BASE + 0x02)
#define ADC_CHSELRA     HC32_REG32(ADC1_BASE + 0x0C)
#define ADC_SSTR(ch)    HC32_REG8(ADC1_BASE + 0x20 + (ch))
#define ADC_ISR         HC32_REG8(ADC1_BASE + 0x46)
#define ADC_DR(ch)      HC32_REG16(ADC1_BASE + 0x50 + 2 * (ch))

static int8_t adcChannels[ADC_SOURCE_COUNT] = { [0 ... ADC_SOURCE_COUNT - 1] = -1 };

static int adcChannelByTag(ioTag_t tag)
{
    const int port = DEFIO_TAG_GPIOID(tag);
    const int pin = DEFIO_TAG_PIN(tag);

    if (port == 0 && pin <= 7) {
        return pin;
    }
    if (port == 1 && pin <= 1) {
        return 8 + pin;
    }
    if (port == 2 && pin <= 5) {
        return 10 + pin;
    }
    return -1;
}

static void adcAddChannel(adcSource_e source, const adcChannelConfig_t *channelConfig)
{
    if (!channelConfig->enabled) {
        return;
    }
    const IO_t io = IOGetByTag(channelConfig->ioTag);
    const int channel = adcChannelByTag(channelConfig->ioTag);
    if (!io || channel < 0) {
        return;
    }
    IOInit(io, OWNER_ADC_BATT + source, 0);
    hc32IoConfigAnalog(io);
    ADC_SSTR(channel) = 0xFF;   // longest sampling, the inputs are high-impedance dividers
    ADC_CHSELRA |= 1U << channel;
    adcChannels[source] = channel;
}

void adcInit(const adcConfig_t *config)
{
    PWC_FCG3 &= ~FCG3_ADC1;
    ADC_STR = 0;
    ADC_CR0 = 0;                // 12 bits, right aligned, single scan of sequence A
    ADC_CHSELRA = 0;

    adcAddChannel(ADC_BATTERY, &config->vbat);
    adcAddChannel(ADC_CURRENT, &config->current);
    adcAddChannel(ADC_EXTERNAL1, &config->external1);
    adcAddChannel(ADC_RSSI, &config->rssi);

    if (ADC_CHSELRA) {
        ADC_STR = 1;
    }
}

uint16_t adcGetValue(adcSource_e source)
{
    if ((unsigned)source >= ARRAYLEN(adcChannels) || adcChannels[source] < 0) {
        return 0;
    }
    const uint16_t value = ADC_DR(adcChannels[source]);
    if (ADC_ISR & 1) {
        ADC_ISR = 0;
        ADC_STR = 1;
    }
    return value;
}

#endif // USE_ADC
