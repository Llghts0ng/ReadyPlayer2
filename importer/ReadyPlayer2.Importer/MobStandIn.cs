// Step 6d-1 (plan: docs/research/dragonborn-combat-in-minecraft.md, confirmed by the owner, November 20, 2026): the stand-in
// Skyrim places for each Minecraft mob near the visiting Dragonborn, so Skyrim's own combat (reach, swing timing, power and
// sneak attacks, arrows, spells) can hit it. The plugin gives it its name and size, moves it with the mob and hides it
// (adapters/skyrim/src/McMobs.cpp). One record of our own: a plain level-1 Nord (Skyrim's own race, referenced, not
// copied) with no gear, no dialogue, no factions and no AI packages; nothing from Skyrim is copied into it.

using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;

namespace ReadyPlayer2.Importer;

static class MobStandIn
{
    // Fixed local form ID, so the Skyrim plugin can find it (McMobs.cpp kStandInLocalId).
    public const uint StandInId = 0xE00;

    static readonly FormKey NordRace = new(ModKey.FromFileName("Skyrim.esm"), 0x013746);

    public static void Add(SkyrimMod mod)
    {
        var npc = new Npc(new FormKey(mod.ModKey, StandInId), SkyrimRelease.SkyrimSE)
        {
            EditorID = "RP2_MinecraftMobStandIn",
            Name = "Minecraft mob",
            Height = 1.0f,
            Weight = 50.0f,
        };
        npc.Race.SetTo(NordRace);
        npc.Configuration.Level = new NpcLevel { Level = 1 };
        npc.Configuration.HealthOffset = 0;
        npc.AIData.Aggression = Aggression.Unaggressive;
        npc.AIData.Confidence = Confidence.Cowardly;
        npc.AIData.Responsibility = Responsibility.NoCrime;
        mod.Npcs.Add(npc);
        Console.WriteLine($"Minecraft mob stand-in: one NPC at {StandInId:X} (race {NordRace})");
    }
}
