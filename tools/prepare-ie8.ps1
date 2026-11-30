$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$downloads = Join-Path $project 'downloads'
$runtime = Join-Path $project 'runtime\ie8'
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
if (!(Test-Path -LiteralPath $seven)) { throw 'Install 7-Zip before extracting IE8.' }
New-Item -ItemType Directory -Force $downloads, $runtime, (Join-Path $project 'reports') | Out-Null
$package = Join-Path $downloads 'IE8-WindowsXP-x86-ENU.exe'
$url = 'https://download.microsoft.com/download/C/C/0/CC0BD555-33DD-411E-936B-73AC6F95AE11/IE8-WindowsXP-x86-ENU.exe'
$expected = '5A2C6C82774BFE99B175F50A05B05BCD1FAC7E9D0E54DB2534049209F50CD6EF'
if (!(Test-Path -LiteralPath $package)) {
    & curl.exe --fail --location --connect-timeout 15 --max-time 180 --output $package $url
    if ($LASTEXITCODE -ne 0) { throw 'IE8 package download failed.' }
}
if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $expected) { throw 'IE8 checksum mismatch; extraction stopped.' }
$signature = Get-AuthenticodeSignature -LiteralPath $package
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') { throw 'IE8 Microsoft signature validation failed.' }
$unpacked = Join-Path $downloads 'ie8-extracted'
& $seven x $package "-o$unpacked" -y | Out-Null
if ($LASTEXITCODE -gt 1) { throw 'IE8 extraction failed.' }
Get-ChildItem -LiteralPath $unpacked -File | Copy-Item -Destination $runtime -Force
[PSCustomObject]@{File=(Split-Path -Leaf $package); Source=$url; SHA256=$expected; Status=[string]$signature.Status; Signer=$signature.SignerCertificate.Subject; Version=(Get-Item (Join-Path $runtime 'iexplore.exe')).VersionInfo.FileVersion} | ConvertTo-Json | Set-Content (Join-Path $project 'reports\ie8-provenance.json') -Encoding UTF8
Write-Output "Verified and extracted IE8 to $runtime. No installer was run."
