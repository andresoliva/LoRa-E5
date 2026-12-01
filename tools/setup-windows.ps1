<#
  One-time setup for working on LoRa-E5 on Windows.
  Installs what is missing, then checks everything and runs the tests.

  Run from a normal (not admin) PowerShell, inside the repository:
      cd E:\git\LoRa-E5
      powershell -ExecutionPolicy Bypass -File tools\setup-windows.ps1

  Safe to run again: it skips what is already installed.
#>
$ErrorActionPreference = "Continue"
$repo  = Split-Path -Parent $PSScriptRoot
$msys  = "C:\msys64"
$bash  = "$msys\usr\bin\bash.exe"
$report = @()

function Have($cmd) { [bool](Get-Command $cmd -ErrorAction SilentlyContinue) }
function Note($tool, $status, $detail) {
    $script:report += [pscustomobject]@{ Tool = $tool; Status = $status; Detail = $detail }
}
function Winget($id, $name) {
    $listed = winget list --id $id -e --accept-source-agreements 2>$null | Select-String $id
    if ($listed) { Write-Host "$name already installed"; return }
    Write-Host "Installing $name ..." -ForegroundColor Cyan
    winget install --id $id -e --silent --accept-package-agreements --accept-source-agreements
}
function Msys($cmd) {
    $env:MSYSTEM = "UCRT64"; $env:CHERE_INVOKING = "1"
    & $bash -lc $cmd
}

Write-Host "=== 1. Install missing tools ===" -ForegroundColor Cyan
Winget "ArduinoSA.IDE.stable" "Arduino IDE 2"
Winget "ArduinoSA.CLI"        "arduino-cli"
Winget "GitHub.cli"           "GitHub CLI (gh)"
# refresh PATH for this session so the new tools are found
$env:Path = [Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [Environment]::GetEnvironmentVariable("Path", "User")

if (Test-Path $bash) {
    Write-Host "Updating MSYS2 toolchain (gcc, make, cppcheck) ..." -ForegroundColor Cyan
    Msys "pacman -S --needed --noconfirm mingw-w64-ucrt-x86_64-gcc make mingw-w64-ucrt-x86_64-cppcheck >/dev/null && echo ok"
} else {
    Write-Host "MSYS2 not found at $msys. Install it: winget install MSYS2.MSYS2" -ForegroundColor Yellow
}

if (Have "py") { py -m pip install --user --quiet pyserial } elseif (Have "python") { python -m pip install --user --quiet pyserial }

Write-Host "=== 2. Arduino board cores used by the examples ===" -ForegroundColor Cyan
if (Have "arduino-cli") {
    $esp = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
    arduino-cli config init --overwrite 2>$null | Out-Null
    arduino-cli config add board_manager.additional_urls $esp
    arduino-cli core update-index
    arduino-cli core install esp32:esp32          # XIAO ESP32S3 (and every ESP32 board)
    arduino-cli core install arduino:mbed_nano    # Nano 33 BLE / BLE Sense
    # Make this repository visible to the IDE and arduino-cli as an installed library
    $libs = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Arduino\libraries"
    New-Item -ItemType Directory -Force -Path $libs | Out-Null
    $link = Join-Path $libs "LoRa-E5"
    if (-not (Test-Path $link)) { cmd /c mklink /J "$link" "$repo" | Out-Null; Write-Host "Linked $link -> $repo" }
}

Write-Host "=== 3. WSL Ubuntu (for AddressSanitizer runs) ===" -ForegroundColor Cyan
$distros = (wsl -l -q 2>$null) -replace "`0", "" | Where-Object { $_ -match "Ubuntu" }
if (-not $distros) {
    Write-Host "No Ubuntu in WSL. To add it (needs admin, then a reboot):  wsl --install -d Ubuntu" -ForegroundColor Yellow
}

Write-Host "=== 4. Check ===" -ForegroundColor Cyan
foreach ($t in "git", "gh", "arduino-cli", "python", "code", "cppcheck") {
    if (Have $t) { Note $t "OK" ((& $t --version 2>&1 | Select-Object -First 1) -as [string]) } else { Note $t "MISSING" "" }
}
$ide = @("$env:LOCALAPPDATA\Programs\Arduino IDE\Arduino IDE.exe", "$env:ProgramFiles\Arduino IDE\Arduino IDE.exe") | Where-Object { Test-Path $_ }
Note "Arduino IDE" ($(if ($ide) { "OK" } else { "MISSING" })) ($ide | Select-Object -First 1)
if (Test-Path $bash) {
    Note "gcc (MSYS2 UCRT64)" "OK" (Msys "gcc --version | head -1")
    Note "make (MSYS2)" ($(if (Msys "command -v make") { "OK" } else { "MISSING" })) (Msys "make --version | head -1")
}
$py = if (Have "py") { "py" } else { "python" }
& $py -c "import serial" 2>$null
$pyserialOk = $?
Note "pyserial" ($(if ($pyserialOk) { "OK" } else { "MISSING" })) ""
Note "Unity" ($(if (Test-Path (Join-Path (Split-Path $repo) "Unity\src\unity.c")) { "OK" } else { "MISSING: clone next to the repo" })) ""
Note "WSL Ubuntu" ($(if ($distros) { "OK" } else { "optional" })) "for SAN=1 runs"
$report | Format-Table -AutoSize

Write-Host "=== 5. Run the tests ===" -ForegroundColor Cyan
& $py "$repo\tools\wioe5_sim\wioe5_sim.py" --selftest | Select-Object -Last 1
if (Test-Path $bash) { Msys "cd '$($repo -replace '\\','/')' && make test" }
if (Have "arduino-cli") {
    arduino-cli compile --fqbn esp32:esp32:XIAO_ESP32S3 "$repo\examples\Grove-Wio-E5_basic" --warnings default |
        Select-Object -Last 3
}
Write-Host "`nDone. Paste this output to Claude if anything says MISSING or FAIL." -ForegroundColor Green
