$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$qtRoot = Join-Path $projectRoot '.deps\Qt\5.15.2\mingw81_64'
$mingwBin = Join-Path $projectRoot '.deps\Qt\Tools\mingw810_64\bin'
$boostRoot = (Join-Path $projectRoot '.deps\boost_1_85_0').Replace('\', '/')
$env:PATH = "$mingwBin;$qtRoot\bin;$env:PATH"
$buildRoot = Join-Path $projectRoot 'build-win64'
$version = (& git -C $projectRoot describe --tags --always).Trim()
New-Item -ItemType Directory -Force $buildRoot | Out-Null
Push-Location $buildRoot
try {
    & "$qtRoot\bin\qmake.exe" "$projectRoot\glogg.pro" 'CONFIG+=release' 'CONFIG-=debug' "BOOST_PATH=$boostRoot" "VERSION=$version"
    if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
    & "$mingwBin\mingw32-make.exe" '-j4' 'release'
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }
    foreach ($dll in @('Qt5Core.dll', 'Qt5Gui.dll', 'Qt5Network.dll', 'Qt5Widgets.dll', 'libEGL.dll', 'libGLESv2.dll')) {
        Copy-Item -LiteralPath "$qtRoot\bin\$dll" -Destination 'release' -Force
    }
    foreach ($dll in @('libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')) {
        Copy-Item -LiteralPath "$mingwBin\$dll" -Destination 'release' -Force
    }
    foreach ($plugin in @('platforms', 'imageformats', 'styles', 'bearer')) {
        New-Item -ItemType Directory -Force "release\$plugin" | Out-Null
        Get-ChildItem "$qtRoot\plugins\$plugin\*.dll" | Where-Object { $_.BaseName -notmatch 'd$' } | Copy-Item -Destination "release\$plugin" -Force
    }
} finally {
    Pop-Location
}
