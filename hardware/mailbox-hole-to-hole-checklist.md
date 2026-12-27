# Mailbox board: hole-to-hole checklist

Use this with [mailbox-hole-map.png](mailbox-hole-map.png), which shows the same thing as a picture, and [mailbox-schematic.svg](mailbox-schematic.svg). Reference names (R21, C14 and so on) match `mailbox.fzz`.

## How to read it

- **R** is the row, counted from the FRONT edge (LEDs and wake button): R1 to R28.
- **C** is the column, counted from the LEFT (USB side): C1 to C17.
- Everything is given **from the component side**, the plain side with no copper. On the copper side, left and right are swapped: C1 is on your right when the front edge is at the top.
- Parts named R1, R21, C14 and so on always come with their value, so they don't get mixed up with holes, which are written like R16C1.

## Before soldering

- [ ] Dry-fit the Wio. Its two pin rows should drop into **R21** and **R28**, with 5V in R21C5 and GND in R28C5. The rows are 7 holes apart on the real board. `mailbox.fzz` shows them 8 apart (R20 and R28), because the Fritzing part is slightly too tall. If yours fits differently, stop and adjust the Wio end of the wires.
- [ ] Check the 2N3904 pinout against its datasheet. This layout assumes E, B, C from left to right with the flat face toward you.
- [ ] Check that the Wio works and that every pin you need is good. It's very hard to remove once soldered in.

## 1. Parts

Fit from the component side. Resistors and the ceramic capacitors can go in either way round. The 2-hole spacing is 5 mm, so stand the resistors upright if they're too long to lie flat.

| Done | Part | Value | Job | Hole | Hole |
|---|---|---|---|---|---|
| ☐ | D1 | 1N4148 | buzzer diode | R6C2 (striped end) | R6C6 |
| ☐ | R3 | 470Ω | camera LED | R6C13 | R6C15 |
| ☐ | R9 | 1k | buzzer base | R9C7 | R9C9 |
| ☐ | R21 | 10M | mail button pull-up | R16C1 | R18C1 |
| ☐ | R22 | 10M | mail reed pull-up | R16C4 | R18C4 |
| ☐ | R23 | 10M | package button pull-up | R16C7 | R18C7 |
| ☐ | R24 | 10M | package reed pull-up | R16C10 | R18C10 |
| ☐ | R25 | 100k | mail reed series | R14C6 | R16C6 |
| ☐ | R26 | 100k | mail button series | R14C3 | R16C3 |
| ☐ | R27 | 100k | package button series | R14C9 | R16C9 |
| ☐ | R28 | 100k | package reed series | R14C12 | R16C12 |
| ☐ | R29 | 100k | USB detect, top | R10C4 | R12C4 |
| ☐ | R30 | 100k | USB detect, bottom | R9C1 | R9C3 |
| ☐ | R31 | 10M | battery divider, top | R3C8 | R5C8 |
| ☐ | R32 | 10M | battery divider, bottom | R5C9 | R5C11 |
| ☐ | R33 | 100k | buzzer base pull-down | R11C9 | R13C9 |
| ☐ | R34 | 1k | yellow LED | R2C3 | R2C5 |
| ☐ | R35 | 330Ω | green LED | R1C3 | R1C5 |
| ☐ | C1 | 100µF | battery reservoir | R1C11 | R3C11 |
| ☐ | C6 | 100µF | battery reservoir | R1C13 | R3C13 |
| ☐ | C14 | 10nF | mail button filter | R14C2 | R16C2 |
| ☐ | C15 | 10nF | package reed filter | R14C11 | R16C11 |
| ☐ | C16 | 10nF | package button filter | R14C8 | R16C8 |
| ☐ | C17 | 10nF | mail reed filter | R14C5 | R16C5 |
| ☐ | C18 | 10nF | battery divider filter | R6C9 | R6C11 |

- [ ] **Q1, 2N3904:** emitter R10C8, base R10C9, collector R10C10. The flat face points toward the BACK (the Wio).
- [ ] **J4, reflash header (4 pins):** R19C7 DIO, R19C8 DLK, R19C9 RST, R19C10 GND.
- [ ] **JST-XH connectors (right-angle), openings facing the RIGHT edge, pins in column 17:**

| Done | Connector | Pin 1 | Pin 2 | Pin 3 | Pin 4 | Pin 5 |
|---|---|---|---|---|---|---|
| ☐ | Camera LED (2-pin) | R5C17: − | R6C17: + |  |  |  |
| ☐ | Mailbox (4-pin) | R8C17: button | R9C17: GND | R10C17: GND | R11C17: reed |  |
| ☐ | Package (5-pin) | R13C17: button | R14C17: GND | R15C17: empty | R16C17: GND | R17C17: reed |

Pin 1 is always the one nearest the FRONT.

The connectors sit in column 17, the last one, so their openings reach the case wall that the antenna goes through. The rest of the connector wiring ends in column 16, and joints B34 to B43 bridge each pin across. `mailbox.fzz` may still show the pins in column 16.

## 2. Solder joints on the copper side

Join every hole in the range. Use a bare tinned wire for the long ones and a bent-over lead or a solder bridge for the short ones. Joints that end at R21 finish at a Wio pin, so do the last bit after the Wio is in.

| Done | Joint | What | Holes |
|---|---|---|---|
| ☐ | B1 | Battery minus bus | R1C10 to R1C16 |
| ☐ | B2 | Battery plus bus | R3C8 to R3C16 |
| ☐ | B3 | 3V3 at the buzzer | R5C2 to R7C2 |
| ☐ | B4 | 3V3 bus | R18C1 to R18C12, R18C6 to R21C6 |
| ☐ | B5a | Main GND bus | R5C11 to R5C16 |
| ☐ | B5b | Main GND bus | R6C11 to R6C12 |
| ☐ | B5c | Main GND bus | R10C12 to R10C16 |
| ☐ | B5d | Main GND bus | R13C1 to R13C14 |
| ☐ | B5e | Main GND bus | R14C14 to R14C16 |
| ☐ | B5f | Main GND bus | R9C1 to R13C1 |
| ☐ | B5g | Main GND bus | R13C2 to R14C2 |
| ☐ | B5h | Main GND bus | R13C5 to R14C5 |
| ☐ | B5i | Main GND bus | R10C8 to R14C8 |
| ☐ | B5j | Main GND bus | R13C11 to R14C11 |
| ☐ | B5k | Main GND bus | R5C12 to R13C12 |
| ☐ | B5l | Main GND bus | R13C14 to R14C14 |
| ☐ | B5m | Main GND bus | R9C16 to R10C16 |
| ☐ | B5n | Main GND bus | R14C16 to R16C16 |
| ☐ | B6 | Transistor collector to buzzer − | R9C10 to R10C10 |
| ☐ | B7 | Transistor base | R9C9 to R11C9 |
| ☐ | B8 | Buzzer − | R5C6 to R7C6 |
| ☐ | B9 | Battery divider middle | R5C8 to R5C9, R6C8 to R6C9, R5C8 to R6C8 |
| ☐ | B10 | Green LED resistor to D10 wire | R1C2 to R1C3 |
| ☐ | B11 | Green LED resistor to LED wire | R1C5 to R1C6 |
| ☐ | B12 | Yellow LED resistor to D9 wire | R2C2 to R2C3 |
| ☐ | B13 | Yellow LED resistor to LED wire | R2C5 to R2C6 |
| ☐ | B14 | Camera LED resistor to SCK wire | R6C13 to R7C13 |
| ☐ | B15 | Camera LED resistor to connector | R6C15 to R6C16 |
| ☐ | B16 | Mailbox pin 1 | R8C15 to R8C16 |
| ☐ | B17 | USB detect middle | R9C3 to R9C4, R9C4 to R10C4 |
| ☐ | B18 | Buzzer base resistor to A3 wire | R9C6 to R9C7 |
| ☐ | B19 | Mailbox pin 4 | R11C15 to R11C16 |
| ☐ | B20 | USB detect 5V | R12C3 to R12C4 |
| ☐ | B21 | Package pin 1 | R13C15 to R13C16 |
| ☐ | B22 | Mail button, connector side | R14C3 to R14C4 |
| ☐ | B23 | Mail reed, connector side | R14C6 to R14C7 |
| ☐ | B24 | Package button, connector side | R14C9 to R14C10 |
| ☐ | B25 | Package reed, connector side | R14C12 to R14C13 |
| ☐ | B26 | Mail button, Wio side | R16C1 to R16C3, R16C2 to R17C2 |
| ☐ | B27 | Mail reed, Wio side | R16C4 to R16C6, R16C5 to R17C5 |
| ☐ | B28 | Package button, Wio side | R16C7 to R16C9, R16C8 to R17C8 |
| ☐ | B29 | Package reed, Wio side | R16C10 to R16C12, R16C11 to R17C11 |
| ☐ | B30 | Reflash DIO | R19C7 to R21C7 |
| ☐ | B31 | Reflash DLK | R19C8 to R21C8 |
| ☐ | B32 | Reflash RST | R19C9 to R21C9 |
| ☐ | B33 | Reflash GND | R19C10 to R21C10 |
| ☐ | B34 | Camera LED pin 1 (−) | R5C16 to R5C17 |
| ☐ | B35 | Camera LED pin 2 (+) | R6C16 to R6C17 |
| ☐ | B36 | Mailbox pin 1 (button) | R8C16 to R8C17 |
| ☐ | B37 | Mailbox pin 2 (GND) | R9C16 to R9C17 |
| ☐ | B38 | Mailbox pin 3 (GND) | R10C16 to R10C17 |
| ☐ | B39 | Mailbox pin 4 (reed) | R11C16 to R11C17 |
| ☐ | B40 | Package pin 1 (button) | R13C16 to R13C17 |
| ☐ | B41 | Package pin 2 (GND) | R14C16 to R14C17 |
| ☐ | B42 | Package pin 4 (GND) | R16C16 to R16C17 |
| ☐ | B43 | Package pin 5 (reed) | R17C16 to R17C17 |

