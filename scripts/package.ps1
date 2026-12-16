param(
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot ".."))
$exe = Join-Path $root "build/$Configuration/WinterWindows.exe"
if (-not (Test-Path $exe)) {
    throw "Build not found: $exe"
}

$version = (Get-Item $exe).VersionInfo.FileVersion
$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$archiveName = "WinterWindows-$version-x64.zip"
$archive = Join-Path $dist $archiveName
Compress-Archive -Path $exe -DestinationPath $archive -Force
$hash = (Get-FileHash $archive -Algorithm SHA256).Hash
"$hash  $archiveName" | Set-Content -Path (Join-Path $dist "$archiveName.sha256") -Encoding ascii
Write-Output $archive
Write-Output "SHA-256: $hash"
