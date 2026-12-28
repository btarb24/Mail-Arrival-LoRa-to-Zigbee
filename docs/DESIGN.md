# Design: features, protocol and Home Assistant entities

The agreed design for the firmware on both ends. Both ends are always flashed together, so the packet format carries no version field.

## Mailbox unit

### Hardware (pin labels as printed on the Wio-E5 mini)

The drawings are in [`hardware/`](../hardware/): schematic, hole map, build checklist and parts list. For battery changes, reflashing and fault finding, see [MAINTENANCE.md](MAINTENANCE.md).

| Feature | Label (MCU pin) | Circuit |
|---|---|---|
| "Mail collected" button | Rx1 (PC0) | 10 MΩ pull-up, 10 nF to GND on the pin side, 100 kΩ series to the wire, twisted pair |
| Mail door reed | Tx1 (PC1) | Same |
| "Packages collected" button | Rx2 (PA3) | Same |
| Package door reed | Tx2 (PA2) | Same |
| Battery voltage | A4 (PB4, ADC_IN3) | 10 MΩ / 10 MΩ divider + 10 nF |
| "Wake and fetch" button | MISO (PB14) | To GND, internal pull-up, mounted on the enclosure |
| USB detect | NSS (PB9) | 100 kΩ from 5V, 100 kΩ to GND. Turns on serial logging |
| LED 1, yellow: awake / transmitting | D9 (PA9) | 1 kΩ, pin → resistor → LED → GND (active high) |
| LED 2, green: ack received | D10 (PB10) | 330 Ω (at 1 kΩ it looked much dimmer than the yellow), pin → resistor → LED → GND (active high) |
| Camera LED, red, in the dummy camera | SCK (PB13) | 470 Ω on the board, pin → resistor → LED → GND (active high), leads exit the enclosure |
| Buzzer (KY-012, active) | A3 (PB3) | 2N3904, 1 kΩ base, 100 kΩ pull-down, 1N4148 across the buzzer |
| Battery | + / − pads | LS14250 in a spring holder inside the case, wired straight to the board with no connector or switch. 2× 100 µF ceramic across it |
| Reflash header | DIO (PA13), DLK (PA14), RST, GND | ST-Link. Leave its 3.3 V off |

**Connectors** (JST-XH, pin 1 nearest the front):

| Connector | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Camera LED | − | + | | | |
| Mailbox | button | GND | GND | reed | |
| Package | button | GND | empty | GND | reed |

**Leave unconnected:**
- **SDA and SCL:** the Wio has 4.7 kΩ pull-ups on them, which would waste about 0.7 mA whenever the pin is held low.
- **RX and TX** (PB7, PB6): wired to the onboard USB chip.
- **D0 and MOSI:** spare.

**Wake lines:** each wake input has its own interrupt line: 0 mail button, 1 mail reed, 2 package reed, 3 package button, 9 USB detect, 14 wake button. D0 (line 0) and A3 (line 3) share lines with inputs already in use, so they can't be used as wake inputs. A3 is fine as the buzzer output.

Not used: the onboard BOOT and RESET buttons (the enclosure is sealed), a debug switch, a sweep button.

### Behavior

- **Door events:** wake on either reed, then send opened, closed or abandoned. Retry with power ramping until the house acks.
- **Cooldown:** per door, configurable in minutes. 0 turns it off. It only exists to spare the house from repeats, so it's off while the house isn't answering. The buttons ignore it, and a "collected" press ends it early for that door (see below).
- **Abandoned:** a door open longer than the configured minutes sends an "abandoned" event. 0 turns it off.
- **"Wake and fetch" button:** sends "awake, send anything pending". The house replies with the current config.
- **"Collected" buttons:** "Mail collected" at the mailbox and "Packages collected" in the package hut. Each one tells the house that someone has picked up what was there.
  - The button is behind its door, so a press always comes shortly after that door's "opened" message. It's never blocked by the cooldown, by the door being open, or by a message sent moments before.
  - A press clears every earlier message about that door that's still waiting, since they no longer matter.
  - If the door is open, a press starts the abandoned timer again.
  - It ends that door's cooldown, starting when the door is next closed. A carrier who comes minutes after you've collected still counts as new mail.
  - It wakes the unit if it's asleep, and retries like a door event.
