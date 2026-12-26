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
 * USB CDC ACM on the Synopsys DWC2 full-speed core, slave mode (no DMA).
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "platform.h"

#ifdef USE_VCP

#include "common/maths.h"
#include "common/utils.h"

#include "drivers/nvic.h"
#include "drivers/serial.h"
#include "drivers/serial_usb_vcp.h"
#include "drivers/time.h"
#include "drivers/usb_descriptor.h"

#include "scheduler/scheduler.h"

#define USB_TIMEOUT         50
#define EP_SIZE             64

#define USB_REG(offset)     HC32_REG32(0x400C0000U + (offset))
#define GAHBCFG             USB_REG(0x008)
#define GUSBCFG             USB_REG(0x00C)
#define GRSTCTL             USB_REG(0x010)
#define GINTSTS             USB_REG(0x014)
#define GINTMSK             USB_REG(0x018)
#define GRXSTSP             USB_REG(0x020)
#define GRXFSIZ             USB_REG(0x024)
#define DIEPTXF0            USB_REG(0x028)
#define DIEPTXF(n)          USB_REG(0x100 + 4 * (n))
#define DCFG                USB_REG(0x800)
#define DCTL                USB_REG(0x804)
#define DIEPMSK             USB_REG(0x810)
#define DOEPMSK             USB_REG(0x814)
#define DAINTMSK            USB_REG(0x81C)
#define DIEPCTL(n)          USB_REG(0x900 + 0x20 * (n))
#define DIEPINT(n)          USB_REG(0x908 + 0x20 * (n))
#define DIEPTSIZ(n)         USB_REG(0x910 + 0x20 * (n))
#define DOEPCTL(n)          USB_REG(0xB00 + 0x20 * (n))
#define DOEPINT(n)          USB_REG(0xB08 + 0x20 * (n))
#define DOEPTSIZ(n)         USB_REG(0xB10 + 0x20 * (n))
#define PCGCCTL             USB_REG(0xE00)
#define USB_FIFO(n)         USB_REG(0x1000 + 0x1000 * (n))

#define INT_RXFLVL          (1U << 4)
#define INT_USBSUSP         (1U << 11)
#define INT_USBRST          (1U << 12)
#define INT_ENUMDNE         (1U << 13)
#define INT_IEPINT          (1U << 18)
#define INT_WKUPINT         (1U << 31)

#define EPCTL_EPENA         (1U << 31)
#define EPCTL_SD0PID        (1U << 28)
#define EPCTL_SNAK          (1U << 27)
#define EPCTL_CNAK          (1U << 26)
#define EPCTL_TXFNUM(n)     ((n) << 22)
#define EPCTL_STALL         (1U << 21)
#define EPCTL_BULK          (2U << 18)
#define EPCTL_INTERRUPT     (3U << 18)
#define EPCTL_USBAEP        (1U << 15)

#define DCTL_SDIS           (1U << 1)
#define PKTCNT(n)           ((n) << 19)

#define EP_DATA             1
#define EP_NOTIFY           2

static uint8_t txRing[2048];    // ring sizes are powers of two, the indexes run freely
static uint8_t rxRing[1024];
static volatile uint32_t txHead, txTail, rxHead, rxTail;
static volatile bool txBusy, rxPaused, zlpNeeded;
static volatile bool configured, suspended, everConfigured;

static uint8_t setupPacket[8];
static uint8_t ep0Buffer[EP_SIZE];
static uint8_t lineCoding[7] = { 0x00, 0xC2, 0x01, 0x00, 0, 0, 8 };
static bool lineCodingPending;
static uint8_t configuration;

static void (*ctrlLineStateCb)(void *context, uint16_t ctrlLineState);
static void *ctrlLineStateContext;
static void (*baudRateCb)(serialPort_t *context, uint32_t baud);
static serialPort_t *baudRateContext;

static vcpPort_t vcpPort;

static const uint8_t deviceDescriptor[] = {
    18, 1, 0x00, 0x02,
    2, 0, 0, EP_SIZE,           // CDC
    0x83, 0x04, 0x40, 0x57,     // same IDs as other Betaflight virtual com ports
    0x00, 0x02, 1, 2, 3, 1
};