Package pin 3 (R15C17) gets no bridge. Keep it clear of the GND joint beside it in column 16.

## 3. Wires

Use insulated wire. The Wio ends can be soldered in the hole next to the pin (R20 for the front row, R27 for the back row) and bridged to it. Fit any that pass under the Wio before the Wio goes in.

| Done | Wire | From | To | What |
|---|---|---|---|---|
| ☐ | W1 | Wio "+" pad | R3C10 | Battery plus to the Wio "+" pad |
| ☐ | W2 | Wio "−" pad | R1C10 | Battery minus to the Wio "−" pad |
| ☐ | W3 | R13C1 | R28C5 (Wio GND) | GND bus to the Wio |
| ☐ | W4 | R5C2 | R18C12 | 3V3 to the buzzer |
| ☐ | W5 | R12C3 | R21C5 (Wio 5V) | 5V for USB detect |
| ☐ | W6 | R6C8 | R28C8 (Wio A4) | Battery reading |
| ☐ | W7 | R9C6 | R28C9 (Wio A3) | Buzzer drive |
| ☐ | W8 | R9C4 | R21C13 (Wio NSS) | USB detect |
| ☐ | W9 | R7C13 | R21C14 (Wio SCK) | Camera LED |
| ☐ | W10 | R1C2 | R21C15 (Wio D10) | Green LED |
| ☐ | W11 | R2C2 | R21C16 (Wio D9) | Yellow LED |
| ☐ | W12 | R5C6 | R9C10 | Buzzer − to the transistor |
| ☐ | W13 | R17C2 | R28C13 (Wio Rx1) | Mail button |
| ☐ | W14 | R17C5 | R28C14 (Wio Tx1) | Mail reed |
| ☐ | W15 | R17C8 | R28C15 (Wio Rx2) | Package button |
| ☐ | W16 | R17C11 | R28C16 (Wio Tx2) | Package reed |
| ☐ | W17 | R14C4 | R8C15 | Mail button to mailbox pin 1 |
| ☐ | W18 | R14C7 | R11C15 | Mail reed to mailbox pin 4 |
| ☐ | W19 | R14C10 | R13C15 | Package button to package pin 1 |
| ☐ | W20 | R14C13 | R17C16 | Package reed to package pin 5 |

## 4. The Wio

- [ ] Solder it in last, top side up, with USB over the LEFT edge and the antenna jack over the RIGHT edge.
- [ ] Solder all the pins, then finish the joints and wires that end at R21 and R28.
- [ ] Solder W1 and W2 to the "+" and "−" pads, which hang off the left edge of the board.
- [ ] Leave SCL, SDA, RX, TX, D0 and MOSI unconnected. SCL and SDA have 4.7k pull-ups on the Wio that would drain the battery, and RX and TX go to its USB chip.

## 5. Parts off the board

| Done | Wire | Hole | Goes to |
|---|---|---|---|
| ☐ | E1 | R1C6 | Green LED, long leg (+) |
| ☐ | E2 | R10C1 | Green LED, short leg (−) |
| ☐ | E3 | R2C6 | Yellow LED, long leg (+) |
| ☐ | E4 | R11C1 | Yellow LED, short leg (−) |
| ☐ | E5 | R12C1 | Wake button, either terminal |
| ☐ | E6 | R21C12 (Wio MISO) | Wake button, other terminal |
| ☐ | E7 | R7C2 | Buzzer S |
| ☐ | E8 | R7C6 | Buzzer − |
| ☐ | E9 | R1C16 | Battery holder − |
| ☐ | E10 | R3C16 | Battery holder + |

The buzzer module's middle pin stays empty. Solder the battery holder wires (E9, E10) last, with no battery in the holder.

**Cables from the connectors:**

| Connector | Plug pin | Goes to |
|---|---|---|
| Camera LED | 1 | LED short leg (−) |
| Camera LED | 2 | LED long leg (+) |
| Mailbox | 1 and 2 | "Mail collected" button |
| Mailbox | 3 and 4 | Mailbox door reed |
| Package | 1 and 2 | "Packages collected" button |
| Package | 3 | Empty |
| Package | 4 and 5 | Package door reed |

## 6. Meter checks before power

Battery out of its holder, USB unplugged, buttons not pressed, reed cables unplugged.

- [ ] Beeps: battery holder − contact to the Wio "−" pad, and to the Wio GND pin. Battery holder + contact to the Wio "+" pad.
- [ ] Beeps: every connector GND pin (Camera LED 1, Mailbox 2 and 3, Package 2 and 4) to the Wio GND pin.
- [ ] No steady beep (a short one while capacitors charge is normal): battery "+" to "−", 3V3 to GND, 5V to GND.
- [ ] No beep between neighbouring Wio pins, in both rows, except where the schematic joins them.
- [ ] No beep from Mailbox pin 1 or 4, or Package pin 1 or 5, to GND.
- [ ] Before the first battery goes in, check that the **+** end of the holder is the one that beeps to the Wio "+" pad, and mark a bold **+** on the holder and on the case beside it. A reversed battery could damage the Wio.