- **Daily check-in:** at a configurable interval in hours. Carries door states and battery.
- **LEDs:**
  - Yellow is on while awake and flickers on each transmit.
  - Green lights on ack and stays on for the stay-awake time.
  - Yellow blinks fast if every retry fails.
  - A door opened during its cooldown gives one short yellow blip.
  - Check-ins and "abandoned" messages don't light them.
  - Stay-awake time 0 turns the LEDs off.
- **Camera LED:** flashes 500 ms on, 500 ms off while the package door is open. It's capped at the configured max-on minutes; 0 turns it off. It's dark while the radio is sending.
- **Buzzer:** chirps after a door opens. Settings live in one config byte. It never sounds while the radio is sending.
- **Logging:** serial log over the Wio's USB, only while USB is detected.
- **Link:**
  - Default SF9, starting at 14 dBm and ramping on retries up to the max power.
  - Auto-SF and auto-power are run from the house. Auto-SF is off by default, so the SF stays at 9 unless it's changed in Home Assistant.
  - Why a static SF9: after losing power the mailbox always starts on SF9. If the house were listening on another SF, it could miss the mailbox for up to 26 h or a little more. SF7, SF8 and SF9 all delivered every packet in the range test, and SF9 has the most margin.
  - An SF change uses a handshake with fallback to SF9.

**Details settled while writing the firmware (December 2026):**
- **Messages wait when the house is silent.** After the retries fail, the message stays queued and is tried again after 1, 5, 15 and 60 minutes, then every 3 hours. A new door or button event tries again at once. Up to 12 messages wait, in order. The wake button's message and the sweep messages aren't kept.
- **The queue cleans itself, per door,** so the house ends up with the current state:

  | New message | Removes these waiting messages for that door |
  |---|---|
  | Collected | All |
  | Opened | All |
  | Closed | Abandoned |
  | Abandoned | None |

  - Normally that leaves at most 2 per door: opened or collected, then closed or abandoned.
  - A repeat of the same event, which a reset can cause, replaces the first one.
  - A message that's being sent finishes its round of tries, and is then dropped if it's no longer needed.
- **The house counts as not answering** from the first failed try until the next ack. The cooldown is ignored during that time, except for the 10 s after "collected", because a bouncing door would look like new mail.
- **When the queue is full, the oldest message is thrown away.** The boot message is the exception, because it clears the house's duplicate check.
- **"Closed" is sent only if the house believes the door is open,** so an opening hidden by the cooldown doesn't send a stray "closed".
- **After "collected", the cooldown ends 10 s after the door shuts,** so a bouncing door isn't taken for new mail.
- **Resets:** queued messages and settings survive a watchdog or button reset, but not a dead battery. The watchdog restarts the chip within about 32 s of a hang.
- **Retry power:** 3 dB more on each retry, up to the max, even with auto-power off.
- **Retry rounds:** the first round is 7 tries (1 + the retries setting). After a failed round, each later one is 2 tries at max power until the house answers.
- **Cooldown timing:** it runs from the last opening that was sent. Openings hidden by the cooldown don't extend it. A reset clears it.
- **An opening during the cooldown** still chirps the buzzer, flashes the camera LED and can still send "abandoned".
- **SF fallback:** if an SF other than 9 gets no answer, 3 more tries go out on SF9. If one works, the mailbox stays on SF9 until the house sends new settings.
- **A door already open at power-up** is reported in the boot message, with no separate "opened". "Abandoned" follows after the abandoned time.
- **Buzzer patterns:** 0 one short, 1 two, 2 three, 3 one long, 4 two long, 5 trill, 6 short-long, 7 two seconds.
- **The buzzer and camera LED stay off while the radio is sending,** retries and sweeps included, so their current doesn't add to the radio's on the small battery. Listening for the ack isn't affected.
  - A beep that's due during a send waits for the send to finish. A send that's due during a beep waits for the beep to finish. This has been so since the first version.
  - The camera LED goes dark for each send (about 0.2 s on SF9), then carries on with the same flashing pattern and max-on time. Added in firmware 1.7.
  - Why: in the battery dip tests on 27 December 2026 (firmware 1.6), the lowest voltage was 3.33 V for the wake button at full power, 3.18 V for a package door opening at normal power, and 3.08 V for a package door opening at full power. Repeated the same day with this guard in place, a package door opening at full power gave 3.20 V with the buzzer on and 3.11 V with it off, so the buzzer isn't the cause. The dip comes from the radio itself, and readings vary by about 0.1 V from run to run.
