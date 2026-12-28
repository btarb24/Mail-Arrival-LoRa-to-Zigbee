# Mail arrival: LoRa to Zigbee

Get a Home Assistant notification when the mail carrier opens the mailbox door or the package door of a roadside mailbox hut, about 1/4 mile from the house through forest.

> Status: **work in progress.** Radio range is proven, the programming chain works and the low-power board mod is done, with a measured sleep current of 1.4 µA. The mailbox firmware runs on the real board, and the house firmware is written but not yet tried on hardware.

## How it works

```
 Mailbox hut (battery)                     House (USB power, attic)
 ┌──────────────────────┐   LoRa 915 MHz   ┌──────────────────────────────┐   Zigbee   ┌────────────────┐
 │ Wio-E5 mini (STM32WL)│ ───────────────▶ │ Wio-E5 mini (stock AT fw)    │            │ Home Assistant │
 │ reed switches, LEDs, │ ◀─────────────── │      │ UART                  │ ─────────▶ │ (ZHA)          │
 │ buzzer, button       │       ack        │ ESP32-C6 (Zigbee router)     │            └────────────────┘
 └──────────────────────┘                  └──────────────────────────────┘
```

- **Mailbox unit:** a Seeed Wio-E5 mini running custom firmware. It's designed to sleep at about 1–2 µA (the bare board measured 1.4 µA) and wakes when a door reed switch changes. It sends a tiny LoRa packet and retries, raising power, until the house acks.
- **House unit:** a second Wio-E5 mini on Seeed's factory AT firmware does the radio work. An ESP32-C6 drives it over UART and appears in Home Assistant as a Zigbee device.
- **Kitchen indicator (later):** a small Zigbee box with Mail and Package LEDs, a beep and a clear button.

## Features (planned)

- **Two doors:** the mailbox door and the package (hut) door, each with opened, closed and abandoned events.
- **Configurable from Home Assistant:** new settings reach the mailbox inside the ack to its next message.
- **One "wake and fetch" button** on the enclosure, to pull pending settings right away.
- **Theft deterrents:** a buzzer, and a red LED in a dummy camera.
- **Signed packets**, so stray or forged radio messages are ignored.

See [docs/DESIGN.md](docs/DESIGN.md) for the full feature list, pin map, packet format and Home Assistant entities.

## Hardware

| Part | Use |
|---|---|
| 2× Seeed Wio-E5 mini (STM32WLE5JC LoRa) | Mailbox unit, house radio |
| ESP32-C6 dev board | House Zigbee bridge |
| ST-Link V2 (clone is fine) + STM32CubeProgrammer | Flashing the mailbox Wio over SWD |
| Saft LS14250 3.6 V cell | Mailbox power |
| TI TPS7A0233DBVR LDO (25 nA Iq) | Replaces the Wio's AP2112K regulator (55 µA Iq) |
| GS1010FL diode | Replaces the Wio's USB OR-ing diode D10 |
| 2× TDK FK22X5R0J107M 100 µF ceramic | Battery-side bulk for TX bursts |
| 2× reed switches, 10 MΩ resistors, 10 nF caps | Door sensing |
| Active buzzer module, LEDs, three buttons (wake and fetch, mail collected, packages collected) | UI |

See [docs/BUILD-GUIDE.md](docs/BUILD-GUIDE.md) for the board mod and every step so far, and [docs/DESIGN.md](docs/DESIGN.md) for the pin map.

## Repository layout

| Path | What |
|---|---|
| `docs/BUILD-GUIDE.md` | Full build log, step by step, so you can reproduce it |
| `docs/DESIGN.md` | Features, packet format and Home Assistant entities |
| `docs/MAINTENANCE.md` | Battery changes, reflashing, expected readings and fault finding for the mailbox unit |
| `hardware/` | Mailbox board: schematic, hole map, build checklist, parts list and Fritzing file |
| `Wio test scripts for stock firmware/` | PowerShell scripts for bench and range tests between two stock Wio-E5 minis |
| `Wio firmware/blink-test/` | Tiny bare-metal LED blink used to prove the SWD flashing chain |
| `Wio firmware/sleep-test/` | Sleep-current test (Stop2 forever) for measuring battery draw |
| `Wio firmware/mailbox/` | Package hut firmware, with flashing and test steps in its README |
| `ESP32 firmware/house-receiver/` | House receiver firmware and its Home Assistant device file, with flashing and pairing steps in its README |

## Range results so far

Winter, leaves down, about 1/4 mile through forest, hut is 1/2" plywood, stock antennas, attic receiver one floor above a desktop PC:

- SF7, SF8 and SF9 at 125 kHz all delivered 100% from 0 dBm to 14 dBm (1104 of 1104 packets).
- RSSI was about −84 dBm at 14 dBm and −95 dBm at 0 dBm. SNR hit about 0 dB at 0 dBm, so the indoor noise floor, not distance, sets the margin.
- Chosen defaults: SF9, start at 14 dBm, escalate to 17/20/22 dBm on retries, house acks at 22 dBm.

## License

Not chosen yet.
