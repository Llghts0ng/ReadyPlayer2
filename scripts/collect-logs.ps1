# Collects what matters from the last test session's logs, short enough to read in full (for Claude Code after the
# owner tests). Both logs are rewritten each time their game starts, so each holds one session.
#  - Skyrim: the plugin's own log (every line is ours).
#  - Minecraft (test client): only Ready Player-2's lines, chat lines, and warnings or errors that mention our code.
# Runs of lines that differ only in their numbers (the "in 10 s ..." reports) are folded: the first and last are shown
# with the count in between. Usage: scripts\collect-logs.ps1 [-Game skyrim|minecraft|both] [-MaxLines 300]
param(
    [ValidateSet('skyrim', 'minecraft', 'both')] [string]$Game = 'both',
    [int]$MaxLines = 300
)
$repo = Split-Path $PSScriptRoot -Parent
$skyrimLog = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Skyrim Special Edition\SKSE\ReadyPlayer2.log'
$minecraftLog = Join-Path $repo 'adapters\minecraft\run\logs\latest.log'

function Fold([string[]]$lines) {
    # Same text once digits are ignored (and the time stamp removed) = the same kind of line.
    $out = New-Object System.Collections.Generic.List[string]
    $i = 0
    while ($i -lt $lines.Count) {
        $key = ($lines[$i] -replace '^\[[^\]]*\]\s*(\[[^\]]*\]\s*)*', '') -replace '\d+(\.\d+)?', '#'
        $j = $i + 1
        while ($j -lt $lines.Count -and ((($lines[$j] -replace '^\[[^\]]*\]\s*(\[[^\]]*\]\s*)*', '') -replace '\d+(\.\d+)?', '#') -eq $key)) { $j++ }
        $run = $j - $i
        $out.Add($lines[$i])
        if ($run -gt 2) { $out.Add("    ... $($run - 2) more like this ...") }
        if ($run -ge 2) { $out.Add($lines[$j - 1]) }
        $i = $j
    }
    return $out
}

function Show([string]$title, [string]$path, [scriptblock]$keep) {
    if (-not (Test-Path $path)) { Write-Output "== $title`: no log at $path"; return }
    $item = Get-Item $path
    Write-Output "== $title`: $path (written $($item.LastWriteTime.ToString('yyyy-MM-dd HH:mm')))"
    $lines = @(Get-Content $path | Where-Object $keep)
    $folded = @(Fold $lines)
    if ($folded.Count -gt $MaxLines) {
        Write-Output "   ($($folded.Count) lines after folding; showing the first $([int]($MaxLines / 2)) and the last $([int]($MaxLines / 2)))"
        $folded = @($folded[0..([int]($MaxLines / 2) - 1)]) + @('    ... cut ...') + @($folded[($folded.Count - [int]($MaxLines / 2))..($folded.Count - 1)])
    }
    $folded | ForEach-Object { Write-Output $_ }
    Write-Output ''
}

if ($Game -in 'skyrim', 'both') {
    Show 'Skyrim plugin' $skyrimLog { $true }
}
if ($Game -in 'minecraft', 'both') {
    Show 'Minecraft test client' $minecraftLog {
        ($_ -match '\(readyplayer2|ReadyPlayer2/|\[CHAT\]|readyplayer2\.') -or
        (($_ -match '/(WARN|ERROR)\]') -and ($_ -match 'readyplayer2|ReadyPlayer2|Mixin|mixin'))
    }
}
