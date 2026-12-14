# Builds the mod and makes the release zip in dist\, laid out like the game folder:
#   plugins\apple-radio.asi
#   scripts\apple_music_phone.luau
#   scripts\apple-radio\tile.png, phone_icon.png
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

cmd /c "`"$PSScriptRoot\build.cmd`""
if ($LASTEXITCODE -ne 0) { throw "build failed" }

$version = '1.0.0'
$stage = Join-Path $PSScriptRoot 'dist\stage'
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$stage\plugins", "$stage\scripts\apple-radio" | Out-Null

Copy-Item build\apple-radio.asi "$stage\plugins\"
Copy-Item scripts\apple_music_phone.luau "$stage\scripts\"
Copy-Item assets\icon.png "$stage\scripts\apple-radio\tile.png"
Copy-Item assets\icon.png "$stage\scripts\apple-radio\phone_icon.png"
Copy-Item README.md, LICENSE "$stage\"
Copy-Item include\LICENSE-VISE.txt "$stage\"

$zip = Join-Path $PSScriptRoot "dist\apple-music-radio-gta6-$version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path "$stage\*" -DestinationPath $zip
Remove-Item $stage -Recurse -Force
Write-Host "OK: $zip"