static const uint8_t configurationDescriptor[] = {
    9, 2, 67, 0, 2, 1, 0, 0x80, 250,
    9, 4, 0, 0, 1, 2, 2, 1, 0,
    5, 0x24, 0, 0x10, 1,
    5, 0x24, 1, 0, 1,
    4, 0x24, 2, 2,
    5, 0x24, 6, 0, 1,
    7, 5, 0x80 | EP_NOTIFY, 3, 8, 0, 16,
    9, 4, 1, 0, 2, 10, 0, 0, 0,
    7, 5, EP_DATA, 2, EP_SIZE, 0, 0,
    7, 5, 0x80 | EP_DATA, 2, EP_SIZE, 0, 0
};
STATIC_ASSERT(sizeof(configurationDescriptor) == 67, configuration_descriptor_length);

static void fifoWrite(unsigned ep, const uint8_t *data, uint32_t count)
{
    for (uint32_t i = 0; i < count; i += 4) {
        uint32_t word = 0;
        memcpy(&word, data + i, MIN(count - i, 4U));
        USB_FIFO(ep) = word;
    }
}

static void fifoRead(uint8_t *data, uint32_t count, uint32_t max)
{
    for (uint32_t i = 0; i < count; i += 4) {
        const uint32_t word = USB_FIFO(0);
        if (i < max) {
            const uint32_t left = MIN(count, max) - i;
            memcpy(data + i, &word, MIN(left, 4U));
        }
    }
}

static void fifoFlush(void)
{
    GRSTCTL = (0x10U << 6) | (1U << 5);
    while (GRSTCTL & (1U << 5));
    GRSTCTL = 1U << 4;
    while (GRSTCTL & (1U << 4));
}

static void ep0Receive(void)
{
    DOEPTSIZ(0) = (3U << 29) | PKTCNT(1U) | EP_SIZE;
    DOEPCTL(0) |= EPCTL_EPENA | EPCTL_CNAK;
}

static void ep0Send(const void *data, uint32_t count)
{
    DIEPTSIZ(0) = PKTCNT(count > EP_SIZE ? 2U : 1U) | count;
    DIEPCTL(0) |= EPCTL_EPENA | EPCTL_CNAK;
    fifoWrite(0, data, count);
}

static void dataReceive(void)
{
    DOEPTSIZ(EP_DATA) = PKTCNT(1U) | EP_SIZE;
    DOEPCTL(EP_DATA) |= EPCTL_EPENA | EPCTL_CNAK;
}

static uint32_t rxFree(void)
{
    return sizeof(rxRing) - (rxHead - rxTail);
}

static uint32_t txFree(void)
{
    return sizeof(txRing) - (txHead - txTail);
}

// Called from the USB interrupt, or with that interrupt disabled
static void dataSendNext(void)
{
    if (txBusy || !configured) {
        return;
    }

    const uint32_t pending = txHead - txTail;
    const uint32_t count = MIN(pending, (uint32_t)EP_SIZE);
    if (count == 0 && !zlpNeeded) {
        return;
    }

    uint8_t packet[EP_SIZE];
    for (uint32_t i = 0; i < count; i++) {
        packet[i] = txRing[(txTail + i) % sizeof(txRing)];
    }
    txTail += count;
    txBusy = true;
    zlpNeeded = count == EP_SIZE;   // a full packet does not end a transfer, the host would wait for more

    DIEPTSIZ(EP_DATA) = PKTCNT(1U) | count;
    DIEPCTL(EP_DATA) |= EPCTL_EPENA | EPCTL_CNAK;
    fifoWrite(EP_DATA, packet, count);
}

static void dataKick(void)
{
    NVIC_DisableIRQ(USBFS_IRQn);
    dataSendNext();
    NVIC_EnableIRQ(USBFS_IRQn);
}

static uint32_t stringDescriptor(const char *string)
{
    uint32_t n = 2;
    while (*string && n < sizeof(ep0Buffer)) {
        ep0Buffer[n++] = *string++;
        ep0Buffer[n++] = 0;
    }
    ep0Buffer[0] = n;
    ep0Buffer[1] = 3;
    return n;
}

static void serialNumber(char *string)
{
    static const char hex[] = "0123456789ABCDEF";
    const uint32_t id[3] = { U_ID_0, U_ID_1, U_ID_2 };
    for (unsigned i = 0; i < 24; i++) {
        string[i] = hex[(id[i / 8] >> (28 - 4 * (i % 8))) & 0xF];
    }
    string[24] = 0;
}

