// Ready Player-2 test helper: checks an avatar .glb without any game running (protocol/avatar-link.md section 4).
//  - Loads it with SharpGLTF, which validates the file (a broken file stops here with the reason).
//  - Prints the bones with their rest positions (world, in blocks), the triangle count and the size (bounds).
//  - Draws a front view and a side view into a PNG, textured (nearest) where the file has a base colour image,
//    after turning any bones given on the command line about their own X axis. Bending bones shows whether the bone
//    pivots and skin weights are right: limbs must turn at the joint (shoulder, neck, hip) and stay attached.
// Usage: gltf-check <file.glb> <out.png> [<bone name> <degrees>]...   (scripts\gltf-check.cmd does the same)
using System.Drawing; using System.Drawing.Imaging; using System.Numerics;
using SharpGLTF.Schema2; using SharpGLTF.Geometry.VertexTypes;

var model = ModelRoot.Load(args[0]);
Console.WriteLine($"valid glTF: meshes {model.LogicalMeshes.Count}, skins {model.LogicalSkins.Count}, joints {(model.LogicalSkins.Count > 0 ? model.LogicalSkins[0].JointsCount : 0)}, images {model.LogicalImages.Count}, nodes {model.LogicalNodes.Count}");
foreach (var n in model.LogicalNodes) Console.WriteLine($"  bone {n.Name,-28} at {n.WorldMatrix.Translation}");
for (int i = 2; i + 1 < args.Length; i += 2)
{
    var node = model.LogicalNodes.FirstOrDefault(n => n.Name == args[i]) ?? throw new ArgumentException($"no bone named {args[i]}");
    node.LocalMatrix = Matrix4x4.CreateRotationX(float.Parse(args[i + 1]) * MathF.PI / 180) * node.LocalMatrix;
}
var tris = model.DefaultScene.EvaluateTriangles<VertexPositionNormal, VertexTexture1>().ToList();
var images = new Dictionary<object, Bitmap>();
Bitmap Texture(Material m)
{
    if (m == null) return null;
    if (images.TryGetValue(m, out var b)) return b;
    var img = m.FindChannel("BaseColor")?.Texture?.PrimaryImage;
    var bmp = img != null ? new Bitmap(new MemoryStream(img.Content.Content.ToArray())) : null;
    images[m] = bmp;
    return bmp;
}
var all = tris.SelectMany(t => new[] { t.A.Geometry.Position, t.B.Geometry.Position, t.C.Geometry.Position }).ToList();
var min = all.Aggregate(Vector3.Min); var max = all.Aggregate(Vector3.Max);
Console.WriteLine($"triangles {tris.Count}; bounds {min} to {max} (blocks; Y up, front +Z)");

// The file's own normals against each triangle's face (shaders light by them; owner's test with Iris, November 20, 2026).
// Good normals agree with their faces: mean near +1. Inward: near -1. Scrambled or in the wrong axes: near 0.
{
    double sum = 0; int count = 0, against = 0, zero = 0;
    foreach (var t in tris)
    {
        var p = new[] { t.A.Geometry.Position, t.B.Geometry.Position, t.C.Geometry.Position };
        var f = Vector3.Cross(p[1] - p[0], p[2] - p[0]); if (f.LengthSquared() < 1e-12f) continue;
        f = Vector3.Normalize(f);
        foreach (var vn in new[] { t.A.Geometry.Normal, t.B.Geometry.Normal, t.C.Geometry.Normal })
        {
            if (vn.LengthSquared() < 1e-6f) { zero++; continue; }
            var d = Vector3.Dot(Vector3.Normalize(vn), f);
            sum += d; count++; if (d < 0) against++;
        }
    }
    Console.WriteLine($"normals: mean agreement with their faces {(count > 0 ? sum / count : 0):F2} (good: near +1), {against} of {count} point against their face, {zero} are zero");
    foreach (var group in tris.GroupBy(t => t.Material?.Name ?? "(none)"))
    {
        double gs = 0; int gc = 0;
        foreach (var t in group)
        {
            var p = new[] { t.A.Geometry.Position, t.B.Geometry.Position, t.C.Geometry.Position };
            var f = Vector3.Cross(p[1] - p[0], p[2] - p[0]); if (f.LengthSquared() < 1e-12f) continue;
            f = Vector3.Normalize(f);
            foreach (var vn in new[] { t.A.Geometry.Normal, t.B.Geometry.Normal, t.C.Geometry.Normal })
                if (vn.LengthSquared() >= 1e-6f) { gs += Vector3.Dot(Vector3.Normalize(vn), f); gc++; }
        }
        Console.WriteLine($"  {group.Key,-40} {group.Count(),6} triangles, normals agree {(gc > 0 ? gs / gc : 0):F2}");
    }
}

