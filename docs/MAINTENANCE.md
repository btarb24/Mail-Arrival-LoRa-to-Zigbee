# Mailbox unit: maintenance sheet

For whoever opens this box next, possibly ten years from now. Items marked **(confirm)** depend on firmware that wasn't written yet when this was made (December 2026). Check them once it's installed.

> **Three rules**
> 1. **Battery polarity:** match the battery's **+** end to the **+** mark on the holder. A reversed battery can damage the board.
> 2. **Never feed power into the Wio's 3V3 pin.** Leave the ST-Link's 3.3 V wire off.
> 3. **Never charge the battery.** It's lithium thionyl chloride, not rechargeable. Don't short it, heat it, or solder straight onto the cell.

## What it is

- **Mailbox unit (this box):** a Seeed Wio-E5 mini on a perfboard, modified to save power (U2 is a TPS7A0233, D10 is a GS1010FL). It sleeps until a door or button changes, then sends a LoRa message.
- **House unit (attic):** a second Wio-E5 mini on factory firmware, plus an ESP32-C6 that passes messages to Home Assistant (ZHA) and acts as a Zigbee router.

| You need | Look in |
|---|---|
| Circuit | [mailbox-schematic.svg](../hardware/mailbox-schematic.svg) |
| Where each part and wire is | [mailbox-hole-map.png](../hardware/mailbox-hole-map.png), [checklist](../hardware/mailbox-hole-to-hole-checklist.md) |
| Part numbers and spares | [mailbox-parts-list.md](../hardware/mailbox-parts-list.md) |
| Regulator and diode swap, first-time flashing | [BUILD-GUIDE.md](BUILD-GUIDE.md), steps 5 and 7 |
| Behavior, settings, message format | [DESIGN.md](DESIGN.md) |

## Change the battery

**When:** about every 10 years, or when Home Assistant shows the voltage clearly falling. This cell holds about 3.6 V for nearly its whole life and then drops quickly, so a normal reading doesn't tell you how much is left. Cold weather lowers it a little.

**What:** Saft **LS14250** (½AA, 3.6 V), the plain kind without solder tabs. It sits in a spring holder screwed inside the case, and the holder's wires are soldered to the board. Buy it fresh, because spares age on the shelf too.

1. Check the new battery with a meter. It should read about **+3.6 V**. Find the **+** mark on the holder.
2. Unplug USB if it's connected, then take the old battery out. This is the only way to switch the unit off.
3. Look at the holder. The spring should still push firmly, and both contacts should be clean and bright. Wipe them, then add a very thin film of dielectric grease.
4. Wait 5 minutes, or press the Wio's RESET button after step 5. The board draws so little that its capacitors can keep it running for a few minutes without a battery, so it may not restart by itself.
5. Put the new battery in, **+** to **+**. It should fit snugly and not rattle.
6. Press the wake button. Yellow should light, then green when the house answers **(confirm)**.
7. Open and close each door, and check that Home Assistant shows both.
8. Check that Home Assistant's config status says **Applied (confirm)**. Until it does, the mailbox is using its default settings.
9. Recycle the old cell as a lithium battery.

The mailbox sends a boot message after a restart, which tells the house to start counting messages afresh **(confirm)**. Nothing needs resetting at the house.

A new or long-stored cell can sag on its first few transmissions. If the first tries fail, press the wake button a few more times before suspecting a fault.

## Connectors

Pin 1 is the one nearest the front (the LEDs and wake button).

| Connector | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Camera LED | − | + | | | |
| Mailbox | button | GND | GND | reed | |
| Package | button | GND | empty | GND | reed |

The battery has no connector. Its holder is soldered to the board: **−** at R1C16 and **+** at R3C16.

Reflash header J4, from the USB side: **DIO, DLK, RST, GND**.

## Lights, sounds and buttons (confirm)

| You see or hear | Meaning |
|---|---|
| Yellow on | Awake |
| Yellow flicker | Sending |
| Green | The house answered |
| Yellow blinking fast | Every try failed. No answer from the house |
| Camera LED flashing about once a second | Package door is open. It skips briefly while the radio sends. Stops after the set time |
| Buzzer chirp | About 1 second after the package door opens. Can be changed in Home Assistant |
| Wake button (front) | Wakes the unit and fetches pending settings |
| "Mail collected" and "Packages collected" buttons | Turn off "has mail" or "has packages" in Home Assistant. Those stay on until the button is pressed |
| Nothing at all | Normal when asleep, or if the stay-awake time is set to 0 |

## In Home Assistant (confirm)

- **Online:** the mailbox checks in once a day. It shows as offline after about 26 hours of silence.
- **Battery and temperature** arrive with every message.
- **Settings** changed in Home Assistant wait at the house and reach the mailbox with its next message. Press the wake button to fetch them right away.

## Read the log (confirm)

Plug in USB and open its serial port at 115200 baud. The unit notices USB by itself and prints its log. Type `help` for the commands. Logging stops when USB is unplugged.

## Expected readings

