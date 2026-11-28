# Publishes the player package as a GitHub release, so installed launchers can update themselves (Settings, CHECK FOR
# UPDATES; hub/ReadyPlayer2.Hub/Updater.cs). Owner's request, November 28, 2026.
#
# Usage (from the project folder, in PowerShell):  scripts\publish-release.ps1 [-NoBuild] [-Notes "what changed"]
# 1. Builds the package (scripts\build-package.ps1) unless -NoBuild.
# 2. Tags the commit it was built from as v<version> and pushes the tag.
# 3. Creates the GitHub release v<version> with ReadyPlayer2-Setup-<version>.exe attached (GitHub records its SHA-256,
#    which the updater checks).
# Needs the GitHub CLI (winget install GitHub.cli --scope user), signed in once with "gh auth login". Every release
# needs a new launcher version (<Version> in hub\ReadyPlayer2.Hub\ReadyPlayer2.Hub.csproj): launchers update only to a
# higher one.
param([switch]$NoBuild, [string]$Notes = "")
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$repository = 'Llghts0ng/ReadyPlayer2'
function Fail($text) { throw "publish-release: $text" }

$found = Get-Command gh -ErrorAction SilentlyContinue
$gh = if ($found) { $found.Source } else { $null }
if (-not $gh) {
    $gh = @("$env:LOCALAPPDATA\Microsoft\WinGet\Packages\GitHub.cli_Microsoft.Winget.Source_8wekyb3d8bbwe\bin\gh.exe",
            "$env:LOCALAPPDATA\Programs\GitHub CLI\gh.exe", "$env:ProgramFiles\GitHub CLI\gh.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $gh) { Fail 'the GitHub CLI is not installed (winget install GitHub.cli --scope user)' }
$ErrorActionPreference = 'Continue'  # Windows PowerShell 5.1 turns a program's error-stream text into a stop
& $gh auth status *> $null
$ErrorActionPreference = 'Stop'
if ($LASTEXITCODE -ne 0) { Fail 'the GitHub CLI is not signed in: run "gh auth login" once (GitHub.com, HTTPS, log in with a web browser)' }

# Releases come from committed work only, so the tag says exactly what is inside.
git -C $repo diff --quiet HEAD -- hub importer adapters scripts third_party
if ($LASTEXITCODE -ne 0) { Fail 'there are uncommitted changes in the code: commit them first' }

if (-not $NoBuild) { & (Join-Path $PSScriptRoot 'build-package.ps1') }
$package = Get-Content (Join-Path $repo 'Tools\package\app\package.json') -Raw | ConvertFrom-Json
# From here on each program's exit code is checked; git and gh write progress to their error stream, which Windows
# PowerShell 5.1 would otherwise treat as a stop.
$ErrorActionPreference = 'Continue'
$version = $package.version
$commit = $package.commit
$setup = Join-Path $repo "Tools\package\ReadyPlayer2-Setup-$version.exe"
if (-not (Test-Path $setup)) { Fail "$setup is missing (build the package first)" }
$tag = "v$version"

& $gh release view $tag --repo $repository *> $null
if ($LASTEXITCODE -eq 0) { Fail "release $tag already exists: raise <Version> in hub\ReadyPlayer2.Hub\ReadyPlayer2.Hub.csproj, commit, and publish again" }

$full = (git -C $repo rev-parse $commit).Trim()
git -C $repo tag -f $tag $full | Out-Null
git -C $repo push -f origin "refs/tags/$tag"
if ($LASTEXITCODE -ne 0) { Fail "could not push the tag $tag" }

if (-not $Notes) { $Notes = "Ready Player-2 launcher $version (Skyrim plugin $($package.skyrim_plugin), Minecraft mod $($package.minecraft_mod)), built from $commit." }
$Notes += "`n`nInstall: run ReadyPlayer2-Setup-$version.exe (for this Windows user, no administrator rights). Installed launchers update from Settings, CHECK FOR UPDATES. Credits and licences: CREDITS.txt in the install."
& $gh release create $tag $setup --repo $repository --title "Ready Player-2 $version" --notes $Notes --verify-tag
if ($LASTEXITCODE -ne 0) { Fail 'gh could not create the release' }
Write-Output "== published ${tag}: https://github.com/$repository/releases/tag/$tag"
