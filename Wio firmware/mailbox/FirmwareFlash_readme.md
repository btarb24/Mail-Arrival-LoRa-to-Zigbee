# Flash the hut's Wio

**Only for the hut's Wio. Never flash the house Wio.** Its factory firmware can't be put back.

You need an ST-Link V2, STM32CubeProgrammer, a USB-C cable, and `wio-mailbox.hex` from this folder. USB only powers the Wio here. The firmware goes in through the ST-Link.

1. Connect the ST-Link to the reflash header (J4), then plug it into the PC:

   | ST-Link | Hut board |
   |---|---|
   | SWDIO | DIO |
   | SWCLK | DLK |
   | GND | GND |
   | 3.3 V | **Leave off** |
   | RST | Leave off, not needed |

2. Attach the Wio's antenna and plug its USB into the PC. The battery can stay in.
3. In STM32CubeProgrammer choose **ST-LINK**, port **SWD**, mode **Normal**, and click **Connect**.
   - If it won't connect: hold the Wio's RESET button, click Connect, and let go half a second later. It can take a few tries.
4. Open `wio-mailbox.hex`, tick **Verify**, and program it. **Don't choose "Full chip erase"**, because that wipes the secret key and battery calibration.
5. Click Disconnect. **Take the ST-Link leads off the board**, then press the Wio's RESET button. Leads left on an unplugged ST-Link can make the Wio look dead.

## Check it

1. Open the Wio's COM port in Termite at **115200** baud. It shows up as one port, "CP210x". The ST-Link isn't a COM port.
2. Type `status`. It should show the new firmware version, `key set` and the battery voltage.
3. Unplug USB, open and close a door, and look for the green light. It means the house answered.

**First flash, or after a full chip erase:** type `key ` and the 32 digits from `hut.key`. The hut sends nothing until it has the key, and the house needs the same one.

More detail: [README.md](README.md) and [MAINTENANCE.md](../../docs/MAINTENANCE.md).
