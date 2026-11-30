$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$downloads = Join-Path $project 'downloads'
$runtime = Join-Path $project 'runtime\ie7'
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
if (!(Test-Path -LiteralPath $seven)) { throw 'Install 7-Zip before extracting IE7.' }
New-Item -ItemType Directory -Force $downloads, $runtime, (Join-Path $project 'reports') | Out-Null
$package = Join-Path $downloads 'IE7-WindowsXP-x86-enu.exe'
$url = 'https://web.archive.org/web/20200617171343if_/https://download.microsoft.com/download/3/8/8/38889DC1-848C-4BF2-8335-86C573AD86D9/IE7-WindowsXP-x86-enu.exe'
$expected = 'BF5C325BBE3F4174869B2A8FF75F92833E7F7DEBE64777ED0FAF293C7725CBEF'
if (!(Test-Path -LiteralPath $package)) {
    & curl.exe --fail --location --connect-timeout 15 --max-time 180 --output $package $url
    if ($LASTEXITCODE -ne 0) { throw 'IE7 package download failed.' }
}
if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $expected) { throw 'IE7 checksum mismatch; extraction stopped.' }
$signature = Get-AuthenticodeSignature -LiteralPath $package
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') { throw 'IE7 Microsoft signature validation failed.' }
$unpacked = Join-Path $downloads 'ie7-extracted'
& $seven x $package "-o$unpacked" -y | Out-Null
if ($LASTEXITCODE -gt 1) { throw 'IE7 extraction failed.' }
Get-ChildItem -LiteralPath $unpacked -File | Copy-Item -Destination $runtime -Force
[PSCustomObject]@{File=(Split-Path -Leaf $package); Source=$url; SHA256=$expected; Status=[string]$signature.Status; Signer=$signature.SignerCertificate.Subject; Version=(Get-Item (Join-Path $runtime 'iexplore.exe')).VersionInfo.FileVersion} | ConvertTo-Json | Set-Content (Join-Path $project 'reports\ie7-provenance.json') -Encoding UTF8
Write-Output "Verified and extracted IE7 to $runtime. No installer was run."
