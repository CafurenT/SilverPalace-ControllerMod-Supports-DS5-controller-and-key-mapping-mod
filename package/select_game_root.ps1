function Resolve-SilverPalaceRoot {
    param([string]$ExplicitRoot = '')
    $candidates = @()
    if ($ExplicitRoot) { $candidates += $ExplicitRoot }
    else {
        $candidates += @('D:\SilverPalaceLauncherCN\Silver Palace\SilverPalace',
            (Join-Path $env:ProgramFiles 'SilverPalaceLauncherCN\Silver Palace\SilverPalace'),
            (Join-Path ${env:ProgramFiles(x86)} 'SilverPalaceLauncherCN\Silver Palace\SilverPalace'),
            (Join-Path $env:LOCALAPPDATA 'Programs\SilverPalaceLauncherCN\Silver Palace\SilverPalace'))
    }
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath (Join-Path $candidate 'Binaries\Win64') -PathType Container)) {
            return [IO.Path]::GetFullPath($candidate)
        }
    }
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Title = 'Select SilverPalaceClient-Win64-Shipping.exe'
    $dialog.Filter = 'SilverPalace game executable|SilverPalaceClient-Win64-Shipping.exe|All executables|*.exe'
    $dialog.CheckFileExists = $true
    $dialog.Multiselect = $false
    $dialog.FileName = 'SilverPalaceClient-Win64-Shipping.exe'
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { throw 'No game executable selected; operation cancelled.' }
    $exe = Get-Item -LiteralPath $dialog.FileName
    if ($exe.Name -ine 'SilverPalaceClient-Win64-Shipping.exe') { throw 'Selected file is not SilverPalaceClient-Win64-Shipping.exe.' }
    $bin = $exe.Directory.FullName
    if ((Split-Path -Leaf $bin) -ine 'Win64' -or (Split-Path -Leaf (Split-Path -Parent $bin)) -ine 'Binaries') { throw 'Game executable must be inside Binaries\Win64.' }
    return [IO.Directory]::GetParent([IO.Directory]::GetParent($bin).FullName).FullName
}
