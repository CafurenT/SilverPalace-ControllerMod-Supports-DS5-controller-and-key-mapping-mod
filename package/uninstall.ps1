[CmdletBinding(SupportsShouldProcess)]
param([string]$GameRoot='', [switch]$NoElevate)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'select_game_root.ps1')
$GameRoot=Resolve-SilverPalaceRoot -ExplicitRoot $GameRoot
$win64=Join-Path $GameRoot 'Binaries\Win64'
if(-not(Test-Path -LiteralPath $win64 -PathType Container)){throw 'Game Binaries\Win64 folder not found.'}
$all=@('xinput1_4.dll','SilverPalaceController.ini','SilverPalaceControllerConfig.exe')
$remove=@('xinput1_4.dll','SilverPalaceControllerConfig.exe')
$ini=Join-Path $win64 'SilverPalaceController.ini'
$iniBackup=$ini+'.silverpalace.orig'
if(Test-Path -LiteralPath $iniBackup){$remove+='SilverPalaceController.ini'}
if(-not $NoElevate -and -not $WhatIfPreference){
    $identity=[Security.Principal.WindowsIdentity]::GetCurrent()
    $principal=New-Object Security.Principal.WindowsPrincipal($identity)
    if(-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){
        $args=@('-NoLogo','-NoProfile','-ExecutionPolicy','Bypass','-File',([char]34+$PSCommandPath+[char]34),'-GameRoot',([char]34+$GameRoot+[char]34),'-NoElevate')
        $child=Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList ($args -join ' ') -Wait -PassThru
        exit $child.ExitCode
    }
}
if(-not $PSCmdlet.ShouldProcess($win64,'Uninstall Silver Palace controller mod')){return}
$stage=Join-Path $win64 ('.SilverPalaceController.uninstall-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage -ErrorAction Stop|Out-Null
try{
    foreach($name in $remove){$target=Join-Path $win64 $name;if(Test-Path -LiteralPath $target -PathType Leaf){Move-Item -LiteralPath $target -Destination (Join-Path $stage $name) -Force}}
    $restored=0
    foreach($name in $all){$target=Join-Path $win64 $name;$backup=$target+'.silverpalace.orig';if(Test-Path -LiteralPath $backup){Move-Item -LiteralPath $backup -Destination $target -Force;$restored++}}
    [pscustomobject]@{Status='OK';GameWin64=$win64;RemovedFiles=$remove.Count;PreservedUserConfig=((Test-Path -LiteralPath $ini) -and -not(Test-Path -LiteralPath $iniBackup));RestoredBackups=$restored}|Format-List
}catch{
    foreach($name in $remove){$target=Join-Path $win64 $name;$saved=Join-Path $stage $name;if((Test-Path -LiteralPath $saved)-and -not(Test-Path -LiteralPath $target)){Move-Item -LiteralPath $saved -Destination $target -Force}}
    throw
}finally{if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue}}
