<#
  Wio-E5 range test TRANSMITTER (runs on the desktop, stock AT firmware).

  Steps through TX power levels forever, sending a few packets at each level.
  Payload = power (2 digits) + sequence number (2 hex digits),
  e.g. "1407" = sent at 14 dBm, packet 07. The receiver shows it as RX "1407".

  Usage (PowerShell window, from the folder holding this file):
    powershell -ExecutionPolicy Bypass -File .\wio-transmitter.ps1
    powershell -ExecutionPolicy Bypass -File .\wio-transmitter.ps1 -Port COM5
  Stop with Ctrl+C. Close Termite first: only one program can open the COM port.
#>
param(
    [string]$Port = "",
    [int]$Freq = 915,
    [int]$SF = 9,
    [int[]]$Powers = @(22, 20, 17, 14, 11, 8, 5),
    [int]$PacketsPerPower = 3,
    [double]$IntervalSec = 2
)

$ErrorActionPreference = "Stop"

function Find-WioPort {
    $dev = Get-CimInstance Win32_PnPEntity |
        Where-Object { $_.Name -like "*CP210x*" -and $_.Name -match "\(COM\d+\)" } |
        Select-Object -First 1
    if ($dev -and ($dev.Name -match "\((COM\d+)\)")) { return $Matches[1] }
    return $null
}

if (-not $Port) { $Port = Find-WioPort }
if (-not $Port) { throw "No CP210x COM port found. Plug in the Wio or pass -Port COMx." }

$sp = New-Object System.IO.Ports.SerialPort $Port, 9600, ([System.IO.Ports.Parity]::None), 8, ([System.IO.Ports.StopBits]::One)
$sp.NewLine = "`r`n"
$sp.ReadTimeout = 500

function Send-Cmd([string]$cmd, [int]$waitMs = 400) {
    # The AT firmware needs the whole command in one burst; WriteLine does that.
    $sp.WriteLine($cmd)
    Start-Sleep -Milliseconds $waitMs
    $reply = $sp.ReadExisting().Trim()
    if ($reply) { Write-Host ("  " + ($reply -replace "`r?`n", "`n  ")) }
    return $reply
}

try {
    $sp.Open()
    Write-Host "Opened $Port. Freq $Freq MHz, SF$SF, 125 kHz. Ctrl+C to stop."
    Send-Cmd "AT" | Out-Null
    Send-Cmd "AT+MODE=TEST" | Out-Null

    $seq = 0
    $round = 0
    while ($true) {
        $round++
        Write-Host ""
        Write-Host ("=== Round {0}  {1} ===" -f $round, (Get-Date).ToString("HH:mm:ss"))
        foreach ($p in $Powers) {
            $r = Send-Cmd ("AT+TEST=RFCFG,{0},SF{1},125,12,15,{2},ON,OFF,OFF" -f $Freq, $SF, $p)
            if ($r -match "ERROR") { Write-Host "  Power $p dBm rejected, skipping."; continue }
            for ($i = 0; $i -lt $PacketsPerPower; $i++) {
                $seq = ($seq + 1) % 256
                $payload = "{0:D2}{1:X2}" -f $p, $seq
                Write-Host ("{0}  TX {1} dBm  payload {2}" -f (Get-Date).ToString("HH:mm:ss"), $p, $payload)
                Send-Cmd ('AT+TEST=TXLRPKT,"{0}"' -f $payload) 600 | Out-Null
                Start-Sleep -Milliseconds ([int]($IntervalSec * 1000) - 600)
            }
        }
    }
}
finally {
    if ($sp.IsOpen) { $sp.Close() }
    Write-Host "Port closed."
}
