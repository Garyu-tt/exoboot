$ErrorActionPreference='Stop'
$exoQa=Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d\shared-ui-b130-home'
$exoPath=Join-Path $exoQa 'app\ExobootCompanion.exe'
$exoExpected='40fafdb528c7a19f1043f588f1309f35b8c122ac2a7e132f74fc6004fedaeaca'
if((Get-FileHash -LiteralPath $exoPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $exoExpected){throw 'EXE hash mismatch'}
$exoProfile=Join-Path $env:LOCALAPPDATA 'ExobootCompanion-QA-b130-cab492'
if(Test-Path -LiteralPath $exoProfile){throw 'Fresh offline profile already exists; inspect before launching'}
if(Test-Path -LiteralPath (Join-Path $exoQa 'launch.json')){throw 'Launch receipt already exists; inspect process before launching'}
$exoP=Start-Process -FilePath $exoPath -ArgumentList '--offline --offline-profile b130-cab492' -WorkingDirectory (Split-Path $exoPath) -PassThru
$exoMeta=[ordered]@{PID=$exoP.Id;Path=$exoPath;StartTicks=$exoP.StartTime.ToUniversalTime().Ticks.ToString();HWND=0;Arguments='--offline --offline-profile b130-cab492';SHA256=$exoExpected;Profile=$exoProfile;StartedUTC=[DateTime]::UtcNow.ToString('o')}
$exoMeta|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $exoQa 'launch.json') -Encoding UTF8
$null=$exoP.WaitForInputIdle(10000)
$exoP.Refresh()
for($exoAttempt=0;$exoAttempt -lt 20 -and $exoP.MainWindowHandle -eq 0;$exoAttempt++){Start-Sleep -Milliseconds 100;$exoP.Refresh()}
if($exoP.MainWindowHandle -eq 0){throw 'No main window; process receipt preserved'}
$exoMeta.HWND=$exoP.MainWindowHandle.ToInt64()
$exoMeta|ConvertTo-Json -Depth 5|Set-Content -LiteralPath (Join-Path $exoQa 'launch.json') -Encoding UTF8
. (Join-Path $exoQa 'visual-ui-current.ps1')
[ordered]@{Launch=$exoMeta;Window=$exoRoot.Current.Name;Visible=(ExoVisible)}|ConvertTo-Json -Depth 7
