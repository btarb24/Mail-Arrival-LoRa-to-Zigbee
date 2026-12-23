# Wio-E5 range tests (stock AT firmware)

## Test 2: SF + power sweep (wio-tx-sweep.ps1 + wio-rx-sweep.ps1)
The transmitter first sends sync beacons for 5 s (SF9) announcing when the sweep starts.
The receiver waits for one, then both switch spreading factor on the same schedule:
one SF per 60 s slot (SF7, SF8, SF9, repeating). The PC clocks don't need to match.
The transmitter only sends between second 4 and 56 of each slot.

Copy wio-common.ps1, wio-rx-sweep.ps1 and wio-tx-sweep.ps1 to both PCs, in the same folder. Close Termite.

Either machine can be either end. In the sweep we ran, the transmitter was at the hut
and the receiver was at the house.

Receiver, start FIRST (it waits for the beacon):
  powershell -ExecutionPolicy Bypass -File .\wio-rx-sweep.ps1
Transmitter, start within a minute or so after:
  powershell -ExecutionPolicy Bypass -File .\wio-tx-sweep.ps1

Both stop by themselves after about 15 minutes (5 full SF cycles) and print a summary.
Paste both summaries back (the receiver also writes rx-summary.txt and rx-log.csv,
the transmitter writes tx-log.csv). Power levels the firmware rejects are skipped.
Options: -Port COMx, -Minutes N, -SFs 7,8,9,10, -Powers 14,8,5,2,0,-4,-9

## Test 1: power sweep at one SF (wio-transmitter.ps1 + Termite)
Desktop: powershell -ExecutionPolicy Bypass -File .\wio-transmitter.ps1   (-SF n to change SF)
Laptop Termite: AT+MODE=TEST, AT+TEST=RFCFG,915,SF9,125,12,15,14,ON,OFF,OFF, AT+TEST=RXLRPKT
Payload "1407" = 14 dBm, packet 07.

## Safety
Antennas on both Wios before powering (transmitting without one can damage the radio).
