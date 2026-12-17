$ErrorActionPreference='Stop'
$exoQa=Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d\shared-ui-b130-home'
$exoPath=Join-Path $exoQa 'app\ExobootTelemetryUiFixture.exe'
$exoExpected='63573c2b7332a46b665b4461e8da1b47da2755a9043c6710a71e7af0340d6f57'
if((Get-FileHash -LiteralPath $exoPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $exoExpected){throw 'Fixture hash mismatch'}
$exoReceipt=Join-Path $exoQa 'gui-b130-offline\telemetry-fixture.json'
if(Test-Path -LiteralPath $exoReceipt){throw 'Fixture receipt exists'}
$exoP=Start-Process -FilePath $exoPath -ArgumentList '--synthetic-telemetry --lifetime-ms 5000 --age-ms 0' -WorkingDirectory (Split-Path $exoPath) -PassThru
$exoStart=$exoP.StartTime.ToUniversalTime().Ticks.ToString()
$null=$exoP.WaitForInputIdle(10000)
$exoP.Refresh()
$exoCaption=$exoP.MainWindowTitle;$exoHandle=$exoP.MainWindowHandle.ToInt64()
if(!$exoP.WaitForExit(15000)){throw 'Bounded fixture did not exit; inspect own PID before cleanup'}
$r=[ordered]@{schema='exoboot.b130.windows-telemetry-fixture.v1';time_utc=[DateTime]::UtcNow.ToString('o');PID=$exoP.Id;Path=$exoPath;StartTicks=$exoStart;SHA256=$exoExpected;Arguments='--synthetic-telemetry --lifetime-ms 5000 --age-ms 0';Caption=$exoCaption;HWND=$exoHandle;HasExited=$exoP.HasExited;ExitCode=$exoP.ExitCode;Method='existing fixture lifetime timer';Scope='synthetic GUI startup/normal timeout close; no physical console'}
$r|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $exoReceipt -Encoding UTF8
$r|ConvertTo-Json -Depth 5
