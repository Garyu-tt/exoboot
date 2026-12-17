# Source prepared for post-R20 execution only. One reviewed suite per call.
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('Protocol','Package','SharedUi','Telemetry','Gateway','Zephyr','SyntheticHost')]
    [string]$Suite,
    [ValidatePattern('^shared-ui(?:-[a-z0-9-]{1,32})?$')]
    [string]$QaLeaf='shared-ui'
)
$ErrorActionPreference='Stop'
$exoQa=Join-Path (Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d') $QaLeaf
$exoPayload=Join-Path $exoQa 'app'
$exoManifestPath=Join-Path $exoQa 'manifest.json'
$exoManifest=Get-Content -LiteralPath $exoManifestPath -Raw | ConvertFrom-Json
$exoNames=@{
    Protocol='ExobootProtocolTests.exe';Package='ExobootPackageTests.exe';SharedUi='ExobootSharedUiTests.exe';
    Telemetry='ExobootTelemetryTests.exe';Gateway='ExobootGatewayTests.exe';Zephyr='ExobootZephyrTests.exe';
    SyntheticHost='ZephyrHostPanel.exe'
}
function ExoVerifiedFile([string]$Name) {
    if($Name -notmatch '^(Exoboot(?:Protocol|Package|SharedUi|Telemetry|Gateway|Zephyr)Tests\.exe|ZephyrHostPanel\.exe|fixtures/[a-z0-9-]+\.zip)$') {
        throw 'Unexpected executable or fixture path'
    }
    $entry=@($exoManifest.files | Where-Object {$_.name -ceq $Name})
    if($entry.Count -ne 1 -or $entry[0].sha256 -notmatch '^[0-9a-fA-F]{64}$' -or [long]$entry[0].bytes -le 0) {
        throw ('Missing/untrusted manifest entry '+$Name)
    }
    $path=Join-Path $exoPayload $Name
    $item=Get-Item -LiteralPath $path -ErrorAction Stop
    if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Payload must be a regular file' }
    $hash=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    if($hash -ne $entry[0].sha256.ToLowerInvariant() -or $item.Length -ne [long]$entry[0].bytes) {
        throw ('Payload digest/size changed before execution: '+$Name)
    }
    return [ordered]@{Path=$item.FullName;Name=$Name;SHA256=$hash;Bytes=$item.Length}
}
if(!(Test-Path -LiteralPath $exoPayload -PathType Container)) { throw 'Verified QA payload directory is absent' }
foreach($directory in @($exoQa,$exoPayload)) {
    if((Get-Item -LiteralPath $directory).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'QA directory may not be a reparse point' }
}
$exoSpec=ExoVerifiedFile $exoNames[$Suite]
$exoFixtureReceipts=@()
if($Suite -eq 'Package') {
    $exoExpectedFixtures=@('valid-deflate','valid-stored','valid-native','valid-legacy','reject-sha','reject-magic',
        'reject-profile','reject-revision','reject-traversal','reject-duplicate','reject-symlink','reject-truncated',
        'reject-appended','reject-encrypted','reject-local-crc','reject-bomb')
    $exoFixtureReceipts=@(foreach($name in $exoExpectedFixtures){ExoVerifiedFile ('fixtures/'+$name+'.zip')})
}
$exoRunDirectory=Join-Path $exoQa ('native-'+$Suite.ToLowerInvariant())
if(Test-Path -LiteralPath $exoRunDirectory) { throw 'This suite already has a run directory; inspect its receipt instead of repeating it' }
[IO.Directory]::CreateDirectory($exoRunDirectory)|Out-Null
$exoRunPath=Join-Path $exoRunDirectory 'receipt.json'
$exoReceipt=[ordered]@{
    State='Prepared';Suite=$Suite;Executable=$exoSpec.Name;Path=$exoSpec.Path;SHA256=$exoSpec.SHA256;
    ManifestSHA256=(Get-FileHash -LiteralPath $exoManifestPath -Algorithm SHA256).Hash.ToLowerInvariant();
    Host=$env:COMPUTERNAME;OS=[Environment]::OSVersion.VersionString;OS64Bit=[Environment]::Is64BitOperatingSystem;
    PowerShell=$PSVersionTable.PSVersion.ToString();Fixtures=$exoFixtureReceipts;MainApplicationLaunched=$false;
    ExecutionContract='Reviewed synthetic fixture only; no USB, owner keys or ordinary settings'
}
function ExoWriteReceipt {
    [IO.File]::WriteAllText($exoRunPath,($exoReceipt|ConvertTo-Json -Depth 7),[Text.UTF8Encoding]::new($false))
}
ExoWriteReceipt
$exoInfo=[Diagnostics.ProcessStartInfo]::new()
$exoInfo.FileName=$exoSpec.Path
$exoInfo.WorkingDirectory=$exoPayload
$exoInfo.UseShellExecute=$false
$exoInfo.CreateNoWindow=$true
$exoInfo.RedirectStandardOutput=$true
$exoInfo.RedirectStandardError=$true
if($Suite -eq 'Package') { $exoInfo.Arguments='"'+(Join-Path $exoPayload 'fixtures')+'"' }
if($Suite -eq 'SyntheticHost') {
    $exoInfo.Arguments='--synthetic-host'
    $exoInfo.WorkingDirectory=$exoRunDirectory
    $exoInfo.RedirectStandardInput=$true
}
$exoProcess=[Diagnostics.Process]::new()
$exoProcess.StartInfo=$exoInfo
$exoWatch=[Diagnostics.Stopwatch]::StartNew()
$exoTimedOut=$false
$exoStarted=$false
$exoChildId=$null
$exoChildTicks=$null
try {
    if(!$exoProcess.Start()) { throw 'Offline test process did not start' }
    $exoStarted=$true
    $exoChildId=$exoProcess.Id
    $exoChildTicks=$exoProcess.StartTime.ToUniversalTime().Ticks.ToString()
    # Start pipe drainage before any receipt I/O or host input can fail.
    $exoStdoutTask=$exoProcess.StandardOutput.ReadToEndAsync()
    $exoStderrTask=$exoProcess.StandardError.ReadToEndAsync()
    $exoReceipt.State='Running';$exoReceipt.PID=$exoChildId;$exoReceipt.StartTicks=$exoChildTicks
    $exoReceipt.StartedUtc=$exoProcess.StartTime.ToUniversalTime().ToString('o')
    $exoReceipt.Arguments=$exoInfo.Arguments
    ExoWriteReceipt
    # Drain both pipes while the process runs, not after a potentially blocked
    # WaitForExit. Reviewed suites produce bounded summary/failure text.
    if($Suite -eq 'SyntheticHost') {
        $exoCommands=@('view','show','open zephyr/exoboot','view','open exoboot/system/zephyr','view',
            'open zephyr/exoboot','view','accent 8DE1D3','frame host-accent.ppm','cancel','frame host-cancelled.ppm','quit')
        $exoProcess.StandardInput.Write(($exoCommands -join "`n")+"`n")
        $exoProcess.StandardInput.Close()
    }
    $exoLimit=if($Suite -eq 'SyntheticHost'){10000}else{30000}
    if(!$exoProcess.WaitForExit($exoLimit)) {
        $exoTimedOut=$true
        $exoLive=Get-Process -Id $exoChildId -ErrorAction SilentlyContinue
        if($exoLive) {
            if($exoLive.Path -ine $exoSpec.Path -or $exoLive.StartTime.ToUniversalTime().Ticks.ToString() -ne $exoChildTicks) {
                throw 'Timed-out child identity changed; no termination attempted'
            }
            # This is only the runner-created synthetic test child, never the
            # application or another owner's process. A timeout stays failed.
            $exoProcess.Kill()
            if(!$exoProcess.WaitForExit(5000)) { throw 'Owned test child did not exit after timeout termination' }
        }
    }
    if(!$exoStdoutTask.Wait(2000) -or !$exoStderrTask.Wait(2000)) { throw 'Owned test output did not close within its deadline' }
    $exoStdout=$exoStdoutTask.Result;$exoStderr=$exoStderrTask.Result
    if($exoStdout.Length -gt 1048576 -or $exoStderr.Length -gt 1048576) { throw 'Unexpected test output size' }
    [IO.File]::WriteAllText((Join-Path $exoRunDirectory 'stdout.txt'),$exoStdout,[Text.UTF8Encoding]::new($false))
    [IO.File]::WriteAllText((Join-Path $exoRunDirectory 'stderr.txt'),$exoStderr,[Text.UTF8Encoding]::new($false))
    $exoReceipt.ExitCode=$exoProcess.ExitCode
    $exoReceipt.TimedOut=$exoTimedOut
    $exoReceipt.Stdout=$exoStdout;$exoReceipt.Stderr=$exoStderr
    $exoReceipt.State=if($exoTimedOut -or $exoProcess.ExitCode -ne 0){'Failed'}else{'Passed'}
    if($Suite -eq 'SyntheticHost' -and $exoReceipt.State -eq 'Passed') {
        # Context aliases open their first canonical section (or restore the
        # remembered section); this fresh host enters Home, then System.
        if($exoStdout -notmatch 'SYNTHETIC HOST' -or $exoStdout -notmatch 'view route=zephyr visible=0 focus=0' -or
            $exoStdout -notmatch 'view route=exoboot/home visible=1 focus=1' -or $exoStdout -notmatch 'view route=zephyr/system visible=1 focus=1' -or
            [regex]::Matches($exoStdout,'(?m)^result=Ready\r?$').Count -ne 12) { throw 'Synthetic host route/result transcript does not match the explicit command script' }
        $exoHeader=[Text.Encoding]::ASCII.GetBytes("P6`n# Synthetic host; not a console image`n480 270`n255`n")
        $exoFrames=@(foreach($name in @('host-accent.ppm','host-cancelled.ppm')) {
            $path=Join-Path $exoRunDirectory $name
            $bytes=[IO.File]::ReadAllBytes($path)
            if($bytes.Length -ne $exoHeader.Length+480*270*3) { throw 'Unexpected synthetic compositor frame size' }
            for($i=0;$i -lt $exoHeader.Length;$i++){if($bytes[$i] -ne $exoHeader[$i]){throw 'Unexpected synthetic PPM header'}}
            [ordered]@{Name=$name;Bytes=$bytes.Length;SHA256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
        })
        if($exoFrames[0].SHA256 -eq $exoFrames[1].SHA256) { throw 'Synthetic preview and cancel frames are unexpectedly identical' }
        $exoReceipt.Frames=$exoFrames
        $exoReceipt.VisualAcceptance='Compositor fixture only; no installed OS or console display acceptance'
    }
} catch {
    $exoReceipt.State='Failed';$exoReceipt.Error=$_.Exception.Message
} finally {
    # A receipt/input/pipe exception must not leave a runner-created fixture
    # alive. Verify both start time and exact path before terminating it.
    if($exoStarted) {
        try {
            if(!$exoProcess.HasExited) {
                $exoReceipt.State='Failed'
                if(!$exoChildId -or !$exoChildTicks) { throw 'Child identity was not captured; no termination attempted' }
                $exoLive=Get-Process -Id $exoChildId -ErrorAction SilentlyContinue
                if($exoLive) {
                    if($exoLive.Path -ine $exoSpec.Path -or $exoLive.StartTime.ToUniversalTime().Ticks.ToString() -ne $exoChildTicks) {
                        throw 'Child identity changed; no termination attempted'
                    }
                    $exoProcess.Kill()
                    if(!$exoProcess.WaitForExit(5000)) { throw 'Owned fixture remains alive after bounded cleanup' }
                    $exoReceipt.Cleanup='Runner-owned fixture terminated after failure'
                }
            }
        } catch { $exoReceipt.CleanupError=$_.Exception.Message }
    }
    $exoWatch.Stop();$exoReceipt.DurationMilliseconds=$exoWatch.ElapsedMilliseconds
    try { ExoWriteReceipt } finally { $exoProcess.Dispose() }
}
$exoReceipt|ConvertTo-Json -Depth 7
if($exoReceipt.State -ne 'Passed') { exit 1 }
