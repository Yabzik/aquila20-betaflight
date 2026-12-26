"""Send commands to the Betaflight CLI and print the replies (pip install pyserial).

  python bf_cli.py "status" "tasks" ...
  python bf_cli.py "bl"                    # reboot into the factory bootloader for flashing

Leaves the CLI with `exit noreboot`, so nothing is saved unless a command says `save`.
Arming stays blocked until the board restarts: python bf_cli.py "exit".
"""
import sys, time, serial
from serial.tools import list_ports

ports = [p.device for p in list_ports.comports() if (p.vid, p.pid) == (0x0483, 0x5740)]
if len(ports) != 1:
    sys.exit(f"Need exactly one Betaflight port 0483:5740, found: {ports}")


def read_all(p, quiet=0.7):
    out = b""
    t = time.time()
    while time.time() - t < quiet:
        b = p.read(4096)
        if b:
            out += b
            t = time.time()
    return out.decode(errors="replace").replace("\r", "")


with serial.Serial(ports[0], 115200, timeout=0.05, write_timeout=3) as p:
    p.dtr = True
    p.write(b"#")
    print(read_all(p))
    for c in sys.argv[1:]:
        p.write(c.encode() + b"\n")
        print(read_all(p))
    p.write(b"exit noreboot\n")
    read_all(p)