static void openEndpoints(void)
{
    DIEPCTL(EP_DATA) = EPCTL_USBAEP | EPCTL_TXFNUM(1U) | EPCTL_BULK | EPCTL_SD0PID | EP_SIZE;
    DIEPCTL(EP_NOTIFY) = EPCTL_USBAEP | EPCTL_TXFNUM(2U) | EPCTL_INTERRUPT | EPCTL_SD0PID | 8;
    DOEPCTL(EP_DATA) = EPCTL_USBAEP | EPCTL_BULK | EPCTL_SD0PID | EP_SIZE;
    txBusy = false;
    zlpNeeded = false;
    rxPaused = false;
    txTail = txHead;
    dataReceive();
}

static bool handleGetDescriptor(const void **data, uint32_t *count)
{
    char serial[25];

    switch (setupPacket[3]) {
    case 1:
        *data = deviceDescriptor;
        *count = sizeof(deviceDescriptor);
        return true;
    case 2:
        *data = configurationDescriptor;
        *count = sizeof(configurationDescriptor);
        return true;
    case 3:
        switch (setupPacket[2]) {
        case 0: // languages
            ep0Buffer[0] = 4;
            ep0Buffer[1] = 3;
            ep0Buffer[2] = 0x09;
            ep0Buffer[3] = 0x04;
            *count = 4;
            return true;
        case 1:
            *count = stringDescriptor("Betaflight");
            return true;
        case 2:
            *count = stringDescriptor(usbDescriptorProductString());
            return true;
        case 3:
            serialNumber(serial);
            *count = stringDescriptor(serial);
            return true;
        }
        break;
    }
    return false;
}

static bool handleStandardRequest(const void **data, uint32_t *count)
{
    switch (setupPacket[1]) {
    case 0: // GET_STATUS
        ep0Buffer[0] = ep0Buffer[1] = 0;
        *count = 2;
        return true;
    case 1: // CLEAR_FEATURE
    case 3: // SET_FEATURE
    case 11: // SET_INTERFACE
        return true;
    case 5: // SET_ADDRESS
        DCFG = (DCFG & ~0x7F0U) | (uint32_t)(setupPacket[2] & 0x7F) << 4;
        return true;
    case 6:
        return handleGetDescriptor(data, count);
    case 8: // GET_CONFIGURATION
        ep0Buffer[0] = configuration;
        *count = 1;
        return true;
    case 9: // SET_CONFIGURATION
        configuration = setupPacket[2];
        configured = configuration != 0;
        if (configured) {
            everConfigured = true;
            suspended = false;
            openEndpoints();
        }
        return true;
    case 10: // GET_INTERFACE
        ep0Buffer[0] = 0;
        *count = 1;
        return true;
    }
    return false;
}

static void handleSetup(void)
{
    const void *data = ep0Buffer;
    uint32_t count = 0;
    bool ok = false;

    switch (setupPacket[0] & 0x60) {
    case 0x00:
        ok = handleStandardRequest(&data, &count);
        break;
    case 0x20: // CDC
        switch (setupPacket[1]) {
        case 0x20: // SET_LINE_CODING, the status stage follows the data
            lineCodingPending = true;
            ep0Receive();
            return;
        case 0x21: // GET_LINE_CODING
            data = lineCoding;
            count = sizeof(lineCoding);
            ok = true;
            break;
        case 0x22: // SET_CONTROL_LINE_STATE
            if (ctrlLineStateCb) {
                ctrlLineStateCb(ctrlLineStateContext, setupPacket[2] | setupPacket[3] << 8);
            }
            ok = true;
            break;
        case 0x23: // SEND_BREAK
            ok = true;
            break;
        }
        break;
    }

    if (ok) {
        const uint32_t requested = setupPacket[6] | setupPacket[7] << 8;
        ep0Send(data, MIN(count, requested));
    } else {
        DIEPCTL(0) |= EPCTL_STALL;
        DOEPCTL(0) |= EPCTL_STALL;
    }
    ep0Receive();
}

static void handleLineCoding(void)
{
    lineCodingPending = false;
    memcpy(lineCoding, ep0Buffer, sizeof(lineCoding));
    if (baudRateCb) {
        baudRateCb(baudRateContext, usbVcpGetBaudRate(NULL));
    }
    ep0Send(NULL, 0);
}

static void handleReceiveFifo(void)
{
    const uint32_t status = GRXSTSP;
    const unsigned ep = status & 0xF;
    const uint32_t count = (status >> 4) & 0x7FF;
    uint8_t packet[EP_SIZE];

    switch ((status >> 17) & 0xF) {
    case 2: // data packet
        if (ep == EP_DATA) {
            fifoRead(packet, count, sizeof(packet));
            for (uint32_t i = 0; i < count && i < sizeof(packet); i++) {
                rxRing[rxHead % sizeof(rxRing)] = packet[i];
                rxHead++;
            }
        } else {
            fifoRead(ep0Buffer, count, sizeof(ep0Buffer));
            if (lineCodingPending && count >= sizeof(lineCoding)) {
                handleLineCoding();
            }
        }
        break;
    case 3: // transfer complete
        if (ep == EP_DATA) {
            if (rxFree() >= EP_SIZE) {
                dataReceive();
            } else {
                rxPaused = true;
            }
        } else {
            ep0Receive();
        }
        break;
    case 4: // setup stage complete
        DOEPINT(0) = 0xFF;
        handleSetup();
        break;
    case 6: // setup packet
        fifoRead(setupPacket, count, sizeof(setupPacket));
        break;
    }
}

void USBFS_Handler(void);
void USBFS_Handler(void)
{
    const uint32_t status = GINTSTS & GINTMSK;

    if (status & INT_USBRST) {
        GINTSTS = INT_USBRST;
        configured = false;
        configuration = 0;
        lineCodingPending = false;
        txBusy = false;
        DCFG &= ~0x7F0U;
        DOEPCTL(0) |= EPCTL_SNAK;
        fifoFlush();
        DAINTMSK = 1U | (1U << EP_DATA);
        ep0Receive();
    }
    if (status & INT_ENUMDNE) {
        GINTSTS = INT_ENUMDNE;
        DIEPCTL(0) &= ~3U;          // 64 byte packets
        DCTL |= 1U << 8;            // clear global IN NAK
    }
    while (GINTSTS & INT_RXFLVL) {
        handleReceiveFifo();
    }
    if (status & INT_IEPINT) {
        if (DIEPINT(0) & 1) {
            DIEPINT(0) = 0xFF;
        }
        if (DIEPINT(EP_DATA) & 1) {
            DIEPINT(EP_DATA) = 0xFF;
            txBusy = false;
            dataSendNext();
        }
    }
    if (status & INT_USBSUSP) {
        GINTSTS = INT_USBSUSP;
        suspended = true;
    }
    if (status & INT_WKUPINT) {
        GINTSTS = INT_WKUPINT;
        suspended = false;
    }
    __DSB();
}

void usbVcpInit(void)
{
    // D- and D+ are analog pins, VBUS sensing is pin function 10
    HC32_PCR(0, 11) = PCR_DDIS;
    HC32_PCR(0, 12) = PCR_DDIS;
    HC32_PFSR(0, 9) = 10;

    PWC_FCG1 &= ~FCG1_USBFS;

    GAHBCFG = 0;
    GUSBCFG |= 1U << 6;                         // embedded transceiver
    while (!(GRSTCTL & (1U << 31)));
    GRSTCTL |= 1;
    while (GRSTCTL & 1);
    delayMicroseconds(10);
    GUSBCFG = (GUSBCFG & ~(0xFU << 10)) | (1U << 6) | (1U << 30) | (6U << 10); // device mode, turnaround 6
    delay(50);

    PCGCCTL = 0;
    DCTL |= DCTL_SDIS;
    DCFG = 3;                                   // full speed
    GRXFSIZ = 128;                              // in words, 320 in total
    DIEPTXF0 = (64U << 16) | 128;
    DIEPTXF(1) = (64U << 16) | 192;
    DIEPTXF(2) = (32U << 16) | 256;
    fifoFlush();
    DIEPMSK = 1;
    DOEPMSK = 0;                                // receive events come through the FIFO status
    DAINTMSK = 0;
    GINTSTS = 0xFFFFFFFF;
    GINTMSK = INT_USBRST | INT_ENUMDNE | INT_RXFLVL | INT_IEPINT | INT_USBSUSP | INT_WKUPINT;
    hc32IrqAssign(USBFS_IRQn, INT_SRC_USBFS_GLB, NVIC_PRIO_USB);
    GAHBCFG = 1;

    delay(20);                                  // let the host notice the disconnect
    DCTL &= ~DCTL_SDIS;
}

uint8_t usbVcpIsConnected(void)
{
    return everConfigured;
}

uint8_t usbVcpIsActive(void)
{
    return configured && !suspended;
}

uint32_t usbVcpGetBaudRate(serialPort_t *instance)
{
    UNUSED(instance);
    uint32_t baudRate;
    memcpy(&baudRate, lineCoding, sizeof(baudRate));
    return baudRate;
}

