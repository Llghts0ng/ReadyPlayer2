// Updating an installed launcher from GitHub Releases (launcher 0.8.0; owner, November 28, 2026: "make an updater option
// so I can just update the launcher on the second PC"). Settings has CHECK FOR UPDATES: the newest release of the project's
// GitHub repository is compared with this launcher's version; INSTALL downloads its ReadyPlayer2-Setup-<version>.exe,
// checks it against the SHA-256 GitHub records for the file, runs it silently with /update=yes (the installer then starts
// the launcher again, hub/installer/ReadyPlayer2.iss) and closes this launcher. Releases are made on the developer's PC
// with scripts\publish-release.ps1. Only the installed launcher updates this way; the development setup updates with Git.
// GitHub's API answers without signing in only for a public repository.

using System.Diagnostics;
using System.Net.Http.Headers;
using System.Security.Cryptography;
using System.Text.Json.Nodes;

namespace ReadyPlayer2.Launcher;

static class Updater
{
    public const string Repository = "Llghts0ng/ReadyPlayer2";

    public sealed record Release(Version Version, string Tag, string Url, string FileName, long Size, string? Sha256);

    private static readonly HttpClient http = CreateClient();

    private static HttpClient CreateClient()
    {
        var c = new HttpClient { Timeout = TimeSpan.FromMinutes(10) };
        c.DefaultRequestHeaders.UserAgent.Add(new ProductInfoHeaderValue("ReadyPlayer2-launcher", BridgeServer.HubVersion));
        return c;
    }

    public static Version Current => Version.TryParse(BridgeServer.HubVersion, out var v) ? v : new Version(0, 0, 0);

    /// <summary>The newest release with an installer, or null when the repository has none (or cannot be seen: private).
    /// Throws HttpRequestException when GitHub cannot be reached.</summary>
    public static async Task<Release?> Latest()
    {
        using var request = new HttpRequestMessage(HttpMethod.Get, $"https://api.github.com/repos/{Repository}/releases/latest");
        request.Headers.Accept.Add(new MediaTypeWithQualityHeaderValue("application/vnd.github+json"));
        using var response = await http.SendAsync(request);
        if (response.StatusCode == System.Net.HttpStatusCode.NotFound) return null;
        response.EnsureSuccessStatusCode();
        var json = JsonNode.Parse(await response.Content.ReadAsStringAsync())!;
        var tag = json["tag_name"]?.GetValue<string>() ?? "";
        if (!Version.TryParse(tag.TrimStart('v', 'V'), out var version)) return null;
        foreach (var asset in json["assets"]?.AsArray() ?? [])
        {
            var name = asset?["name"]?.GetValue<string>() ?? "";
            if (!name.StartsWith("ReadyPlayer2-Setup-", StringComparison.OrdinalIgnoreCase) || !name.EndsWith(".exe", StringComparison.OrdinalIgnoreCase)) continue;
            var digest = asset!["digest"]?.GetValue<string>();  // "sha256:<hex>", recorded by GitHub when the file was uploaded
            return new Release(version, tag, asset["browser_download_url"]!.GetValue<string>(), name, asset["size"]?.GetValue<long>() ?? 0,
                digest is { } d && d.StartsWith("sha256:", StringComparison.Ordinal) ? d["sha256:".Length..].ToLowerInvariant() : null);
        }
        return null;
    }

    /// <summary>Downloads the release's installer into %LOCALAPPDATA%\ReadyPlayer2\downloads and checks it. Returns its path.</summary>
    public static async Task<string> Download(Release release, Action<string> status)
    {
        var folder = Directory.CreateDirectory(Path.Combine(Install.UserFolder, "downloads")).FullName;
        var path = Path.Combine(folder, release.FileName);
        using (var response = await http.GetAsync(release.Url, HttpCompletionOption.ResponseHeadersRead))
        {
            response.EnsureSuccessStatusCode();
            var total = response.Content.Headers.ContentLength ?? release.Size;
            await using var from = await response.Content.ReadAsStreamAsync();
            await using var to = File.Create(path + ".part");
            var buffer = new byte[1 << 16];
            long done = 0;
            var shown = DateTime.MinValue;
            int n;
            while ((n = await from.ReadAsync(buffer)) > 0)
            {
                await to.WriteAsync(buffer.AsMemory(0, n));
                done += n;
                if (DateTime.Now - shown > TimeSpan.FromMilliseconds(500))
                {
                    shown = DateTime.Now;
                    status(total > 0 ? $"DOWNLOADING {release.Tag}: {done >> 20} OF {total >> 20} MB" : $"DOWNLOADING {release.Tag}: {done >> 20} MB");
                }
            }
        }
        if (release.Sha256 is { } expected)
        {
            status("CHECKING THE DOWNLOAD");
            string actual;
            await using (var s = File.OpenRead(path + ".part")) actual = Convert.ToHexStringLower(await SHA256.HashDataAsync(s));
            if (actual != expected)
            {
                File.Delete(path + ".part");
                throw new InvalidOperationException("the download did not match GitHub's checksum; try again");
            }
        }
        File.Move(path + ".part", path, overwrite: true);
        return path;
    }

    /// <summary>Runs the installer silently (it shows its progress) as an update; the installer restarts the launcher.
    /// The caller closes this launcher right after.</summary>
    public static void RunInstaller(string path) =>
        Process.Start(new ProcessStartInfo(path, "/SILENT /SUPPRESSMSGBOXES /NORESTART /update=yes") { UseShellExecute = true });
}
