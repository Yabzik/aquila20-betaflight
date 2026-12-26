"""Flash firmware through the factory BetaFPV bootloader over USB (pip install pyserial).
Protocol: docs/BOOTLOADER.md

  python flash_usb.py firmware.bin

The board must be in bootloader mode: hold the button while powering up (white LED),
or type `bl` in the Betaflight CLI. The bootloader (0x0-0xBFFF) and the factory settings
sector (0x7C000) are not touched. Betaflight keeps its own settings at 0x7E000, they survive a reflash.
"""
import struct, sys, time

BASE, LIMIT, BLOCK, FRAME = 0xC000, 0x70000, 1024, 0x405
ACK, EOT, READY = 0x06, 0x04, ord("C")
BOOTLOADER_VID_PID = (0x0493, 0x5740)


class FlashError(Exception):
    pass


def crc16(d):
    c = 0
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c


def check(img):
    if not 0x200 <= len(img) <= LIMIT:
        raise FlashError(f"image is {len(img)} bytes, the limit is {LIMIT}")
    sp, pc = struct.unpack_from("<II", img)
    if not 0x1FFF8000 < sp <= 0x20027000 or sp & 3:
        raise FlashError(f"bad initial stack pointer {sp:#x}: not a firmware for this board")
    if not pc & 1 or not BASE <= pc < BASE + len(img):
        raise FlashError(f"entry point {pc:#x} is outside the image: not built for 0xC000")


def frame(n, data):
    # quirk of this bootloader: the CRC covers the block without its last byte
    return bytes((2, n & 255, ~n & 255)) + data + struct.pack(">H", crc16(data[:-1]))


def wait(port, want, timeout, ignore=()):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        b = port.read(1)
        if b and b[0] == want:
            return
        if b and b[0] not in ignore:
            raise FlashError(f"unexpected reply {b[0]:#04x}")
    raise FlashError("no reply")


def flash(port, img, log=print):
    check(img)
    img += b"\xff" * (-len(img) % BLOCK)
    total = len(img) // BLOCK
    port.reset_input_buffer()
    log("Erasing...")
    port.write(b"\x01")
    wait(port, READY, 30)
    for i in range(total):
        port.write(frame(i + 1, img[i * BLOCK:(i + 1) * BLOCK]))
        # extra 'C's may have queued up before the first block; after that a 'C' means a bad block
        try:
            wait(port, ACK, 5, ignore=(READY,) if i == 0 else ())
        except FlashError as e:
            raise FlashError(f"block {i + 1} of {total}: {e}. Power the board off, enter the bootloader "
                             "and start again") from None
        if (i + 1) % 16 == 0 or i + 1 == total:
            log(f"  {i + 1}/{total}")
    port.write(bytes((EOT,)).ljust(FRAME, b"\0"))
    log("Done, the board restarts.")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    import serial
    from serial.tools import list_ports
    ports = [p.device for p in list_ports.comports() if (p.vid, p.pid) == BOOTLOADER_VID_PID]
    if len(ports) != 1:
        sys.exit(f"Need exactly one bootloader port {BOOTLOADER_VID_PID[0]:04x}:{BOOTLOADER_VID_PID[1]:04x}, found: {ports}")
    img = open(sys.argv[1], "rb").read()
    try:
        with serial.Serial(ports[0], 115200, timeout=0.2, write_timeout=5) as p:
            p.dtr = True
            flash(p, img)
    except FlashError as e:
        sys.exit(f"ERROR: {e}")


if __name__ == "__main__":
    main()
