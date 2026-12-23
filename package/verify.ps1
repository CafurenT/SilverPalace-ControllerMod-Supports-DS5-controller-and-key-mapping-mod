[CmdletBinding()]
param([string]$GameRoot = 'D:\SilverPalaceLauncherCN\Silver Palace\SilverPalace')
$ErrorActionPreference = 'Stop'
$package = $PSScriptRoot
$packageFiles = @('xinput1_4.dll','SilverPalaceController.ini','SilverPalaceControllerConfig.exe')
foreach ($name in $packageFiles) { if (-not (Test-Path -LiteralPath (Join-Path $package $name) -PathType Leaf)) { throw "包内缺少文件：$name" } }
$launchers = @('Install.bat','Repair.bat','Uninstall.bat','install.ps1','uninstall.ps1','select_game_root.ps1')
foreach ($name in $launchers) { if (-not (Test-Path -LiteralPath (Join-Path $package $name) -PathType Leaf)) { throw "包内缺少安装入口/脚本：$name" } }
$iniPath = Join-Path $package 'SilverPalaceController.ini'
$lines = Get-Content -LiteralPath $iniPath
$sections = @{}
$section = ''
foreach ($line in $lines) {
    if ($line -match '^\s*\[([^\]]+)\]\s*$') { $section = $Matches[1]; $sections[$section] = @{}; continue }
    if ($section -and $line -match '^\s*([^;#][^=]*)=(.*)$') { $sections[$section][$Matches[1].Trim()] = $Matches[2].Trim() }
}
$allowedXbox = @('A','B','X','Y','LB','RB','LT','RT','Back','Start','LS','RS','DpadUp','DpadDown','DpadLeft','DpadRight','LeftStick','None')
$allowedDS5 = @('Cross','Circle','Square','Triangle','L1','R1','L2','R2','Share','Options','L3','R3','DpadUp','DpadDown','DpadLeft','DpadRight','LeftStick','None')
$actions = @('Map','Skill','Wheel','Menu','Absorb','Sprint','Mount','Execute','Jump','Interact','Camera','Partner1','Partner2','Partner3','Partner4','LeftStick')
foreach ($name in @('XboxPreset1','XboxPreset2','DS5Preset1','DS5Preset2')) {
    if (-not $sections.ContainsKey($name)) { throw "缺少 [$name]" }
    foreach ($key in $actions) {
        if (-not $sections[$name].ContainsKey($key)) { throw "[$name] 缺少动作 $key" }
        $allowed = if ($name -like 'DS5*') { $allowedDS5 } else { $allowedXbox }
        if ($sections[$name][$key] -notin $allowed) { throw "[$name] $key 使用了无效键值：$($sections[$name][$key])" }
    }
}
foreach ($name in @('XboxAxes','DS5Axes')) { if (-not $sections.ContainsKey($name)) { throw "缺少 [$name]" } }
if (-not $sections.ContainsKey('Selection') -or $sections['Selection']['XboxPreset'] -notin @('1','2') -or $sections['Selection']['DS5Preset'] -notin @('1','2')) { throw 'Selection 中 XboxPreset / DS5Preset 必须为 1 或 2' }
$win64 = Join-Path $GameRoot 'Binaries\Win64'
$installed = Test-Path -LiteralPath $win64 -PathType Container
$knownInstalledHashes = @{ 'xinput1_4.dll'=@('2449F0E56C360287500E11466DCADB532A7A46970E14911A9883E772238F7B79','1AFF21F27D336560370A33715DB711DAC2CE3A71B47FF668C8918797AF0FE111','B828C046917AAD50FBF522AAA96221F5F0EFBF06DAFAC8AABD33F7E4E7F0B6B7','E69646D917B047667E6A785685779D743D44B079D4F8D5C9A011867112BBD1E7','F93F60F7A09D47654901FEE55223AA7B1EBE4143E58AE300DEEAB611AB524B2F'); 'SilverPalaceControllerConfig.exe'=@('3A272BEE4DD75F3A2A96CFAB1834A60033EEE26218C7255F0E2996DB1C10293D','3AD1C2CE497C8FAD33E858CC727711636591B1138542D5FBA1A664D26486D11C','ACD471A2E456565FDA57BD1941CD0DCE2804F1F66451475041FBD5BC09C7D604') }
$rows = foreach ($name in $packageFiles) {
    $f = Join-Path $package $name; $dst = Join-Path $win64 $name
    $pkgHash = (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.ToUpperInvariant()
    $hasInstalled = $installed -and (Test-Path -LiteralPath $dst -PathType Leaf)
    $installedHash = if ($hasInstalled) { (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash.ToUpperInvariant() } else { $null }
    $same = $hasInstalled -and $installedHash -eq $pkgHash
    $known = $knownInstalledHashes.ContainsKey($name) -and $installedHash -in $knownInstalledHashes[$name]
    $compatible = $hasInstalled -and (($name -eq 'SilverPalaceController.ini') -or $same -or $known)
    [pscustomobject]@{Name=$name;PackageLength=(Get-Item -LiteralPath $f).Length;PackageSHA256=$pkgHash;Installed=$hasInstalled;InstalledSHA256=$installedHash;InstalledMatchesPackage=$same;InstalledCompatible=$compatible}
}
$rows | Format-List Name,PackageLength,PackageSHA256,Installed,InstalledSHA256,InstalledMatchesPackage,InstalledCompatible
$compatibleCount = @($rows | Where-Object InstalledCompatible).Count
$sameCount = @($rows | Where-Object InstalledMatchesPackage).Count
$status = if (-not $installed) { 'GAME_NOT_FOUND' } elseif ($compatibleCount -eq $packageFiles.Count) { 'OK' } else { 'NEEDS_REPAIR' }
[pscustomobject]@{PackageRoot=$package;PresetSections='4/4 OK';ActionsPerPreset='16/16 OK';GameWin64=$win64;GameWin64Exists=$installed;PackageStatus='OK';InstalledFilesMatching="$sameCount/$($packageFiles.Count)";InstalledFilesCompatible="$compatibleCount/$($packageFiles.Count)";InstallStatus=$status} | Format-List
