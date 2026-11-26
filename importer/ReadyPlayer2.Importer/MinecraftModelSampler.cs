// Step 5d-4: the Minecraft sampler (protocol/avatar-link.md sections 2 and 10). Builds Minecraft characters as glTF from
// the player's own Minecraft install, without starting the game:
//  1. Runs importer/minecraft-models/ModelDump.java with the player's Minecraft game file and its libraries (the class
//     path is built from the version's .json, as the launcher does). It asks Minecraft's own model code for every entity
//     model and writes them to cache/minecraft/models/entity_models.json.
//  2. Turns one model (the player, "minecraft:player#main") into a skinned .glb: every model part is a bone (named by its
//     path, for example "body/jacket"), every face is fixed to its part's bone (weight 1), and the skin texture is the
//     default skin from the game file (pixel art: nearest filtering).
// Minecraft's model space: pixels (16 per block), Y down, front -Z, feet at y = 24 (the game draws models moved down by
// 1.501 blocks and turned upside down; the player renderer then shrinks it to 0.9375 around the feet). glTF: blocks, Y up,
// front +Z: (x, y, z) -> (x / 16, 1.501 - y / 16, -z / 16) x renderScale.

using System.Diagnostics;
using System.IO.Compression;
using System.Numerics;
using System.Text.Json;
using System.Text.Json.Nodes;
using SharpGLTF.Geometry;
using SharpGLTF.Geometry.VertexTypes;
using SharpGLTF.Materials;
using SharpGLTF.Memory;
using SharpGLTF.Scenes;
using SharpGLTF.Schema2;

namespace ReadyPlayer2.Importer;

static class MinecraftModelSampler
{
	const float ModelYOffset = 1.501f;  // blocks; Minecraft's LivingEntityRenderer moves models by this

	/// Model space (pixels) to glTF space (blocks), for row vectors.
	static Matrix4x4 ToGltf =
		Matrix4x4.CreateScale(1 / 16f, -1 / 16f, -1 / 16f) * Matrix4x4.CreateTranslation(0, ModelYOffset, 0);

	static Matrix4x4 LinearFromGltf()
	{
		var linear = ToGltf;
		linear.Translation = Vector3.Zero;
		return Invert(linear);
	}

	/// The renderer's own resize (the player: 0.9375, read from Minecraft's renderer by the model tool), around the feet.
	static void UseRenderScale(Vector3 scale)
	{
		ToGltf = Matrix4x4.CreateScale(1 / 16f, -1 / 16f, -1 / 16f) * Matrix4x4.CreateTranslation(0, ModelYOffset, 0) * Matrix4x4.CreateScale(scale);
	}

	static Matrix4x4 Invert(Matrix4x4 m) => Matrix4x4.Invert(m, out var inv) ? inv : throw new InvalidOperationException("matrix not invertible");

