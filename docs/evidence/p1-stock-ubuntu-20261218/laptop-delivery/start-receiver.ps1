$ErrorActionPreference = 'Stop'
$directory = 'C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-stock-ubuntu-desktop-a6a743-v1'
$python = 'C:\Users\mIrbI\AppData\Local\Programs\Python\Python314\python.exe'
$receiver = Join-Path $directory 'receive_windows.py.partial'
$manifest = Join-Path $directory 'delivery-receipt.json.partial'
$receiverSha = 'a8a41a6002ebe373dfc421d11c0118476d104de316ff259cbc4bfabeeb40c5c9'
$manifestSha = '58b00d906525a0a3997edefba524e42f7e4dfcc74b014b67532c07f3356a82f8'
if ((Get-Item -LiteralPath $receiver).Length -ne 7874 -or
    (Get-FileHash -LiteralPath $receiver -Algorithm SHA256).Hash.ToLowerInvariant() -ne $receiverSha) {
    throw 'Receiver source identity mismatch'
}
if ((Get-Item -LiteralPath $manifest).Length -ne 3842 -or
    (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant() -ne $manifestSha) {
    throw 'Manifest identity mismatch'
}
foreach ($name in @('receiver-launch.json','receiver-bootstrap.stdout','receiver-bootstrap.stderr','receiver-started.json','receiver-result.json','receiver-supervisor-result.json')) {
    if (Test-Path -LiteralPath (Join-Path $directory $name)) { throw ('Existing receiver artifact: ' + $name) }
}
$arguments = @($receiver, '--directory', $directory, '--manifest-sha', $manifestSha, '--manifest-bytes', '3842')
$process = Start-Process -FilePath $python -ArgumentList $arguments -WindowStyle Hidden -PassThru `
    -RedirectStandardOutput (Join-Path $directory 'receiver-bootstrap.stdout') `
    -RedirectStandardError (Join-Path $directory 'receiver-bootstrap.stderr')
$record = [ordered]@{
    pid = $process.Id
    start_utc = [DateTime]::UtcNow.ToString('o')
    python = $python
    arguments = $arguments
    receiver_sha256_verified = $receiverSha
    manifest_sha256_verified = $manifestSha
    outer_supervisor_wall_bound_seconds = 1800
    physical_operations = $false
}
$json = $record | ConvertTo-Json -Depth 5
$bytes = [Text.Encoding]::UTF8.GetBytes($json + "`n")
$stream = [IO.File]::Open((Join-Path $directory 'receiver-launch.json'), [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
try { $stream.Write($bytes, 0, $bytes.Length); $stream.Flush($true) } finally { $stream.Dispose() }
$json
