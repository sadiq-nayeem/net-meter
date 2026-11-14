# Dot-source this file: . ./scripts/dev-env.ps1
$netmeterRoot = Split-Path -Parent $PSScriptRoot
$netmeterQt = Join-Path $netmeterRoot '.tools/Qt/6.8.3/mingw_64'
$netmeterCompiler = Join-Path $netmeterRoot '.tools/Qt/Tools/mingw1310_64/bin'
if (!(Test-Path -LiteralPath $netmeterQt) -or !(Test-Path -LiteralPath $netmeterCompiler)) {
    throw 'Local Qt/MinGW not found. Follow README setup or configure your own Qt toolchain.'
}
$env:PATH = "$netmeterRoot/.tools/venv/Scripts;$netmeterCompiler;$netmeterQt/bin;" + $env:PATH
$env:CMAKE_PREFIX_PATH = $netmeterQt
Write-Host 'NetMeter Qt 6.8.3 / MinGW 13.1 environment is ready in this shell.'
