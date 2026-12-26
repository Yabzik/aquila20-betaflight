# Building

Tested on Ubuntu 22.04 in WSL 2 with the toolchain Betaflight installs itself (Arm GNU 13.3.rel1, GCC 13.3.1).
A different GCC (for example PlatformIO's 12.3.1) did not work.

```sh
# 1. Betaflight 2026.12.2 and its config repository
git clone https://github.com/betaflight/betaflight.git
cd betaflight
git checkout 2026.12.2            # f2dcc029b93038e3bb7db1f6add578cea8463cbb
make configs                      # fetches src/config; the port was built with config commit a2e47255

# 2. Toolchain
make arm_sdk_install

# 3. Copy this port in (path to your checkout of this repository)
PORT=../aquila20-betaflight
cp -r $PORT/betaflight/src/platform/HC32 src/platform/
mkdir -p src/config/configs/BEFH
cp -r $PORT/config/AQUILA20HC32 src/config/configs/BEFH/

# 4. Build and make the raw image for the bootloader
make CONFIG=AQUILA20HC32 -j8
tools/arm-gnu-toolchain-13.3.rel1-x86_64-arm-none-eabi/bin/arm-none-eabi-objcopy -O binary \
    obj/main/betaflight_HC32F460_AQUILA20HC32.elf obj/aquila20.bin
```

Nothing under `src/main` is changed: the platform folder and the config are picked up by Betaflight's own make files
through `TARGET_MCU := HC32F460` in `src/platform/HC32/target/HC32F460/target.mk`.

Expected size (2026.12.2): about 314 KB of 448 KB flash, about 40 KB of RAM.

Flash `obj/aquila20.bin` with `tools/flash_usb.py`, see [FLASHING.md](FLASHING.md). The `.hex` that make produces is not usable with
Configurator on this board.
