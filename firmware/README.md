# Prebuilt firmware

`aquila20_betaflight_2026.12.2_poc.bin`: the exact image that was used in the test flights.

- Betaflight 2026.12.2 (`f2dcc029b93038e3bb7db1f6add578cea8463cbb`), config repository at `a2e472554b1296b6d1c98dadfeb87bdbf324ba33`,
  plus `betaflight/src/platform/HC32/` and `config/AQUILA20HC32/` from this repository. Nothing else in Betaflight is changed.
- Raw binary linked for 0xC000, for `tools/flash_usb.py`. It is **not** a Configurator `.hex` and Configurator cannot flash it.
- SHA-256: `ce35460c026998c6997551aadc07b35e853277dd79c79a46b5cd87ee8b4f28b2`
- Rebuilding from these sources gives the same file except the build date and time strings.
