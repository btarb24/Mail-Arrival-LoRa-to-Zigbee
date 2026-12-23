<#
  Wio-E5 SF + power sweep RECEIVER. Pair with wio-tx-sweep.ps1 on the other machine.
  Either machine can be either end. In the sweep we ran, the receiver was at the house
  and the transmitter was at the hut.

  Waits for the transmitter's sync beacons (SF9), then switches spreading factor on the
  same schedule as the transmitter,
  decodes each packet's SF / power / sequence, logs it, and prints a summary at the end.

  Usage:  powershell -ExecutionPolicy Bypass -File .\wio-rx-sweep.ps1
          (options: -Port COM4  -Minutes 15  -SFs 7,8,9)
  Start this FIRST, then the transmitter. Close Termite first.
#>
param(
    [string]$Port = "",
    [int]$Freq = 915,
    [int[]]$SFs = @(7, 8, 9),
    [int]$SlotSec = 60,
    [double]$Minutes = 15,
    [string]$LogFile = ".\rx-log.csv",
    [string]$SummaryFile = ".\rx-summary.txt"
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\wio-common.ps1"

$stats = @{}      # key "SF|power" -> list of @(rssi, snr)
$wrongSf = 0
$current = 0
$pending = $null
$stopAt = (Get-Date).AddMinutes($Minutes)
$sp = Open-Wio $Port
try {
    Send-Cmd $sp "AT" | Out-Null
    Send-Cmd $sp "AT+MODE=TEST" "MODE" | ForEach-Object { Write-Host "  $_" }
    "time,sf,power,seq,rssi,snr" | Set-Content -Encoding ASCII $LogFile

    # --- Sync phase: wait for a beacon that says when the sweep starts ---
    Send-Cmd $sp ("AT+TEST=RFCFG,{0},SF{1},125,12,15,14,ON,OFF,OFF" -f $Freq, $SyncSF) "RFCFG" | Out-Null
    Send-Cmd $sp "AT+TEST=RXLRPKT" "RXLRPKT" | Out-Null
    Write-Host "Waiting for sync beacon from the transmitter (start it now)..."
    $base = $null
    while (-not $base) {
        try { $line = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
        if ($line -match 'RX\s+"AA([0-9A-Fa-f]{4})"') {
            $base = (Get-Epoch) + ([Convert]::ToInt32($Matches[1], 16) / 10.0)
            Write-Host ("Synced. Sweep starts in {0:N1} s." -f ($base - (Get-Epoch)))
        }
    }
    while ((Get-Epoch) -lt $base) { Start-Sleep -Milliseconds 50 }
    $stopAt = (Get-Date).AddMinutes($Minutes)
    Write-Host ("Listening until {0}. Ctrl+C stops early (summary still prints)." -f $stopAt.ToString("HH:mm:ss"))

    while ((Get-Date) -lt $stopAt) {
        $slot = Get-Slot $SFs $SlotSec $base
        if ($slot.SF -ne $current) {
            Send-Cmd $sp "AT+TEST=STOP" "STOP" | Out-Null
            Send-Cmd $sp ("AT+TEST=RFCFG,{0},SF{1},125,12,15,14,ON,OFF,OFF" -f $Freq, $slot.SF) "RFCFG" | Out-Null
            Send-Cmd $sp "AT+TEST=RXLRPKT" "RXLRPKT" | Out-Null
            $current = $slot.SF
            Write-Host ("--- {0}  now listening on SF{1} ---" -f (Get-Date).ToString("HH:mm:ss"), $current)
        }
        try { $line = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
        if (-not $line) { continue }
        if ($line -match 'RSSI:\s*(-?\d+),\s*SNR:\s*(-?\d+)') {
            $pending = @([int]$Matches[1], [int]$Matches[2])
        }
        elseif ($line -match 'RX\s+"AA[0-9A-Fa-f]{4}"') { $pending = $null; continue }
        elseif ($line -match 'RX\s+"([0-9A-Fa-f]{6})"') {
            $hex = $Matches[1]
            $sf  = [Convert]::ToInt32($hex.Substring(0, 2), 16)
            $pw  = [Convert]::ToInt32($hex.Substring(2, 2), 16); if ($pw -gt 127) { $pw -= 256 }
            $sq  = [Convert]::ToInt32($hex.Substring(4, 2), 16)
            $rssi = if ($pending) { $pending[0] } else { $null }
            $snr  = if ($pending) { $pending[1] } else { $null }
            $pending = $null
            $t = (Get-Date).ToString("HH:mm:ss.f")
            Write-Host ("{0}  SF{1}  {2,3} dBm  seq {3,3}  RSSI {4,4}  SNR {5,3}" -f $t, $sf, $pw, $sq, $rssi, $snr)
            "$t,$sf,$pw,$sq,$rssi,$snr" | Add-Content -Encoding ASCII $LogFile
            if ($sf -ne $current) { $wrongSf++ }
            $k = "{0}|{1}" -f $sf, $pw
            if (-not $stats.ContainsKey($k)) { $stats[$k] = New-Object System.Collections.ArrayList }
            [void]$stats[$k].Add(@($rssi, $snr))
        }
    }
}
finally {
    if ($sp.IsOpen) { try { $sp.WriteLine("AT+TEST=STOP") } catch {}; $sp.Close() }
    $out = @("=== RECEIVED per SF / power ===", "SF   Power  Count  AvgRSSI  MinRSSI  AvgSNR  MinSNR")
    $keys = $stats.Keys | Sort-Object { [int]($_.Split('|')[0]) }, { -[int]($_.Split('|')[1]) }
    foreach ($k in $keys) {
        $sf, $pw = $k.Split('|')
        $r = $stats[$k] | ForEach-Object { $_[0] } | Where-Object { $_ -ne $null }
        $s = $stats[$k] | ForEach-Object { $_[1] } | Where-Object { $_ -ne $null }
        $ra = ($r | Measure-Object -Average -Minimum)
        $sa = ($s | Measure-Object -Average -Minimum)
        $out += ("SF{0,-2} {1,5}  {2,5}  {3,7:N1}  {4,7}  {5,6:N1}  {6,6}" -f $sf, $pw, $stats[$k].Count, $ra.Average, $ra.Minimum, $sa.Average, $sa.Minimum)
    }
    if ($wrongSf) { $out += "Packets decoded while expecting a different SF: $wrongSf (clock offset?)" }
    $out | ForEach-Object { Write-Host $_ }
    $out | Set-Content -Encoding ASCII $SummaryFile
    Write-Host "Log: $LogFile   Summary: $SummaryFile"
}
