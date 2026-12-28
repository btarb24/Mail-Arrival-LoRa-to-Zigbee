# House receiver: wiring

An ESP32-C6-DEV-KIT-N8 and an unmodified Wio-E5 mini on its stock AT firmware. Drawing: [house-schematic.svg](house-schematic.svg).

## Connections

| # | ESP32 board | Through | Wio-E5 mini | Purpose |
|---|---|---|---|---|
| 1 | 5V | wire | **+** pad (beside the USB socket) | Wio power |
| 2 | G (next to 5V) | wire | **−** pad | Ground |
| 3 | 10 (GPIO10) | R1, 1 kΩ | RX (PB7) | Commands to the Wio |
| 4 | 11 (GPIO11) | R2, 1 kΩ | TX (PB6) | Replies from the Wio |
| 5 | 2 (GPIO2) | R3, 1 kΩ | RST | Pull low to reset |

All five ESP32 pins are on the same header, near the USB end. In order they are 8, **10, 11, 2**, 3, **5V, G**, NC.

Parts: 3× 1 kΩ resistors and one USB-C cable with a 5 V, 1 A or larger charger.

## Bench hookup, before the + and − pads are soldered

Same three signal wires and resistors. Only the power wires differ:

| ESP32 board | Wio-E5 mini |
|---|---|
| 3V3 | 3V3 pin |
| G | GND pin (either one) |

- Leave the Wio's 5V pin, + pad and USB-C unconnected, so the ESP32 board is its only supply.
- Check: the Wio's 3V3 pin reads 3.2 to 3.4 V. Skip the + pad check further down.
- When you solder the + and − pads for the final build, remove the 3V3 wire.

## Leave alone

- **Wio 5V pin:** don't connect it. It also powers the Wio's USB chip (CP2102N), whose output drives the same RX line through 20 Ω and would block the ESP32. The + pad powers only the radio side.
- **Wio 3V3 pin:** leave open in the final build. It's used only for the bench hookup below.
- **Wio RX1, TX1, RX2, TX2:** different serial ports. The AT firmware uses the pins marked plain RX and TX.
- **Wio USB-C:** empty in normal use. See below.
- **ESP32 TX and RX (GPIO16, 17):** they print the ESP32's boot messages, which the Wio would take as commands. They stay free for flashing and logs over USB.

## Why each resistor is there

- **R1:** the ESP32 and the Wio's USB chip share the RX line. If the Wio's USB is ever plugged in, R1 limits the clash to about 3 mA.
- **R2:** limits current into the ESP32 if only the Wio has power.
- **R3:** protects GPIO2 if someone presses the Wio's RESET button while the pin is high by mistake. The reset line still falls to about 0.1 V.

## Reset

- GPIO2 is open-drain: pulled low to reset, floating the rest of the time. The Wio's chip has its own pull-up, so none is needed here.
- A 100 ms low pulse is plenty.
- The Wio's RESET button still works.

## Using the Wio's own USB port

- **PC and ESP32 both powered:** safe, but the PC's side wins the RX line, so the ESP32 can't send commands until the cable is out.
- **Only the Wio powered:** the unpowered ESP32 may hold RST low, and the Wio will look dead. Power the ESP32 too, or unplug the RST wire.

## Check it on the bench

Black meter lead on G.

1. **No power:** no short between 5V and G on the ESP32 board, or between + and − on the Wio.
2. **ESP32 only, on USB, with wire 1 (5V to +) disconnected:** the 5V pin reads 4.5 to 5.2 V.
3. **Unplug, connect the Wio, fit its antenna, power up:**

| Point | Expected |
|---|---|
| Wio + pad | Same as the ESP32's 5V pin |
| Wio 3V3 pin | 3.2 to 3.4 V |
| Wio 5V pin | Clearly below the + pad. If it equals it, wire 1 is on the wrong point |
| Wio RST pin | About 3.3 V |
| Wio TX pin | About 3.3 V |

4. **Once test firmware is on the ESP32:** the Wio RX pin should idle above 2.8 V, and `AT` should return `+AT: OK`. If RX is lower than that, the unpowered USB chip is loading the line, so change R1 to 330 Ω.

## Placement

- Keep the Wio's antenna away from the ESP32's antenna end, the charger and the USB cable.
- Don't put wires, copper or metal beside or under the ESP32's antenna (the zigzag at the end away from the USB socket).

## Sources

- [Wio-E5 mini schematic](https://files.seeedstudio.com/products/113990939/LoRa-E5%20mini%20v1.0.pdf)
- [Seeed forum: external UART works from the ± pads, not the 5V pin](https://forum.seeedstudio.com/t/using-wio-e5-mini-with-external-uart/284470)
- [Waveshare ESP32-C6-DEV-KIT-N8](https://docs.waveshare.com/ESP32-C6-DEV-KIT-N8)
