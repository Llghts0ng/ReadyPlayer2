# Puts Desktop shortcuts to the launcher and the test games. Nothing else is moved or changed; delete the shortcuts any
# time. Run again after moving the repository.
# "Ready Player-2" opens the launcher (it runs the hub, and its Play starts the games). RP2 2, RP2 3 and RP2 3T still
# start one game by hand; they connect to the launcher's hub. The old "RP2 1 - Hub" is removed: the hub is in the launcher.
$repo = Split-Path -Parent $PSScriptRoot
$desktop = [Environment]::GetFolderPath('Desktop')
$shell = New-Object -ComObject WScript.Shell
$links = @(
    @{ Name = 'Ready Player-2';         Target = "$repo\scripts\start-launcher.cmd";       Icon = "$repo\hub\ReadyPlayer2.Hub\Assets\portal.ico,0"; Minimized = $true },
    @{ Name = 'RP2 2 - Minecraft test'; Target = "$repo\adapters\minecraft\run-test-client.cmd"; Icon = "$env:SystemRoot\System32\shell32.dll,41" },
    @{ Name = 'RP2 3 - Skyrim test';    Target = "$repo\scripts\start-skyrim-test.cmd";    Icon = 'C:\Games\Skyrim RP2\SkyrimSE.exe,0' },
    @{ Name = 'RP2 3T - Skyrim Together test'; Target = "$repo\scripts\start-skyrim-test.cmd"; Arguments = 'together'; Icon = 'C:\Games\Skyrim RP2\Data\SkyrimTogetherReborn\SkyrimTogether.exe,0' }
)
foreach ($l in $links) {
    $s = $shell.CreateShortcut((Join-Path $desktop "$($l.Name).lnk"))
    $s.TargetPath = $l.Target
    if ($l.Arguments) { $s.Arguments = $l.Arguments }
    if ($l.Minimized) { $s.WindowStyle = 7 }  # the build window starts minimized; only the launcher shows
    $s.WorkingDirectory = Split-Path -Parent $l.Target
    $s.IconLocation = $l.Icon
    $s.Save()
    "Made: $($l.Name)"
}
$old = Join-Path $desktop 'RP2 1 - Hub.lnk'
if (Test-Path $old) { Remove-Item $old; "Removed: RP2 1 - Hub (the hub now runs inside the launcher)" }
"On the Desktop: $desktop"
