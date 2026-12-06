param([Parameter(Mandatory=$true)][ValidateSet('backup','build','flash','run')][string]$Stage)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Py { & python @args; if ($LASTEXITCODE -ne 0) { throw "Python command failed ($LASTEXITCODE)" } }
$devices = @(
  @{Env='satellite';Port='COM3';Chip='esp32s3';Size='0x1000000';Bytes=16777216},
  @{Env='ground';Port='COM4';Chip='esp32';Size='0x400000';Bytes=4194304},
  @{Env='security';Port='COM6';Chip='esp32c3';Size='0x400000';Bytes=4194304}
)
if ($Stage -eq 'backup') {
  New-Item -ItemType Directory -Force backups | Out-Null
  foreach ($d in $devices) {
    $file = "backups/$($d.Env)-$($d.Port).bin"
    if (Test-Path $file) { throw "Backup already exists: $file. Move it to a safe folder before making another backup." }
    Py -m esptool --chip $d.Chip --port $d.Port read-flash 0 $d.Size "$file.partial"
    if ((Get-Item "$file.partial").Length -ne $d.Bytes) { throw "Unexpected backup size" }
    Move-Item "$file.partial" $file
    (Get-FileHash $file -Algorithm SHA256).Hash | Set-Content "$file.sha256"
  }
} elseif ($Stage -eq 'build') {
  Py -m platformio run
} elseif ($Stage -eq 'flash') {
  foreach ($d in $devices) {
    $file = "backups/$($d.Env)-$($d.Port).bin"
    if (!(Test-Path $file) -or !(Test-Path "$file.sha256")) { throw "Missing backup for $($d.Port)" }
    if ((Get-Item $file).Length -ne $d.Bytes -or (Get-FileHash $file -Algorithm SHA256).Hash -ne (Get-Content "$file.sha256").Trim()) { throw "Backup verification failed: $file" }
  }
  if ((Read-Host 'This replaces firmware on COM3, COM4, COM6. Type FLASH to continue') -cne 'FLASH') { throw 'Cancelled' }
  foreach ($d in $devices) { Py -m platformio run -e $d.Env -t upload --upload-port $d.Port }
} else { Py dashboard.py }
