// Step 5d: samples the Dragonborn's body from the player's own Skyrim install into one glTF binary file
// (master design 4.10, docs/research/avatar-rendering.md section 3.1). Generic: works for any race and sex.
//  - The race's naked body: the race's skin (an armour record), its armour addons for this race, and each
//    addon's mesh for the character's sex. Meshes with weight variants (_0 and _1) are blended by body weight,
//    as Skyrim does.
//  - The race's default head parts (head, eyes, mouth, brows...), until the player's own face is sampled.
//  - The race's skeleton, for the bone tree and its rest pose.
// Read with Mutagen (records and archives) and NiflySharp (meshes); textures decoded with BCnEncoder.Net and
// written with SharpGLTF. The output stays in cache/ and is never committed or sent to other players.
//
// Axes and scale in the .glb: glTF's convention (Y up, metres, front +Z), 70 Skyrim units = 1 metre = 1 block.
// Skyrim (x, y, z) becomes glTF (-x, z, y).

using System.Drawing;
using System.Drawing.Imaging;
using System.Numerics;
using System.Runtime.InteropServices;
using System.Text.Json;
using System.Text.Json.Nodes;
using BCnEncoder.Decoder;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Archives;
using Mutagen.Bethesda.Environments;
using Mutagen.Bethesda.Plugins.Cache;
using Mutagen.Bethesda.Skyrim;
using NiflySharp;
using NiflySharp.Blocks;
using NiflySharp.Structs;
using SharpGLTF.Geometry;
using SharpGLTF.Geometry.VertexTypes;
using SharpGLTF.Materials;
using SharpGLTF.Memory;
using SharpGLTF.Scenes;

namespace ReadyPlayer2.Importer;

/// Loose files in Data first, then the game's archives (later archives win, as in the game).
sealed class GameFiles
{
    readonly string dataFolder;
    readonly Dictionary<string, IArchiveFile> archived = new(StringComparer.OrdinalIgnoreCase);

    public GameFiles(string dataFolder)
    {
        this.dataFolder = dataFolder;
        foreach (var archivePath in Archive.GetApplicableArchivePaths(GameRelease.SkyrimSE, dataFolder))
            foreach (var file in Archive.CreateReader(GameRelease.SkyrimSE, archivePath).Files)
                archived[Normalize(file.Path)] = file;
    }

    public static string Normalize(string path) => path.Replace('/', '\\').TrimStart('\\').ToLowerInvariant();

    public byte[]? Read(string path)
    {
        path = Normalize(path);
        var loose = Path.Combine(dataFolder, path);
        if (File.Exists(loose)) return File.ReadAllBytes(loose);
        return archived.TryGetValue(path, out var file) ? file.GetBytes() : null;
    }
}

static class BodySampler
{
    const float UnitsPerMetre = 70f;

    /// Basis change from Skyrim to glTF, for row vectors (System.Numerics): p_gltf = p_skyrim * ToGltf.
    static readonly Matrix4x4 ToGltf = new(
        -1 / UnitsPerMetre, 0, 0, 0,
        0, 0, 1 / UnitsPerMetre, 0,
        0, 1 / UnitsPerMetre, 0, 0,
        0, 0, 0, 1);
    static readonly Matrix4x4 FromGltf = Invert(ToGltf);

    static Matrix4x4 Invert(Matrix4x4 m) => Matrix4x4.Invert(m, out var inv) ? inv : throw new InvalidOperationException("matrix not invertible");
    static Matrix4x4 Convert(Matrix4x4 skyrim) => FromGltf * skyrim * ToGltf;

    /// A NIF transform (rotation applied to column vectors, then scale, then translation) as a row-vector matrix.
    static Matrix4x4 Mat(Matrix33 r, Vector3 t, float s) => new(
        s * r.M11, s * r.M12, s * r.M13, 0,
        s * r.M21, s * r.M22, s * r.M23, 0,
        s * r.M31, s * r.M32, s * r.M33, 0,
        t.X, t.Y, t.Z, 1);
    static Matrix4x4 Mat(NiTransform t) => Mat(t.Rotation, t.Translation, t.Scale);
    static Matrix4x4 Local(NiAVObject o) => Mat(o.Rotation, o.Translation, o.Scale);

    sealed record Part(string Mesh, string? Mesh1);  // Mesh1: the heavy (_1) variant to blend toward

