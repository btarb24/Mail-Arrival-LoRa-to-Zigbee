# Sleep-current test

Blinks the onboard red LED 3 times (so you know it booted), waits 2 s, puts the LoRa radio to sleep, sets every pin to analog and enters Stop2 forever. Use it to measure the board's real sleep current on battery. See [docs/BUILD-GUIDE.md](../../docs/BUILD-GUIDE.md) step 7.

- **Expected after the low-power mod:** about 1–3 µA.
- **To reflash:** SWD is off while it sleeps. Either connect within 2 s of a reset, or use the RESET-button trick (hold RESET, click Connect, release).
- **Unplug the ST-Link while measuring:** an attached debugger keeps parts of the chip awake.

## Measuring

1. Battery + → meter µA jack. Meter COM → Wio + pad. Battery − → Wio − pad.
2. Clip a jumper across the meter leads, so the boot current doesn't drop the supply through the µA shunt.
3. Connect the battery. Wait for the 3 blinks, plus about 5 s.
4. Select DC µA and remove the jumper. Read the meter after 10–20 s.

## Build

Uses ST's official HAL. Clone these next to this folder:

```
git clone --depth 1 https://github.com/STMicroelectronics/stm32wlxx_hal_driver
git clone --depth 1 https://github.com/STMicroelectronics/cmsis_device_wl
git clone --depth 1 https://github.com/STMicroelectronics/cmsis_core
```

Copy `stm32wlxx_hal_driver/Inc/stm32wlxx_hal_conf_template.h` into this folder as `stm32wlxx_hal_conf.h`, unchanged. Then run:

```
E=..   # folder that holds the three clones
D=$E/stm32wlxx_hal_driver/Src
arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -Os -ffunction-sections -fdata-sections \
  -DSTM32WLE5xx -DUSE_HAL_DRIVER -DCORE_CM4 \
  -I. -I$E/stm32wlxx_hal_driver/Inc -I$E/cmsis_device_wl/Include -I$E/cmsis_core/CMSIS/Core/Include \
  main.c $E/cmsis_device_wl/Source/Templates/system_stm32wlxx.c \
  $D/stm32wlxx_hal.c $D/stm32wlxx_hal_rcc.c $D/stm32wlxx_hal_gpio.c $D/stm32wlxx_hal_pwr.c \
  $D/stm32wlxx_hal_pwr_ex.c $D/stm32wlxx_hal_cortex.c $D/stm32wlxx_hal_subghz.c \
  $E/cmsis_device_wl/Source/Templates/gcc/startup_stm32wle5xx.s \
  -T $E/cmsis_device_wl/Source/Templates/gcc/linker/STM32WLE5XX_FLASH.ld \
  -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs -o wio-sleep-test.elf
arm-none-eabi-objcopy -O ihex wio-sleep-test.elf wio-sleep-test.hex
```
