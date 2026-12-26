"""Read-only SWD backup of the HC32F460 (pip install pyocd). Writes to the chip's memory are blocked.

  python swd_backup.py probes   - is the debug probe visible (the board need not be connected)
  python swd_backup.py check    - does the chip answer, is the flash readable
  python swd_backup.py dump     - all 512 KB of flash twice, compared, plus OTP and RAM snapshots

See docs/SWD.md. Never unlock or mass-erase the chip: the factory bootloader exists nowhere else.
"""
import datetime, hashlib, pathlib, struct, sys

HERE = pathlib.Path(__file__).resolve().parent
FLASH, OTP, RAM = (0x0, 0x80000), (0x03000C00, 0x3FC), (0x1FFF8000, 0x2F000)
APP, STEP = 0xC000, 0x400
FREQ = 1_000_000
DEBUG_REGS = 0xE0000000      # nothing below this address may be written


def install_guard():
    """Any write below the core debug registers raises before it reaches the chip."""
    from pyocd.coresight.ap import MEM_AP

    def wrap(orig):
        def guarded(self, addr, *a, **k):
            if not DEBUG_REGS <= addr <= 0xE00FFFFF or DEBUG_REGS + 0x42000 <= addr < DEBUG_REGS + 0x43000:
                raise PermissionError(f"write to {addr:#x} blocked")
            return orig(self, addr, *a, **k)
        return guarded
    for n in ("_write_memory", "_write_memory_block32", "_accelerated_write_memory",
              "_accelerated_write_memory_block32", "_accelerated_write_memory_block8"):
        setattr(MEM_AP, n, wrap(getattr(MEM_AP, n)))


def read(ap, start, size):
    """Returns (data, list of unreadable addresses). Unreadable words are filled with 0xFF."""
    from pyocd.core.exceptions import TransferFaultError
    out, bad = bytearray(), []
    for a in range(start, start + size, STEP):
        n = min(STEP, start + size - a)
        try:
            out += struct.pack(f"<{n // 4}I", *ap.read_memory_block32(a, n // 4))
        except TransferFaultError:
            for w in range(a, a + n, 4):
                try:
                    out += struct.pack("<I", ap.read_memory(w))
                except TransferFaultError:
                    out += b"\xff" * 4
                    bad.append(w)
        if size > 0x10000 and (a - start) % 0x10000 == 0:
            print(f"  {a:#010x}", flush=True)
    return bytes(out), bad


def vectors_ok(d):
    sp, pc = struct.unpack_from("<II", d)
    return RAM[0] < sp <= RAM[0] + RAM[1] and pc & 1 and pc < FLASH[1]


def do_check(ap):
    ok = True
    for name, a in (("bootloader", 0), ("application", APP)):
        d, bad = read(ap, a, 0x100)
        good = not bad and vectors_ok(d)
        ok &= good
        print(f"{name} {a:#07x}: {d[:16].hex(' ')}  {'looks like code' if good else 'does NOT look like code'}")
    print("Flash is readable, dump can be taken." if ok else
          "STOP. Looks like read protection or a bad contact. Do not unlock anything.")
    return ok


def do_dump(ap, outdir=None):
    if not do_check(ap):
        return 2
    print("Pass 1"); one, bad1 = read(ap, *FLASH)
    print("Pass 2"); two, bad2 = read(ap, *FLASH)
    out = outdir or HERE / "swd_dumps" / datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    out.mkdir(parents=True)
    (out / "flash_1.bin").write_bytes(one)
    (out / "flash_2.bin").write_bytes(two)
    if one != two or bad1 != bad2:
        print("STOP. The two passes differ: check the wiring and repeat. Do not trust these files.")
        return 3
    print("Passes match. sha256", hashlib.sha256(one).hexdigest())
    if bad1:
        print(f"{len(bad1)} unreadable words: {bad1[0]:#x}..{bad1[-1]:#x} (filled with FF)")
    for name, reg in (("otp", OTP), ("ram", RAM)):
        d, bad = read(ap, *reg)
        (out / f"{name}.bin").write_bytes(d)
        print(f"{name}: {len(d)} bytes, {len(bad)} unreadable words")
    print("Done:", out)
    return 0


def main(cmd):
    from pyocd.core.helpers import ConnectHelper
    probes = ConnectHelper.get_all_connected_probes(blocking=False)
    for p in probes:
        print("Probe:", p.description, p.unique_id)
    if not probes:
        print("No debug probe found."); return 1
    if cmd == "probes":
        return 0
    if len(probes) > 1:
        print("Leave only one debug probe connected."); return 1
    install_guard()
    from pyocd.core.session import Session
    # cortex_m, not hc32f460: pyOCD's HC32 target writes to chip registers when it connects
    with Session(probes[0], options=dict(
            target_override="cortex_m", connect_mode="attach", auto_unlock=False,
            frequency=FREQ, resume_on_disconnect=True, no_config=True)) as s:
        ap = s.board.target.selected_core.ap
        print(f"CPUID {ap.read_memory(0xE000ED00):#010x} (Cortex-M4 = 0x410fc24x)")
        return (0 if do_check(ap) else 2) if cmd == "check" else do_dump(ap)


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in ("probes", "check", "dump"):
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
