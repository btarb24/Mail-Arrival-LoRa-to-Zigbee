# Package hut firmware

Runs on the modified Wio-E5 mini in the hut. It sleeps until a door or button changes, sends a signed LoRa message, retries until the house answers, and goes back to sleep. The behaviour and message format are in [docs/DESIGN.md](../../docs/DESIGN.md).

> **Status, December 2026:** the logic passes its tests on a PC, and the compiled file has been run in an emulator. On the real board, both doors, both "collected" buttons and the radio work at close range (27 December). Range from the hut and sleep current still need checking.

## Flash it

1. Connect the ST-Link and power the Wio from USB, as in [BUILD-GUIDE step 5](../../docs/BUILD-GUIDE.md). Leave the ST-Link's 3.3 V off.
2. In STM32CubeProgrammer, connect (hold RESET, click Connect, let go) and program `wio-mailbox.hex` with **Verify** ticked.
3. Take the ST-Link leads off the board, then press RESET. Leads left on an ST-Link that isn't plugged into USB can hold the Wio in reset, so it looks dead.

Later updates keep the secret key and battery calibration, as long as you don't choose "Full chip erase". While USB is plugged in this firmware stays awake, so the RESET trick shouldn't be needed.

## Set the key (once)

The hut and the house share a secret key. It isn't in the `.hex` or in this repo, and nothing is sent until it's set.

1. In `Wio test scripts for stock firmware/`, run `wio-house-sim.ps1 -NewKey`. It saves `hut.key` (Git ignores it) and prints a line starting with `key`.
2. Open the hut's serial port in Termite at **115200** baud, and paste that line. The hut saves the key and restarts.

Keep a copy of `hut.key` somewhere safe. The ESP32 will need the same key.

## Test it with a PC as the house

The stock Wio plugged into a PC can answer the hut until the ESP32 firmware exists:

```
powershell -ExecutionPolicy Bypass -File .\wio-house-sim.ps1 -Port COM5
```

| Do this | Expect |
|---|---|
| Restart the hut | `boot` on the PC. Yellow, then green for 10 s |
| Open the package door | `package door OPENED`, a chirp after 1 s, camera LED flashing |
| Close it | `package door closed` |
| Open it again | Nothing sent (15 min cooldown). A short yellow blip |
| Press "Packages collected" with the door open, close it, wait 10 s, open it | `package COLLECTED`, then `OPENED` again |
| Leave a door open for 5 min | `ABANDONED` |
| Run the script with `-Mute`, press the wake button | Yellow blinks fast after about 15 s |
| Run it with `-MailCooldown 0`, press the wake button | `settings applied` |
| Run it with `-Sweep`, press the wake button | A table of signal strength by SF and power, after about 2 min |

**On a bare Wio, before the perfboard is built,** the inputs have no pull-ups, so jumper them: Tx1 and Tx2 to GND (doors shut), Rx1 and Rx2 to 3V3 (buttons not pressed), NSS to 3V3 (turns on the serial console). Move Tx1 or Tx2 from GND to 3V3 to "open" a door.

## Serial console

Only on while USB is plugged in. 115200 baud.

| Command | Does |
|---|---|
| `status` | Battery, temperature, doors, settings, link, key check |
| `key <32 hex digits>` | Saves the key and restarts |
| `battery 3652` | Calibrates the battery reading. Give what your meter reads across the holder, in mV |
| `buzz 0` to `buzz 7` | Plays a buzzer pattern |
| `restart` | Restarts |

## Build it (optional)

Needs `arm-none-eabi-gcc` and `make`. Clone ST's three repositories into the parent folder (`Wio firmware/`), then run `make`. `make test` runs the logic tests on a PC.

```
git clone --depth 1 https://github.com/STMicroelectronics/stm32wlxx_hal_driver
git clone --depth 1 https://github.com/STMicroelectronics/cmsis_device_wl
git clone --depth 1 https://github.com/STMicroelectronics/cmsis_core
```

| File | What |
|---|---|
| `app.c` | All the behaviour. No hardware access |
| `main.c` | Pins, clock, sleep, watchdog, battery reading, console |
| `radio.c` | The LoRa radio |
| `cmac.c` | Message signatures |
| `test/sim.c` | Simulated house, doors and clock |