- **Internal:**
  - An input must be steady for 20 ms to count.
  - There's a random pause of 0.1 to 0.6 s between tries.
  - The boot message goes ahead of waiting messages.
  - Repeat wake-button presses merge into one if one is already waiting.
  - If a door shuts while the last waiting message is being sent, a "closed" follows to correct the house.
  - The chip wakes at least every 16 s to reset the watchdog.
  - If the clock crystal fails, it uses the less accurate internal clock.
  - If the radio reports a fault, it's reset automatically.

## Defaults (first boot, until the house sends a config)

- Cooldown: 15 min per door
- Abandoned timer: 5 min
- Stay-awake / LED time: 10 s
- Camera LED max-on: 10 min
- Check-in: every 24 h
- Link: static SF9 (auto-SF off), auto-power on, starting power 14 dBm, max power 22 dBm, 6 retries
- Buzzer: chirp on the package door after 1 s

## Packet format

Every packet ends with a 4-byte AES-CMAC signature using a shared key. A packet with a bad signature is dropped.

### Uplink (mailbox → house): 10 bytes + signature

| Byte | Field | Encoding |
|---|---|---|
| 0 | Message type, temperature tenths | Bits 0–3: 1 door event, 2 check-in, 3 button fetch, 4 boot, 5 config applied, 6 sweep, 7 collected. Bits 4–7: tenths of a °C, 0–9, added to byte 9 (hut 1.9 on; 0 before) |
| 1 | Sequence number | New message +1. Retries reuse it |
| 2 | Retry number | 0 = first try. Keeps counting while a message waits out an outage, so a high number means it's old |
| 3 | Doors | Bit 0 mail open, bit 1 package open, bits 2–3 triggering door or "collected" button (0 none, 1 mail, 2 package), bits 4–5 event (0 opened, 1 closed, 2 abandoned; ignored for type 7), bits 6–7 sweep phase (1 start, 2 test packet, 3 finished) |
| 4 | Battery | (mV − 2000) / 10 |
| 5 | TX power | int8, dBm |
| 6 | Config version applied | 0 = built-in defaults, after a battery change |
| 7 | Previous ack RSSI | −dBm |
| 8 | Previous ack SNR | int8, dB × 4 |
| 9 | Temperature | int8, whole °C, rounded down. −0.3 °C is −1 here and 7 tenths in byte 0 |

**Temperature:** it comes from the sensor inside the radio chip, so it's the temperature in the box.
- **Changes** show to about 0.1 or 0.2 °C. One raw step is about 0.3 °C, so the hut averages 64 readings.
- **The absolute value** can be off by several °C. ST's factory calibration is only good to ±5 °C. A fixed offset can be corrected in Home Assistant.
- **Versions:** house 1.1 understands every hut version. House 1.0 ignores a hut on 1.9, so update the house first.

**Type 7, collected:** bits 2–3 of byte 3 say which button was pressed, 1 mail or 2 package. Bits 0–1 still carry the door states, and the house acks it like any other message.

### Downlink (house → mailbox): ack 2 bytes, or ack + config 15 bytes, + signature

| Byte | Field | Encoding |
|---|---|---|
| 0 | Type | 8 ack, 9 ack + config |
| 1 | Sequence number acked | |
| 2 | Commands | Bit 0 run sweep, the rest spare |
| 3 | Config version | 1 to 255, then back to 1. Never 0 |
| 4 | Mail cooldown | Minutes, 0 = off |
| 5 | Package cooldown | Minutes, 0 = off |
| 6 | Abandoned timer | Minutes, 0 = off |
| 7 | Stay-awake / LED time | Seconds, 0 = LEDs off |
| 8 | Link mode | Bit 0 auto-SF, bit 1 auto-power, bits 4–6 SF − 7 |
| 9 | Starting TX power | int8, dBm |
| 10 | Max TX power | int8, dBm |
| 11 | Retries | |
| 12 | Check-in interval | Hours, 0 = off |
| 13 | Buzzer | Bits 0–1 chirp on mail / package, bits 2–4 delay in 0.5 s steps, bits 5–7 pattern |
| 14 | Camera LED max-on | Minutes, 0 = off |

