# Copia o build do motor (NRO + assets) para o SD do Eden.
#
# Uso (a partir da raiz do repositório):
#   powershell -ExecutionPolicy Bypass -File tools/deploy_eden.ps1
#   powershell -ExecutionPolicy Bypass -File tools/deploy_eden.ps1 -SkipMedia
#
# Depois disso o homebrew pode ser aberto pelo menu do Eden em
# sdmc:/switch/lost-vikings-2-nx/lost-vikings-2-nx.nro

param(
    [string]$SdRoot = "$env:APPDATA\Eden\sdmc",
    [string]$Nro = (Join-Path $PSScriptRoot "..\engine\lost-vikings-2-nx.nro"),
    [string]$Assets = (Join-Path $PSScriptRoot "..\build\engine_assets"),
    [string]$DosAudio = (Join-Path $PSScriptRoot "..\build\dos_audio"),
    [string]$DosRoot = "$env:USERPROFILE\Downloads\LV2iso",
    [switch]$SkipMedia
)

$ErrorActionPreference = "Stop"
$dest = Join-Path $SdRoot "switch\lost-vikings-2-nx"
$script:failures = 0
New-Item -ItemType Directory -Force $dest | Out-Null
New-Item -ItemType Directory -Force (Join-Path $dest "assets") | Out-Null

function Copy-File($src, $dst) {
    if (-not (Test-Path $src)) {
        Write-Output "  (pulado, nao existe) $src"
        return
    }
    try {
        Copy-Item $src $dst -Force
    } catch {
        $script:failures++
        Write-Output "  (FALHOU) $src -> $dst : $($_.Exception.Message)"
    }
}

Copy-File $Nro (Join-Path $dest "lost-vikings-2-nx.nro")
if (Test-Path $Assets) {
    Get-ChildItem $Assets -File | ForEach-Object { Copy-File $_.FullName (Join-Path $dest "assets\$($_.Name)") }
}

foreach ($sub in @("levels", "sprites", "entities", "ui", "hud")) {
    $src = Join-Path $Assets $sub
    if (Test-Path $src) {
        $dst = Join-Path $dest "assets\$sub"
        New-Item -ItemType Directory -Force $dst | Out-Null
        Get-ChildItem $src -File | ForEach-Object { Copy-File $_.FullName (Join-Path $dst $_.Name) }
    }
}

if (-not $SkipMedia) {
    $music = Join-Path $DosAudio "music"
    if (Test-Path $music) {
        $dst = Join-Path $dest "assets\music"
        New-Item -ItemType Directory -Force $dst | Out-Null
        Get-ChildItem $music -Filter "*.wav" | ForEach-Object { Copy-File $_.FullName (Join-Path $dst $_.Name) }
    }
    $sfxRoot = Join-Path $DosAudio "sfx"
    if (Test-Path $sfxRoot) {
        $dstRoot = Join-Path $dest "assets\sfx"
        New-Item -ItemType Directory -Force $dstRoot | Out-Null
        Get-ChildItem $sfxRoot -Directory | ForEach-Object {
            $bank = $_.Name
            $dst = Join-Path $dstRoot $bank
            New-Item -ItemType Directory -Force $dst | Out-Null
            Get-ChildItem $_.FullName -Filter "*.wav" -File | ForEach-Object {
                Copy-File $_.FullName (Join-Path $dst $_.Name)
            }
        }
    }
    $fmv = Join-Path $DosRoot "FMV"
    if (Test-Path $fmv) {
        $dst = Join-Path $dest "assets\fmv"
        New-Item -ItemType Directory -Force $dst | Out-Null
        Get-ChildItem $fmv -Filter "*.VB" | ForEach-Object {
            $target = Join-Path $dst ($_.Name.ToLower())
            if ((Test-Path $target) -and ((Get-Item $target).Length -eq $_.Length)) { return }
            Copy-File $_.FullName $target
        }
    }
}

Write-Output ""
Write-Output "SD pronto: $dest"
Get-ChildItem $dest | Select-Object Name, Length
if ($script:failures -gt 0) {
    Write-Output "$($script:failures) copia(s) falharam"
    exit 1
}
exit 0
