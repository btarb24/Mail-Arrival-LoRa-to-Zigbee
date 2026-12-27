# Mailbox unit: parts list

Reference names match `mailbox.fzz`, the [schematic](mailbox-schematic.svg) and the [checklist](mailbox-hole-to-hole-checklist.md). **TBD** means not recorded yet; fill it in from the actual part. The spares column is from the project notes of December 2026, not a fresh count.

## On the board

| Ref | Qty | Part | Part number | Spares on hand |
|---|---|---|---|---|
| Wio-E5 mini | 1 | LoRa board, STM32WLE5JC, with the two swaps below | Seeed Wio-E5 mini | TBD |
| C1, C6 | 2 | 100 µF 6.3 V X5R leaded ceramic, 5 mm spacing | TDK FK22X5R0J107M | TBD |
| C14, C15, C16, C17, C18 | 5 | 10 nF ceramic disc, marked "103" | TBD | TBD |
| R21, R22, R23, R24, R31, R32 | 6 | 10 MΩ, 1/8 W | TBD | Yes, count TBD |
| R25, R26, R27, R28, R29, R30, R33 | 7 | 100 kΩ | TBD | TBD |
| R9, R34 | 2 | 1 kΩ | TBD | TBD |
| R35 | 1 | 330 Ω | TBD | TBD |
| R3 | 1 | 470 Ω | TBD | TBD |
| Q1 | 1 | NPN transistor, TO-92 | 2N3904 | TBD |
| D1 | 1 | Signal diode. Fritzing labels it 1N4001, which is wrong | 1N4148 | TBD |
| J4 | 1 | 4-pin male header, 2.54 mm (reflash) | Generic | TBD |
| Perfboard | 1 | Single-sided, 17 × 28 holes, 2.54 mm, 90.3 mm long | TBD | TBD |
| Wire | | Insulated hookup wire, and bare tinned wire for the buses | TBD | TBD |

**Swapped on the Wio itself** (see [BUILD-GUIDE.md](../docs/BUILD-GUIDE.md), step 7):

| Ref on the Wio | Qty | Part | Part number | Spares on hand |
|---|---|---|---|---|
| U2 | 1 | 3.3 V regulator, 25 nA, SOT-23-5 | TI TPS7A0233DBVR | 3 |
| D10 | 1 | Diode, SOD-123FL | GS1010FL | 10 |

Also on hand but **not used**: 10× XC6201P331PR-G regulators. Don't fit one in place of U2 without checking its pinout and idle current.

## Connectors

All JST-XH, 2.5 mm. `mailbox.fzz` shows Molex PicoBlade parts only as stand-ins.

| Connector | Qty | Board side, right-angle | Cable housing | Crimps used |
|---|---|---|---|---|
| Camera LED | 1 | S2B-XH-A | XHP-2 | 2 |
| Mailbox | 1 | S4B-XH-A | XHP-4 | 4 |
| Package | 1 | S5B-XH-A | XHP-5 | 4 |

Crimp contacts: SXH-001T-P0.6, 10 in total, plus a few extra for mistakes. If you used a kit, note its brand here: ________

## Off the board

| Item | Qty | Part | Part number | Spares on hand |
|---|---|---|---|---|
| Battery | 1 | 3.6 V lithium thionyl chloride, ½AA, not rechargeable | Saft LS14250 | 10 |
| Battery holder | 1 | ½AA (14250) plastic holder with a spring contact, screwed inside the case, wires soldered to the board | TBD | TBD |
| Buzzer | 1 | Active buzzer module | Keyes KY-012 | TBD |
| Green LED, yellow LED | 1 each | Front panel | Size and part TBD | TBD |
| Red LED | 1 | In the dummy camera | Size and part TBD | TBD |
| Wake button | 1 | 19 mm momentary panel button, normally open | TBD | TBD |
| "Collected" buttons | 2 | 6 × 6 mm momentary tactile switch, normally open, 4.25 mm tall including the plunger. One each for mailbox and package, in the 3D-printed button cases | Omron B3F-1000 | TBD |
| Reed switches | 2 | Closed when the magnet is near. Already fitted in the hut | TBD | TBD |
| Door cable | | Cat5, twisted pairs | Generic | TBD |
| Antenna | 1 | 915 MHz, came with the Wio | Stock | TBD |

Spare LS14250 cells age on the shelf, so check their date before relying on one years from now.

## Enclosure and finishing

| Item | Part |
|---|---|
| Enclosure | 3D printed in PETG or ASA. Files TBD |
| USB port plug | 3D printed in TPU |
| Contact grease | Dielectric grease, thin film on the battery holder contacts |
| Holder screws | Countersunk stainless, heads covered with Kapton or electrical tape. Size TBD |
| Conformal coating | Krylon clear acrylic, or nail polish |
| Vent membrane (optional) | ePTFE, part TBD |
| Board and enclosure screws | TBD |

No ferrite is used on the mailbox unit.

## Tools for reflashing

ST-Link V2 (a clone works), STM32CubeProgrammer, and a USB cable for the Wio.
