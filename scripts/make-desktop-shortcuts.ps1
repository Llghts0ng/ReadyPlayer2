# Puts Desktop shortcuts to the test launchers, numbered in the order to start them.
# Nothing is moved or changed; delete the shortcuts any time. Run again after moving the repository.
$repo = Split-Path -Parent $PSScriptRoot
$desktop = [Environment]::GetFolderPath('Desktop')
$shell = New-Object -ComObject WScript.Shell
$links = @(
    @{ Name = 'RP2 1 - Hub';            Target = "$repo\scripts\start-hub.cmd";            Icon = "$env:SystemRoot\System32\shell32.dll,18" },
    @{ Name = 'RP2 2 - Minecraft test'; Target = "$repo\adapters\minecraft\run-test-client.cmd"; Icon = "$env:SystemRoot\System32\shell32.dll,41" },
    @{ Name = 'RP2 3 - Skyrim test';    Target = "$repo\scripts\start-skyrim-test.cmd";    Icon = 'C:\Games\Skyrim RP2\SkyrimSE.exe,0' },
    @{ Name = 'RP2 3T - Skyrim Together test'; Target = "$repo\scripts\start-skyrim-test.cmd"; Arguments = 'together'; Icon = 'C:\Games\Skyrim RP2\Data\SkyrimTogetherReborn\SkyrimTogether.exe,0' }
)
foreach ($l in $links) {
    $s = $shell.CreateShortcut((Join-Path $desktop "$($l.Name).lnk"))
    $s.TargetPath = $l.Target
    if ($l.Arguments) { $s.Arguments = $l.Arguments }
    $s.WorkingDirectory = Split-Path -Parent $l.Target
    $s.IconLocation = $l.Icon
    $s.Save()
    "Made: $($l.Name)"
}
"On the Desktop: $desktop"
