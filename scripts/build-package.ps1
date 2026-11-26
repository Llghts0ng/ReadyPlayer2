# Builds Ready Player-2's player package, ReadyPlayer2-Setup-<version>.exe (launcher step L6a; launcher plan, "L6 plan").
#
# Usage (from the project folder, in PowerShell):  scripts\build-package.ps1 [-NoInstaller]
# Output: Tools\package\ReadyPlayer2-Setup-<version>.exe; the gathered files in Tools\package\app (the install's layout,
# hub/ReadyPlayer2.Hub/Install.cs). Downloads are kept in Tools\package-downloads and checked against fixed SHA-256 sums.
# Nothing here is committed (Tools\ is ignored by Git).
#
# Needs: the .NET 10 SDK; Inno Setup 6 (winget install JRSoftware.InnoSetup --scope user); built parts: the Skyrim
# plugin (adapters\skyrim\build.cmd) and the Minecraft mod (gradlew build); the Skyrim test copy (named in
# importer\game-paths.local.json, skyrim_play_copy) holding our Skyrim Together build and Address Library; the Skyrim
# Together source in Tools\TiltedEvolution (for its licence). What may be shipped and why: third_party\*.md.
param([switch]$NoInstaller)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$out = Join-Path $repo 'Tools\package'
$stage = Join-Path $out 'app'
$downloads = Join-Path $repo 'Tools\package-downloads'

function Step($text) { Write-Output "== $text" }
function Fail($text) { throw "build-package: $text" }

# Files downloaded from their official releases (third_party\prism-launcher.md and the L6 findings in the launcher plan).
$fetch = @(
    @{ Name = 'prism'; File = 'PrismLauncher-Windows-MSVC-Portable-11.1.1.zip'
       Url = 'https://github.com/PrismLauncher/PrismLauncher/releases/download/11.1.1/PrismLauncher-Windows-MSVC-Portable-11.1.1.zip'
       Sha = 'ab35a770fb06d89d2ccc098079db5db329fb4e68f42b72babd8b095efde3d2d7' },
    @{ Name = 'depot'; File = 'DepotDownloader-windows-x64-3.4.0.zip'
       Url = 'https://github.com/SteamRE/DepotDownloader/releases/download/DepotDownloader_3.4.0/DepotDownloader-windows-x64.zip'
       Sha = '41c9e9f0df54b3ad02e67a11726756e5c73283bd7c2e1b04acfa5ae4c2ed3767' },
    @{ Name = 'ffmpeg'; File = 'ffmpeg-n9.0.2-982-g836df4e858-win64-lgpl-shared-9.0.zip'
       Url = 'https://github.com/BtbN/FFmpeg-Builds/releases/download/autobuild-2026-11-26-12-56/ffmpeg-n9.0.2-982-g836df4e858-win64-lgpl-shared-9.0.zip'
       Sha = 'f7ba27e7986a2d0835881e742a682dec17896f6dc2cdcf9e596f043d2763d894' }
)

# ---- versions ----
$hubProj = Get-Content (Join-Path $repo 'hub\ReadyPlayer2.Hub\ReadyPlayer2.Hub.csproj') -Raw
if ($hubProj -notmatch '<Version>([^<]+)</Version>') { Fail 'no <Version> in the launcher project' }
$version = $Matches[1]
$modVersion = ((Get-Content (Join-Path $repo 'adapters\minecraft\gradle.properties')) | Where-Object { $_ -like 'version=*' }) -replace '^version=', ''
$cmake = Get-Content (Join-Path $repo 'adapters\skyrim\CMakeLists.txt') -Raw
$pluginVersion = if ($cmake -match '(?m)^\s*VERSION\s+([0-9.]+)') { $Matches[1] } else { '?' }
$paths = Get-Content (Join-Path $repo 'importer\game-paths.local.json') -Raw | ConvertFrom-Json
$skyrimCopy = $paths.skyrim_play_copy
if (-not $skyrimCopy -or -not (Test-Path (Join-Path $skyrimCopy 'SkyrimSE.exe'))) { Fail 'the Skyrim test copy (skyrim_play_copy in importer\game-paths.local.json) was not found' }
Step "Ready Player-2 $version (plugin $pluginVersion, mod $modVersion)"

# ---- fresh stage ----
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage, $downloads | Out-Null
$licenses = New-Item -ItemType Directory -Force (Join-Path $stage 'licenses')

