# Non-mutating tests: never install or remove any Startup shortcut.
$ErrorActionPreference='Stop'
$script=Join-Path (Split-Path $PSScriptRoot -Parent) 'tools/exoboot/meapi_startup.ps1'
$path=Join-Path ([Environment]::GetFolderPath('Startup')) 'Exoboot MEAPI Gateway.lnk'
function Snapshot {
    if (Test-Path -LiteralPath $path) { return (Get-FileHash -LiteralPath $path).Hash }
    return 'absent'
}
$before=Snapshot
$result=& $script -Demo -Action Preview
if ($result.Action -ne 'Preview' -or $result.Mode -ne 'Demo' -or $result.Installed -ne $false -or $result.Port -ne 8765) {
    throw 'Preview result mismatch.'
}
$invalid=@(
    @{Demo=$true;VendorId='1'},
    @{VendorId='invalid';ProductId='1'},
    @{VendorId='65535';ProductId='1'},
    @{VendorId='1';ProductId='2'},
    @{VendorId='0001';ProductId='2'}
)
foreach ($case in $invalid) {
    $rejected=$false
    try { & $script -Action Preview @case | Out-Null }
    catch { $rejected=$true }
    if (-not $rejected) { throw 'Invalid configuration accepted.' }
}
if ((Snapshot) -ne $before) { throw 'Preview modified Startup.' }
Write-Output 'R59 Windows Startup preview and five invalid configurations PASS; no registration performed.'
