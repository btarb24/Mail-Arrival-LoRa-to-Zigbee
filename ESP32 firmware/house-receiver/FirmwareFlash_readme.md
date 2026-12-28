# Flash the house ESP32-C6

The Wio can stay connected to the ESP32. Leave the Wio's own USB unplugged and its antenna on.

1. Plug the ESP32 into the PC with a USB data cable.
2. In Device Manager, under **Ports (COM & LPT)**, find its COM number.
   - **The one USB cable shows up as two COM ports. That's normal, and either one works.** One is the board's USB-to-serial chip (CH343). The other is the ESP32's built-in USB.
   - Not sure which ports are the ESP32's? Unplug it and see which two disappear.
3. Close Termite, so the port is free.
4. In a command prompt, in this folder, run these with your port in place of `COM12`:

   ```
   python -m pip install esptool
   python -m esptool --chip esp32c6 --port COM12 write_flash 0x0 house-receiver-full.bin
   ```

   The first line is only needed once per PC.
5. Wait for `Hash of data verified`, then tap the ESP32's RESET button.

## Which file

| File | Address | Use it for | Key and settings |
|---|---|---|---|
| `house-receiver-full.bin` | `0x0` | First flash, or starting over | **Erased** |
| `house-receiver-app.bin` | `0x20000` | Updates | Kept |

Update command:

```
python -m esptool --chip esp32c6 --port COM12 write_flash 0x20000 house-receiver-app.bin
```

## Check it

Open either COM port in Termite at **115200** baud. Wait 10 seconds and type `status`. It should show the firmware version and `Wio OK`.

After a full flash, also type `key ` and the 32 digits from `hut.key`.

## If it fails

| Problem | Fix |
|---|---|
| `invalid choice: 'write-flash'` | Older esptool. Use `write_flash`, with an underscore |
| Can't open the port | Close Termite and anything else using it |
| Can't connect | Try the other COM port. Or hold BOOT, tap RESET, let go of BOOT, and run the command again |
| No COM ports at all | Try another cable. Some only carry power |
