# Opens the launcher on one screen, saves a picture of its window, and closes it (a check without the owner).
#   scripts\launcher-screenshot.ps1 <out.png> [-Show settings|characters|play|setup] [-Hello] [-Exe <ReadyPlayer2.exe>]
#                                   [-Extra <more launcher options>] [-Wait <seconds before the picture>]
# -Hello connects as a fake "minecraft" adapter first (the games screen should then show Minecraft as connected).
# -Exe: another copy, for example an installed package in the scratchpad (launcher L6a); -Extra: for example
# "--instance","2","--setup-source","<folder>","--setup-all" (launcher L6b).
# Needs a built launcher (scripts\start-launcher.cmd or dotnet build -c Release in hub\ReadyPlayer2.Hub) and no other hub
# running. The window opens on the desktop for a few seconds; PrintWindow captures it even when covered.
param([Parameter(Mandatory)][string]$Out, [string]$Show = "", [switch]$Hello, [string]$Exe = "", [string[]]$Extra = @(), [int]$Wait = 2)
if (-not $Exe) { $Exe = Join-Path (Split-Path -Parent $PSScriptRoot) 'hub\ReadyPlayer2.Hub\bin\Release\net10.0-windows\ReadyPlayer2.exe' }
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class W {
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Ri, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
}
"@
$args2 = @(); if ($Show) { $args2 = @("--show", $Show) }; $args2 += $Extra
# Windows PowerShell joins the list without quoting: quote what has spaces.
$args2 = @($args2 | ForEach-Object { if ($_ -match " ") { "`"$_`"" } else { $_ } })
$p = if ($args2.Count) { Start-Process $Exe -ArgumentList $args2 -PassThru } else { Start-Process $Exe -PassThru }
for ($i = 0; $i -lt 40 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
Start-Sleep -Seconds $Wait
if ($Hello) {
  $ws = New-Object System.Net.WebSockets.ClientWebSocket
  $ws.ConnectAsync([Uri]"ws://127.0.0.1:47682/bridge", [Threading.CancellationToken]::None).Wait()
  $b = [Text.Encoding]::UTF8.GetBytes('{"type":"hello","game":"minecraft","adapter_version":"fake-check","protocol":"0.2"}')
  $ws.SendAsync([ArraySegment[byte]]::new($b), "Text", $true, [Threading.CancellationToken]::None).Wait()
  $buf = New-Object byte[] 4096
  $r = $ws.ReceiveAsync([ArraySegment[byte]]::new($buf), [Threading.CancellationToken]::None).Result
  "hub answered: " + [Text.Encoding]::UTF8.GetString($buf, 0, $r.Count)
  Start-Sleep -Seconds 1
}
$h = $p.MainWindowHandle
$r = New-Object W+R; [W]::GetWindowRect($h, [ref]$r) | Out-Null
$bmp = New-Object System.Drawing.Bitmap ($r.Ri - $r.L), ($r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
[W]::PrintWindow($h, $dc, 2) | Out-Null
$g.ReleaseHdc($dc); $g.Dispose(); $bmp.Save($Out); $bmp.Dispose()
$p.CloseMainWindow() | Out-Null
if (-not $p.WaitForExit(5000)) { $p.Kill() }
"saved $Out"
