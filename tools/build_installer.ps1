param([switch]$RebuildUnpublished)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$binaryDir = Join-Path $projectRoot 'build\Release'
Push-Location $projectRoot
try {
    & python tools/prepare_updater.py
    if ($LASTEXITCODE -ne 0) { throw 'Updater dependency preparation failed.' }
    & cmake -S . -B build-installer -G 'Visual Studio 16 2019' -A Win32 -T v141 "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE=$binaryDir"
    if ($LASTEXITCODE -ne 0) { throw 'Installer helper configuration failed.' }
    & cmake --build build-installer --config Release --target IENative IEUpdater
    if ($LASTEXITCODE -ne 0) { throw 'Installer helper build failed.' }
    if (-not $RebuildUnpublished) {
        & python tools/package_installer_r43.py --bin-dir $binaryDir
        if ($LASTEXITCODE -ne 0) { throw 'Release staging failed.' }
    } else {
        Copy-Item -LiteralPath (Join-Path $binaryDir 'IENative.exe') -Destination dist/IENative-Vista-Complete-20261130-r43/IENative.exe
        Copy-Item -LiteralPath (Join-Path $binaryDir 'IEUpdater.exe') -Destination dist/IENative-Vista-Complete-20261130-r43/tools/IEUpdater.exe
    }
    $packageArguments = @('tools/package_installer_r43.py', '--finalize', '--bin-dir', $binaryDir)
    if ($RebuildUnpublished) { $packageArguments += '--rebuild-unpublished' }
    & python @packageArguments
    if ($LASTEXITCODE -ne 0) { throw 'Installer packaging failed.' }
} finally { Pop-Location }
