# Builds every part and runs every automatic check, with PASS or FAIL per item (owner's request, November 16, 2026:
# checks that run every time, not only when remembered). Claude Code runs this after changes, before asking the owner
# to test. Usage: scripts\check-all.ps1 [-GameTest] [-NoSkyrim]
#   -GameTest  also runs the automated Minecraft client game test (opens a Minecraft window for about a minute) and
#              lists its screenshots (adapters\minecraft\build\run\clientGameTest\screenshots)
#   -NoSkyrim  skips building the Skyrim plugin
# Refuses to run while a test game is open (a build swaps files the running game uses).
param([switch]$GameTest, [switch]$NoSkyrim)
$ErrorActionPreference = 'Continue'
$repo = Split-Path $PSScriptRoot -Parent
$results = New-Object System.Collections.Generic.List[string]
function Result([string]$name, [bool]$ok, [string]$detail) {
    $line = "{0}  {1}{2}" -f ($(if ($ok) { 'PASS' } else { 'FAIL' })), $name, $(if ($detail) { ": $detail" } else { '' })
    $results.Add($line); Write-Host $line
}

$running = Get-CimInstance Win32_Process -Filter "Name='java.exe' OR Name='SkyrimSE.exe'" | Where-Object { $_.Name -eq 'SkyrimSE.exe' -or $_.CommandLine -match 'KnotClient' }
if ($running) { Write-Host "A test game is running (Minecraft test client or Skyrim). Close it first, then run this again."; exit 1 }

# 1. Importer: build, sample the Dragonborn (every mesh's bind check must be 0) and Steve.
$importer = Join-Path $repo 'importer\ReadyPlayer2.Importer'
Push-Location $importer
$build = dotnet build -c Release 2>&1 | Out-String
Result 'importer builds' ($build -match 'Build succeeded') ''
$body = dotnet run -c Release --no-build -- --only body 2>&1 | Out-String
$checks = [regex]::Matches($body, 'bind check ([0-9.]+) units') | ForEach-Object { [double]$_.Groups[1].Value }
Result 'Dragonborn body sampled, bind self-check 0 for every mesh' ($checks.Count -gt 0 -and ($checks | Where-Object { $_ -gt 0.01 }).Count -eq 0 -and $body -match 'Body: wrote') "$($checks.Count) meshes"
$steve = dotnet run -c Release --no-build -- --only steve 2>&1 | Out-String
Result 'Steve sampled from the Minecraft install' ($steve -match 'Steve: wrote') (($steve -split "`n" | Select-String 'entity models from').Line)
Pop-Location

# 2. Both avatar files are valid glTF (pictures in %TEMP%\rp2-check).
$pictures = Join-Path $env:TEMP 'rp2-check'; New-Item -ItemType Directory -Force $pictures | Out-Null
foreach ($f in @('cache\skyrim\avatar\dragonborn.glb', 'cache\minecraft\avatar\steve.glb')) {
    $out = & dotnet run --project "$PSScriptRoot\gltf-check" -c Release -- (Join-Path $repo $f) (Join-Path $pictures ((Split-Path $f -Leaf) + '.png')) 2>&1 | Out-String
    Result "$f is valid glTF" ($out -match 'valid glTF') (($out -split "`n" | Select-String 'bounds').Line)
}

# 3. Minecraft's pose sender maths equals the importer's Steve (0 difference).
$pose = & "$PSScriptRoot\pose-check.ps1" 2>&1 | Out-String
Result "Steve's pose sender matches steve.glb" ($pose -match 'worst position difference 0\.0000\d* blocks, worst turn difference 0\.0') (($pose -split "`n" | Select-String 'bones:').Line)

# 4. Minecraft mod builds (and its game test, when asked).
$env:JAVA_HOME = (Get-ChildItem (Join-Path $repo 'Tools') -Directory -Filter 'jdk-*' | Select-Object -First 1).FullName
Push-Location (Join-Path $repo 'adapters\minecraft')
$mc = .\gradlew.bat build -q 2>&1 | Out-String
Result 'Minecraft mod builds' ($LASTEXITCODE -eq 0) ''
if ($GameTest) {
    $shots = Join-Path $repo 'adapters\minecraft\build\run\clientGameTest\screenshots'
    if (Test-Path $shots) { Get-ChildItem $shots -Filter '*rp2-*' | Remove-Item -Force }
    $gt = .\gradlew.bat runClientGameTest 2>&1 | Out-String
    $taken = @(Get-ChildItem $shots -Filter '*rp2-*.png' -ErrorAction SilentlyContinue)
    Result 'Minecraft game test ran and took its screenshots' ($LASTEXITCODE -eq 0 -and $taken.Count -ge 6) "$($taken.Count) screenshots in $shots"
    # Step 5d-7a: terrain for the Dragonborn (merged boxes hold exactly the full blocks; a slab and a fence keep their shapes).
    $terrain = ($gt -split "`n" | Select-String 'Terrain check:' | Select-Object -First 1).Line
    Result 'Terrain boxes: merge check, partial blocks and water' ($terrain -match 'merge differences 0\).*slab box found; fence box found.*test pool found') "$terrain".Trim()
    # Step 5d-5b: the game test dresses Steve and the live exporter writes his appearance file; it must be valid glTF.
    $live = Get-ChildItem (Join-Path $repo 'cache\minecraft\avatar\live') -Filter '*.glb' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($live) {
        $out = & dotnet run --project "$PSScriptRoot\gltf-check" -c Release -- $live.FullName (Join-Path $pictures 'steve-live.png') 2>&1 | Out-String
        Result "Minecraft's live export ($($live.Name)) is valid glTF" ($out -match 'valid glTF' -and $live.LastWriteTime -gt (Get-Date).AddMinutes(-15)) (($out -split "`n" | Select-String 'valid glTF').Line)
    } else {
        Result "Minecraft's live export is valid glTF" $false 'no file in cache\minecraft\avatar\live'
    }
}
Pop-Location

# 5. Skyrim plugin builds.
if (-not $NoSkyrim) {
    $sk = cmd /c (Join-Path $repo 'adapters\skyrim\build.cmd') 2>&1 | Out-String
    Result 'Skyrim plugin builds' ($sk -match 'Built build') (($sk -split "`n" | Select-String 'error C|error LNK|FAILED' | Select-Object -First 3) -join ' | ')
    # Step 5d-6a: the plugin's appearance-file writer (DDS to PNG, skinned .glb) checked without the game.
    $gw = cmd /c (Join-Path $PSScriptRoot 'glb-writer-check.cmd') (Join-Path $pictures 'glb-writer-check') 2>&1 | Out-String
    Result "Skyrim exporter's file writer (offline)" ($gw -match 'OK: wrote' -and $gw -match 'valid glTF: meshes 1, skins 1, joints 2, images 1') (($gw -split "`n" | Select-String 'DDS \(|FAIL' | Select-Object -First 2).Line -join ' | ')
}

Write-Host ''
Write-Host 'Summary:'
$results | ForEach-Object { Write-Host "  $_" }
if ($results | Where-Object { $_ -like 'FAIL*' }) { exit 1 } else { exit 0 }
