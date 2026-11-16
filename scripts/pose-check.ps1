# Checks Minecraft's pose sender maths against the importer's steve.glb, without starting Minecraft (see
# pose-check\PoseCheck.java). Uses the newest Minecraft game file in the launcher install, its libraries, and the jgltf and
# Jackson jars from the Gradle cache (build the Minecraft mod once first). Usage: scripts\pose-check.ps1
$repo = Split-Path $PSScriptRoot -Parent
$mc = "$env:APPDATA\.minecraft"
$jar = Get-ChildItem "$mc\versions" -Recurse -Filter *.jar | Sort-Object LastWriteTime -Descending | Select-Object -First 1
$v = Get-Content ([IO.Path]::ChangeExtension($jar.FullName, '.json')) -Raw | ConvertFrom-Json
$libs = foreach ($l in $v.libraries) {
    if ($l.rules) { $ok = $false; foreach ($r in $l.rules) { if (-not $r.os -or $r.os.name -eq 'windows') { $ok = ($r.action -eq 'allow') } }; if (-not $ok) { continue } }
    if ($l.downloads.artifact) { "$mc\libraries\" + ($l.downloads.artifact.path -replace '/', '\') }
}
$gl = Get-ChildItem "$env:USERPROFILE\.gradle\caches\modules-2" -Recurse -Include "jgltf-*-2.0.4.jar","jackson-*-2.13.4*.jar" | Where-Object { $_.Name -notmatch 'sources' } | ForEach-Object FullName
$cp = (@($jar.FullName) + $libs + $gl) -join ';'
$java = Get-ChildItem "$repo\Tools" -Recurse -Filter java.exe | Select-Object -First 1
Write-Host "Minecraft $($jar.BaseName)"
$work = Join-Path $env:TEMP "rp2-pose-check"; New-Item -ItemType Directory -Force $work | Out-Null
Push-Location $work  # Minecraft's logger writes a logs folder where it runs
& $java.FullName -cp $cp "$PSScriptRoot\pose-check\PoseCheck.java" "$repo\cache\minecraft\avatar\steve.glb" 2>&1 | Where-Object { "$_" -notmatch 'WARNING|Unsafe' }
Pop-Location