# ---- the launcher and the importer, self-contained (no .NET to install) ----
Step 'publishing the launcher'
dotnet publish (Join-Path $repo 'hub\ReadyPlayer2.Hub') -c Release -r win-x64 --self-contained true -o $stage -nologo -v quiet
if ($LASTEXITCODE -ne 0) { Fail 'the launcher did not publish' }
Step 'publishing the importer'
$importer = Join-Path $stage 'importer'
dotnet publish (Join-Path $repo 'importer\ReadyPlayer2.Importer') -c Release -r win-x64 --self-contained true -o $importer -nologo -v quiet
if ($LASTEXITCODE -ne 0) { Fail 'the importer did not publish' }
Copy-Item (Join-Path $repo 'importer\minecraft-models\ModelDump.java') $importer
# Debug symbols of the libraries (about 100 MB, mostly SkiaSharp's) are not needed by players.
Get-ChildItem $stage -Recurse -Filter '*.pdb' | Remove-Item

# ---- Skyrim: our plugin, Address Library, our Skyrim Together build (into the Skyrim copy's Data folder later) ----
Step 'gathering the Skyrim files'
$data = Join-Path $stage 'skyrim\Data'
$plugins = New-Item -ItemType Directory -Force (Join-Path $data 'SKSE\Plugins')
$plugin = Join-Path $repo 'adapters\skyrim\build\release\ReadyPlayer2.dll'
if (-not (Test-Path $plugin)) { Fail 'the Skyrim plugin is not built (adapters\skyrim\build.cmd)' }
Copy-Item $plugin $plugins
$copyData = Join-Path $skyrimCopy 'Data'
$addressLibrary = Get-ChildItem (Join-Path $copyData 'SKSE\Plugins') -Filter 'versionlib-1-6-1170-0*.bin'
if ($addressLibrary.Count -ne 2) { Fail "expected the two Address Library files for 1.6.1170 in $copyData\SKSE\Plugins" }
$addressLibrary | Copy-Item -Destination $plugins
# Skyrim Together: every file its archive added (third_party\skyrim-together-files.txt), as installed in the test copy,
# which holds our build of its launcher and menu (third_party\skyrim-together.md).
$strFiles = Get-Content (Join-Path $repo 'third_party\skyrim-together-files.txt') | Where-Object { $_.Trim() }
foreach ($f in $strFiles) {
    $from = Join-Path $copyData $f
    if (-not (Test-Path $from)) { Fail "Skyrim Together file missing from the test copy: $f" }
    $to = Join-Path $data $f
    New-Item -ItemType Directory -Force (Split-Path -Parent $to) | Out-Null
    Copy-Item $from $to
}
$strExe = Join-Path $data 'SkyrimTogetherReborn\SkyrimTogether.exe'
$nexusExe = Join-Path $copyData 'SkyrimTogetherReborn\SkyrimTogether.exe.nexus-1.8.4'
if ((Test-Path $nexusExe) -and ((Get-FileHash $strExe).Hash -eq (Get-FileHash $nexusExe).Hash)) { Fail 'the test copy has the original Skyrim Together launcher, not our build with --connect' }
$strLicense = Join-Path $repo 'Tools\TiltedEvolution\LICENSE'
if (-not (Test-Path $strLicense)) { Fail 'Skyrim Together source (Tools\TiltedEvolution) not found, for its licence' }
Copy-Item $strLicense (Join-Path $licenses 'SkyrimTogether-LICENSE.txt')

# ---- Minecraft: our mod ----
Step 'gathering the Minecraft mod'
$mod = Join-Path $repo "adapters\minecraft\build\libs\readyplayer2-minecraft-$modVersion.jar"
if (-not (Test-Path $mod)) { Fail "our mod $modVersion is not built (cd adapters\minecraft; .\gradlew build)" }
Copy-Item $mod (New-Item -ItemType Directory -Force (Join-Path $stage 'minecraft'))

