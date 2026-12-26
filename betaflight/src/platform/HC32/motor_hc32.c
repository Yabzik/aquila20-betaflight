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
 * DShot output for up to eight motors on one GPIO port.
 *
 * A bit is three equal slots: all lines high, then the lines that send a zero go low, then all lines go low. Timer A unit 3
 * overflows once per slot and every overflow makes DMA1 channel 0 write one prepared word to the set and reset registers
 * of the port. A frame needs no interrupt: the channel disables itself after the last word, which leaves all lines low.
 */

#include <math.h>

#include "platform.h"

#include "common/utils.h"

#include "drivers/dshot.h"
#include "drivers/dshot_command.h"
#include "drivers/io.h"
#include "drivers/io_impl.h"
#include "drivers/motor_types.h"
#include "drivers/pwm_output.h"

#ifdef USE_PWM_OUTPUT

// There is no analog output. Returning false makes Betaflight use its null motor device, no motor pin is driven then.
bool motorPwmDevInit(motorDevice_t *device, const motorDevConfig_t *motorDevConfig, uint16_t idlePulse)
{
    UNUSED(device);
    UNUSED(motorDevConfig);
    UNUSED(idlePulse);
    return false;
}

#endif // USE_PWM_OUTPUT

#ifdef USE_DSHOT

#define FRAME_BITS          16
#define SLOTS_PER_BIT       3
#define FRAME_SLOTS         (FRAME_BITS * SLOTS_PER_BIT)

#define DMA_CH              0

// A word for the adjacent 16-bit registers POSR (low half) and PORR (high half)
#define PORT_SET(pins)      ((uint32_t)(pins))
#define PORT_RESET(pins)    ((uint32_t)(pins) << 16)

typedef struct {
    dshotProtocolControl_t protocolControl;
    IO_t io;
    uint16_t pin;
    uint16_t packet;
} motorOutput_t;

bool useDshotTelemetry = false;

static FAST_DATA_ZERO_INIT motorOutput_t motors[MAX_SUPPORTED_MOTORS];
static uint32_t frame[FRAME_SLOTS];

static uint32_t dshotBitRate(uint8_t protocol)
{
    switch (protocol) {
    case MOTOR_PROTOCOL_DSHOT150:
        return 150000;
    case MOTOR_PROTOCOL_DSHOT300:
        return 300000;
    case MOTOR_PROTOCOL_DSHOT600:
        return 600000;
    default:
        return 0;
    }
}

static FAST_CODE void dshotWriteInt(uint8_t index, uint16_t value)
{
    if (index >= dshotMotorCount) {
        return;
    }
    motorOutput_t * const motor = &motors[index];

    // A pending command replaces the throttle value
    if (dshotCommandIsProcessing()) {
        value = dshotCommandGetCurrent(index);
        if (value) {
            motor->protocolControl.requestTelemetry = true;
        }
    }

    motor->protocolControl.value = value;
    motor->packet = prepareDshotPacket(&motor->protocolControl);
}

static FAST_CODE void dshotWrite(uint8_t index, float value)
{
    dshotWriteInt(index, lrintf(value));
}

static FAST_CODE void dshotUpdateComplete(void)
{
    // A queued command decides itself in which cycles something is sent
    if (!dshotCommandQueueEmpty() && !dshotCommandOutputIsEnabled(dshotMotorCount)) {
        return;
    }

    if (HC32_DMA1->CHEN & (1U << DMA_CH)) {
        return;     // the previous frame is still being sent, never change it halfway
    }

    for (unsigned bit = 0; bit < FRAME_BITS; bit++) {
        uint32_t zeros = 0;
        for (unsigned i = 0; i < dshotMotorCount; i++) {
            if (!(motors[i].packet & (0x8000U >> bit))) {
                zeros |= motors[i].pin;
            }
        }
        frame[bit * SLOTS_PER_BIT + 1] = PORT_RESET(zeros);
    }

    HC32_TMRA3->BCSTR &= ~TMRA_BCSTR_START;
    HC32_TMRA3->CNTER = 0;
    HC32_DMA1->CH[DMA_CH].SAR = (uint32_t)frame;
    HC32_DMA1->CH[DMA_CH].DTCTL = DMA_DTCTL(1, FRAME_SLOTS);
    __DSB();
    HC32_DMA1->CHEN |= 1U << DMA_CH;
    HC32_TMRA3->BCSTR |= TMRA_BCSTR_START;
}

