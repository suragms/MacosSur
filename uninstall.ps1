$ErrorActionPreference = 'Stop'

$programsDir = [IO.Path]::GetFullPath((Join-Path $env:LOCALAPPDATA 'Programs'))
$installDir = [IO.Path]::GetFullPath((Join-Path $programsDir 'MacosSur'))
$expectedDir = [IO.Path]::GetFullPath((Join-Path (Join-Path $env:LOCALAPPDATA 'Programs') 'MacosSur'))
if ($installDir -ine $expectedDir -or [IO.Path]::GetDirectoryName($installDir) -ine $programsDir) {
    throw 'The MacosSur install location did not match the expected per-user Programs folder.'
}

$startMenuShortcut = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\MacosSur\MacosSur.lnk'
$uninstallShortcut = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\MacosSur\Uninstall MacosSur.lnk'
Remove-Item -LiteralPath $startMenuShortcut -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $uninstallShortcut -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath (Split-Path -Parent $startMenuShortcut) -Force -ErrorAction SilentlyContinue

$runKey = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Microsoft\Windows\CurrentVersion\Run', $true)
if ($runKey) {
    $runKey.DeleteValue('MacosSur', $false)
    $runKey.Close()
}

if (Test-Path -LiteralPath $installDir -PathType Container) {
    $resolvedInstallDir = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $installDir).Path)
    if ($resolvedInstallDir -ine $expectedDir) { throw 'Refusing to remove an unexpected resolved path.' }
    $installedExe = Join-Path $expectedDir 'MacosSur.exe'
    Get-Process -Name MacosSur -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -ieq $installedExe } |
        Stop-Process -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $expectedDir -Recurse -Force
}

Write-Host 'MacosSur was removed for this Windows user. Your saved preferences were kept.'
