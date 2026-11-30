$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$package = Join-Path $project 'downloads\WindowsXP-KB2691442-x86-ENU.exe'
$url = 'https://catalog.s.download.windowsupdate.com/msdownload/update/software/secu/2012/06/windowsxp-kb2691442-x86-enu_5badc4a8d9dddd74695b2d3c3cd793c029fad257.exe'
$expected = '37DBD0B7BCACC3138C354350400411BF6397400369D298A0AF64FB3B1FA20329'
New-Item -ItemType Directory -Force (Split-Path -Parent $package) | Out-Null
if (!(Test-Path -LiteralPath $package)) {
    & curl.exe --fail --location --connect-timeout 15 --max-time 120 --output $package $url
    if ($LASTEXITCODE -ne 0) { throw 'Microsoft graphics-source download failed.' }
}
if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $expected) { throw 'Graphics package does not match Microsoft-published SHA-256.' }
$signature = Get-AuthenticodeSignature -LiteralPath $package
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') { throw 'Microsoft signature validation failed for the graphics package.' }
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
$extracted = Join-Path $project 'downloads\shell-xp'
& $seven x $package "-o$extracted" -y | Out-Null
if ($LASTEXITCODE -gt 1) { throw 'Graphics package extraction failed.' }
& python (Join-Path $PSScriptRoot 'unpack_graphics.py') $extracted
if ($LASTEXITCODE -ne 0) { throw 'Graphics payload decoding failed.' }
New-Item -ItemType Directory -Force (Join-Path $project 'reports') | Out-Null
[PSCustomObject]@{Package='WindowsXP-KB2691442-x86-ENU.exe';SHA256=$expected;Status=[string]$signature.Status;Signer=$signature.SignerCertificate.Subject;Source=$url;Use='Resource data only; executable code is never loaded'} | ConvertTo-Json | Set-Content (Join-Path $project 'reports\graphics-provenance.json') -Encoding UTF8
