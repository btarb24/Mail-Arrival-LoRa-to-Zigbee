# Blink test

A tiny bare-metal program (no HAL) that blinks the Wio-E5 mini's onboard red LED (PB5, active low): 3 quick flashes, a pause, repeat. It proves that SWD flashing works. See [docs/BUILD-GUIDE.md](../../docs/BUILD-GUIDE.md) step 5 for how to flash it.

Build (arm-none-eabi-gcc):

```
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os -nostdlib -T link.ld blink.c -o wio-blink-test.elf
arm-none-eabi-objcopy -O ihex wio-blink-test.elf wio-blink-test.hex
```