# ---- downloaded tools ----
$got = @{}
foreach ($d in $fetch) {
    $file = Join-Path $downloads $d.File
    if (-not (Test-Path $file)) {
        Step "downloading $($d.File)"
        $ProgressPreference = 'SilentlyContinue'
        Invoke-WebRequest -Uri $d.Url -OutFile $file -UseBasicParsing -Headers @{ 'User-Agent' = 'ReadyPlayer2-build' }
    }
    $sha = (Get-FileHash $file -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($d.Sha -and $sha -ne $d.Sha) { Remove-Item $file; Fail "$($d.File) does not match its SHA-256 (got $sha); downloaded again next time" }
    if (-not $d.Sha) { Write-Output "   $($d.File) SHA-256 $sha (not pinned yet: write it into this script)" }
    $got[$d.Name] = $file
}
$tools = New-Item -ItemType Directory -Force (Join-Path $stage 'tools')
$unpack = Join-Path $out 'unpack'
if (Test-Path $unpack) { Remove-Item -Recurse -Force $unpack }

function Expand($zip, $name) {
    $to = Join-Path $unpack $name
    Expand-Archive -Path $zip -DestinationPath $to -Force
    # A zip holding a single folder: use what is inside it.
    $inside = @(Get-ChildItem $to)
    if ($inside.Count -eq 1 -and $inside[0].PSIsContainer) { return $inside[0].FullName }
    return $to
}

Step 'unpacking Prism Launcher'
$prismFrom = Expand $got['prism'] 'prism'
$prism = Join-Path $tools 'PrismLauncher'
Copy-Item $prismFrom $prism -Recurse
if (-not (Test-Path (Join-Path $prism 'prismlauncher.exe'))) { Fail 'prismlauncher.exe not found in the Prism zip' }
# Not portable: the launcher passes --dir %LOCALAPPDATA%\ReadyPlayer2\prism, so its data survives updates.
Remove-Item (Join-Path $prism 'portable.txt') -ErrorAction SilentlyContinue
$prismCopying = Get-ChildItem $prism -Recurse -Filter 'COPYING*' | Select-Object -First 1
if ($prismCopying) { Copy-Item $prismCopying.FullName (Join-Path $licenses 'PrismLauncher-COPYING.md') }
else { Write-Output '   Prism zip has no COPYING file: fetching it from its source (tag 11.1.1)'
       Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/PrismLauncher/PrismLauncher/11.1.1/COPYING.md' -OutFile (Join-Path $licenses 'PrismLauncher-COPYING.md') -UseBasicParsing }

Step 'unpacking DepotDownloader'
$depotFrom = Expand $got['depot'] 'depot'
Copy-Item $depotFrom (Join-Path $tools 'DepotDownloader') -Recurse
if (-not (Test-Path (Join-Path $tools 'DepotDownloader\DepotDownloader.exe'))) { Fail 'DepotDownloader.exe not found in its zip' }
$depotLicense = Join-Path $tools 'DepotDownloader\LICENSE'
if (-not (Test-Path $depotLicense) -or (Get-Content $depotLicense -Raw) -notmatch 'GNU GENERAL PUBLIC LICENSE') { Fail 'DepotDownloader''s zip has no GPL licence file' }
Copy-Item $depotLicense (Join-Path $licenses 'DepotDownloader-LICENSE.txt')

Step 'unpacking FFmpeg'
$ffFrom = Expand $got['ffmpeg'] 'ffmpeg'
$ffBin = New-Item -ItemType Directory -Force (Join-Path $tools 'ffmpeg\bin')
Copy-Item (Join-Path $ffFrom 'bin\ffmpeg.exe') $ffBin
Get-ChildItem (Join-Path $ffFrom 'bin') -Filter '*.dll' | Copy-Item -Destination $ffBin
Copy-Item (Join-Path $ffFrom 'LICENSE.txt') (Join-Path $licenses 'FFmpeg-LICENSE.txt')
$encoders = & (Join-Path $ffBin 'ffmpeg.exe') -hide_banner -encoders 2>&1 | Out-String
if ($encoders -notmatch 'libvorbis') { Fail 'this FFmpeg build has no libvorbis encoder (the importer needs it)' }
Remove-Item -Recurse -Force $unpack

# ---- licences and credits ----
Copy-Item (Join-Path $repo 'LICENSE') (Join-Path $licenses 'ReadyPlayer2-LICENSE.txt')
Copy-Item (Join-Path $repo 'hub\ReadyPlayer2.Hub\Assets\Fonts\OFL.txt') (Join-Path $licenses 'PressStart2P-OFL.txt')
Copy-Item (Join-Path $repo 'hub\installer\CREDITS.txt') $stage

# ---- package.json: what is inside (Install.cs reads "version") ----
$package = [ordered]@{
    version = $version
    built = (Get-Date).ToString('yyyy-MM-dd HH:mm')
    commit = (git -C $repo rev-parse --short HEAD)
    skyrim_plugin = $pluginVersion
    minecraft_mod = $modVersion
    skyrim_together = '1.8.4 with Ready Player-2 --connect'
    address_library = '1.6.1170 (All in One 13)'
    prism_launcher = '11.1.1'
    depotdownloader = '3.4.0'
    ffmpeg = '9.0 LGPL (BtbN)'
}
$package | ConvertTo-Json | Set-Content -Encoding utf8 (Join-Path $stage 'package.json')
$size = (Get-ChildItem $stage -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Step ("gathered {0:N0} MB in {1}" -f $size, $stage)

if ($NoInstaller) { return }
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { Fail 'Inno Setup 6 not found (winget install JRSoftware.InnoSetup --scope user)' }
Step 'building the installer (Inno Setup; a few minutes)'
& $iscc /Q "/DAppVersion=$version" "/DStage=$stage" "/DOutDir=$out" (Join-Path $repo 'hub\installer\ReadyPlayer2.iss')
if ($LASTEXITCODE -ne 0) { Fail 'Inno Setup failed' }
$setup = Join-Path $out "ReadyPlayer2-Setup-$version.exe"
Step ("done: {0} ({1:N0} MB)" -f $setup, ((Get-Item $setup).Length / 1MB))
