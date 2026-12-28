# PROJECT:     RVW OS Terminal
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Make PowerShell take the commands of Linux as well as its own
# COPYRIGHT:   Copyright 2026 RVW OS

# A name that both have, such as ls, goes to the cmdlet when an argument names one of its parameters (ls -Recurse) and to
# BusyBox otherwise (ls -la). Only the Terminal loads this file, so programs that start PowerShell see no change.

$Host.UI.RawUI.WindowTitle = 'PowerShell'
# The Linux commands speak UTF-8 in pipes
[Console]::InputEncoding = [Console]::OutputEncoding = [Text.UTF8Encoding]::new()
$global:RvwLinux = "$env:SystemDrive\bin\busybox.exe"
if (-not (Test-Path $RvwLinux)) { return }

function global:Test-RvwCmdlet {
    param([string]$Cmdlet, [object[]]$List)

    $Parameters = (Get-Command $Cmdlet).Parameters.Keys
    foreach ($Item in $List) {
        if ($Item -is [string] -and $Item -match '^-([A-Za-z]{3,})(:.*)?$' -and ($Parameters -like "$($Matches[1])*")) {
            return $true
        }
        if ($Item -isnot [string] -and $Item -isnot [ValueType]) { return $true }
    }
    return $false
}

# BusyBox does not know the ~ of PowerShell, nor / when it is the root of a drive
function global:Get-RvwArgument {
    param([object[]]$List)

    foreach ($Item in $List) {
        if ($Item -isnot [string]) { $Item }
        elseif ($Item -eq '/') { "$env:SystemDrive/" }
        elseif ($Item -eq '~' -or $Item -match '^~[\\/]') { $HOME + $Item.Substring(1) }
        else { $Item }
    }
}

foreach ($Pair in @(
    @('ls', 'Get-ChildItem'), @('cat', 'Get-Content'), @('cp', 'Copy-Item'), @('mv', 'Move-Item'), @('rm', 'Remove-Item'),
    @('rmdir', 'Remove-Item'), @('mkdir', 'New-Item'), @('sleep', 'Start-Sleep'), @('sort', 'Sort-Object'),
    @('diff', 'Compare-Object'), @('tee', 'Tee-Object'), @('ps', 'Get-Process'), @('kill', 'Stop-Process'),
    @('grep', ''), @('egrep', ''), @('sed', ''), @('awk', ''), @('find', ''), @('head', ''), @('tail', ''), @('wc', ''),
    @('touch', ''), @('chmod', ''), @('cut', ''), @('tr', ''), @('uniq', ''), @('xargs', ''), @('which', ''), @('vi', ''),
    @('less', ''), @('du', ''), @('df', ''), @('basename', ''), @('dirname', ''), @('env', ''), @('seq', ''), @('od', ''),
    @('md5sum', ''), @('sha256sum', ''), @('gzip', ''), @('gunzip', ''), @('unzip', ''), @('wget', ''), @('uname', ''),
    @('id', ''), @('date', 'Get-Date'), @('sh', ''), @('bash', ''))) {
    $Name, $Cmdlet = $Pair
    Remove-Item "Alias:$Name" -Force -ErrorAction Ignore
    $Extra = if ($Name -eq 'ls' -or $Name -like '*grep') { '--color=auto ' } else { '' }
    $Applet = if ($Name -eq 'bash') { 'sh' } else { $Name }
    $Linux = "`$Words = @(Get-RvwArgument `$args); if (`$MyInvocation.ExpectingInput) { `$input | & `$RvwLinux $Applet $Extra@Words } else { & `$RvwLinux $Applet $Extra@Words }"
    if ($Cmdlet) {
        $Linux = "if (Test-RvwCmdlet $Cmdlet `$args) { `$Line = `$args; if (`$MyInvocation.ExpectingInput) { `$input | $Cmdlet @Line } else { $Cmdlet @Line } } else { $Linux }"
    }
    Set-Item "Function:global:$Name" ([scriptblock]::Create($Linux))
}
Remove-Variable Pair, Name, Cmdlet, Extra, Applet, Linux

# Docker runs in Linux; install it with: wsl --install docker
if (-not (Get-Command docker -CommandType Application -ErrorAction Ignore)) {
    function global:docker { if ($MyInvocation.ExpectingInput) { $input | wsl -u root -e docker @args } else { wsl -u root -e docker @args } }
}
