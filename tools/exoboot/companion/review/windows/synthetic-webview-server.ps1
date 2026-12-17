# Prepared R22 helper. Serves fixed synthetic HTML on an ephemeral IPv4 loopback
# port for at most 180 seconds. No gateway forwarding, console or filesystem API.
$ErrorActionPreference = 'Stop'
$exoQa = Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d\visual-build06'
if (!(Test-Path -LiteralPath $exoQa -PathType Container)) { throw 'QA directory missing' }
$exoReady = Join-Path $exoQa 'webview-test-ready.json'
$exoStopped = Join-Path $exoQa 'webview-test-stopped.json'
$exoStop = Join-Path $exoQa 'webview-test-stop'
if ((Test-Path -LiteralPath $exoReady) -or (Test-Path -LiteralPath $exoStopped) -or
    (Test-Path -LiteralPath $exoStop)) { throw 'Test receipts already exist; inspect before repeating' }
$exoHtml = '<!doctype html><html><head><meta charset="utf-8"><title>Exoboot synthetic WebView2 check</title><style>body{font:20px Segoe UI,sans-serif;background:#101419;color:#e4eaf2;margin:3rem}h1{color:#65cfff}strong{color:#72d6ce}</style></head><body><h1>Exoboot Companion</h1><p><strong>Synthetic WebView2 acceptance page</strong></p><p>Rendered inside the native application.</p><p>No console, USB, firmware or IPMI gateway is connected to this test.</p></body></html>'
$exoBody = [Text.Encoding]::UTF8.GetBytes($exoHtml)
$exoHeader = [Text.Encoding]::ASCII.GetBytes(('HTTP/1.1 200 OK' + "`r`n" +
    'Content-Type: text/html; charset=utf-8' + "`r`n" +
    'Content-Security-Policy: default-src ''none''; style-src ''unsafe-inline''' + "`r`n" +
    'Cache-Control: no-store' + "`r`n" + 'Connection: close' + "`r`n" +
    'Content-Length: ' + $exoBody.Length + "`r`n`r`n"))
$exoListener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
$exoRequests = 0
$exoFailures = 0
$exoStart = [DateTime]::UtcNow
$exoDeadline = $exoStart.AddSeconds(180)
$exoListener.Start()
$exoPort = ([Net.IPEndPoint]$exoListener.LocalEndpoint).Port
try {
    $exoReceipt = [ordered]@{PID=$PID; StartUtc=$exoStart.ToString('o'); Address='127.0.0.1';
        Port=$exoPort; DeadlineUtc=$exoDeadline.ToString('o'); Content='SYNTHETIC ONLY'}
    [IO.File]::WriteAllText($exoReady, ($exoReceipt | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
    while ([DateTime]::UtcNow -lt $exoDeadline -and !(Test-Path -LiteralPath $exoStop)) {
        if (!$exoListener.Pending()) { Start-Sleep -Milliseconds 50; continue }
        $exoClient = $exoListener.AcceptTcpClient()
        try {
            $exoStream = $exoClient.GetStream()
            $exoStream.ReadTimeout = 1000
            $exoStream.WriteTimeout = 1000
            $exoBuffer = New-Object byte[] 8192
            $exoCount = 0
            $exoRequestDeadline = [DateTime]::UtcNow.AddSeconds(2)
            while ($exoCount -lt $exoBuffer.Length -and [DateTime]::UtcNow -lt $exoRequestDeadline) {
                $exoRead = $exoStream.Read($exoBuffer, $exoCount, $exoBuffer.Length - $exoCount)
                if ($exoRead -eq 0) { break }
                $exoCount += $exoRead
                if ([Text.Encoding]::ASCII.GetString($exoBuffer,0,$exoCount).Contains("`r`n`r`n")) { break }
            }
            if ($exoCount -eq 0) { throw 'Empty request' }
            $exoStream.Write($exoHeader,0,$exoHeader.Length)
            $exoStream.Write($exoBody,0,$exoBody.Length)
            $exoStream.Flush()
            $exoRequests++
        } catch { $exoFailures++ }
        finally { $exoClient.Close() }
    }
} finally {
    $exoListener.Stop()
    $exoReceipt = [ordered]@{PID=$PID; StoppedUtc=[DateTime]::UtcNow.ToString('o');
        Address='127.0.0.1'; Port=$exoPort; Responses=$exoRequests; FailedRequests=$exoFailures;
        StopRequested=(Test-Path -LiteralPath $exoStop); Content='SYNTHETIC ONLY'}
    [IO.File]::WriteAllText($exoStopped, ($exoReceipt | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
}
