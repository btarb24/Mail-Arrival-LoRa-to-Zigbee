<#
  Wio-E5 SF + power sweep TRANSMITTER. Pair with wio-rx-sweep.ps1 on the other machine.
  Either machine can be either end. In the sweep we ran, the transmitter was at the hut
  and the receiver was at the house.

  First it sends sync beacons for 5 s (SF9) announcing when the sweep starts, so the
  receiver can line up its schedule without the PC clocks having to match.
  Then every 60 s slot uses one spreading factor (cycling SF7, SF8, SF9).
  Inside each slot it cycles the power levels, one packet at a time.
  Payload (3 bytes hex) = SF, power, sequence. The receiver decodes it.

  Usage:  powershell -ExecutionPolicy Bypass -File .\wio-tx-sweep.ps1
          (options: -Port COM5  -Minutes 15  -SFs 7,8,9  -Powers 14,8,5,2,0,-4,-9)
  Start the receiver FIRST, then this. Close Termite first.
#>
param(
    [string]$Port = "",
    [int]$Freq = 915,
    [int[]]$SFs = @(7, 8, 9),
    [int[]]$Powers = @(14, 8, 5, 2, 0, -4, -9),
    [int]$SlotSec = 60,
    [int]$GuardSec = 4,
    [int]$SyncSec = 5,
    [int]$GapMs = 300,
    [double]$Minutes = 15,
    [string]$LogFile = ".\tx-log.csv"
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\wio-common.ps1"

$sent = @{}
$seq = 0
$stopAt = (Get-Date).AddMinutes($Minutes)
$sp = Open-Wio $Port
try {
    Send-Cmd $sp "AT" | Out-Null
    Send-Cmd $sp "AT+MODE=TEST" "MODE" | ForEach-Object { Write-Host "  $_" }
    "time,sf,power,seq" | Set-Content -Encoding ASCII $LogFile

    # --- Sync phase: announce the start time over the radio ---
    $base = (Get-Epoch) + $SyncSec
    Send-Cmd $sp ("AT+TEST=RFCFG,{0},SF{1},125,12,15,{2},ON,OFF,OFF" -f $Freq, $SyncSF, $SyncPower) "RFCFG" | Out-Null
    Write-Host "Sending sync beacons for $SyncSec s..."
    while (($remain = $base - (Get-Epoch)) -gt 1.0) {
        $payload = "AA{0:X4}" -f [int]($remain * 10)
        Send-Cmd $sp ('AT+TEST=TXLRPKT,"{0}"' -f $payload) "TX DONE|ERROR" 2000 | Out-Null
        Write-Host ("  beacon: sweep starts in {0:N1} s" -f $remain)
        Start-Sleep -Milliseconds 700
    }
    while ((Get-Epoch) -lt $base) { Start-Sleep -Milliseconds 50 }
    $stopAt = (Get-Date).AddMinutes($Minutes)
    Write-Host ("Running until {0}. Slot = {1} s per SF, guard {2} s. Ctrl+C stops early." -f $stopAt.ToString("HH:mm:ss"), $SlotSec, $GuardSec)

    while ((Get-Date) -lt $stopAt) {
        foreach ($p in $Powers) {
            $slot = Get-Slot $SFs $SlotSec $base
            if ($slot.Sec -lt $GuardSec -or $slot.Sec -ge ($SlotSec - $GuardSec)) { Start-Sleep -Milliseconds 200; break }
            $sf = $slot.SF
            $r = Send-Cmd $sp ("AT+TEST=RFCFG,{0},SF{1},125,12,15,{2},ON,OFF,OFF" -f $Freq, $sf, $p) "RFCFG|ERROR"
            if (($r -join " ") -match "ERROR") { Write-Host "  SF$sf $p dBm rejected by firmware, skipping."; continue }
            $seq = ($seq + 1) % 256
            $payload = "{0:X2}{1:X2}{2:X2}" -f $sf, ($p -band 0xFF), $seq
            $r = Send-Cmd $sp ('AT+TEST=TXLRPKT,"{0}"' -f $payload) "TX DONE|ERROR" 2000
            $ok = ($r -join " ") -match "TX DONE"
            $t = (Get-Date).ToString("HH:mm:ss.f")
            Write-Host ("{0}  SF{1}  {2,3} dBm  seq {3,3}  {4}" -f $t, $sf, $p, $seq, ($(if ($ok) { "sent" } else { "NO TX DONE" })))
            if ($ok) {
                "$t,$sf,$p,$seq" | Add-Content -Encoding ASCII $LogFile
                $k = "SF{0}|{1}" -f $sf, $p
                if ($sent.ContainsKey($k)) { $sent[$k]++ } else { $sent[$k] = 1 }
            }
            Start-Sleep -Milliseconds $GapMs
        }
    }
}
finally {
    if ($sp.IsOpen) { $sp.Close() }
    Write-Host ""
    Write-Host "=== SENT per SF / power ==="
    foreach ($sf in $SFs) { foreach ($p in $Powers) {
        $k = "SF{0}|{1}" -f $sf, $p
        Write-Host ("SF{0}  {1,3} dBm  sent {2}" -f $sf, $p, $(if ($sent.ContainsKey($k)) { $sent[$k] } else { 0 }))
    } }
    Write-Host "Log: $LogFile"
}