static void usbVcpSetBaudRate(serialPort_t *instance, uint32_t baudRate)
{
    UNUSED(instance);
    UNUSED(baudRate);
}

static void usbVcpSetMode(serialPort_t *instance, portMode_e mode)
{
    UNUSED(instance);
    UNUSED(mode);
}

static void usbVcpSetCtrlLineStateCb(serialPort_t *instance, void (*cb)(void *context, uint16_t ctrlLineState), void *context)
{
    UNUSED(instance);
    ctrlLineStateContext = context;
    ctrlLineStateCb = cb;
}

static void usbVcpSetBaudRateCb(serialPort_t *instance, void (*cb)(serialPort_t *context, uint32_t baud), serialPort_t *context)
{
    UNUSED(instance);
    baudRateContext = context;
    baudRateCb = cb;
}

static bool isUsbVcpTransmitBufferEmpty(const serialPort_t *instance)
{
    UNUSED(instance);
    static usbVcpTxDrain_t txDrain;

    if (!usbVcpIsActive()) {
        return true;
    }
    return usbVcpTxDrained(&txDrain, (txHead - txTail) + txBusy, USB_TIMEOUT);
}

static uint32_t usbVcpAvailable(const serialPort_t *instance)
{
    UNUSED(instance);
    return rxHead - rxTail;
}

static uint8_t usbVcpRead(serialPort_t *instance)
{
    UNUSED(instance);

    if (rxHead == rxTail) {
        return 0;
    }
    const uint8_t data = rxRing[rxTail % sizeof(rxRing)];
    rxTail++;
    if (rxPaused && rxFree() >= EP_SIZE) {
        NVIC_DisableIRQ(USBFS_IRQn);
        if (rxPaused && configured) {
            rxPaused = false;
            dataReceive();
        }
        NVIC_EnableIRQ(USBFS_IRQn);
    }
    return data;
}

static void usbVcpWriteBuf(serialPort_t *instance, const void *data, int count)
{
    UNUSED(instance);

    const uint8_t *p = data;
    const timeMs_t start = millis();
    while (count > 0 && usbVcpIsActive()) {
        const uint32_t space = txFree();
        uint32_t n = MIN(space, (uint32_t)count);
        count -= n;
        while (n--) {
            txRing[txHead % sizeof(txRing)] = *p++;
            txHead++;
        }
        dataKick();
        if (count > 0) {
            schedulerIgnoreTaskExecTime();  // waiting for the host is not task execution time
            if (millis() - start > USB_TIMEOUT) {
                break;
            }
        }
    }
}

static void usbVcpFlush(vcpPort_t *port)
{
    const uint8_t count = port->txAt;
    port->txAt = 0;
    usbVcpWriteBuf(&port->port, port->txBuf, count);
}

static void usbVcpWrite(serialPort_t *instance, uint8_t c)
{
    vcpPort_t *port = container_of(instance, vcpPort_t, port);

    port->txBuf[port->txAt++] = c;
    if (!port->buffering || port->txAt >= ARRAYLEN(port->txBuf)) {
        usbVcpFlush(port);
    }
}

static void usbVcpBeginWrite(serialPort_t *instance)
{
    vcpPort_t *port = container_of(instance, vcpPort_t, port);
    port->buffering = true;
}

static uint32_t usbVcpTxBytesFree(const serialPort_t *instance)
{
    UNUSED(instance);
    return txFree();
}

static void usbVcpEndWrite(serialPort_t *instance)
{
    vcpPort_t *port = container_of(instance, vcpPort_t, port);
    port->buffering = false;
    usbVcpFlush(port);
}

static const struct serialPortVTable usbVTable[] = {
    {
        .serialWrite = usbVcpWrite,
        .serialTotalRxWaiting = usbVcpAvailable,
        .serialTotalTxFree = usbVcpTxBytesFree,
        .serialRead = usbVcpRead,
        .serialSetBaudRate = usbVcpSetBaudRate,
        .isSerialTransmitBufferEmpty = isUsbVcpTransmitBufferEmpty,
        .setMode = usbVcpSetMode,
        .setCtrlLineStateCb = usbVcpSetCtrlLineStateCb,
        .setBaudRateCb = usbVcpSetBaudRateCb,
        .writeBuf = usbVcpWriteBuf,
        .beginWrite = usbVcpBeginWrite,
        .endWrite = usbVcpEndWrite
    }
};

serialPort_t *usbVcpOpen(void)
{
    vcpPort.port.vTable = usbVTable;
    return &vcpPort.port;
}

#endif // USE_VCP
