# Shared helpers for the Wio-E5 sweep scripts (dot-sourced by wio-tx-sweep.ps1 and wio-rx-sweep.ps1).

function Find-WioPort {
    $dev = Get-CimInstance Win32_PnPEntity |
        Where-Object { $_.Name -like "*CP210x*" -and $_.Name -match "\(COM\d+\)" } |
        Select-Object -First 1
    if ($dev -and ($dev.Name -match "\((COM\d+)\)")) { return $Matches[1] }
    return $null
}

function Open-Wio([string]$Port) {
    if (-not $Port) { $Port = Find-WioPort }
    if (-not $Port) { throw "No CP210x COM port found. Plug in the Wio or pass -Port COMx." }
    $sp = New-Object System.IO.Ports.SerialPort $Port, 9600, ([System.IO.Ports.Parity]::None), 8, ([System.IO.Ports.StopBits]::One)
    $sp.NewLine = "`r`n"
    $sp.ReadTimeout = 200
    $sp.Open()
    Write-Host "Opened $Port"
    return $sp
}

# Send one AT command in a single burst, then collect reply lines until one matches $until or $timeoutMs passes.
function Send-Cmd($sp, [string]$cmd, [string]$until = "", [int]$timeoutMs = 400) {
    $sp.WriteLine($cmd)
    $lines = @()
    $deadline = (Get-Date).AddMilliseconds($timeoutMs)
    while ((Get-Date) -lt $deadline) {
        try { $l = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
        if ($l) { $lines += $l; if ($until -and $l -match $until) { break } }
    }
    return $lines
}

function Get-Epoch { return [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() / 1000.0 }

# Slot schedule shared by both ends, counted from a common start time ($BaseEpoch).
# The transmitter picks the start time and announces it over the radio (sync beacons),
# so the two PCs' clocks don't need to agree.
function Get-Slot([int[]]$SFs, [int]$SlotSec, [double]$BaseEpoch) {
    $t = (Get-Epoch) - $BaseEpoch
    $idx = [math]::Floor($t / $SlotSec)
    return @{ SF = $SFs[[int]($idx % $SFs.Count)]; Sec = $t - ($idx * $SlotSec); Index = $idx }
}

# Sync beacons go out at this fixed setting; the receiver listens here until it hears one.
$SyncSF = 9
$SyncPower = 14