    public static int Build(IGameEnvironment<ISkyrimMod, ISkyrimModGetter> env, ILinkCache links, string dataFolder,
        JsonNode character, string cacheFolder, float weight)
    {
        string raceId = character["race"]!.GetValue<string>();
        bool female = character["sex"]!.GetValue<string>() == "female";
        if (!links.TryResolve<IRaceGetter>(raceId, out var race)) { Console.WriteLine($"Body: race {raceId} not found."); return 1; }
        var files = new GameFiles(dataFolder);

        // Body parts from the race's skin.
        var parts = new List<Part>();
        var skin = race.Skin.TryResolve(links);
        if (skin != null)
            foreach (var addonLink in skin.Armature)
            {
                var addon = addonLink.TryResolve(links);
                if (addon == null || !(addon.Race.FormKey == race.FormKey || addon.AdditionalRaces.Any(r => r.FormKey == race.FormKey))) continue;
                var model = female ? addon.WorldModel?.Female : addon.WorldModel?.Male;
                if (model?.File.DataRelativePath.Path is { Length: > 0 } path) parts.Add(WeightVariants(path, files));
            }
        // Default head parts (and the parts they bring along).
        var headData = female ? race.HeadData?.Female : race.HeadData?.Male;
        var seen = new HashSet<string>();
        void AddHead(IHeadPartGetter? part)
        {
            if (part == null || !seen.Add(part.FormKey.ToString())) return;
            if (part.Model?.File.DataRelativePath.Path is { Length: > 0 } path) parts.Add(new Part(path, null));
            foreach (var extra in part.ExtraParts) AddHead(extra.TryResolve(links));
        }
        if (headData != null)
            foreach (var reference in headData.HeadParts) AddHead(reference.Head.TryResolve(links));

        var skeletonPath = (female ? race.SkeletalModel?.Female : race.SkeletalModel?.Male)?.File.DataRelativePath.Path;
        Console.WriteLine($"Body: {raceId} {(female ? "female" : "male")}, weight {weight}, {parts.Count} meshes, skeleton {skeletonPath}");

        // Skeleton: every node with its rest pose.
        var scene = new SceneBuilder();
        var nodes = new Dictionary<string, NodeBuilder>(StringComparer.OrdinalIgnoreCase);
        var restWorld = new Dictionary<string, Matrix4x4>(StringComparer.OrdinalIgnoreCase);
        var root = new NodeBuilder("Skyrim skeleton");
        if (skeletonPath != null && LoadNif(files, skeletonPath) is { } skeleton && skeleton.GetRootNode() is { } skelRoot)
            AddNodeTree(skeleton, skelRoot, root, Matrix4x4.Identity, nodes, restWorld);
        else Console.WriteLine("Body: skeleton not found; bones are placed from the meshes only.");

        var mesh = new MeshBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4>("Dragonborn body");
        var joints = new List<(NodeBuilder Joint, Matrix4x4 InverseBind)>();
        var jointIndex = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        var materials = new Dictionary<string, MaterialBuilder>(StringComparer.OrdinalIgnoreCase);
        var report = new JsonArray();
        int totalVerts = 0, totalTris = 0;

        foreach (var part in parts)
        {
            var nif = LoadNif(files, part.Mesh);
            if (nif == null) { Console.WriteLine($"  missing {part.Mesh}"); continue; }
            var heavy = part.Mesh1 != null ? LoadNif(files, part.Mesh1) : null;
            foreach (var shape in nif.GetShapes().OfType<BSTriShape>())
            {
                string shapeName = shape.Name?.String ?? "shape";
                var heavyShape = heavy?.GetShapes().OfType<BSTriShape>().FirstOrDefault(s => s.Name?.String == shapeName);
                var info = AddShape(nif, shape, heavyShape, weight / 100f, part.Mesh, files, mesh, joints, jointIndex,
                    nodes, restWorld, root, materials);
                if (info == null) continue;
                totalVerts += info["vertices"]!.GetValue<int>();
                totalTris += info["triangles"]!.GetValue<int>();
                report.Add(info);
                Console.WriteLine($"  {part.Mesh} [{shapeName}]: {info["vertices"]} vertices, {info["triangles"]} triangles, " +
                    $"{info["bones"]} bones, bind check {info["bind_error_units"]} units");
            }
        }
        if (joints.Count == 0) { Console.WriteLine("Body: nothing to write."); return 1; }

        scene.AddSkinnedMesh(mesh, joints.ToArray());
        var outFolder = Path.Combine(cacheFolder, "skyrim", "avatar");
        Directory.CreateDirectory(outFolder);
        var glb = Path.Combine(outFolder, "dragonborn.glb");
        scene.ToGltf2().SaveGLB(glb);

        var summary = new JsonObject
        {
            ["race"] = raceId,
            ["sex"] = female ? "female" : "male",
            ["weight"] = weight,
            ["skeleton"] = skeletonPath,
            ["skeleton_nodes"] = nodes.Count,
            ["skeleton_npc_nodes"] = nodes.Keys.Count(n => n.StartsWith("NPC ", StringComparison.OrdinalIgnoreCase)),
            ["joints"] = new JsonArray(joints.Select(j => (JsonNode?)JsonValue.Create(j.Joint.Name)).ToArray()),
            ["vertices"] = totalVerts,
            ["triangles"] = totalTris,
            ["shapes"] = report,
            ["axes"] = "glTF: Y up, metres, front +Z; Skyrim (x, y, z) -> (-x, z, y) / 70",
        };
        File.WriteAllText(Path.Combine(outFolder, "dragonborn.json"), summary.ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
        Console.WriteLine($"Body: wrote {glb} ({new FileInfo(glb).Length / 1024} KB): {totalVerts} vertices, {totalTris} triangles, " +
            $"{joints.Count} joints, {materials.Count} textures; skeleton has {nodes.Count} nodes ({summary["skeleton_npc_nodes"]} \"NPC\").");
        return 0;
    }

    static Part WeightVariants(string path, GameFiles files)
    {
        var lower = path.ToLowerInvariant();
        if (lower.EndsWith("_0.nif") || lower.EndsWith("_1.nif"))
        {
            string stem = path[..^6];
            string thin = stem + "_0.nif", heavy = stem + "_1.nif";
            if (files.Read(thin) != null && files.Read(heavy) != null) return new Part(thin, heavy);
        }
        return new Part(path, null);
    }

    static NifFile? LoadNif(GameFiles files, string path)
    {
        if (!path.StartsWith("meshes", StringComparison.OrdinalIgnoreCase)) path = Path.Combine("meshes", path);
        var bytes = files.Read(path);
        if (bytes == null) return null;
        var nif = new NifFile();
        using var stream = new MemoryStream(bytes);
        return nif.Load(stream, new NifFileLoadOptions()) == 0 ? nif : null;
    }

    static void AddNodeTree(NifFile nif, NiNode node, NodeBuilder parent, Matrix4x4 parentWorld,
        Dictionary<string, NodeBuilder> nodes, Dictionary<string, Matrix4x4> restWorld)
    {
        string name = node.Name?.String ?? "";
        var local = Local(node);
        var world = local * parentWorld;
        var builder = parent;
        if (name.Length > 0 && !nodes.ContainsKey(name))
        {
            builder = parent.CreateNode(name);
            builder.LocalMatrix = Convert(local);
            nodes[name] = builder;
            restWorld[name] = world;
        }
        foreach (var childRef in node.Children.References)
            if (nif.GetBlock(childRef) is NiNode child) AddNodeTree(nif, child, builder, world, nodes, restWorld);
    }

    static JsonObject? AddShape(NifFile nif, BSTriShape shape, BSTriShape? heavyShape, float weight, string meshPath,
        GameFiles files, MeshBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4> mesh,
        List<(NodeBuilder Joint, Matrix4x4 InverseBind)> joints, Dictionary<string, int> jointIndex,
        Dictionary<string, NodeBuilder> nodes, Dictionary<string, Matrix4x4> restWorld, NodeBuilder root,
        Dictionary<string, MaterialBuilder> materials)
    {
        if (!shape.HasSkinInstance || nif.GetBlock(shape.SkinInstanceRef) is not NiSkinInstance skinInstance) return null;
        if (nif.GetBlock(skinInstance.Data) is not NiSkinData skinData) return null;
        var partition = nif.GetBlock(skinInstance.SkinPartition) as NiSkinPartition;
        var boneNames = nif.GetShapeBoneNames(shape);

        // Vertex data: Skyrim SE keeps a skinned shape's vertices in its skin partition.
        var verts = Vertices(shape, partition);
        var heavyVerts = heavyShape != null
            ? Vertices(heavyShape, heavyShape.HasSkinInstance && nif != null ? PartitionOf(heavyShape) : null)
            : null;
        if (heavyVerts != null && heavyVerts.Count != verts.Count) heavyVerts = null;
        var triangles = shape.Triangles is { Count: > 0 } ? shape.Triangles
            : partition?.Partitions.SelectMany(p => p.TrianglesCopy is { Count: > 0 } ? p.TrianglesCopy : p.Triangles ?? []).ToList() ?? [];
        if (verts.Count == 0 || triangles.Count == 0) return null;

        // Skyrim skins a vertex v (in "skin" coordinates) as the sum of weight * v * SkinToBone(i) * BoneWorld(i)
        // (nifly's meaning of NiSkinData). Meshes are bound in different poses: body parts with the skeleton in
        // its rest pose, hair and eyes with the head at the origin. A glTF file has one bind matrix per bone, so
        // each mesh is moved into the skeleton's rest pose: offset = SkinToBone(i) * RestWorld(i), one rigid move
        // for all of the mesh's bones; then every bone's bind matrix is simply the inverse of its rest pose.
        var skinToBone = skinData.BoneList.Select(bd => Mat(bd.SkinTransform)).ToList();
        int known = boneNames.FindIndex(restWorld.ContainsKey);
        var offset = known >= 0 ? skinToBone[known] * restWorld[boneNames[known]] : Invert(Mat(skinData.SkinTransform));
        var localToJoint = new int[boneNames.Count];
        double bindError = 0;
        for (int b = 0; b < boneNames.Count; b++)
        {
            string name = boneNames[b];
            if (!restWorld.ContainsKey(name))
            {
                // Bone missing from the skeleton (some head bones): place it as this mesh was bound.
                var world = Invert(skinToBone[b]) * offset;
                var node = root.CreateNode(name);
                node.LocalMatrix = Convert(world);
                nodes[name] = node;
                restWorld[name] = world;
                Console.WriteLine($"    bone {name} is not in the skeleton; placed from {meshPath}");
            }
            if (!jointIndex.TryGetValue(name, out int j))
            {
                j = joints.Count;
                joints.Add((nodes[name], Convert(Invert(restWorld[name]))));
                jointIndex[name] = j;
            }
            localToJoint[b] = j;
            // Self-check: the move must be the same for every bone of this mesh (measured on its first vertex).
            var sample = verts[0].Position;
            bindError = Math.Max(bindError, Vector3.Distance(
                Vector3.Transform(sample, skinToBone[b] * restWorld[name]), Vector3.Transform(sample, offset)));
        }

        // Material: the diffuse texture (slot 0) of the shape's shader.
        string? texturePath = null;
        if (nif.GetShader(shape) is BSLightingShaderProperty shader && nif.GetBlock(shader.TextureSetRef) is BSShaderTextureSet set
            && set.Textures.Count > 0)
            texturePath = set.Textures[0].Content;
        var material = Material(texturePath, shape.HasAlphaProperty ? nif.GetBlock(shape.AlphaPropertyRef) as NiAlphaProperty : null, files, materials);
        var primitive = mesh.UsePrimitive(material);

        var built = new VertexBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4>[verts.Count];
        for (int i = 0; i < verts.Count; i++)
        {
            var v = verts[i];
            var position = v.Position;
            var normal = v.Normal;
            if (heavyVerts != null)
            {
                position = Vector3.Lerp(position, heavyVerts[i].Position, weight);
                normal = Vector3.Lerp(normal, heavyVerts[i].Normal, weight);
            }
            // Into the skeleton's rest pose, then to glTF axes.
            position = Vector3.Transform(position, offset * ToGltf);
            normal = Vector3.Normalize(Vector3.TransformNormal(normal, offset * ToGltf));
            if (float.IsNaN(normal.X)) normal = Vector3.UnitY;
            var bindings = new List<(int, float)>();
            for (int k = 0; k < 4; k++)
                if (v.Weights[k] > 0 && v.Bones[k] < localToJoint.Length) bindings.Add((localToJoint[v.Bones[k]], v.Weights[k]));
            if (bindings.Count == 0) bindings.Add((localToJoint[0], 1));
            built[i] = new VertexBuilder<VertexPositionNormal, VertexTexture1, VertexJoints4>(
                new VertexPositionNormal(position, normal), new VertexTexture1(v.UV), new VertexJoints4(bindings.ToArray()));
        }
        foreach (var t in triangles)
            if (t.V1 < built.Length && t.V2 < built.Length && t.V3 < built.Length)
                primitive.AddTriangle(built[t.V1], built[t.V2], built[t.V3]);

        return new JsonObject
        {
            ["mesh"] = meshPath,
            ["shape"] = shape.Name?.String,
            ["vertices"] = verts.Count,
            ["triangles"] = triangles.Count,
            ["bones"] = boneNames.Count,
            ["weight_blend"] = heavyVerts != null,
            ["texture"] = texturePath,
            ["bind_error_units"] = Math.Round(bindError, 3),
        };

        NiSkinPartition? PartitionOf(BSTriShape s) =>
            nif.GetBlock(s.SkinInstanceRef) is NiSkinInstance si ? nif.GetBlock(si.SkinPartition) as NiSkinPartition : null;
    }

    readonly record struct Vert(Vector3 Position, Vector3 Normal, Vector2 UV, float[] Weights, byte[] Bones);

    static List<Vert> Vertices(BSTriShape shape, NiSkinPartition? partition)
    {
        var data = shape.VertexDataSSE is { Count: > 0 } own ? own : partition?.VertexData ?? [];
        var dynamic = (shape as BSDynamicTriShape)?.Vertices;
        var result = new List<Vert>(data.Count);
        for (int i = 0; i < data.Count; i++)
        {
            var d = data[i];
            var position = dynamic != null && i < dynamic.Count ? new Vector3(dynamic[i].X, dynamic[i].Y, dynamic[i].Z) : d.Vertex;
            var normal = new Vector3(d.Normal.X / 127f, d.Normal.Y / 127f, d.Normal.Z / 127f);
            var weights = new float[4];
            var bones = new byte[4];
            for (int k = 0; k < 4; k++) { weights[k] = (float)d.BoneWeights[k]; bones[k] = d.BoneIndices[k]; }
            result.Add(new Vert(position, normal, new Vector2((float)d.UV.U, (float)d.UV.V), weights, bones));
        }
        return result;
    }

    static MaterialBuilder Material(string? texturePath, NiAlphaProperty? alpha, GameFiles files, Dictionary<string, MaterialBuilder> materials)
    {
        string key = (texturePath ?? "none") + (alpha != null ? "|alpha" : "");
        if (materials.TryGetValue(key, out var existing)) return existing;
        var material = new MaterialBuilder(Path.GetFileNameWithoutExtension(texturePath ?? "untextured")).WithDoubleSide(false);
        if (alpha != null) material.WithAlpha(SharpGLTF.Materials.AlphaMode.MASK, alpha.Threshold / 255f);
        var png = texturePath != null ? DdsToPng(texturePath, files) : null;
        if (png != null) material.WithBaseColor(new MemoryImage(png));
        else material.WithBaseColor(new Vector4(0.8f, 0.7f, 0.6f, 1));
        materials[key] = material;
        return material;
    }

    static byte[]? DdsToPng(string texturePath, GameFiles files)
    {
        string path = GameFiles.Normalize(texturePath);
        if (!path.StartsWith("textures\\")) path = "textures\\" + path;
        var dds = files.Read(path);
        if (dds == null) { Console.WriteLine($"  texture missing: {path}"); return null; }
        using var input = new MemoryStream(dds);
        var decoder = new BcDecoder();
        var pixels = decoder.Decode2D(input);
        int w = pixels.Width, h = pixels.Height;
        using var bitmap = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
        var lockData = bitmap.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
        var row = new byte[w * 4];
        var span = pixels.Span;
        for (int y = 0; y < h; y++)
        {
            for (int x = 0; x < w; x++)
            {
                var c = span[y, x];
                row[x * 4] = c.b; row[x * 4 + 1] = c.g; row[x * 4 + 2] = c.r; row[x * 4 + 3] = c.a;
            }
            Marshal.Copy(row, 0, lockData.Scan0 + y * lockData.Stride, row.Length);
        }
        bitmap.UnlockBits(lockData);
        using var output = new MemoryStream();
        bitmap.Save(output, ImageFormat.Png);
        return output.ToArray();
    }
}
