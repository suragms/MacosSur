param([switch]$Launch)

$ErrorActionPreference = 'Stop'
$candidatePaths = @(
    (Join-Path $PSScriptRoot 'MacosSur.exe'),
    (Join-Path $PSScriptRoot 'bin\MacosSur.exe')
)
$sourceExe = $candidatePaths | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $sourceExe) {
    throw 'MacosSur.exe was not found beside this script or in the bin folder. Download the release EXE or build the project first.'
}

$installDir = Join-Path $env:LOCALAPPDATA 'Programs\MacosSur'
New-Item -ItemType Directory -Path $installDir -Force | Out-Null
$installedExe = Join-Path $installDir 'MacosSur.exe'
Copy-Item -LiteralPath $sourceExe -Destination $installedExe -Force
foreach ($name in @('uninstall.ps1', 'uninstall.cmd')) {
    $sourceHelper = Join-Path $PSScriptRoot $name
    if (Test-Path -LiteralPath $sourceHelper -PathType Leaf) {
        Copy-Item -LiteralPath $sourceHelper -Destination (Join-Path $installDir $name) -Force
    }
}

$startMenuDir = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\MacosSur'
New-Item -ItemType Directory -Path $startMenuDir -Force | Out-Null
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut((Join-Path $startMenuDir 'MacosSur.lnk'))
$shortcut.TargetPath = $installedExe
$shortcut.WorkingDirectory = $installDir
$shortcut.IconLocation = "$installedExe,0"
$shortcut.Description = 'MacosSur desktop shell'
$shortcut.Save()
if (Test-Path -LiteralPath (Join-Path $installDir 'uninstall.cmd') -PathType Leaf) {
    $uninstaller = $shell.CreateShortcut((Join-Path $startMenuDir 'Uninstall MacosSur.lnk'))
    $uninstaller.TargetPath = Join-Path $installDir 'uninstall.cmd'
    $uninstaller.WorkingDirectory = $installDir
    $uninstaller.Description = 'Remove MacosSur for this Windows user'
    $uninstaller.Save()
}

Write-Host "Installed MacosSur for this Windows user at $installDir"
Write-Host 'No administrator permission was required. Your preferences are kept in Local AppData when you uninstall.'
if ($Launch) { Start-Process -FilePath $installedExe }
