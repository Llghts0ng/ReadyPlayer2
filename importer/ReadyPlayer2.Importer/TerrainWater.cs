// Step 5d-8 (plan: docs/research/minecraft-water-in-skyrim.md, confirmed by the owner, November 19, 2026): Minecraft's
// water as Skyrim water, so the visiting Dragonborn swims the Skyrim way. Skyrim's own placed water (measured in
// Skyrim.esm: Water1024.nif) is an activator with a water type whose mesh holds a water-shader plane and an invisible box
// on Havok's water layer (a phantom); Skyrim treats whoever is inside the box as in water, with the box's top as the
// surface. These are our own generated meshes of the same make-up, one per size, since objects only scale evenly:
// widths 1 to 16 blocks along Skyrim's x and y, depths 1 to 16 blocks (5 x 5 x 5 = 125 activators). Each mesh's origin
// is the centre of its surface; the box hangs below it. The water type is Skyrim's own record, referenced, not copied.

using System.Numerics;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;
using Noggog;
using NiflySharp;
using NiflySharp.Blocks;
using NiflySharp.Enums;
using NiflySharp.Structs;

namespace ReadyPlayer2.Importer;

static class TerrainWater
{
    // Fixed local form IDs, so the Skyrim plugin can find them (adapters/skyrim/src/McWater.cpp).
    public const uint FirstWaterId = 0xD00;  // + (x * 5 + y) * 5 + z: size indices (2^i blocks) along Skyrim's x, y, and depth
    public const int Sizes = 5;              // 1, 2, 4, 8, 16 blocks
    public const uint BigWaterId = 0xD80;    // the one big swim piece (plugin 0.58, McWater.cpp kBigWaterLocalId)
    public const int BigWidthBlocks = 512, BigDepthBlocks = 384;  // 384: Minecraft's whole world height (owner, November 19: "make it deep")
    const float BlockUnits = 70f;
    const float HavokScale = 1f / 69.99125f;

    // Skyrim.esm's DefaultIntWaterWaistHeightStill: the still interior water Skyrim's own interior pools use (placed 71 times
    // with Water1024.nif in Skyrim.esm). Our space is an interior cell.
    static readonly FormKey WaterType = new(ModKey.FromFileName("Skyrim.esm"), 0x0CC7B4);

