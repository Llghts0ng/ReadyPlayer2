// Step 6d-1 (plan: docs/research/dragonborn-combat-in-minecraft.md, confirmed by the owner, November 20, 2026): the stand-ins
// Skyrim places for the Minecraft mobs near the visiting Dragonborn, so Skyrim's own combat (reach, swing timing, power and
// sneak attacks, arrows, spells) can hit them. The plugin gives each its name and size, moves it with its mob and hides it
// (adapters/skyrim/src/McMobs.cpp). Records of our own; Skyrim's races are referenced, never copied.
// - A plain level-1 Nord with no gear, no dialogue, no factions and no AI packages: for villagers and traders, so they can
//   be talked to later (owner, November 22, 2026).
// - The same as a wolf (6d-2 polish, owner's idea, November 22, 2026): for every other mob, so Skyrim shows its name with no
//   "Talk" prompt, as for its own creatures: for low, wide mobs (animals, spiders).
// - The same as a draugr (owner's test of 0.98: a wolf scaled to a zombie's height was so long that swords hit from far away):
//   for tall, narrow mobs (zombies, skeletons, creepers, endermen); no "Talk" prompt either.

using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Cache;
using Mutagen.Bethesda.Skyrim;

namespace ReadyPlayer2.Importer;

static class MobStandIn
{
    // Fixed local form IDs, so the Skyrim plugin can find them (McMobs.cpp kStandInLocalId, kCreatureStandInLocalId).
    public const uint StandInId = 0xE00;
    public const uint CreatureStandInId = 0xE01;
    public const uint TallStandInId = 0xE02;

    static readonly FormKey NordRace = new(ModKey.FromFileName("Skyrim.esm"), 0x013746);
    const string CreatureRaceEditorId = "WolfRace";
    const string TallRaceEditorId = "DraugrRace";
    static FormKey? creatureRace, tallRace;

    /// Finds the creature race in the player's own Skyrim (by its editor ID), before Add.
    public static void FindRaces(ILinkCache links)
    {
        creatureRace = FindRace(links, CreatureRaceEditorId);
        tallRace = FindRace(links, TallRaceEditorId);
    }

    static FormKey FindRace(ILinkCache links, string editorId)
    {
        if (!links.TryResolve<IRaceGetter>(editorId, out var race) || race.FormKey.ModKey != ModKey.FromFileName("Skyrim.esm"))
            throw new InvalidOperationException($"{editorId} is not in this Skyrim's Skyrim.esm");
        Console.WriteLine($"Minecraft mob stand-in race: {race.FormKey} = {race.EditorID}");
        return race.FormKey;
    }

    static Npc Make(SkyrimMod mod, uint id, string editorId, FormKey race)
    {
        var npc = new Npc(new FormKey(mod.ModKey, id), SkyrimRelease.SkyrimSE)
        {
            EditorID = editorId,
            Name = "Minecraft mob",
            Height = 1.0f,
            Weight = 50.0f,
        };
        npc.Race.SetTo(race);
        npc.Configuration.Level = new NpcLevel { Level = 1 };
        npc.Configuration.HealthOffset = 0;
        npc.AIData.Aggression = Aggression.Unaggressive;
        npc.AIData.Confidence = Confidence.Cowardly;
        npc.AIData.Responsibility = Responsibility.NoCrime;
        mod.Npcs.Add(npc);
        return npc;
    }

    public static void Add(SkyrimMod mod)
    {
        var creature = creatureRace ?? throw new InvalidOperationException("MobStandIn.FindRaces was not called");
        Make(mod, StandInId, "RP2_MinecraftMobStandIn", NordRace);
        Make(mod, CreatureStandInId, "RP2_MinecraftCreatureStandIn", creature);
        var tall = tallRace ?? throw new InvalidOperationException("MobStandIn.FindRaces was not called");
        Make(mod, TallStandInId, "RP2_MinecraftTallStandIn", tall);
        Console.WriteLine($"Minecraft mob stand-in for tall mobs at {TallStandInId:X} (race {tall})");
        Console.WriteLine($"Minecraft mob stand-ins: a person at {StandInId:X} (race {NordRace}), a creature at {CreatureStandInId:X} (race {creature})");
    }
}
