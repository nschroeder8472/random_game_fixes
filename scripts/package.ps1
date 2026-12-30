<#
Builds every mod and packs each one into dist\{game}-{mod}-{version}.zip.
Also writes dist\release-notes.md. The folder layout is described in CONTRIBUTING.md.
Works in Windows PowerShell 5.1 and PowerShell 7.
#>
param(
    # Only package this mod, given as game/mod.
    [string]$Mod,
    # Repository and tag used for links in the release notes.
    [string]$Repository = 'nschroeder8472/random_game_fixes',
    [string]$Ref = 'main'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$dist = Join-Path $root 'dist'
$notGames = 'scripts', 'dist'
$payloadName = 'Copy into game folder'

function Read-Mod($dir) {
    $id = "$($dir.Parent.Name)/$($dir.Name)"
    if ($id -cnotmatch '^[a-z0-9]+(-[a-z0-9]+)*/[a-z0-9]+(-[a-z0-9]+)*$') {
        throw "${id}: folder names may only use lowercase letters, numbers and hyphens."
    }
    foreach ($name in 'README.md', 'mod.json') {
        if (-not (Test-Path (Join-Path $dir.FullName $name) -PathType Leaf)) { throw "${id}: $name is missing." }
    }
    try { $info = Get-Content (Join-Path $dir.FullName 'mod.json') -Raw -Encoding UTF8 | ConvertFrom-Json }
    catch { throw "${id}: mod.json is not valid JSON. $_" }
    foreach ($key in 'name', 'game', 'version') {
        if (-not $info.$key) { throw "${id}: mod.json has no '$key'." }
    }
    if ($info.version -notmatch '^\d+\.\d+\.\d+$') { throw "${id}: version must look like 1.0.0." }
    [pscustomobject]@{
        Id = $id; Path = $dir.FullName; Name = $info.name; Game = $info.game; Version = $info.version
        Zip = "$($id -replace '/', '-')-$($info.version).zip"
    }
}

function Build-Mod($mod) {
    $out = Join-Path $mod.Path 'out'
    if (Test-Path $out) { Remove-Item $out -Recurse -Force }
    $script = Join-Path $mod.Path 'build.bat'
    if (-not (Test-Path $script)) { return }
    & $script | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "$($mod.Id): build.bat failed with exit code $LASTEXITCODE." }
}

function Export-Mod($mod) {
    $stage = Join-Path $dist 'stage'
    $payload = Join-Path $stage $payloadName
    New-Item $payload -ItemType Directory -Force | Out-Null
    foreach ($source in 'files', 'out') {
        $path = Join-Path $mod.Path $source
        if (Test-Path $path) { Get-ChildItem $path -Force | Copy-Item -Destination $payload -Recurse -Force }
    }
    if (-not (Get-ChildItem $payload -Recurse -File -Force)) { throw "$($mod.Id): nothing to ship in files\ or out\." }

    # Saved as .txt so that a double-click opens them on any Windows PC.
    Copy-Item (Join-Path $mod.Path 'README.md') (Join-Path $stage 'README.txt')
    Copy-Item (Join-Path $root 'LICENSE') (Join-Path $stage 'LICENSE.txt')
    Compress-Archive -Path (Join-Path $stage '*') -DestinationPath (Join-Path $dist $mod.Zip)
    Remove-Item $stage -Recurse -Force
}

$games = Get-ChildItem $root -Directory | Where-Object { $_.Name -notlike '.*' -and $_.Name -notin $notGames }
$mods = @($games | ForEach-Object { Get-ChildItem $_.FullName -Directory } | ForEach-Object { Read-Mod $_ })
if ($Mod) { $mods = @($mods | Where-Object { $_.Id -eq ($Mod -replace '\\', '/').Trim('/') }) }
if (-not $mods) { throw 'No mods found.' }

if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item $dist -ItemType Directory | Out-Null

$notes = @(
    'Download the zip for your game under **Assets** below, extract it, and follow the steps in `README.txt`.'
    'The "Source code" files are not needed.'
    ''
    '| Game | Fix | Version | Download |'
    '|---|---|---|---|'
)
foreach ($item in $mods) {
    Write-Host "== $($item.Id) $($item.Version)"
    Build-Mod $item
    Export-Mod $item
    $url = "https://github.com/$Repository"
    $notes += "| $($item.Game) | [$($item.Name)]($url/blob/$Ref/$($item.Id)/README.md) | $($item.Version) | [$($item.Zip)]($url/releases/download/$Ref/$($item.Zip)) |"
}
# Written without a byte order mark, which Windows PowerShell would add.
[IO.File]::WriteAllLines((Join-Path $dist 'release-notes.md'), [string[]]$notes)
Get-ChildItem $dist | ForEach-Object { Write-Host $_.Name }