	public static int Build(Options options)
	{
		if (options.MinecraftFolder == null) { Console.WriteLine("Steve: no Minecraft folder (minecraft_java in game-paths.local.json)."); return 1; }
		var (version, jar, classPath) = FindMinecraft(options.MinecraftFolder);
		if (jar == null) { Console.WriteLine("Steve: no Minecraft game file found."); return 1; }
		Console.WriteLine($"Steve: Minecraft {version} ({jar})");

		var modelsFolder = Path.Combine(options.CacheFolder, "minecraft", "models");
		Directory.CreateDirectory(modelsFolder);
		var dumpPath = Path.Combine(modelsFolder, "entity_models.json");
		if (!RunModelDump(options, classPath!, dumpPath)) return 1;

		var dump = JsonNode.Parse(File.ReadAllText(dumpPath))!;
		var layers = dump["layers"]!.AsObject();
		Console.WriteLine($"Steve: {layers.Count} entity models from Minecraft {dump["minecraft"]}.");
		var player = layers["minecraft:player#main"];
		if (player == null) { Console.WriteLine("Steve: the player model is missing."); return 1; }

		var scale = dump["renderers"]?["minecraft:player"]?["scale"]?.AsArray();
		var renderScale = scale != null ? new Vector3(scale[0]!.GetValue<float>(), scale[1]!.GetValue<float>(), scale[2]!.GetValue<float>()) : Vector3.One;
		if (scale == null) Console.WriteLine("Steve: the player renderer's scale is missing; drawn at model size.");
		UseRenderScale(renderScale);

		using var zip = ZipFile.OpenRead(jar);
		var skinEntry = zip.GetEntry("assets/minecraft/textures/entity/player/wide/steve.png");
		if (skinEntry == null) { Console.WriteLine("Steve: the default skin is missing from the game file."); return 1; }
		byte[] skin;
		using (var s = skinEntry.Open()) using (var ms = new MemoryStream()) { s.CopyTo(ms); skin = ms.ToArray(); }

		var outFolder = Path.Combine(options.CacheFolder, "minecraft", "avatar");
		Directory.CreateDirectory(outFolder);
		var glb = Path.Combine(outFolder, "steve.glb");
		var summary = WriteGlb(player, skin, glb, $"minecraft:{version}:player#main");
		summary["minecraft"] = dump["minecraft"]?.GetValue<string>();
		summary["render_scale"] = renderScale.X;
		File.WriteAllText(Path.Combine(outFolder, "steve.json"), summary.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
		Console.WriteLine($"Steve: wrote {glb} ({new FileInfo(glb).Length / 1024} KB): {summary["bones"]} bones, {summary["faces"]} faces.");
		return 0;
	}

	/// The newest installed Minecraft with a game file, and its class path from the version's .json.
	static (string? Version, string? Jar, string? ClassPath) FindMinecraft(string minecraftFolder)
	{
		var versions = Path.Combine(minecraftFolder, "versions");
		var jar = Directory.Exists(versions)
			? Directory.GetFiles(versions, "*.jar", SearchOption.AllDirectories).OrderByDescending(File.GetLastWriteTimeUtc).FirstOrDefault()
			: null;
		if (jar == null) return (null, null, null);
		var version = Path.GetFileNameWithoutExtension(jar);
		var json = JsonNode.Parse(File.ReadAllText(Path.ChangeExtension(jar, ".json")))!;
		var parts = new List<string> { jar };
		foreach (var lib in json["libraries"]!.AsArray())
		{
			if (lib?["rules"] is JsonArray rules && !Allowed(rules)) continue;
			var path = lib?["downloads"]?["artifact"]?["path"]?.GetValue<string>();
			if (path == null) continue;
			var file = Path.Combine(minecraftFolder, "libraries", path.Replace('/', Path.DirectorySeparatorChar));
			if (File.Exists(file)) parts.Add(file);
			else Console.WriteLine($"  library missing: {path}");
		}
		return (version, jar, string.Join(Path.PathSeparator, parts));
	}

	/// The launcher's library rules: the last rule that applies to Windows decides.
	static bool Allowed(JsonArray rules)
	{
		bool allowed = false;
		foreach (var rule in rules)
		{
			var os = rule?["os"]?["name"]?.GetValue<string>();
			if (os == null || os == "windows") allowed = rule?["action"]?.GetValue<string>() == "allow";
		}
		return allowed;
	}

	static bool RunModelDump(Options options, string classPath, string output)
	{
		// The model tool's source: in the project, or beside the program in the player package (launcher L6a).
		var source = Options.RepoRoot is { } repo
			? Path.Combine(repo, "importer", "minecraft-models", "ModelDump.java")
			: Path.Combine(AppContext.BaseDirectory, "ModelDump.java");
		// TEMPORARY: a full JDK runs the tool from source: --java (in the player package, the Java 25 that Prism downloads
		// for Minecraft, passed by the launcher; L6b, UNVERIFIED that it is a full JDK), else the project's portable JDK.
		// Later it becomes a small compiled jar.
		var java = options.JavaPath
			?? (Options.RepoRoot is { } r && Directory.Exists(Path.Combine(r, "Tools"))
				? Directory.GetFiles(Path.Combine(r, "Tools"), "java.exe", SearchOption.AllDirectories).FirstOrDefault() : null);
		if (java == null) { Console.WriteLine("Steve: no Java found (pass --java, or see docs\\setup.md for Tools\\)."); return false; }
		// Working folder: the cache, since Minecraft's logger writes a logs folder where it runs.
		var start = new ProcessStartInfo(java) { RedirectStandardOutput = true, RedirectStandardError = true, UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(output)! };
		start.ArgumentList.Add("-cp");
		start.ArgumentList.Add(classPath);
		start.ArgumentList.Add(source);
		start.ArgumentList.Add(output);
		using var process = Process.Start(start)!;
		var errors = process.StandardError.ReadToEndAsync();
		var text = process.StandardOutput.ReadToEnd();
		process.WaitForExit();
		Console.Write(text);
		if (process.ExitCode != 0)
		{
			Console.WriteLine($"Steve: the model tool failed ({process.ExitCode}):");
			Console.WriteLine(string.Join('\n', errors.Result.Split('\n').Where(l => !l.Contains("sun.misc.Unsafe") && !l.Contains("MemUtil")).Take(20)));
			return false;
		}
		return true;
	}

	static JsonObject WriteGlb(JsonNode root, byte[] skinPng, string path, string skeletonKey)
	{
		var scene = new SceneBuilder();
		var material = new MaterialBuilder("skin")
			.WithDoubleSide(true)
			.WithAlpha(SharpGLTF.Materials.AlphaMode.MASK, 0.1f);
		material.UseChannel(KnownChannel.BaseColor).UseTexture()
			.WithPrimaryImage(new MemoryImage(skinPng))
			.WithSampler(TextureWrapMode.CLAMP_TO_EDGE, TextureWrapMode.CLAMP_TO_EDGE, TextureMipMapFilter.NEAREST, TextureInterpolationFilter.NEAREST);

		var mesh = new MeshBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4>("Steve");
		var primitive = mesh.UsePrimitive(material);
		var joints = new List<(NodeBuilder, Matrix4x4)>();
		int faces = 0;
		var rootNode = new NodeBuilder("Minecraft model");
		AddPart(root, "root", rootNode, Matrix4x4.Identity, Matrix4x4.Identity, primitive, joints, ref faces);

		scene.AddSkinnedMesh(mesh, joints.ToArray());
		var model = scene.ToGltf2();
		model.Asset.Extras = new JsonObject
		{
			["rp2"] = new JsonObject { ["game"] = "minecraft", ["skeleton"] = skeletonKey, ["built_by"] = "sampler" },
		};
		model.SaveGLB(path);
		return new JsonObject
		{
			["skeleton"] = skeletonKey,
			["bones"] = joints.Count,
			["faces"] = faces,
			["joints"] = new JsonArray(joints.Select(j => (JsonNode?)JsonValue.Create(j.Item1.Name)).ToArray()),
			["axes"] = "glTF: Y up, blocks, front +Z; Minecraft model space (x, y, z) -> (x / 16, 1.501 - y / 16, -z / 16)",
		};
	}

	/// One model part: a bone at its rest pose, and its faces fixed to it.
	static void AddPart(JsonNode part, string name, NodeBuilder parent, Matrix4x4 parentWorld, Matrix4x4 parentJoint,
		IPrimitiveBuilder primitive, List<(NodeBuilder, Matrix4x4)> joints, ref int faces)
	{
		// Minecraft's ModelPart.translateAndRotate: move by (x, y, z), turn Z then Y then X (as column vectors: Rz Ry Rx),
		// then scale. For row vectors: scale, then turn X, Y, Z, then move.
		float F(string key, float fallback = 0) => part[key]?.GetValue<float>() ?? fallback;
		var local = Matrix4x4.CreateScale(F("xScale", 1), F("yScale", 1), F("zScale", 1))
			* Matrix4x4.CreateRotationX(F("xRot")) * Matrix4x4.CreateRotationY(F("yRot")) * Matrix4x4.CreateRotationZ(F("zRot"))
			* Matrix4x4.CreateTranslation(F("x"), F("y"), F("z"));
		var world = local * parentWorld;                // Minecraft model space, pixels
		// The bone in glTF space, its origin at the part's pivot: glTF directions and units inside the part (the linear part
		// of the conversion), then the part's transform, then the full conversion (with Minecraft's 1.501-block shift). A plain
		// conjugation would cancel that shift and put every pivot at the feet.
		var worldGltf = LinearFromGltf() * world * ToGltf;

		var node = parent.CreateNode(name);
		node.LocalMatrix = worldGltf * Invert(parentJoint);
		int joint = joints.Count;
		joints.Add((node, Invert(worldGltf)));

		bool visible = part["visible"]?.GetValue<bool>() ?? true;
		if (visible)
		{
			foreach (var cube in part["cubes"]!.AsArray())
			foreach (var face in cube!["faces"]!.AsArray())
			{
				var v = face!["vertices"]!.AsArray().Select(a => a!.AsArray()).ToArray();
				if (v.Length != 4) continue;
				var n = face["normal"]!.AsArray();
				var normal = Vector3.Normalize(Vector3.TransformNormal(
					new Vector3(n[0]!.GetValue<float>(), n[1]!.GetValue<float>(), n[2]!.GetValue<float>()), world * ToGltf));
				VertexBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4> Vert(JsonArray p) => new(
					new VertexPositionNormal(Vector3.Transform(new Vector3(p[0]!.GetValue<float>(), p[1]!.GetValue<float>(), p[2]!.GetValue<float>()), world * ToGltf), normal),
					new VertexTexture1(new Vector2(p[3]!.GetValue<float>(), p[4]!.GetValue<float>())),
					new VertexJoints4((joint, 1f)));
				var q = v.Select(Vert).ToArray();
				primitive.AddTriangle(q[0], q[1], q[2]);
				primitive.AddTriangle(q[0], q[2], q[3]);
				faces++;
			}
		}
		foreach (var child in part["children"]!.AsObject())
			AddPart(child.Value!, name == "root" ? child.Key : $"{name}/{child.Key}", node, world, worldGltf, primitive, joints, ref faces);
	}
}
