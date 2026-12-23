[CmdletBinding(SupportsShouldProcess)]
param([string]$GameRoot='', [switch]$Force, [switch]$NoElevate)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'select_game_root.ps1')
$GameRoot = Resolve-SilverPalaceRoot -ExplicitRoot $GameRoot
$win64 = Join-Path $GameRoot 'Binaries\Win64'
$files = @('xinput1_4.dll','SilverPalaceController.ini','SilverPalaceControllerConfig.exe')
foreach ($name in $files) { if (-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $name) -PathType Leaf)) { throw "Package missing: $name" } }
$iniTarget = Join-Path $win64 'SilverPalaceController.ini'
$preserveIni = $false
if (Test-Path -LiteralPath $iniTarget -PathType Leaf) {
    $configText = Get-Content -LiteralPath $iniTarget -Raw
    $preserveIni = ($configText -match '(?im)^\[DS5Preset2\]\s*$' -and $configText -match '(?im)^\[XboxPreset1\]\s*$' -and $configText -match '(?im)^DS5Preset=')
}
$deployFiles = if ($preserveIni) { @('xinput1_4.dll','SilverPalaceControllerConfig.exe') } else { $files }
$knownLegacy = @{
    'xinput1_4.dll' = @('33F2DB6C2F8928B4A33A17EC357520AED1F053D9A8CC4E32F1E48B6C80F3E7F4','2449F0E56C360287500E11466DCADB532A7A46970E14911A9883E772238F7B79','1AFF21F27D336560370A33715DB711DAC2CE3A71B47FF668C8918797AF0FE111','B828C046917AAD50FBF522AAA96221F5F0EFBF06DAFAC8AABD33F7E4E7F0B6B7','E69646D917B047667E6A785685779D743D44B079D4F8D5C9A011867112BBD1E7','F93F60F7A09D47654901FEE55223AA7B1EBE4143E58AE300DEEAB611AB524B2F')
    'SilverPalaceControllerConfig.exe' = @('3A272BEE4DD75F3A2A96CFAB1834A60033EEE26218C7255F0E2996DB1C10293D','3AD1C2CE497C8FAD33E858CC727711636591B1138542D5FBA1A664D26486D11C','ACD471A2E456565FDA57BD1941CD0DCE2804F1F66451475041FBD5BC09C7D604')
    'SilverPalaceController.ini' = @('F908BA85919EAF6FD618C312C6CF09FED524DEA403BE451FD2041D7B52D2665F','894F8C92F1E9CF43D912D51D60AC4E43254F2D4106E115C3598924CAE6711A16')
}
$sourceHashes = @{}
$targetHashes = @{}
foreach ($name in $files) {
    $sourceHashes[$name] = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot $name) -Algorithm SHA256).Hash.ToUpperInvariant()
    $target = Join-Path $win64 $name
    if (Test-Path -LiteralPath $target -PathType Leaf) { $targetHashes[$name] = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToUpperInvariant() }
}
$unrecognized = @()
foreach ($name in $deployFiles) {
    if (-not $targetHashes.ContainsKey($name)) { continue }
    $hash = $targetHashes[$name]
    $isKnown = ($hash -eq $sourceHashes[$name]) -or ($knownLegacy.ContainsKey($name) -and $hash -in $knownLegacy[$name])
    if (-not $isKnown) { $unrecognized += $name }
}
if ($unrecognized.Count -gt 0 -and -not $Force) { throw ('Existing unrelated files detected: ' + ($unrecognized -join ', ') + '. Rerun with -Force to back up and replace.') }
$allCurrent = $true
foreach ($name in $deployFiles) { if (-not $targetHashes.ContainsKey($name) -or $targetHashes[$name] -ne $sourceHashes[$name]) { $allCurrent = $false } }
if ($allCurrent) { Set-Content -LiteralPath (Join-Path $PSScriptRoot 'InstallPath.ini') -Encoding Unicode -Value @('[Install]', ('GameIni=' + $iniTarget)); [pscustomobject]@{Status='AlreadyCurrent';GameWin64=$win64;PreservedExistingConfig=$preserveIni} | Format-List; return }
if (-not $NoElevate -and -not $WhatIfPreference) {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = New-Object Security.Principal.WindowsPrincipal($identity)
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        $args = @('-NoLogo','-NoProfile','-ExecutionPolicy','Bypass','-File',([char]34+$PSCommandPath+[char]34),'-GameRoot',([char]34+$GameRoot+[char]34),'-NoElevate')
        if ($Force) { $args += '-Force' }
        $child = Start-Process -FilePath 'powershell.exe' -Verb RunAs -ArgumentList ($args -join ' ') -Wait -PassThru
        exit $child.ExitCode
    }
}
if (-not $PSCmdlet.ShouldProcess($win64,'Install Silver Palace controller mod')) { return }
$stage = Join-Path $win64 ('.SilverPalaceController.install-' + [guid]::NewGuid().ToString('N'))
$rollback = Join-Path $stage 'rollback'
$installed = @()
$suffix = '.silverpalace.orig'
try {
    New-Item -ItemType Directory -Path $stage -ErrorAction Stop | Out-Null
    New-Item -ItemType Directory -Path $rollback -ErrorAction Stop | Out-Null
    foreach ($name in $deployFiles) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination (Join-Path $stage $name) }
    foreach ($name in $deployFiles) {
        $target = Join-Path $win64 $name
        if (Test-Path -LiteralPath $target -PathType Leaf) {
            Copy-Item -LiteralPath $target -Destination (Join-Path $rollback $name)
            $backup = $target + $suffix
            $known = $knownLegacy.ContainsKey($name) -and $targetHashes[$name] -in $knownLegacy[$name]
            if (-not (Test-Path -LiteralPath $backup) -and $targetHashes[$name] -ne $sourceHashes[$name] -and -not $known) { Copy-Item -LiteralPath $target -Destination $backup }
            if ($name -eq 'xinput1_4.dll' -and $known -and -not (Test-Path -LiteralPath $backup)) { Copy-Item -LiteralPath (Join-Path $env:windir 'System32\xinput1_4.dll') -Destination $backup }
        }
    }
    foreach ($name in $deployFiles) { Move-Item -LiteralPath (Join-Path $stage $name) -Destination (Join-Path $win64 $name) -Force; $installed += $name }
    $results = foreach ($name in $deployFiles) {
        $target = Join-Path $win64 $name
        $actual = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToUpperInvariant()
        if ($actual -ne $sourceHashes[$name]) { throw "Post-install hash mismatch: $name" }
        [pscustomobject]@{File=$name;SHA256=$actual;Verified=$true}
    }
    $results | Format-Table -AutoSize
    # Record the installed INI location so the package copy of the config tool edits the game's INI.
    Set-Content -LiteralPath (Join-Path $PSScriptRoot 'InstallPath.ini') -Encoding Unicode -Value @('[Install]', ('GameIni=' + $iniTarget))
    [pscustomobject]@{Status='OK';GameWin64=$win64;PreservedExistingConfig=$preserveIni;Backups=(($deployFiles | Where-Object { Test-Path -LiteralPath ((Join-Path $win64 $_)+$suffix) }) -join ', ')} | Format-List
} catch {
    foreach ($name in $deployFiles) {
        $target = Join-Path $win64 $name
        $old = Join-Path $rollback $name
        if (Test-Path -LiteralPath $old) { Copy-Item -LiteralPath $old -Destination $target -Force }
        elseif ($installed -contains $name) { Remove-Item -LiteralPath $target -Force -ErrorAction SilentlyContinue }
    }
    throw
} finally { if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue } }
