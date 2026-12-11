# Explicit, per-user Windows Startup shortcut. Preview is non-mutating.
[CmdletBinding()]
param(
    [ValidateSet('Preview','Install','Remove')][string]$Action='Preview',
    [string]$Python='python.exe',
    [ValidateRange(1,65535)][int]$Port=8765,
    [string]$VendorId,
    [string]$ProductId,
    [string]$KeyFile,
    [switch]$Demo
)
$ErrorActionPreference='Stop'
$startup=[Environment]::GetFolderPath('Startup')
if (-not $startup) { throw 'Current user Startup folder unavailable.' }
$shortcut=Join-Path $startup 'Exoboot MEAPI Gateway.lnk'
$description='Exoboot MEAPI local Gateway (user startup)'
if ($Action -eq 'Remove') {
    if (Test-Path -LiteralPath $shortcut) {
        $shell=New-Object -ComObject WScript.Shell
        $existing=$shell.CreateShortcut($shortcut)
        if ($existing.Description -ne $description) { throw 'Unrecognized shortcut; refusing removal.' }
        Remove-Item -LiteralPath $shortcut
        Write-Output 'MEAPI Startup shortcut removed.'
    } else { Write-Output 'No MEAPI Startup shortcut.' }
    return
}
$exe=(Get-Command $Python -CommandType Application | Select-Object -First 1).Source
if (-not $exe -or [IO.Path]::GetFileName($exe) -notmatch '^python(?:[0-9.]*)?\.exe$') {
    throw 'Select a Python console executable.'
}
$gateway=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot 'meapi_gateway.py')).Path
if ($Demo) {
    if ($VendorId -or $ProductId -or $KeyFile) { throw 'Demo and device options are mutually exclusive.' }
    $arguments='-B "'+$gateway+'" --demo --port '+$Port
} else {
    foreach ($id in @($VendorId,$ProductId)) {
        if ($id -notmatch '^(0[xX][0-9a-fA-F]{1,4}|[1-9][0-9]{0,4})$') { throw 'Explicit VID and PID required.' }
        $number=if ($id -match '^0[xX]') {[Convert]::ToInt32($id.Substring(2),16)}else{[int]$id}
        if ($number -le 0 -or $number -ge 65535) { throw 'Invalid USB identity.' }
    }
    if (-not $KeyFile) { throw 'Provisioned key file required.' }
    $key=(Resolve-Path -LiteralPath $KeyFile).Path
    if ((Get-Item -LiteralPath $key).Length -ne 32) { throw 'Expected 32-byte key file.' }
    $arguments='-B "'+$gateway+'" --port '+$Port+' --vid '+$VendorId+' --pid '+$ProductId+' --key "'+$key+'"'
}
# Validate dependencies without opening hardware or reading key contents.
& $exe -B -c "import sys; sys.path.insert(0,sys.argv[1]); import meapi_gateway; from meapi_http import WS_AVAILABLE; assert WS_AVAILABLE, 'Install requirements-web.txt for browser control'" $PSScriptRoot
if ($LASTEXITCODE -ne 0) { throw 'Gateway dependency check failed.' }
if (-not $Demo) {
    & $exe -B -c "import usb.core,usb.util"
    if ($LASTEXITCODE -ne 0) { throw 'Install PyUSB and the appropriate USB backend before enabling startup.' }
}
if ($Action -eq 'Preview') {
    [pscustomobject]@{ Action='Preview'; Mode= $(if($Demo){'Demo'}else{'USB'}); Interpreter=$exe; Port=$Port; Shortcut=$shortcut; Installed=$false }
    return
}
if (Test-Path -LiteralPath $shortcut) {
    throw 'Startup shortcut already exists; remove explicitly before replacing.'
}
$shell=New-Object -ComObject WScript.Shell
$link=$shell.CreateShortcut($shortcut)
$link.TargetPath=$exe
$link.Arguments=$arguments
$link.WorkingDirectory=$PSScriptRoot
$link.Description=$description
$link.WindowStyle=1
$link.Save()
Write-Output 'MEAPI Gateway will start visibly at your next Windows sign-in. No elevation or service registration.'
