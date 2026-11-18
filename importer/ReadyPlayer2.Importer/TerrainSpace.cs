// Step 5d-7a (docs/research/minecraft-terrain-in-skyrim.md; plan confirmed by the owner, November 18, 2026): the empty
// interior cell where the Dragonborn stands while he visits Minecraft, and the set of boxes Skyrim builds Minecraft's
// terrain from. Skyrim objects can only be scaled evenly, so a box of any size cannot be made by stretching one: the set
// holds every combination of power-of-two sizes from 1/16 of a block to 16 blocks per side (9 x 9 x 9 = 729 statics).
// The boxes are our own generated shapes with a box collision; for now they show the sampled stone texture, tiled once
// per block, so the owner can compare the shapes with Minecraft (TEMPORARY look; nobody sees Skyrim during a real trip).

using System.Numerics;
using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;
using Noggog;

namespace ReadyPlayer2.Importer;

static class TerrainSpace
{
    // Fixed local form IDs, so the Skyrim plugin can find them (adapters/skyrim/src/McBlockCollision.cpp).
    public const uint CellId = 0x980;
    public const uint MarkerId = 0x981;
    public const uint FirstBoxId = 0xA00;  // + (x * 9 + y) * 9 + z, each the size index along Skyrim's x, y, z
    const int Sizes = 9;                   // 2^0 .. 2^8 sixteenths of a block
    const float UnitsPerSixteenth = 70f / 16f;

    static readonly FormKey MarkerBase = new(ModKey.FromFileName("Skyrim.esm"), 0x000032);  // COCMarkerHeading

    /// Adds the cell and the box set to the plugin and writes the box meshes. Returns the files written.
    public static List<string> Add(SkyrimMod mod, string dataFolder)
    {
        var written = new List<string>();
        var release = SkyrimRelease.SkyrimSE;
        for (int x = 0; x < Sizes; x++)
        for (int y = 0; y < Sizes; y++)
        for (int z = 0; z < Sizes; z++)
        {
            var size = new Vector3(1 << x, 1 << y, 1 << z) * UnitsPerSixteenth;
            string meshRel = $@"readyplayer2\terrain\box_{x}{y}{z}.nif";
            BlockSampler.WriteBox(Path.Combine(dataFolder, "meshes", meshRel), size, BlockSampler.StoneTexture, BlockSampler.StoneNormal, tile: true, quiet: true);
            written.Add(@"Data\meshes\" + meshRel);
            var stat = new Static(new FormKey(mod.ModKey, FirstBoxId + (uint)((x * Sizes + y) * Sizes + z)), release)
            {
                EditorID = $"RP2_TerrainBox{x}{y}{z}",
                Model = new Model { File = meshRel },
                // Outdoors Skyrim hides (culls) anything whose bounds are zero.
                ObjectBounds = new ObjectBounds
                {
                    First = new P3Int16((short)-Math.Ceiling(size.X / 2), (short)-Math.Ceiling(size.Y / 2), (short)-Math.Ceiling(size.Z / 2)),
                    Second = new P3Int16((short)Math.Ceiling(size.X / 2), (short)Math.Ceiling(size.Y / 2), (short)Math.Ceiling(size.Z / 2)),
                },
            };
            mod.Statics.Add(stat);
        }

        var cell = new Cell(new FormKey(mod.ModKey, CellId), release)
        {
            EditorID = "RP2_MinecraftSpace",
            Name = "Ready Player-2 Minecraft space",
            Flags = Cell.Flag.IsInteriorCell | Cell.Flag.CantTravelFromHere,
            // Bright and even, so the owner can see the box shapes during the test.
            Lighting = new CellLighting
            {
                AmbientColor = System.Drawing.Color.FromArgb(150, 150, 150),
                DirectionalColor = System.Drawing.Color.FromArgb(200, 200, 190),
                DirectionalRotationXY = 30,
                DirectionalRotationZ = 60,
                FogNearColor = System.Drawing.Color.FromArgb(120, 160, 220),
                FogFarColor = System.Drawing.Color.FromArgb(120, 160, 220),
                FogNear = 0f,
                FogFar = 20000f,
                FogPower = 1f,
                FogMax = 0.5f,
                LightFadeBegin = 0f,
                LightFadeEnd = 20000f,
            },
        };
        var marker = new PlacedObject(new FormKey(mod.ModKey, MarkerId), release)
        {
            EditorID = "RP2_MinecraftSpaceArrival",
            Placement = new Placement { Position = new P3Float(0f, 0f, 0f), Rotation = new P3Float(0f, 0f, 0f) },
        };
        marker.Base.SetTo(MarkerBase);
        cell.Persistent.Add(marker);

        // Interior cells are filed in blocks and sub-blocks by the last two decimal digits of their form ID (as the holding
        // cell); join a group that already exists.
        int block = (int)(CellId % 10), subBlock = (int)(CellId / 10 % 10);
        var cellBlock = mod.Cells.Records.FirstOrDefault(b => b.BlockNumber == block);
        if (cellBlock == null)
        {
            cellBlock = new CellBlock { BlockNumber = block, GroupType = GroupTypeEnum.InteriorCellBlock, SubBlocks = new ExtendedList<CellSubBlock>() };
            mod.Cells.Records.Add(cellBlock);
        }
        var sub = cellBlock.SubBlocks.FirstOrDefault(s => s.BlockNumber == subBlock);
        if (sub == null)
        {
            sub = new CellSubBlock { BlockNumber = subBlock, GroupType = GroupTypeEnum.InteriorCellSubBlock, Cells = new ExtendedList<Cell>() };
            cellBlock.SubBlocks.Add(sub);
        }
        sub.Cells.Add(cell);
        Console.WriteLine($"Minecraft space: {cell.FormKey} with arrival marker {marker.FormKey}; {Sizes * Sizes * Sizes} terrain boxes from {FirstBoxId:X}");
        return written;
    }
}
