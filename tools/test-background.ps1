param([switch]$BlankPage, [switch]$Trace, [switch]$IconProbe, [ValidateSet(6,7,8)][int]$Version = 6, [int]$Port = 0, [int]$RefreshCount = 0, [int]$RefreshDelay = 350, [switch]$RefreshKey, [string]$Page = '', [string]$RuntimeDirectory = '', [switch]$AllowLoading)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$tool = if ($Trace) { 'build\Release\IEProbe.exe' } else { 'build\Release\IENormalTest.exe' }
if ($IconProbe) { $tool = 'build\Release\IEIconProbe.exe' }
$probe = Join-Path $project $tool
$browser = Join-Path $project "runtime\ie$Version-private\iexplore.exe"
if ($RuntimeDirectory) { if ($RuntimeDirectory -notmatch '^ie[678]-private[-a-z0-9]*$') { throw 'Invalid private runtime directory' }; $browser = Join-Path $project "runtime\$RuntimeDirectory\iexplore.exe" }
$reportName = if ($BlankPage) { 'reports\background-blank.txt' } else { 'reports\background-verification.txt' }
if ($Trace) { if ($RuntimeDirectory) { if ($RuntimeDirectory -notmatch '^ie[678]-private[-a-z0-9]*$') { throw 'Invalid private runtime directory' }; $browser = Join-Path $project "runtime\$RuntimeDirectory\iexplore.exe" }
$reportName = if ($BlankPage) { 'reports\background-blank-trace.txt' } else { 'reports\background-trace.txt' } }
if ($IconProbe) { $reportName = 'reports\favicon-probe.txt' }
$report = Join-Path $project $reportName
if ($Version -ge 7) { $report = Join-Path $project ("reports\ie$Version-" + (Split-Path -Leaf $reportName)) }
$server = $null
try {
    $arguments = @($browser, $report); if ($AllowLoading) { $arguments += '--allow-loading' }
    if ($RefreshCount -gt 0) { $arguments += "--refresh-count=$RefreshCount"; $arguments += "--refresh-delay=$RefreshDelay" }; if ($RefreshKey) { $arguments += '--refresh-key' }
    if (!$BlankPage) {
        if ($Port -eq 0) { $Port = 18080 + $Version }
        $fixture = if ($Version -ge 7) { "native-page-ie$Version.html" } else { 'native-page.html' }; if ($Page) { $fixture = $Page }
        $listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Loopback, $port)
        try { $listener.Start() } finally { $listener.Stop() }
        $python = (Get-Command python -ErrorAction Stop).Source
        $testDirectory = Join-Path $project 'tests'
        $server = Start-Process -FilePath $python -ArgumentList @('-m','http.server',"$port",'--bind','127.0.0.1','--directory',"`"$testDirectory`"") -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $project 'reports\loopback-server.txt') -RedirectStandardError (Join-Path $project 'reports\loopback-server-errors.txt')
        $ready = $false
        for ($attempt = 0; $attempt -lt 30; $attempt++) {
            try { Invoke-WebRequest -UseBasicParsing -Uri "http://127.0.0.1:$port/$fixture" -TimeoutSec 1 | Out-Null; $ready = $true; break } catch { Start-Sleep -Milliseconds 100 }
        }
        if (!$ready) { throw 'The loopback-only test server did not start.' }
        $arguments += "--url=http://127.0.0.1:$port/$fixture"
        if (!$Page) { $arguments += '--assert-local-page' }
    }
    & $probe @arguments
    if ($LASTEXITCODE -ne 0) { throw "IE$Version background verification failed. See $report" }
    if ($IconProbe) { Get-Content $report } else { Get-Content "$report.result.json" }
} finally {
    if ($server -and !$server.HasExited) { Stop-Process -Id $server.Id }
}