**Config flow:**
1. An edit in Home Assistant bumps the config version.
2. The next ack carries the whole block.
3. The mailbox answers "config applied".
4. Home Assistant's config status changes from Pending to Applied.

**Duplicates:** the house acks a retry it has already seen, but doesn't raise a second event.

**After a reboot or battery change:** the sequence number restarts. When the house receives a boot message (type 4), it clears its duplicate check.

**Replays:** the signature blocks forged packets, not replayed real ones. That's limited because the mailbox only accepts an ack for the message it just sent, and the house ignores a repeat of the last message. The worst case is a stale config or event, which is acceptable here.

### What the house firmware must do

- **Radio:** 915 MHz, 125 kHz, CR 4/5, CRC on, normal IQ, private network. On the stock Wio: `AT+TEST=RFCFG,915,SF9,125,12,15,22,ON,OFF,OFF`.
- **Signature:** the first 4 bytes of the AES-CMAC over everything before it.
- **Answer fast:** the ack must start within 1.5 s of the end of the uplink. The mailbox sends its next message as soon as 0.3 s after an ack, so go straight back to listening.
- **When to send the config block:** whenever byte 6 of the uplink differs from the house's config version, and always for a button fetch (type 3). Keep the version through house restarts.
- **SF default:** static SF9, with auto-SF off and auto-power on. Only change the SF if auto-SF is turned on or the static SF is edited in Home Assistant.
- **Changing SF:** send the config on the old SF, then listen on the new one. The mailbox sends "config applied" on the new SF about 1 s later. If nothing is heard for 30 s, go back to SF9. If nothing is heard for 26 h, go to SF9 too. When the mailbox gets no answer on its own SF, it also tries SF9, and stays there if that works.
- **Sweep:**
  1. The house sets command bit 0 in a type 9 ack, and clears it once a sweep start arrives.
  2. The mailbox sends type 6, phase 1. The house acks it. If it repeats, ack again and restart the clock.
  3. 5 s after the ack, four 25 s slots begin: SF7, SF8, SF9, SF10. Each has 40 unacked test packets (phase 2), cycling 14, 8, 5, 2 and 0 dBm. Byte 1 is the packet number (0–39) and byte 2 is SF − 7.
  4. The house returns to the normal SF, and the mailbox sends phase 3, which is acked. Door events during a sweep are sent afterwards.
- **Recover a stuck Wio:** on 27 December 2026 the stock Wio stopped accepting commands but kept receiving and printing packets, so the mailbox got no acks. The cause is unknown. Its RESET button cleared it, with no power cut.
  1. Wire a spare ESP32 pin to the Wio's RST. Pull it low to reset, and otherwise leave it floating (open-drain), never driven high.
  2. Every command gets a reply. If one doesn't, try once more, then pulse RST.
  3. A reset leaves test mode, so set it all up again: `AT+MODE=TEST`, the `RFCFG` line, then `AT+TEST=RXLRPKT`.
  4. Send a check command every few minutes when idle, then `AT+TEST=RXLRPKT` again, so a stuck Wio is found before a message arrives.
  5. The mailbox's first round of tries lasts about 15 s, so finish the reset and setup well within that.

**Details settled while writing the house firmware (December 2026):**
- **Repeats and door states:** a repeat never raises a second event, but the door states in it are still used, because they're newer.
- **"Mailbox online"** goes off when nothing is heard for the check-in interval plus 2 hours, which is 26 h by default. With check-ins off, it never goes off.
- **Missed messages** counts gaps in the numbering. Messages the hut dropped because a newer one replaced them count too.
- **Settings and sweeps:** settings never go out in the answer to a sweep message. They wait for the next one.
- **Limits:** times are 0 to 240, power −9 to 22 dBm, retries 0 to 15, SF 7 to 12. Lowering the max power below the starting power lowers both.
- **First start:** the config version starts at a random number, so an erased house can't match the number the hut already has. The hut gets the house's settings at its first message.
- **Auto-power:** aims for an SNR 10 dB above the least the SF can decode, using the weakest of the last 8 messages.
  - It raises the power after 3 messages and lowers it only after 8.
  - Changes under 3 dB are skipped, and it never goes below 0 dBm, the lowest power tested in the range sweep.
  - Each change costs the hut one extra "config applied" message.
