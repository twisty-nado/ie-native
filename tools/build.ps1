$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
& python (Join-Path $PSScriptRoot 'generate_shims.py')
if ($LASTEXITCODE -ne 0) { throw 'Compatibility export generation failed. Prepare IE6 first.' }
$output = Join-Path $project 'build\Release'
& cmake -S $project -B (Join-Path $project 'build-vista') -G 'Visual Studio 16 2019' -A Win32 -T v141 "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE=$output"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed. Install the v141 toolset in Visual Studio 2019.' }
& cmake --build (Join-Path $project 'build-vista') --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
& python (Join-Path $PSScriptRoot 'stage_private.py')
if ($LASTEXITCODE -ne 0) { throw 'Private runtime staging failed.' }
if (Test-Path -LiteralPath (Join-Path $project 'runtime\ie7\iexplore.exe')) {
    & python (Join-Path $PSScriptRoot 'ie7_manifest.py')
    if ($LASTEXITCODE -ne 0) { throw 'IE7 activation manifest generation failed.' }
    & python (Join-Path $PSScriptRoot 'stage_ie7.py')
    if ($LASTEXITCODE -ne 0) { throw 'IE7 private staging failed.' }
}
if (Test-Path -LiteralPath (Join-Path $project 'runtime\ie8\iexplore.exe')) {
    & python (Join-Path $PSScriptRoot 'ie7_manifest.py') 8
    if ($LASTEXITCODE -ne 0) { throw 'IE8 activation manifest generation failed.' }
    & python (Join-Path $PSScriptRoot 'stage_ie7.py') --version=8
    if ($LASTEXITCODE -ne 0) { throw 'IE8 private staging failed.' }
}
& python (Join-Path $PSScriptRoot 'audit_vista.py')
if ($LASTEXITCODE -ne 0) { throw 'Vista build-header audit failed.' }
