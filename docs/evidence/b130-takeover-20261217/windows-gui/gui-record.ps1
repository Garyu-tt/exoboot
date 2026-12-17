$ErrorActionPreference='Stop'
. (Join-Path (Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d\shared-ui-b130-home') 'visual-ui-registered.ps1')
Add-Type -AssemblyName System.Drawing
$exoGui=Join-Path $exoQa 'gui-b130-offline'
if(!(Test-Path -LiteralPath $exoGui)){New-Item -ItemType Directory -Path $exoGui|Out-Null}
function ExoRecord([string]$label) {
  if($label -notmatch '^[a-z0-9-]+$'){throw 'Invalid snapshot label'}
  $exoJson=Join-Path $exoGui ($label+'.json')
  $exoPng=Join-Path $exoGui ($label+'.png')
  if((Test-Path -LiteralPath $exoJson) -or (Test-Path -LiteralPath $exoPng)){throw 'Snapshot already exists'}
  $exoLive=Get-Process -Id $exoLaunch.PID
  if($exoLive.Path -ine $exoLaunch.Path -or $exoLive.StartTime.ToUniversalTime().Ticks.ToString() -ne $exoLaunch.StartTicks){throw 'Identity changed'}
  $exoBox=$exoRoot.Current.BoundingRectangle
  $exoLeft=[int]$exoBox.Left+8;$exoTop=[int]$exoBox.Top+8
  $exoWidth=[int]$exoBox.Width-16;$exoHeight=[int]$exoBox.Height-16
  $exoChecks=@()
  foreach($exoX in @(($exoLeft+2),($exoLeft+[int]($exoWidth/2)),($exoLeft+$exoWidth-3))){
    foreach($exoY in @(($exoTop+2),($exoTop+[int]($exoHeight/2)),($exoTop+$exoHeight-3))){
      $exoPointOwner=[Windows.Automation.AutomationElement]::FromPoint([Windows.Point]::new($exoX,$exoY))
      if($exoPointOwner.Current.ProcessId -ne $exoLive.Id){throw ('Window occluded at '+$exoX+','+$exoY)}
      $exoChecks += [ordered]@{X=$exoX;Y=$exoY;ProcessId=$exoPointOwner.Current.ProcessId}
    }
  }
  $exoDc=[Drawing.Graphics]::FromHwnd([IntPtr]$exoLaunch.HWND)
  $exoDpi=@($exoDc.DpiX,$exoDc.DpiY);$exoDc.Dispose()
  $exoBmp=[Drawing.Bitmap]::new($exoWidth,$exoHeight)
  $exoGraphics=[Drawing.Graphics]::FromImage($exoBmp)
  try{$exoGraphics.CopyFromScreen($exoLeft,$exoTop,0,0,[Drawing.Size]::new($exoWidth,$exoHeight));$exoBmp.Save($exoPng,[Drawing.Imaging.ImageFormat]::Png)}
  finally{$exoGraphics.Dispose();$exoBmp.Dispose()}
  $exoFocused=[Windows.Automation.AutomationElement]::FocusedElement
  $exoData=[ordered]@{schema='exoboot.b130.windows-gui.snapshot.v1';label=$label;time_utc=[DateTime]::UtcNow.ToString('o');launch=$exoLaunch;window_name=$exoRoot.Current.Name;window_class=$exoRoot.Current.ClassName;window_bounds=$exoBox.ToString();capture_bounds=@($exoLeft,$exoTop,$exoWidth,$exoHeight);dpi=$exoDpi;ownership=$exoChecks;provider_count=$exoProviderTable.Count;initial_provider_failure=$exoProviderInitialFailure;focused=@{Id=$exoFocused.Current.AutomationId;Name=$exoFocused.Current.Name;ProcessId=$exoFocused.Current.ProcessId};visible=(ExoVisible);image_sha256=(Get-FileHash -LiteralPath $exoPng -Algorithm SHA256).Hash.ToLowerInvariant()}
  $exoData|ConvertTo-Json -Depth 9|Set-Content -LiteralPath $exoJson -Encoding UTF8
  [ordered]@{label=$label;window_bounds=$exoData.window_bounds;capture_bounds=$exoData.capture_bounds;dpi=$exoDpi;focused=$exoData.focused;image_sha256=$exoData.image_sha256;visible=$exoData.visible}|ConvertTo-Json -Depth 6
}