static bool dshotEnableMotors(void)
{
    return true;
}

// Frames are only sent by updateComplete(), which is not called while the motors are disabled
static void dshotDisableMotors(void)
{
}

static void dshotShutdown(void)
{
}

static bool dshotIsMotorEnabled(unsigned index)
{
    return index < dshotMotorCount;
}

static bool dshotIsMotorIdle(unsigned index)
{
    return index < dshotMotorCount && motors[index].protocolControl.value == 0;
}

static IO_t dshotGetMotorIO(unsigned index)
{
    return index < dshotMotorCount ? motors[index].io : IO_NONE;
}

static void dshotRequestTelemetry(unsigned index)
{
    if (index < dshotMotorCount) {
        motors[index].protocolControl.requestTelemetry = true;
    }
}

static const motorVTable_t dshotVTable = {
    .convertExternalToMotor = dshotConvertFromExternal,
    .convertMotorToExternal = dshotConvertToExternal,
    .enable = dshotEnableMotors,
    .disable = dshotDisableMotors,
    .isMotorEnabled = dshotIsMotorEnabled,
    .write = dshotWrite,
    .writeInt = dshotWriteInt,
    .updateComplete = dshotUpdateComplete,
    .shutdown = dshotShutdown,
    .isMotorIdle = dshotIsMotorIdle,
    .getMotorIO = dshotGetMotorIO,
    .requestTelemetry = dshotRequestTelemetry,
};

bool dshotPwmDevInit(motorDevice_t *device, const motorDevConfig_t *motorDevConfig)
{
    dshotMotorCount = 0;

    const uint32_t bitRate = dshotBitRate(motorDevConfig->motorProtocol);
    if (!bitRate || device->count > MAX_SUPPORTED_MOTORS) {
        return false;
    }

    // Check every pin before any of them is driven
    GPIO_TypeDef *port = NULL;
    uint32_t allPins = 0;
    for (unsigned i = 0; i < device->count; i++) {
        const IO_t io = IOGetByTag(motorDevConfig->ioTags[motorDevConfig->motorOutputReordering[i]]);
        if (!io || !IOIsFreeOrPreinit(io)) {
            return false;
        }
        GPIO_TypeDef * const ioPort = (GPIO_TypeDef *)IO_Rec(io)->gpio;
        if ((port && ioPort != port) || (allPins & IO_Pin(io))) {
            return false;
        }
        port = ioPort;
        allPins |= IO_Pin(io);
        motors[i].io = io;
        motors[i].pin = IO_Pin(io);
    }
    if (!allPins) {
        return false;
    }

    for (unsigned i = 0; i < device->count; i++) {
        IOInit(motors[i].io, OWNER_MOTOR, RESOURCE_INDEX(i));
        IOLo(motors[i].io);
        IOConfigGPIO(motors[i].io, IOCFG_OUT_PP);
    }

    for (unsigned bit = 0; bit < FRAME_BITS; bit++) {
        frame[bit * SLOTS_PER_BIT] = PORT_SET(allPins);
        frame[bit * SLOTS_PER_BIT + 2] = PORT_RESET(allPins);
    }

    PWC_FCG0PC = FCG0PC_UNLOCK;
    PWC_FCG0 &= ~(FCG0_DMA1 | FCG0_AOS);
    PWC_FCG0PC = FCG0PC_LOCK;
    PWC_FCG2 &= ~FCG2_TMRA3;

    HC32_TMRA3->BCSTR = TMRA_BCSTR_UP;      // stopped, timer clock not divided
    HC32_TMRA3->PERAR = (HC32_PCLK1_HZ + bitRate * SLOTS_PER_BIT / 2) / (bitRate * SLOTS_PER_BIT) - 1;

    HC32_DMA1->EN = 1;
    HC32_DMA1->CHEN &= ~(1U << DMA_CH);
    HC32_DMA1->CH[DMA_CH].DAR = (uint32_t)&port->POSR;
    HC32_DMA1->CH[DMA_CH].CHCTL = DMA_CHCTL_SINC | DMA_CHCTL_WORD;
    AOS_DMA1_TRGSEL(DMA_CH) = EVT_TMRA3_OVF;

    dshotMotorCount = device->count;
    device->vTable = &dshotVTable;
    return true;
}

#endif // USE_DSHOT