int W = 300, H = 500;
var image = new Bitmap(W * 2, H);
using (var g = Graphics.FromImage(image)) g.Clear(Color.FromArgb(40, 40, 60));
for (int view = 0; view < 2; view++)  // 0: from the front (camera on +Z); 1: from the side (camera on +X)
{
    var depth = new float[W * H]; Array.Fill(depth, float.MaxValue);
    float s = (H - 40) / Math.Max(max.Y - min.Y, 0.01f);
    foreach (var t in tris)
    {
        var tex = Texture(t.Material);
        var p = new[] { t.A.Geometry.Position, t.B.Geometry.Position, t.C.Geometry.Position };
        var uv = new[] { t.A.Material.TexCoord, t.B.Material.TexCoord, t.C.Material.TexCoord };
        Vector3 P(Vector3 v) => view == 0 ? new(W / 2 - v.X * s, H - 20 - (v.Y - min.Y) * s, -v.Z) : new(W / 2 + v.Z * s, H - 20 - (v.Y - min.Y) * s, -v.X);
        var a = P(p[0]); var b = P(p[1]); var c = P(p[2]);
        var n = Vector3.Normalize(Vector3.Cross(p[1] - p[0], p[2] - p[0])); if (float.IsNaN(n.X)) continue;
        float lit = Math.Abs(view == 0 ? n.Z : n.X) * 0.6f + 0.4f;
        int x0 = (int)Math.Max(0, Math.Min(a.X, Math.Min(b.X, c.X))), x1 = (int)Math.Min(W - 1, Math.Max(a.X, Math.Max(b.X, c.X)));
        int y0 = (int)Math.Max(0, Math.Min(a.Y, Math.Min(b.Y, c.Y))), y1 = (int)Math.Min(H - 1, Math.Max(a.Y, Math.Max(b.Y, c.Y)));
        float area = (b.X - a.X) * (c.Y - a.Y) - (c.X - a.X) * (b.Y - a.Y); if (Math.Abs(area) < 1e-6) continue;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
            {
                float w0 = ((b.X - x) * (c.Y - y) - (c.X - x) * (b.Y - y)) / area, w1 = ((c.X - x) * (a.Y - y) - (a.X - x) * (c.Y - y)) / area, w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                float d = w0 * a.Z + w1 * b.Z + w2 * c.Z; if (d >= depth[y * W + x]) continue;
                Color col = Color.FromArgb(230, 200, 175);
                if (tex != null)
                {
                    var u = w0 * uv[0] + w1 * uv[1] + w2 * uv[2];
                    col = tex.GetPixel(Math.Clamp((int)(u.X * tex.Width), 0, tex.Width - 1), Math.Clamp((int)(u.Y * tex.Height), 0, tex.Height - 1));
                    if (col.A < 26) continue;
                }
                depth[y * W + x] = d;
                image.SetPixel(view * W + x, y, Color.FromArgb((int)(col.R * lit), (int)(col.G * lit), (int)(col.B * lit)));
            }
    }
}
image.Save(args[1], ImageFormat.Png);
Console.WriteLine("picture: " + args[1]);
