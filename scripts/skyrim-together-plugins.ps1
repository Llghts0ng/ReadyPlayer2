# Turns Skyrim Together Reborn's two plugins on or off in Skyrim's plugin list (third_party/skyrim-together.md).
# Off for our normal tests: with them on, Skyrim started any way other than SkyrimTogether.exe shows a
# "Skyrim Together is not running!" box. On for Skyrim Together sessions (start-skyrim-test.cmd together).
# The list (%LOCALAPPDATA%\Skyrim Special Edition\Plugins.txt) is shared with the owner's Steam install, where these
# files do not exist; Skyrim ignores lines for missing files there.
# Usage: scripts\skyrim-together-plugins.ps1 -State on|off
param([Parameter(Mandatory)] [ValidateSet('on', 'off')] [string]$State)
$list = Join-Path $env:LOCALAPPDATA 'Skyrim Special Edition\Plugins.txt'
$ours = @('SkyrimTogether.esp', 'SkyrimTogetherQuestPatches.esp')
$lines = @(Get-Content $list | Where-Object { $ours -notcontains ($_.TrimStart('*').Trim()) })
if ($State -eq 'on') { $lines += $ours | ForEach-Object { "*$_" } }
[IO.File]::WriteAllLines($list, [string[]]$lines)
Write-Output "Skyrim Together plugins $State"
