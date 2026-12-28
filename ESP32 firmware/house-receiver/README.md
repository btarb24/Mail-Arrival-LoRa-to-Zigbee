# House receiver firmware (ESP32-C6)

Listens to the package hut through the stock Wio-E5 mini, answers it, and shows everything in Home Assistant over Zigbee. It's also a Zigbee router. Wiring: [house-wiring.md](../../hardware/house-wiring.md). Behavior and message format: [DESIGN.md](../../docs/DESIGN.md).

## 1. Flash it

Use the ESP32 board's USB port. If two COM ports appear, either one works.

In PowerShell, with Python installed:

```
pip install esptool
python -m esptool --chip esp32c6 --port COM5 write_flash 0x0 house-receiver-full.bin
```

Change `COM5` to your port. `write_flash` works in esptool 4 and 5. If it can't connect, hold BOOT, tap RESET, release BOOT, and try again.

**For later updates, use the app file instead.** It keeps the key, the settings and the Zigbee pairing. The full file erases the first two:

```
python -m esptool --chip esp32c6 --port COM5 write_flash 0x20000 house-receiver-app.bin
```

## 2. Give it the key

It needs the same key as the hut, from `hut.key` in "Wio test scripts for stock firmware".

1. Open the port in Termite at **115200** baud.
2. Type `key ` and the 32 digits. It answers `Key saved`.
3. Type `status`. It should say `key set` and `Wio OK`.

Then press the hut's wake button. You should see `Wake button`, then `Settings applied`. Stop `wio-house-sim.ps1` first, or both will answer.

| Command | Does |
|---|---|
| `status` | Shows the key, Wio, Zigbee, doors, battery and counters |
| `key <32 digits>` | Saves the key |
| `pair` | Leaves the Zigbee network and looks for a new one |
| `restart` | Restarts the ESP32 |

## 3. Add it to Home Assistant

Do these in order, because ZHA only shows the entities if it has the device file first.

1. Copy `home-assistant/mailbox_hut.py` to a `custom_zha_quirks` folder inside Home Assistant's config folder.
2. Add this to `configuration.yaml`. If there's already a `zha:` section, add the two lines to it:

   ```yaml
   zha:
     enable_quirks: true
     custom_quirks_path: /config/custom_zha_quirks/
   ```
3. Restart Home Assistant.
4. In ZHA, choose Add device, with the receiver powered. It looks for a network by itself until it finds one.

It appears as "Mailbox House receiver". If it only shows LQI and RSSI, the device file wasn't loaded: check the path, restart Home Assistant, then remove the device and add it again.

After replacing `mailbox_hut.py` with a newer one, restart Home Assistant. There's no need to pair again.

Settings changed in Home Assistant wait in the receiver until the hut's next message. Press the hut's wake button to send them right away. "Config status" shows Pending until the hut confirms.

## Build it yourself

ESP-IDF 5.5, in an ESP-IDF terminal:

```
idf.py set-target esp32c6
idf.py build
```

`sh test/run.sh` runs the receiver's logic on a PC against the hut's real code and a simulated Wio. `python test/test_quirk.py frames.txt` checks the Home Assistant file with the real ZHA library.
