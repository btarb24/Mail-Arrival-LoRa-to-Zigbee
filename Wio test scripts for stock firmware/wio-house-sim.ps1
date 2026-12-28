<#
  Plays the house, so the package hut firmware can be tested before the ESP32 side exists.
  Uses the stock Wio on this PC: prints every message from the hut and answers it.

  First time:  powershell -ExecutionPolicy Bypass -File .\wio-house-sim.ps1 -NewKey
               This makes hut.key and prints the line to type into the hut's serial console.
  Then:        powershell -ExecutionPolicy Bypass -File .\wio-house-sim.ps1

  Options:
    -Port COM5            if it picks the wrong Wio (the hut's is a CP210x too, so give this
                          whenever both are plugged into the same PC)
    -MailCooldown 0 -PackageCooldown 0 -Abandoned 1 -LedSeconds 10 -Camera 10 -CheckIn 24
    -StartPower 14 -MaxPower 22 -Retries 6 -Buzzer 10
                          give any of these to send settings to the hut with the next answer
    -Sweep                ask the hut to run a range sweep, then print a summary
    -Mute                 listen without answering, to see retries and the fast yellow blink
  Close Termite first. Ctrl+C stops. hut.key is a secret: keep it out of Git.
#>
param(
    [string]$Port = "", [int]$Freq = 915, [string]$KeyFile = "$PSScriptRoot\hut.key", [switch]$NewKey,
    [int]$MailCooldown = 15, [int]$PackageCooldown = 15, [int]$Abandoned = 5, [int]$LedSeconds = 10,
    [int]$StartPower = 14, [int]$MaxPower = 22, [int]$Retries = 6, [int]$CheckIn = 24,
    [int]$Buzzer = 10, [int]$Camera = 10,
    [switch]$Sweep, [switch]$Mute, [string]$LogFile = ".\hut-log.txt", [double]$Minutes = 0
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/wio-common.ps1"

# ---- key and AES-CMAC (RFC 4493) ----
if ($NewKey) {
    if (Test-Path $KeyFile) { throw "$KeyFile already exists. Delete it first if you really want a new key." }
    $k = New-Object byte[] 16
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    $rng.GetBytes($k)
    $hex = ($k | ForEach-Object { $_.ToString("X2") }) -join ""
    Set-Content -Encoding ASCII -Path $KeyFile -Value $hex
    Write-Host "Saved $KeyFile. In the hut's serial console (115200 baud), type:"
    Write-Host "  key $hex"
    return
}
if (-not (Test-Path $KeyFile)) { throw "No key file. Run once with -NewKey." }
$hex = (Get-Content $KeyFile -TotalCount 1).Trim()
if ($hex -notmatch '^[0-9A-Fa-f]{32}$') { throw "$KeyFile must hold 32 hex digits." }

function ConvertFrom-Hex([string]$h) {
    $b = New-Object byte[] ($h.Length / 2)
    for ($i = 0; $i -lt $b.Length; $i++) { $b[$i] = [Convert]::ToByte($h.Substring(2 * $i, 2), 16) }
    return , $b
}
$aes = [System.Security.Cryptography.Aes]::Create()
$aes.Mode = [System.Security.Cryptography.CipherMode]::ECB
$aes.Padding = [System.Security.Cryptography.PaddingMode]::None
$aes.Key = ConvertFrom-Hex $hex
$enc = $aes.CreateEncryptor()
function Get-Aes([byte[]]$in) { $o = New-Object byte[] 16; [void]$enc.TransformBlock($in, 0, 16, $o, 0); return , $o }
function Get-Double([byte[]]$b) {
    $o = New-Object byte[] 16
    for ($i = 0; $i -lt 16; $i++) {
        $next = 0; if ($i -lt 15) { $next = $b[$i + 1] -shr 7 }
        $o[$i] = (($b[$i] * 2) -band 0xFF) -bor $next
    }
    if ($b[0] -band 0x80) { $o[15] = $o[15] -bxor 0x87 }
    return , $o
}
$K1 = Get-Double (Get-Aes (New-Object byte[] 16))
$K2 = Get-Double $K1
function Get-Mac([byte[]]$m) {          # messages here are always 15 bytes or less, or exactly 16
    $x = New-Object byte[] 16
    [Array]::Copy($m, $x, $m.Length)
    $k = $K1
    if ($m.Length -lt 16) { $x[$m.Length] = 0x80; $k = $K2 }
    for ($i = 0; $i -lt 16; $i++) { $x[$i] = $x[$i] -bxor $k[$i] }
    return (((Get-Aes $x)[0..3] | ForEach-Object { $_.ToString("X2") }) -join "")
}
function ConvertTo-Hex([byte[]]$b) { return (($b | ForEach-Object { $_.ToString("X2") }) -join "") }
function Get-Signed([int]$v) { if ($v -gt 127) { return $v - 256 } else { return $v } }

# ---- settings block: only sent when a setting was given on the command line ----
$names = "MailCooldown", "PackageCooldown", "Abandoned", "LedSeconds", "StartPower", "MaxPower", "Retries", "CheckIn", "Buzzer", "Camera"
$sendConfig = $false
foreach ($n in $names) { if ($PSBoundParameters.ContainsKey($n)) { $sendConfig = $true } }
$block = @($MailCooldown, $PackageCooldown, $Abandoned, $LedSeconds, 0x23, ($StartPower -band 0xFF), ($MaxPower -band 0xFF), $Retries, $CheckIn, $Buzzer, $Camera)
$version = 0
foreach ($v in $block) { $version = ($version * 31 + $v) % 255 }
$version++                                # same settings, same version: 1..255

$types = @{ 1 = "door"; 2 = "check-in"; 3 = "wake button"; 4 = "boot"; 5 = "settings applied"; 6 = "sweep"; 7 = "collected" }
$doors = "", "mail", "package", "?"
$events = "OPENED", "closed", "ABANDONED", "?"

function Write-Log([string]$s) {
    $l = "{0}  {1}" -f (Get-Date).ToString("HH:mm:ss.f"), $s
    Write-Host $l
    Add-Content -Encoding ASCII -Path $LogFile -Value $l
}
function Set-Radio([int]$sf) {
    Send-Cmd $sp ("AT+TEST=RFCFG,{0},SF{1},125,12,15,22,ON,OFF,OFF" -f $Freq, $sf) "RFCFG|ERROR" | Out-Null
    Send-Cmd $sp "AT+TEST=RXLRPKT" "RXLRPKT|ERROR" | Out-Null
}

[void](Get-Mac (New-Object byte[] 10))    # warm up, so the first answer isn't late
$last = -1; $rssi = 0; $snr = 0
$sweepAt = $null; $sweepSf = 9; $stats = @{}; $wantSweep = [bool]$Sweep
$stopAt = [DateTime]::MaxValue
if ($Minutes -gt 0) { $stopAt = (Get-Date).AddMinutes($Minutes) }
$sp = Open-Wio $Port
try {
    Send-Cmd $sp "AT" "OK" | Out-Null
    Send-Cmd $sp "AT+MODE=TEST" "MODE" | ForEach-Object { Write-Host "  $_" }
    Set-Radio 9
    Write-Log "Listening on SF9. Open a door or press a button."
    while ((Get-Date) -lt $stopAt) {
        if ($sweepAt) {                   # follow the hut: 25 s each on SF7, 8, 9, 10
            $t = ((Get-Date) - $sweepAt).TotalSeconds
            $sf = 9
            if ($t -ge 0 -and $t -lt 100) { $sf = 7 + [int][math]::Floor($t / 25) }
            if ($sf -ne $sweepSf) { $sweepSf = $sf; Set-Radio $sf; Write-Log "  now listening on SF$sf" }
            if ($t -ge 100) { $sweepAt = $null }
        }
        try { $line = $sp.ReadLine().Trim() } catch [System.TimeoutException] { continue }
        if ($line -match 'RSSI:\s*(-?\d+),\s*SNR:\s*(-?\d+)') { $rssi = [int]$Matches[1]; $snr = [int]$Matches[2]; continue }
        if ($line -notmatch 'RX\s+"([0-9A-Fa-f]+)"') { continue }
        $h = $Matches[1]
        if ($h.Length -ne 28) { Write-Log "Ignored a packet of $($h.Length / 2) bytes"; continue }
        $p = ConvertFrom-Hex $h
        if ((Get-Mac $p[0..9]) -ne $h.Substring(20, 8).ToUpper()) { Write-Log "Ignored: wrong signature. Is the same key set in the hut?"; continue }

        $type = $p[0] -band 15; $phase = $p[3] -shr 6
        if ($type -eq 6 -and $phase -eq 2) {
            $k = "{0}|{1}" -f (7 + $p[2]), (Get-Signed $p[5])
            if (-not $stats.ContainsKey($k)) { $stats[$k] = New-Object System.Collections.ArrayList }
            [void]$stats[$k].Add(@($rssi, $snr))
            continue
        }

        # answer first, print afterwards: the hut is waiting
        $busy = $sendConfig -and ($p[6] -ne $version)
        if (-not $Mute) {
            if ($busy -or $wantSweep) {
                $b = $block; $v = $version
                if (-not $sendConfig) { $v = [int]$p[6] }      # same version: the hut ignores the block
                $cmd = 0; if ($wantSweep) { $cmd = 1 }
                $a = [byte[]](@(9, $p[1], $cmd, $v) + $b)
            } else { $a = [byte[]]@(8, $p[1]) }
            $said = Send-Cmd $sp ('AT+TEST=TXLRPKT,"{0}{1}"' -f (ConvertTo-Hex $a), (Get-Mac $a)) "TX DONE|ERROR" 2000
            if ($type -eq 6 -and $phase -eq 1) { $sweepAt = (Get-Date).AddSeconds(5); $wantSweep = $false }
            Send-Cmd $sp "AT+TEST=RXLRPKT" "RXLRPKT|ERROR" | Out-Null
        }

        if (-not $Mute -and "$said" -notmatch "TX DONE") { Write-Log "  ANSWER NOT SENT. This PC's Wio said: $($said -join ' / ')" }
        $what = $types[$type]
        $d = ($p[3] -shr 2) -band 3
        if ($type -eq 1) { $what = "{0} door {1}" -f $doors[$d], $events[($p[3] -shr 4) -band 3] }
        elseif ($type -eq 7) { $what = "{0} COLLECTED" -f $doors[$d] }
        elseif ($type -eq 6) { $what = @("", "sweep starting", "", "sweep finished")[$phase] }
        $dup = ""; if ($type -ne 4 -and $p[1] -eq $last) { $dup = " (repeat, already counted)" }
        $last = [int]$p[1]
        $open = @(); if ($p[3] -band 1) { $open += "mail" }; if ($p[3] -band 2) { $open += "package" }
        if (-not $open) { $open = @("none") }
        Write-Log ("{0,-24}{1} seq {2} try {3} | {4} dBm, RSSI {5}, SNR {6} | battery {7:N2} V, {8:N1} C | open: {9} | settings v{10}" -f `
            $what, $dup, $p[1], ($p[2] + 1), (Get-Signed $p[5]), $rssi, $snr, (2 + $p[4] / 100), ((Get-Signed $p[9]) + ($p[0] -shr 4) / 10), ($open -join "+"), $p[6])

        if ($type -eq 6 -and $phase -eq 3) {
            Write-Log "SF   Power  Received   AvgRSSI  AvgSNR  (8 of each were sent)"
            foreach ($k in ($stats.Keys | Sort-Object { [int]($_.Split('|')[0]) }, { -[int]($_.Split('|')[1]) })) {
                $r = ($stats[$k] | ForEach-Object { $_[0] } | Measure-Object -Average).Average
                $s = ($stats[$k] | ForEach-Object { $_[1] } | Measure-Object -Average).Average
                Write-Log ("SF{0,-2} {1,5}  {2,8}  {3,8:N1}  {4,6:N1}" -f $k.Split('|')[0], $k.Split('|')[1], $stats[$k].Count, $r, $s)
            }
            $stats = @{}
        }
    }
}
finally { if ($sp.IsOpen) { try { $sp.WriteLine("AT+TEST=STOP") } catch {}; $sp.Close() } }
