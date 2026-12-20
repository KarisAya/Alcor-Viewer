param(
    [string]$BuildDir = "$PSScriptRoot/../build/release",
    [string]$OutputDir = "$PSScriptRoot/../build/dist"
)
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'This packaging script requires PowerShell 7 on Windows.' }
$BuildDir = (Resolve-Path -LiteralPath $BuildDir).Path
New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
$OutputDir = (Resolve-Path -LiteralPath $OutputDir).Path
$cache = Get-Content -LiteralPath (Join-Path $BuildDir 'CMakeCache.txt')
function Get-AlcorCacheValue([string]$name) {
    $line = $cache | Where-Object { $_ -match "^${name}:\w+=" } | Select-Object -First 1
    if ($line) { return ($line -split '=', 2)[1] }
    return ''
}
$version = Get-AlcorCacheValue 'CMAKE_PROJECT_VERSION'
if (!$version) { throw 'Missing CMAKE_PROJECT_VERSION. Configure the application first.' }
$qtRoot = (Resolve-Path -LiteralPath "$(Get-AlcorCacheValue 'Qt6_DIR')/../../..").Path
$toolchain = Split-Path -Parent (Split-Path -Parent (Get-AlcorCacheValue 'CMAKE_CXX_COMPILER'))
$formatDir = Get-AlcorCacheValue 'ALCOR_IMAGEFORMATS_DIR'
$runtimeName = "Alcor-Viewer-$version-windows-x64"
$sdkName = "AlcorViewerSDK-1.0.0-windows-x64"
$stage = Join-Path $OutputDir ('stage-' + [Guid]::NewGuid().ToString('N'))
$runtime = Join-Path $stage $runtimeName
$sdk = Join-Path $stage $sdkName
cmake --install $BuildDir --prefix $runtime --component Runtime
if ($LASTEXITCODE) { throw 'Runtime installation failed.' }
cmake --install $BuildDir --prefix $sdk --component SDK
if ($LASTEXITCODE) { throw 'SDK installation failed.' }
$notices = Join-Path $runtime 'share/Alcor-Viewer/third-party'
New-Item -ItemType Directory -Force -Path $notices | Out-Null
foreach ($file in @('gcc/COPYING3','gcc/COPYING.RUNTIME','gcc/COPYING3.LIB','winpthreads/COPYING','mingw-w64/COPYING.MinGW-w64-runtime.txt','mingw-w64/COPYING.MinGW-w64.txt')) {
    $src = Join-Path $toolchain "licenses/$file"
    if (Test-Path -LiteralPath $src) { Copy-Item -LiteralPath $src -Destination (Join-Path $notices ($file -replace '/', '-')) }
}
foreach ($module in @('qtbase','qtmultimedia','qttranslations','qtimageformats','qtsvg')) {
    $directory = "$qtRoot/sbom"
    if ($module -eq 'qtimageformats' -and $formatDir) { $directory = "$formatDir/../../sbom" }
    if (Test-Path -LiteralPath $directory) {
        Get-ChildItem -LiteralPath $directory -Filter "$module-*.cdx.json" | Copy-Item -Destination $notices
    }
}
foreach ($file in @('bin/Alcor-Viewer.exe','bin/Qt6Widgets.dll','bin/Qt6Multimedia.dll','plugins/platforms/qwindows.dll','plugins/imageformats/qjpeg.dll','plugins/multimedia/ffmpegmediaplugin.dll')) {
    if (!(Test-Path -LiteralPath (Join-Path $runtime $file))) { throw "Missing runtime dependency $file" }
}
if ((Get-AlcorCacheValue 'ALCOR_BUILD_EXAMPLE') -eq 'ON' -and !(Test-Path -LiteralPath "$runtime/bin/extensions/ImageDimensions.dll")) { throw 'Missing sample extension.' }
if (!(Test-Path -LiteralPath "$sdk/include/alcor/plugin.h")) { throw 'Missing SDK header.' }
foreach ($name in @($runtimeName,$sdkName)) {
    $archive = Join-Path $OutputDir "$name.zip"
    cmake -E chdir $stage cmake -E tar cf $archive --format=zip $name
    if ($LASTEXITCODE) { throw "Cannot create $name.zip" }
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash
    "$hash  $name.zip" | Set-Content -LiteralPath "$archive.sha256" -Encoding ascii
    Write-Output $archive
}
