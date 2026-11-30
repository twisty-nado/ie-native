$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$package = Join-Path $project 'downloads\IE9-WindowsVista-x86.exe'
$url = 'https://catalog.s.download.windowsupdate.com/msdownload/update/software/uprl/2011/05/wu-ie9-windowsvista-x86_90e3e90e964c2769a008cbf924eefdc42413dd52.exe'
$expected = 'DE20F531DEDE818AA65C05194B1E7BFED163DD060DC5214C85629D2E8C760FE3'
$seven = Join-Path $env:ProgramFiles '7-Zip\7z.exe'
if (!(Test-Path -LiteralPath $seven)) { throw '7-Zip is required to extract the package as data.' }
New-Item -ItemType Directory -Force (Join-Path $project 'downloads'), (Join-Path $project 'reports\ie9') | Out-Null
if (!(Test-Path -LiteralPath $package)) {
    & curl.exe --fail --location --connect-timeout 15 --max-time 180 --output $package $url
    if ($LASTEXITCODE -ne 0) { throw 'IE9 download failed.' }
}
if ((Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash -ne $expected) { throw 'IE9 package checksum mismatch.' }
$signature = Get-AuthenticodeSignature -LiteralPath $package
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,') { throw 'IE9 Microsoft signature validation failed.' }
$extracted = Join-Path $project 'downloads\ie9-extracted'
if (!(Test-Path -LiteralPath $extracted)) {
    & $seven x $package "-o$extracted" -y | Out-Null
    if ($LASTEXITCODE -gt 1) { throw 'IE9 package extraction failed.' }
}
# Refuse to merge or overwrite a prior extracted runtime.
$runtime = Join-Path $project 'runtime\ie9'
if (Test-Path -LiteralPath $runtime) { throw 'runtime\ie9 already exists; preserve it and inspect its provenance before preparing again.' }
$payload = @(Get-ChildItem -LiteralPath $extracted -Recurse -File | Where-Object { $_.DirectoryName -ne $extracted -and $_.Name -ne 'desktop.ini' })
if (@($payload | Group-Object Name | Where-Object Count -gt 1).Count) { throw 'Ambiguous duplicate payload names; extraction was not staged.' }
New-Item -ItemType Directory $runtime | Out-Null
$files = @()
$payload | ForEach-Object {
    $target = Join-Path $runtime $_.Name
    if (Test-Path -LiteralPath $target) { throw "Duplicate payload name: $($_.Name)" }
    Copy-Item -LiteralPath $_.FullName -Destination $target
    $files += [PSCustomObject]@{File=$_.Name;Source=$_.FullName.Substring($extracted.Length+1);SHA256=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash}
}
[PSCustomObject]@{Source=$url;SHA256=$expected;CatalogSHA1='90e3e90e964c2769a008cbf924eefdc42413dd52';Status=[string]$signature.Status;Signer=$signature.SignerCertificate.Subject;Version=(Get-Item (Join-Path $runtime 'iexplore.exe')).VersionInfo.FileVersion;Files=$files} | ConvertTo-Json -Depth 5 | Set-Content (Join-Path $project 'reports\ie9\provenance.json') -Encoding UTF8
Write-Output "Verified and extracted original IE9 to $runtime. No installer was run."