| Measure | Expect |
|---|---|
| Battery | About 3.6 to 3.7 V (3.67 V when new) |
| 3V3 pin to GND | About 3.3 V |
| 5V pin to GND | About 5.07 V with USB in, near 0 without |
| Lowest battery voltage while sending, room temperature | Above 3.0 V. Breadboard prototype, 27 December 2026: 3.18 to 3.26 V at normal power and 3.08 to 3.33 V at full power, over seven readings. The buzzer makes no difference. Not measured in the cold |
| Sleep current, bare Wio | 1.4 µA (measured December 2026) |
| Sleep current, breadboard prototype with the final firmware | 3.0 to 3.1 µA (measured 27 December 2026, 71 °F, 35% humidity) |
| Sleep current, finished board, both doors shut | About 3 µA. Measured: ________ |
| Rx1, Tx1, Rx2 or Tx2 to GND: door open or button not pressed | About **1.6 V** on a typical 10 MΩ meter. The real voltage is 3.3 V, but the meter pulls it down |
| The same pins: door shut or button pressed | Near 0 V |
| A4 to GND | About **1.2 V** on a typical 10 MΩ meter (really about 1.8 V) |

To measure sleep current, follow the steps in the [sleep test README](../Wio%20firmware/sleep-test/README.md#measuring). Unplug USB and the ST-Link first. On the finished board, take the battery out of its holder and use clip leads: battery + to the meter, meter COM to the holder's + contact, and battery − to the holder's − contact. Don't let the board transmit through the meter's µA range.

## Reflash the firmware

You need an ST-Link V2, STM32CubeProgrammer, a USB-C cable, and `wio-mailbox.hex` from [`Wio firmware/mailbox/`](../Wio%20firmware/mailbox/).

1. With everything unplugged, connect the ST-Link to J4: SWDIO to DIO, SWCLK to DLK, RST to RST, GND to GND. **Leave 3.3 V off.**
2. Power the Wio from its own USB port. The battery can stay in its holder.
3. In STM32CubeProgrammer choose ST-LINK, SWD, mode **Normal** or **Under reset**. Hold the Wio's RESET button, click **Connect**, and let go about half a second later. This is needed because the chip's debug port is off while it sleeps, and the reset wire on our ST-Link clone doesn't reset the Wio.
4. Program the `.hex` file with **Verify** ticked.
5. Unplug the ST-Link and USB. Take the battery out for 5 minutes, put it back, and test both doors.

- **Both ends must match.** The mailbox and house firmware share a message format and a secret key, so update them together.
- **Keep the secret key somewhere safe and private.** Don't put it in this repository, which is public.
- **Never unlock or erase the house Wio.** It runs Seeed's factory firmware, which can't be backed up.

## If something's wrong

| Problem | Check, in this order |
|---|---|
| No messages at all | Battery voltage, and clean, tight holder contacts. Antenna tight. House unit powered. Then plug in USB and press the wake button to read the log |
| Yellow blinks fast | House unit is off, or its antenna or the mailbox antenna is loose |
| One door never reports | Unplug that connector. The pin should go to about 1.6 V, and to 0 V when you short its reed or button pin to GND. If it does, the fault is in the cable, reed or magnet |
| Door always "open" | Broken wire, or the magnet has moved away from the reed |
| Door always "closed" | Shorted cable, or a reed stuck closed |
| Random door events | Damp or a worn cable. Clean, dry and recoat around the 10 MΩ resistors |
| Battery died early | Measure the sleep current. If it's well above 3 µA, look for damp or flux residue, anything wired to SDA or SCL, or a replacement Wio without the regulator swap |
| Battery reading is wrong | Compare with a meter across the holder's contacts. Check R31, R32, C18 and the wire to A4 for damp or a bad joint |
| ST-Link won't connect | USB power on, wires in the right order, then the RESET button trick above. Try a few times, since the timing matters |
| Everything restarts when sending | Weak cell, dirty or loose holder contacts, or a cracked joint on C1 or C6 (100 µF) |

**Replacing the Wio:** a new one needs the regulator and diode swap (BUILD-GUIDE step 7) and unlocking (step 5) first. Without the swap, the battery lasts about 2 years.

## Good to know

- **Reeds** are closed while the door is shut. The mailbox reed is hot-glued deep inside the mailbox and is hard to replace, so rule out the cable first.
- **Door cables** are twisted pairs. Each reed and button is a plain switch to GND.
- **Don't use SDA or SCL** for anything new. The Wio has 4.7k pull-ups on them that would drain the battery.
- **The box is vented on purpose**, and the board is coated against damp. Recoat any joint you rework, and keep coating off the connectors and the battery holder contacts.

## Yearly look (5 minutes)

- [ ] Vents clear, no insects or water inside
- [ ] Cables dip below the box before they enter, and aren't chewed or cracked
- [ ] Antenna upright and tight, USB plug in place
- [ ] No green or white crust on the connectors, the battery holder or the board
- [ ] Both doors and all three buttons show up in Home Assistant

## Fill in

| | |
|---|---|
| Installed on | |
| Battery fitted, brand and date code | |
| Firmware version or commit | |
| Reed and button cable colors, mailbox | |
| Reed and button cable colors, package | |
| Battery holder brand and model | |
| Camera LED cable colors | |

| Date | What was done | Battery V | Sleep µA | By |
|---|---|---|---|---|
| | | | | |
| | | | | |
| | | | | |
