<#
  Phase 1b measurement (master design section 12): records RAM, CPU, and GPU use of Skyrim and
  Minecraft while they run, and appends a summary to docs/measurements/phase1b.csv.

  It waits a few seconds before starting, so you can click back into Skyrim (Skyrim pauses while
  another window has focus). It beeps when it starts and when it finishes. Read-only: it only reads
  Windows performance counters.

  Usage: powershell -ExecutionPolicy Bypass -File scripts\measure-games.ps1 -Label "Skyrim alone"
#>
param(
    [Parameter(Mandatory = $true)][string]$Label,
    [int]$Seconds = 60,
    [int]$DelaySeconds = 10,
    [int]$IntervalSeconds = 2
)

$ErrorActionPreference = 'Stop'
$cores = [Environment]::ProcessorCount

function Find-Games {
    $found = @{}
    $skyrim = Get-Process -Name SkyrimSE -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($skyrim) { $found['Skyrim'] = $skyrim.Id }
    # Minecraft runs inside Java; pick the game process, not Gradle or the launcher.
    $mc = Get-CimInstance Win32_Process -Filter "Name='java.exe' OR Name='javaw.exe'" |
        Where-Object { $_.CommandLine -match 'KnotClient|devlaunchinjector|net\.minecraft\.client\.main\.Main' -and $_.CommandLine -notmatch 'GradleDaemon|GradleWrapperMain' } |
        Select-Object -First 1
    if ($mc) { $found['Minecraft'] = [int]$mc.ProcessId }
    return $found
}

$games = Find-Games
if ($games.Count -eq 0) { Write-Host 'Neither Skyrim nor Minecraft is running.'; exit 1 }
Write-Host ("Found: " + (($games.GetEnumerator() | ForEach-Object { "$($_.Key) (process $($_.Value))" }) -join ', '))
Write-Host "Measuring '$Label' for $Seconds seconds, starting in $DelaySeconds seconds. Click back into the game you want in front now."
Start-Sleep -Seconds $DelaySeconds
[console]::beep(880, 300)

$samples = @{}
foreach ($name in $games.Keys) { $samples[$name] = New-Object System.Collections.Generic.List[object] }
$lastCpu = @{}
$lastTime = Get-Date
foreach ($name in $games.Keys) { $lastCpu[$name] = (Get-Process -Id $games[$name]).TotalProcessorTime }

$end = (Get-Date).AddSeconds($Seconds)
while ((Get-Date) -lt $end) {
    Start-Sleep -Seconds $IntervalSeconds
    $now = Get-Date
    $elapsed = ($now - $lastTime).TotalSeconds
    $lastTime = $now
    $gpu = @{}
    $vram = @{}
    try {
        foreach ($s in (Get-Counter '\GPU Engine(*engtype_3D)\Utilization Percentage' -ErrorAction Stop).CounterSamples) {
            if ($s.InstanceName -match 'pid_(\d+)_') { $gpu[[int]$Matches[1]] += $s.CookedValue }
        }
        foreach ($s in (Get-Counter '\GPU Process Memory(*)\Dedicated Usage' -ErrorAction Stop).CounterSamples) {
            if ($s.InstanceName -match 'pid_(\d+)_') { $vram[[int]$Matches[1]] += $s.CookedValue }
        }
    } catch { }
    foreach ($name in $games.Keys) {
        $processId = $games[$name]
        $p = Get-Process -Id $processId -ErrorAction SilentlyContinue
        if (-not $p) { continue }
        $cpu = ($p.TotalProcessorTime - $lastCpu[$name]).TotalSeconds / ($elapsed * $cores) * 100
        $lastCpu[$name] = $p.TotalProcessorTime
        $samples[$name].Add([pscustomobject]@{
            Cpu = $cpu
            RamMB = $p.WorkingSet64 / 1MB
            GpuPct = [double]($gpu[$processId])
            VramMB = [double]($vram[$processId]) / 1MB
        })
    }
}
[console]::beep(660, 300)

$outDir = Join-Path $PSScriptRoot '..\docs\measurements'
New-Item -ItemType Directory -Force $outDir | Out-Null
$csv = Join-Path $outDir 'phase1b.csv'
$rows = foreach ($name in $samples.Keys) {
    $list = $samples[$name]
    if ($list.Count -eq 0) { continue }
    [pscustomobject]@{
        Date = (Get-Date -Format 'yyyy-MM-dd HH:mm')
        Scenario = $Label
        Game = $name
        Samples = $list.Count
        CpuAvgPct = [math]::Round(($list | Measure-Object Cpu -Average).Average, 1)
        CpuMaxPct = [math]::Round(($list | Measure-Object Cpu -Maximum).Maximum, 1)
        RamAvgMB = [math]::Round(($list | Measure-Object RamMB -Average).Average)
        GpuAvgPct = [math]::Round(($list | Measure-Object GpuPct -Average).Average, 1)
        GpuMaxPct = [math]::Round(($list | Measure-Object GpuPct -Maximum).Maximum, 1)
        VramAvgMB = [math]::Round(($list | Measure-Object VramMB -Average).Average)
    }
}
$rows | Export-Csv -Path $csv -Append -NoTypeInformation -Encoding UTF8
$rows | Format-Table -AutoSize
Write-Host "Saved to docs\measurements\phase1b.csv. CPU is a share of all $cores logical cores."
