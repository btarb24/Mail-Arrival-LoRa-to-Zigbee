# Build guide

Everything done so far, in order, so the project can be rebuilt from scratch. Steps marked **(planned)** aren't done yet. They're the current design and may change.

## 0. Tools and parts

**Tools**
- Windows PC with PowerShell 5+ (the test scripts use `System.IO.Ports`).
- [Termite](https://www.compuphase.com/software_termite.htm) serial terminal. Tera Term sends one key at a time, and the Wio's AT firmware times out (`+INFO: Input timeout`) before the command is finished. Termite sends the whole line at once.
- [Silicon Labs CP210x VCP driver](https://www.silabs.com/developer-tools/usb-to-uart-bridge-vcp-drivers), if Windows shows the Wio as an unknown "CP2102N USB to UART Bridge Controller".
- ST-Link V2 (a cheap USB-stick clone works) and STM32CubeProgrammer from st.com (free account needed).
- Soldering iron, multimeter (a µA range helps), magnet for testing reeds.

**Parts:** see the hardware table in the [README](../README.md).

## 1. Solder headers

- Full-length male headers on both Wio-E5 minis (12 pins per side), with the plastic spacer on the bottom of the board and soldered from the top.
- A 2-pin header on the mailbox Wio's **+ / −** battery pads near the USB connector. Leave the house Wio's pads empty.
- Headers on the ESP32-C6 if it didn't come with them.
- Mailbox perfboard: the Wio is soldered straight in, last, with no sockets. Push-on contacts can corrode over ten years in a damp, unheated hut. It's very hard to remove afterwards, so finish steps 5 to 7 and test it first.

## 2. Check the reed switches

Use the meter's continuity mode with a magnet. **Know which type you have before designing the input circuit.** The switches used here are open with no magnet and **closed when the magnet is present**, which means closed while the door is shut. That's the "NC" alarm style, so current flows through the pull-up all the time the doors are closed. The fix is a high-value pull-up (see step 7). A nice side effect: a broken wire reads as "door open", so it fails safe.

## 3. Bench radio test (both Wios on factory firmware)

The factory firmware is Seeed AT firmware (4.0.11 here). Plug each Wio in over USB, open it in Termite at **9600 8N1** with CR+LF line endings, and send:

```
AT+MODE=TEST
AT+TEST=RFCFG,915,SF9,125,12,15,14,ON,OFF,OFF
```

Then on the receiver send `AT+TEST=RXLRPKT`, and on the transmitter send `AT+TEST=TXLRPKT,"A1B2C3"`.

The receiver should print the payload with RSSI and SNR. On the bench we got RSSI −3/−4 dBm and SNR 11/12 dB, in both directions.

Notes:
- `AT+TEST=STOP` leaves receive mode.
- This firmware rejects negative TX power.

## 4. Range tests (both Wios on factory firmware)

The scripts are in [`Wio test scripts for stock firmware/`](../Wio%20test%20scripts%20for%20stock%20firmware/), and `README-range-test.md` there explains them. If Windows blocks them as unsigned, run:

```powershell
Get-ChildItem *.ps1 | Unblock-File
powershell -ExecutionPolicy Bypass -File .\wio-rx-sweep.ps1
```

**Sweep test:**
- **Setup:** a laptop at the hut runs `wio-tx-sweep.ps1`, and the house PC runs `wio-rx-sweep.ps1`.
- **Sync:** the transmitter sends sync beacons on SF9, then steps through one SF per 60 s slot, cycling TX powers within each slot. Both ends must have `wio-common.ps1` beside them.
- **Output:** the receiver writes `rx-log.csv` and `rx-summary.txt`.

**Results** (winter, about 1/4 mile through forest, hut of 1/2" plywood, stock antennas):

| TX power | RSSI | SNR (SF7) |
|---|---|---|
| 14 dBm | −84 dBm | 9.7 dB |
| 8 dBm | −89 dBm | 6.8 dB |
| 5 dBm | −92 dBm | 4.4 dB |
| 2 dBm | −94 dBm | 2.1 dB |
| 0 dBm | −95 dBm | 0.3 dB |

- SF7, SF8 and SF9 delivered 1104 of 1104 packets.
- SNR near 0 at −95 dBm means the receiver's local noise floor (PC electronics) limits the margin, not distance.
- **Defaults chosen:** SF9 base, start at 14 dBm, escalate to 17/20/22 dBm on retries, house acks at 22 dBm.
- **Placement:** keep the house Wio's antenna at least 1 m from USB chargers and the ESP32, and put a ferrite on its USB cable.
- **Retest:** redo the test in summer with leaves on. Later the firmware's built-in sweep will do this.

## 5. Unlock the mailbox Wio and flash a test program

> **This permanently erases Seeed's factory AT firmware on that board.** The firmware is read-protected, so it can't be backed up. Do this on the **mailbox** Wio only. The house Wio keeps its factory firmware.

**Wiring** (everything unplugged while wiring). The Wio's SWD pins sit together on one side, right after 5V and 3V3:

| ST-Link (go by the labels on its shell) | Wio-E5 mini |
|---|---|
| SWDIO | PA13 / SWDIO |
| SWCLK | PA14 / SWCLK |
| RST | RST |
| GND | GND |
| 3.3V | **leave unconnected** |

Power the Wio from its own USB. After the regulator mod in step 7, **never** feed 3.3 V into the Wio's 3V3 pin. The new regulator can be damaged by reverse current.

**Connect in STM32CubeProgrammer:** choose ST-LINK, port SWD, 4000 kHz, then Connect.
- **If you get `Unable to get core ID` / `No STM32 target found`:** the clone's RST pin probably doesn't reset this chip. We proved that by sending `AT` nonstop during "connect under reset", and the Wio never stopped answering. **Workaround:** with Mode **Under reset** or **Normal** (either worked once the button was held), hold the Wio's **RESET** button, click **Connect**, and release about half a second later.
- **Success looks like:** `Device ID: 0x497` (STM32WLE5). `Data read failed` right after is expected, because the flash is read-protected.
- **"Debug in Low Power mode is not supported":** harmless. Uncheck that box.

**Unlock:** go to **OB** (Option Bytes), then **Read Out Protection**, change **RDP** from **BB** to **AA**, and click **Apply**.
- It finishes in about a second with no clear warning. The chip mass-erases and the connection drops.
- Unplug USB, plug it back in, and reconnect. `Data read successfully` should appear, and the flash reads all `FF`.

**Flash the blink test:**
1. Go to **Erasing & Programming** and choose [`Wio firmware/blink-test/wio-blink-test.hex`](../Wio%20firmware/blink-test/).
2. Tick **Verify programming** and **Run after programming**, then click **Start Programming**.
3. Unplug USB and plug it back in.

**Result:** the red LED blinks 3 quick times, pauses and repeats. ✅ Done.

## 6. Baseline current (optional)

With the blink test running and USB unplugged, power the Wio from a cell on the + / − pads with the meter in series. Expect a few mA. This is your "before" number.

## 7. Low-power board mod (done)

The stock Wio-E5 mini's AP2112K regulator alone draws about 55 µA all the time, about 30–50× everything else asleep combined. That would cut an LS14250's life to about 2 years. The mod:

| Ref | Stock | Replace with | Why |
|---|---|---|---|
| U2 | AP2112K-3.3 (SOT-23-5) | **TPS7A0233DBVR** (same pinout) | 25 nA quiescent current |
| D10 | MBR130 | **GS1010FL** (SOD-123FL) | Negligible leakage; USB power still works |

- **Battery:** stays on the + / − pads. The onboard P-FET keeps USB from back-charging it (never charge a lithium thionyl chloride cell).
- **Bulk capacitors:** 2× 100 µF leaded ceramic (TDK FK22X5R0J107M, 5 mm lead spacing) across battery + and − on the perfboard. They go on the regulator's **input** side, because the TPS7A02's output cap must be 1–22 µF, and the board already has about 15 µF there.
- **Battery measurement:** 10 MΩ / 10 MΩ divider plus 10 nF from the battery to A4 (PB4, ADC_IN3), about 0.18 µA. Calibrate once against a meter.
- **Coating:** after testing, coat the board with clear acrylic (Krylon) or nail polish against hut humidity.
- **Sleep current:** flash [`Wio firmware/sleep-test/`](../Wio%20firmware/sleep-test/) and measure on battery (see its README). Result: **1.4 µA** on an LS14250 reading 3.67 V, with brief dips to about 0.5 µA (Brymen BM235). This is the bare board, before the reed switches and battery divider are added.

**Re-check after the mod:** on battery, the blink test still runs, and 3V3 reads about 3.3 V.

**Finding VIN:** it has no labeled test point. It's the new regulator's pin 1 (left leg of the 3-leg side) or the GS1010FL's striped end. You can skip probing the tiny legs while the board is powered, and measure 3V3 at the header instead.

**Result:** both parts swapped with hot air removal and an iron for fitting. USB power: 3V3 = 3.304 V, blink test runs, nothing warm. Pin checks unpowered: 3V3↔GND and VIN↔GND read OL; diode 0.52 V forward in circuit.

## 8. Mailbox perfboard (planned)

Build it from the files in [`Hardware schematics/`](../Hardware%20schematics/):
- [Hole-to-hole checklist](../Hardware%20schematics/mailbox-hole-to-hole-checklist.md): every part, joint and wire, plus the meter checks to do before power
- [Hole map](../Hardware%20schematics/mailbox-hole-map.png)
- [Schematic](../Hardware%20schematics/mailbox-schematic.svg)
- [Parts list](../Hardware%20schematics/mailbox-parts-list.md)

**Main points:**
- The Wio is soldered straight to the perfboard, last. Its pin rows go in rows **21 and 28**. The Fritzing file draws them at 20 and 28, because its Wio part is one hole too tall. Dry-fit first.
- Wires to the Wio are soldered to its pin stubs on the copper side: wrap the bare end around the stub, or land it in the next hole and bridge it.
- The 4-pin reflash header goes in row 19, just clear of the Wio's edge.

The pin map is in [DESIGN.md](DESIGN.md#hardware-pin-labels-as-printed-on-the-wio-e5-mini).

**Buzzer wiring (KY-012):** S to 3V3, − to the 2N3904's collector, middle pin empty. Peel the sticker off for full volume.

**SWD:** DIO (PA13), DLK (PA14), RST and GND go to the header in row 19.

**Reed and "collected" button wiring:** add a 100 kΩ series resistor between each wire and its pin, with the 10 nF cap on the pin side, and run each one as a twisted pair with GND (ESD protection).

Avoid PB6/PB7 (TX/RX), which are wired to the onboard USB-serial chip, and SDA/SCL, which have 4.7 kΩ pull-ups on the Wio that waste battery.

**Battery estimate (target):** about 35–40 mAh per year with the mod. By capacity alone, 1.1 Ah would last decades, so in practice the cell's shelf life (aging and passivation) is the limit, around 10 years.

## 9. Next (planned)

1. Build the perfboard (step 8), then repeat the sleep-current check with the reed switches and battery divider fitted (bare board: 1.4 µA; expect about 2.2 µA with both doors shut).
2. Mailbox firmware: sleep, wake on reed, send, ack, retries, cooldown, abandoned events, "collected" buttons, buzzer, LEDs, adaptive link, sweep. See [DESIGN.md](DESIGN.md).
3. House firmware on the ESP32-C6: drive the stock Wio over UART (its AT port is PB6/PB7, shared with the onboard USB chip, so leave its USB unplugged once wired). Zigbee router with ZHA entities.
4. Install, commission and run a field sweep.
5. Kitchen indicator.
