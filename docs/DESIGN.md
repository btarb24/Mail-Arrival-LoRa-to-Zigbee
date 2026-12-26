# Design: features, protocol and Home Assistant entities

The agreed design for the firmware on both ends. Both ends are always flashed together, so the packet format carries no version field.

## Mailbox unit

### Hardware (pin labels as printed on the Wio-E5 mini)

The drawings are in [`Hardware schematics/`](../Hardware%20schematics/): schematic, hole map, build checklist and parts list. For battery changes, reflashing and fault finding, see [MAINTENANCE.md](MAINTENANCE.md).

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
| LED 2, green: ack received | D10 (PB10) | 1 kΩ, pin → resistor → LED → GND (active high) |
| Camera LED, red, in the dummy camera | SCK (PB13) | 470 Ω on the board, pin → resistor → LED → GND (active high), leads exit the enclosure |
| Buzzer (KY-012, active) | A3 (PB3) | 2N3904, 1 kΩ base, 100 kΩ pull-down, 1N4148 across the buzzer |
| Battery | + / − pads | LS14250, 2× 100 µF ceramic across it |
| Reflash header | DIO (PA13), DLK (PA14), RST, GND | ST-Link. Leave its 3.3 V off |

**Connectors** (JST-XH, pin 1 nearest the front):

| Connector | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Battery | − | empty | + | | |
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
- **Cooldown:** per door, configurable in minutes. 0 turns it off. The buttons ignore it, and a "collected" press ends it early for that door (see below).
- **Abandoned:** a door open longer than the configured minutes sends an "abandoned" event. 0 turns it off.
- **"Wake and fetch" button:** sends "awake, send anything pending". The house replies with the current config.
- **"Collected" buttons:** "Mail collected" at the mailbox and "Packages collected" in the package hut. Each one tells the house that someone has picked up what was there.
  - The button is behind its door, so a press always comes shortly after that door's "opened" message. It's never blocked by the cooldown, by the door being open, or by a message sent moments before.
  - If the "opened" message is still being sent or retried, the mailbox keeps the press and sends it next. "Opened" always goes first, so a late retry can't turn "has mail" back on.
  - It ends that door's cooldown, starting when the door is next closed. A carrier who comes minutes after you've collected still counts as new mail.
  - It wakes the unit if it's asleep, and retries like a door event.
- **Daily check-in:** at a configurable interval in hours. Carries door states and battery.
- **LEDs:**
  - Yellow is on while awake and flickers on each transmit.
  - Green lights on ack and stays on for the stay-awake time.
  - Yellow blinks fast if every retry fails.
  - Stay-awake time 0 turns the LEDs off.
- **Camera LED:** flashes about 50 ms every second while the package door is open. It's capped at the configured max-on minutes; 0 turns it off.
- **Buzzer:** chirps after a door opens. Settings live in one config byte.
- **Logging:** serial log over the Wio's USB, only while USB is detected.
- **Link:**
  - Default SF9, starting at 14 dBm and ramping on retries up to the max power.
  - Auto-SF and auto-power are run from the house.
  - An SF change uses a handshake with fallback to SF9.

## Defaults (first boot, until the house sends a config)

- Cooldown: 15 min per door
- Abandoned timer: 5 min
- Stay-awake / LED time: 10 s
- Camera LED max-on: 10 min
- Check-in: every 24 h
- Link: SF9, starting power 14 dBm, max power 22 dBm, 6 retries, auto-SF and auto-power on
- Buzzer: chirp on the package door after 1 s

## Packet format

Every packet ends with a 4-byte AES-CMAC signature using a shared key. A packet with a bad signature is dropped.

### Uplink (mailbox → house): 10 bytes + signature

| Byte | Field | Encoding |
|---|---|---|
| 0 | Message type | 1 door event, 2 check-in, 3 button fetch, 4 boot, 5 config applied, 6 sweep, 7 collected |
| 1 | Sequence number | New message +1. Retries reuse it |
| 2 | Retry number | 0 = first try |
| 3 | Doors | Bit 0 mail open, bit 1 package open, bits 2–3 triggering door or "collected" button (0 none, 1 mail, 2 package), bits 4–5 event (0 opened, 1 closed, 2 abandoned; ignored for type 7) |
| 4 | Battery | (mV − 2000) / 10 |
| 5 | TX power | int8, dBm |
| 6 | Config version applied | |
| 7 | Previous ack RSSI | −dBm |
| 8 | Previous ack SNR | int8, dB × 4 |
| 9 | Temperature | int8, °C |

**Type 7, collected** *(proposed encoding: confirm when writing the firmware)*: bits 2–3 of byte 3 say which button was pressed, 1 mail or 2 package. Bits 0–1 still carry the door states, and the house acks it like any other message.

### Downlink (house → mailbox): ack 2 bytes, or ack + config 15 bytes, + signature

| Byte | Field | Encoding |
|---|---|---|
| 0 | Type | 8 ack, 9 ack + config |
| 1 | Sequence number acked | |
| 2 | Commands | Bit 0 run sweep, the rest spare |
| 3 | Config version | Wraps at 255 |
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

**Replays:** the signature blocks forged packets, not replayed real ones. That's limited because the mailbox only accepts an ack for the message it just sent, and the house ignores old sequence numbers. The worst case is a stale config or event, which is acceptable here.

## Home Assistant (ZHA) entities

All on one device, "Mailbox hut", mapped by a custom ZHA quirk.

- **Status:**
  - Mail door, package door (binary sensors)
  - Last event
  - Has mail, has packages (see below)
  - Mail last collected, packages last collected: the time of each *(proposed)*
  - Battery (V)
  - Mailbox temperature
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
  - Switches: auto-SF, auto-power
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
