# Empacota o aplicativo diretamente em .NSP instalavel usando hacBrewPack.exe + suas prod.keys
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

$KeysPath = Join-Path $PSScriptRoot "prod.keys"
$HacBrewPack = Join-Path $PSScriptRoot "hacBrewPack.exe"

if (-not (Test-Path $KeysPath)) {
    Write-Host "ERRO: Coloque o seu arquivo prod.keys nesta pasta: $PSScriptRoot" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path $HacBrewPack)) {
    Write-Host "ERRO: Baixe o hacBrewPack.exe (Windows x64) e coloque em: $PSScriptRoot" -ForegroundColor Red
    exit 1
}

& $HacBrewPack -k $KeysPath --exefsdir="exefs" --romfsdir="romfs" --controldir="control" --nspdir="output" --titleid="0100474241001000" --titlename="Game Boy Advance - Nintendo Classics" --titlepublisher="Nintendo Classics Custom"
Write-Host "NSP gerado em: $PSScriptRoot\output" -ForegroundColor Green