- **Auto-SF** (off by default): picks the fastest of SF7 to SF10 that has the same 10 dB to spare at 14 dBm, or at the starting power if auto-power is off. If the hut falls back to SF9, it stays on SF9 until 8 more messages have been heard.
- **Stuck Wio:** a command has 0.5 s to be answered, is tried once more, and then the Wio is reset. It's never reset during a transmission, unless the ESP32 itself restarts. An idle Wio is checked every 5 minutes.
- **Zigbee:**
  - One custom cluster, 0xFC10, holds everything. Only the custom quirk (`mailbox_hut.py`) makes it readable in ZHA.
  - Changes are sent at once. Everything is sent again every 10 minutes and after a failed send, in case Home Assistant was down.
  - Log lines go out half a second apart, so Home Assistant records each one. Up to 32 wait while Zigbee is down, then the oldest is dropped.
- **Restarts:** has mail, has packages, settings, counters and the last message number are saved after every message. If the firmware hangs for 15 s, it restarts itself.
- **Not built yet:** "Mail last collected" and "packages last collected" times, and updates over Zigbee. The flash layout already has room for updates.

[`wio-house-sim.ps1`](../Wio%20test%20scripts%20for%20stock%20firmware/wio-house-sim.ps1) does all of this from a PC except changing SF for normal messages and recovering a stuck Wio.

## Home Assistant (ZHA) entities

All on one device, "Mailbox hut", mapped by a custom ZHA quirk.

- **Status:**
  - Mail door, package door (binary sensors)
  - Last event
  - Has mail, has packages (see below)
  - Mail last collected, packages last collected: the time of each *(proposed)*
  - Battery (V)
  - Mailbox temperature (one decimal)
  - Mailbox online: problem if nothing is heard for about 26 h
- **"Has mail" and "has packages":**

  | | Has mail | Has packages |
  |---|---|---|
  | Turns on | Mailbox door opened | Package door opened |
  | Turns off | "Mail collected" pressed, and nothing else | "Packages collected" pressed, and nothing else |

  - Closing a door, an "abandoned" event, a check-in or a restart never changes them. The house keeps both states through its own restarts.
  - Opening the door to collect sends "opened" as usual, then the button press turns the state off. Closing the door afterwards leaves it off.
  - The kitchen indicator will show these two states.
- **Arrival notification hold:** opening the door to collect would otherwise send a false "you have mail" alert.
  - Home Assistant waits before sending an arrival notification. The wait is configurable, 60 s by default.
  - If that door's "collected" message arrives during the wait, the notification is cancelled and the visit is logged as a collection.
  - Only the notification waits. "Has mail" and "has packages" still change right away.
- **Settings:**
  - Numbers: mail and package cooldown, abandoned timer, stay-awake time, camera LED max-on, check-in interval, starting TX power, max TX power, retries, static SF
  - Switches: auto-SF (off by default), auto-power (on by default)
  - Buzzer settings: added at buzzer testing
  - Config status sensor
- **Static SF and starting power mirror auto:** while auto is on, these show the values auto is using, and the house rejects edits to them, so they snap back. The dashboard shows them read-only while auto is on, using a conditional card. With auto off, they keep the last value.
- **Diagnostics:**
  - Uplink RSSI and SNR
  - Downlink RSSI and SNR
  - "Last message link" text, such as "SF9 · 14 dBm · 1 try", with attributes
  - Messages received, duplicates and missed
  - Log line
- **Button:** run sweep at next wake. The results go to the log file and to a "last sweep summary" sensor.

**Logging:** the ZHA sensors keep history in the recorder. A Home Assistant automation also appends each log line to a file in the config folder.