    public static List<string> Add(SkyrimMod mod, string dataFolder)
    {
        var written = new List<string>();
        for (int x = 0; x < Sizes; x++)
        for (int y = 0; y < Sizes; y++)
        for (int z = 0; z < Sizes; z++)
        {
            var size = new Vector3(1 << x, 1 << y, 1 << z) * BlockUnits;
            string meshRel = $@"readyplayer2\terrain\water_{x}{y}{z}.nif";
            WriteWater(Path.Combine(dataFolder, "meshes", meshRel), size);
            written.Add(@"Data\meshes\" + meshRel);
            var acti = new Mutagen.Bethesda.Skyrim.Activator(new FormKey(mod.ModKey, FirstWaterId + (uint)((x * Sizes + y) * Sizes + z)), SkyrimRelease.SkyrimSE)
            {
                EditorID = $"RP2_TerrainWater{x}{y}{z}",
                Model = new Model { File = meshRel },
                ObjectBounds = new ObjectBounds
                {
                    First = new P3Int16((short)-Math.Ceiling(size.X / 2), (short)-Math.Ceiling(size.Y / 2), (short)-Math.Ceiling(size.Z)),
                    Second = new P3Int16((short)Math.Ceiling(size.X / 2), (short)Math.Ceiling(size.Y / 2), 0),
                },
            };
            acti.WaterType.SetTo(WaterType);
            mod.Activators.Add(acti);
        }
        Console.WriteLine($"Minecraft water: {Sizes * Sizes * Sizes} water objects from {FirstWaterId:X} (water type {WaterType})");

        // Plugin 0.58 (owner's choice, November 19): one big swim piece, 512 x 512 blocks and 384 deep (64 until 0.60), the same make-up.
        // The space re-centres him within 150 blocks of its middle, so a piece there covers every place he can be and he
        // never crosses into or out of another piece while swimming (each crossing cost Skyrim one frame of water).
        {
            var size = new Vector3(BigWidthBlocks, BigWidthBlocks, BigDepthBlocks) * BlockUnits;
            const string meshRel = @"readyplayer2\terrain\water_big.nif";
            WriteWater(Path.Combine(dataFolder, "meshes", meshRel), size);
            written.Add(@"Data\meshes\" + meshRel);
            var acti = new Mutagen.Bethesda.Skyrim.Activator(new FormKey(mod.ModKey, BigWaterId), SkyrimRelease.SkyrimSE)
            {
                EditorID = "RP2_TerrainWaterBig",
                Model = new Model { File = meshRel },
                ObjectBounds = new ObjectBounds
                {
                    First = new P3Int16((short)-(size.X / 2), (short)-(size.Y / 2), (short)-size.Z),
                    Second = new P3Int16((short)(size.X / 2), (short)(size.Y / 2), 0),
                },
            };
            acti.WaterType.SetTo(WaterType);
            mod.Activators.Add(acti);
            Console.WriteLine($"Minecraft water: the big swim piece {BigWidthBlocks} x {BigWidthBlocks} x {BigDepthBlocks} blocks at {BigWaterId:X}");
        }
        return written;
    }

    // Built like Skyrim's Water1024.nif (measured): BSFadeNode root with BSX flags 130; a bhkSPCollisionObject (flags 129)
    // holding a bhkSimpleShapePhantom on layer SKYL_WATER, whose shape is a bhkTransformShape moving a bhkBoxShape down by
    // half its depth (the box's top is the surface); a BSMultiBoundNode with one flat BSTriShape and a BSWaterShaderProperty.
    static void WriteWater(string path, Vector3 size)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        var version = NiVersion.GetSSE();
        var nif = new NifFile(version, false);
        var root = new BSFadeNode { Name = new NiStringRef("RP2Water") };
        nif.AddBlock(root);
        nif.GetBlockIndex(root, out int rootIndex);

        var bsx = new BSXFlags { Name = new NiStringRef("BSX"), IntegerData = 130 };
        root.ExtraDataList ??= new NiBlockRefArray<NiExtraData>();
        root.ExtraDataList.AddBlockRef(nif.AddBlock(bsx));

        // The swimmable volume.
        var half = size / 2f * HavokScale;
        int boxIndex = nif.AddBlock(new bhkBoxShape
        {
            Dimensions = half,
            Radius = 0.1f,
            Material = new HavokMaterial { Material_SHM = SkyrimHavokMaterial.SKY_HAV_MAT_STONE },
        });
        int moveIndex = nif.AddBlock(new bhkTransformShape
        {
            Shape = new NiBlockRef<bhkShape>(boxIndex),
            Material = new HavokMaterial { Material_SHM = SkyrimHavokMaterial.SKY_HAV_MAT_STONE },
            // Havok's matrix: translation in the fourth column (Water1024.nif: M34 = minus half its depth).
            Transform = new Matrix44 { M11 = 1f, M22 = 1f, M33 = 1f, M34 = -half.Z },
        });
        var filter = new HavokFilter { Layer_SL = SkyrimLayer.SKYL_WATER };
        int phantomIndex = nif.AddBlock(new bhkSimpleShapePhantom
        {
            Shape = new NiBlockRef<bhkShape>(moveIndex),
            HavokFilter = filter,
            Transform = new Matrix44 { M11 = 1f, M22 = 1f, M33 = 1f },
        });
        var collision = new bhkSPCollisionObject
        {
            Flags = bhkCOFlags.ACTIVE | bhkCOFlags.SYNC_ON_UPDATE,
            Body = new NiBlockRef<bhkWorldObject>(phantomIndex),
            Target = new NiBlockPtr<NiAVObject>(rootIndex),
        };
        root.CollisionObject = new NiBlockRef<NiCollisionObject>(nif.AddBlock(collision));

        // The visible surface (seen in Skyrim's window only; Minecraft draws its own water).
        var h = size / 2f;
        var vertices = new List<Vector3> { new(-h.X, -h.Y, 0f), new(h.X, -h.Y, 0f), new(h.X, h.Y, 0f), new(-h.X, h.Y, 0f) };
        var normals = Enumerable.Repeat(Vector3.UnitZ, 4).ToList();
        float su = size.X / BlockUnits, sv = size.Y / BlockUnits;
        var uvs = new List<TexCoord> { new(0f, sv), new(su, sv), new(su, 0f), new(0f, 0f) };
        var triangles = new List<Triangle> { new(0, 1, 2), new(0, 2, 3) };
        var shape = new BSTriShape { IsSkinned = false };
        shape.Create(version, vertices, triangles, uvs, normals);
        shape.Name = new NiStringRef("RP2WaterSurface");
        shape.CalcTangentSpace();
        shape.UpdateBounds();
        var shader = new BSWaterShaderProperty
        {
            ShaderFlags_SSPF1 = SkyrimShaderPropertyFlags1.ZBuffer_Test,
            ShaderFlags_SSPF2 = SkyrimShaderPropertyFlags2.ZBuffer_Write,
            UVOffset = new TexCoord(0f, 0f),
            UVScale = new TexCoord(1f, 1f),
            // As Water1024.nif (196): depth, reflections, refractions.
            WaterShaderFlags = WaterShaderPropertyFlags.DEPTH | WaterShaderPropertyFlags.REFLECTIONS | WaterShaderPropertyFlags.REFRACTIONS,
        };
        shape.ShaderPropertyRef = new NiBlockRef<BSShaderProperty>(nif.AddBlock(shader));
        int shapeIndex = nif.AddBlock(shape);

        int boundDataIndex = nif.AddBlock(new BSMultiBoundOBB
        {
            Center = Vector3.Zero,
            Size = new Vector3(h.X, h.Y, 0f),
            Rotation = new Matrix33 { M11 = 1f, M22 = 1f, M33 = 1f },
        });
        int boundIndex = nif.AddBlock(new BSMultiBound { Data = new NiBlockRef<BSMultiBoundData>(boundDataIndex) });
        var boundNode = new BSMultiBoundNode
        {
            MultiBound = new NiBlockRef<BSMultiBound>(boundIndex),
            CullingMode = BSCPCullingType.CULL_ALLPASS,
            Flags_ui = 14,
        };
        boundNode.Children = new NiBlockRefArray<NiAVObject>();
        boundNode.Children.AddBlockRef(shapeIndex);
        int boundNodeIndex = nif.AddBlock(boundNode);
        root.Children ??= new NiBlockRefArray<NiAVObject>();
        root.Children.AddBlockRef(boundNodeIndex);
        root.Flags_ui = 2062;

        shape.CalcDataSizes(version);
        nif.Save(path, new NifFileSaveOptions());
    }
}
