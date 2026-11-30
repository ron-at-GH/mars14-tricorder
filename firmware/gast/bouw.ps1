# Build a guest program and (optionally) put it on the M.A.R.S. micro-SD via Wi-Fi.
#   .\bouw.ps1 spelbox.yaml            compile only
#   .\bouw.ps1 spelbox.yaml SPEL.BIN   compile + upload to /APPS/SPEL.BIN on 192.168.2.37
param([Parameter(Mandatory = $true)][string]$yaml, [string]$naam = "", [string]$ip = "192.168.2.37")
Set-Location $PSScriptRoot
$env:ESPHOME_ESP_IDF_PREFIX = 'D:\esphome\idf'
$env:PYTHONIOENCODING = 'utf-8'
$log = ".esphome\" + [IO.Path]::GetFileNameWithoutExtension($yaml) + "-build.log"
New-Item -ItemType Directory -Force .esphome | Out-Null
& "$env:LOCALAPPDATA\esphome-venv\Scripts\python.exe" -m esphome compile $yaml *> $log
$ok = $LASTEXITCODE -eq 0
Select-String -Path $log -Pattern "error:|ERROR|Flash:|Successfully compiled" | Select-Object -First 30 | ForEach-Object { $_.Line }
if (-not $ok) { Write-Output "BUILD MISLUKT ($log)"; exit 1 }
if ($naam -ne "") {
  $node = (Select-String -Path $yaml -Pattern '^\s+name:\s*(\S+)' | Select-Object -First 1).Matches[0].Groups[1].Value
  $bin = ".esphome\build\$node\build\firmware.ota.bin"
  & curl.exe -s -m 90 -H "Content-Type: application/octet-stream" --data-binary "@$bin" "http://$ip/sd/app?f=$naam"
  Write-Output ""
}
