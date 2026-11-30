$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$downloads = Join-Path $project 'downloads'
$runtime = Join-Path $project 'runtime\ie6'
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
if (!(Test-Path -LiteralPath $seven)) { throw 'Install 7-Zip before extracting the historical package.' }
New-Item -ItemType Directory -Force $downloads, $runtime | Out-Null
$package = Join-Path $downloads 'ie60-evolt.exe'
$url = 'https://archive.org/download/ie-evolt_browsers/win32/6.0/ie60.exe'
$expected = 'E34E0557D939E7E83185F5354403DF99C92A3F3FF80F5EE0C75F6843EAA6EFB2'
if (!(Test-Path -LiteralPath $package)) {
    & curl.exe --fail --location --connect-timeout 15 --max-time 180 --output $package $url
    if ($LASTEXITCODE -ne 0) { throw 'IE6 archive download failed.' }
}
if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $expected) { throw 'IE6 package SHA-256 mismatch; extraction stopped.' }
$unpacked = Join-Path $downloads 'ie6-full'
& $seven x $package "-o$unpacked" -y | Out-Null
if ($LASTEXITCODE -gt 1) { throw 'Package extraction failed.' }
$signatures = @()
foreach ($cab in Get-ChildItem (Join-Path $unpacked 'IE 6.0 Full') -Filter 'IEW2K_*.CAB') {
    $signature = Get-AuthenticodeSignature -LiteralPath $cab.FullName
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') {
        throw "Microsoft signature validation failed: $($cab.Name) [$($signature.Status)]"
    }
    $signatures += [PSCustomObject]@{ File=$cab.Name; SHA256=(Get-FileHash -LiteralPath $cab.FullName -Algorithm SHA256).Hash; Status=[string]$signature.Status; Signer=$signature.SignerCertificate.Subject }
    & $seven x $cab.FullName "-o$runtime" -y | Out-Null
    if ($LASTEXITCODE -gt 1) { throw "CAB extraction failed: $($cab.Name)" }
}
if ($signatures.Count -ne 4) { throw 'Expected four Windows 2000 IE6 cabinets.' }
$scriptCab = Join-Path $unpacked 'IE 6.0 Full\SCR56EN.CAB'
$scriptSignature = Get-AuthenticodeSignature -LiteralPath $scriptCab
if ($scriptSignature.Status -ne 'Valid' -or $scriptSignature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') {
    throw 'Microsoft signature validation failed for the JScript 5.6 cabinet.'
}
$signatures += [PSCustomObject]@{File='SCR56EN.CAB'; SHA256=(Get-FileHash -LiteralPath $scriptCab -Algorithm SHA256).Hash; Status=[string]$scriptSignature.Status; Signer=$scriptSignature.SignerCertificate.Subject}
& $seven x $scriptCab "-o$runtime" jscript.dll vbscript.dll dispex.dll -y | Out-Null
if ($LASTEXITCODE -gt 1) { throw 'Script engine extraction failed.' }
New-Item -ItemType Directory -Force (Join-Path $project 'reports') | Out-Null
$signatures | ConvertTo-Json | Set-Content (Join-Path $project 'reports\cab-signatures.json') -Encoding UTF8
Write-Output "Verified and extracted IE6 RTM (6.0.2600.0) to $runtime. No installer was run."
