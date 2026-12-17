$ErrorActionPreference='Stop';
[Reflection.Assembly]::LoadWithPartialName('UIAutomationClient')|Out-Null;
[Reflection.Assembly]::LoadWithPartialName('UIAutomationTypes')|Out-Null;

$exoProviderAssembly=[Reflection.Assembly]::LoadWithPartialName('UIAutomationClientsideProviders')
$exoProviderTable=$exoProviderAssembly.GetType('UIAutomationClientsideProviders.UIAutomationClientSideProviders').GetField('ClientSideProviderDescriptionTable').GetValue($null)
$exoProviderInitialFailure=$null
try { [Windows.Automation.ClientSettings]::RegisterClientSideProviders($exoProviderTable) } catch {
  $exoProviderInitialFailure=$_.Exception.ToString()
  [Windows.Automation.ClientSettings]::RegisterClientSideProviders($exoProviderTable)
}

$exoQa=Join-Path $env:TEMP 'ExobootCompanion-QA-20261217-3eb8805d\shared-ui-b130-home';
$exoLaunch=Get-Content -LiteralPath (Join-Path $exoQa 'launch.json') -Raw|ConvertFrom-Json;
$exoProc=Get-Process -Id $exoLaunch.PID -ErrorAction Stop;
if($exoProc.Path -ine $exoLaunch.Path -or $exoProc.StartTime.ToUniversalTime().Ticks.ToString() -ne $exoLaunch.StartTicks){throw 'Process identity mismatch'};
$exoRoot=[Windows.Automation.AutomationElement]::FromHandle([IntPtr]$exoLaunch.HWND);
if($exoRoot.Current.ProcessId -ne $exoProc.Id){throw 'Window ownership mismatch'};
function ExoFind([string]$id){$e=$exoRoot.FindFirst([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.PropertyCondition]::new([Windows.Automation.AutomationElement]::AutomationIdProperty,$id));
if(!$e -or $e.Current.ProcessId -ne $exoProc.Id){throw ('Missing own control '+$id)};return $e};
function ExoInvoke([string]$id){$e=ExoFind $id;if(!$e.Current.IsEnabled -or $e.Current.IsOffscreen){throw ('Unavailable control '+$id)};
$p=$e.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern);$p.Invoke();Start-Sleep -Milliseconds 350};
function ExoVisible { @($exoRoot.FindAll([Windows.Automation.TreeScope]::Descendants,[Windows.Automation.Condition]::TrueCondition)|Where-Object{!$_.Current.IsOffscreen}|ForEach-Object{[ordered]@{Id=$_.Current.AutomationId;Name=$_.Current.Name;Type=$_.Current.ControlType.ProgrammaticName;Enabled=$_.Current.IsEnabled;Rect=$_.Current.BoundingRectangle.ToString();Patterns=@($_.GetSupportedPatterns()|ForEach-Object{$_.ProgrammaticName})}}) };
;
