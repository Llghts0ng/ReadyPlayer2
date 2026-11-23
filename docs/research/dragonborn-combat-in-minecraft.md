# The Dragonborn's combat in Minecraft (research, November 20, 2026)

Status: DECIDED (owner confirmed the plan, November 20, 2026: "go ahead"). Builds on master design 4.11 (translation, home
authority), 4.12 (damage and death across worlds) and principle 5 (the avatar keeps its home game's attack pace and
abilities; the world sets terrain and damage units).

## Goal

While the Dragonborn visits Minecraft, he fights the Skyrim way and Minecraft's mobs fight back the Minecraft way:
- his sword, axe, bow, power attacks, sneak attacks, spells and shouts hurt Minecraft mobs, with Skyrim's own reach,
  timing, perks, criticals and stagger deciding the hit, and Minecraft deciding what a hit does to a mob (hurt flash,
  knockback, death, drops, kill credit);
- zombies, skeletons, creepers and the rest hurt him, with Skyrim's own armour, blocking, perks, hit reaction and sounds
  deciding what a hit does to him; his health is Skyrim's, shown on Skyrim's HUD (done in 6c-1).

## What already exists

- Steve's combat in Skyrim (5e-2, passed): the same problem in the other direction. Skyrim's people near Steve are listed
  for Minecraft, which places an invisible stand-in for each, so Minecraft's own combat hits them; results come back as
  events and land through Skyrim's own melee hit code; hits on Skyrim's hidden player are refunded and sent to Minecraft.
  Code: `SteveCombat.cpp`, `SkyrimCombat.java`, `SkyrimActorEntity.java`, the actor table and event ring in the avatar link.
- The Dragonborn on Minecraft's terrain (5d-7): Skyrim moves him in a space cell built from Minecraft's blocks, so Skyrim's
  physics, projectiles and spells already have Minecraft's ground to hit.
- His Skyrim HUD, menus, keys and mouse in Minecraft (6c): left click attacks, right click blocks, his spells are equipped
  in his menus. Skyrim's enemy health bar is still shown on his HUD.
- The Dragonborn's shout in Minecraft (Phase 1): pushes mobs, with Skyrim's sampled sound.

## Recommended method: the mirror of Steve's combat (PROPOSED)

**His attacks: Skyrim decides the hit, Minecraft decides what it does.**
1. Minecraft lists the mobs near him (type, place, facing, size, health) every tick, into a new mob table in the avatar
   link (Minecraft to Skyrim).
2. Skyrim keeps an invisible stand-in actor for each, at the same place in the space cell, sized to the mob, with no AI
   (it never moves or acts by itself; Skyrim moves it to follow the mob). Skyrim's own combat then works on them unchanged:
   melee reach and swing timing, power and sneak attacks, arrows and spell projectiles (which fly in the space cell and hit
   the stand-ins' collision), area spells and shouts.
3. Each hit Skyrim lands on a stand-in (its own hit event: damage, weapon or spell, power or sneak attack, blocked) goes to
   Minecraft as a damage share and type (4.12 item 1: a share of a standard character's health, 100 in Skyrim, 20 in
   Minecraft, as for Steve), and Minecraft applies it to the mob from the player as attacker: hurt flash, knockback,
   death, drops and kill credit work the Minecraft way.
4. The stand-in carries the mob's name and health share, so Skyrim's own crosshair name and enemy health bar show
   "Zombie" and its Minecraft health.

**Their attacks: Minecraft decides the hit, Skyrim decides what it does.**
5. When a mob hits the Minecraft player while he visits (melee, arrow, explosion, fire, lava, drowning; fall damage is
   already Skyrim's), Minecraft cancels its own damage and sends the share and type to Skyrim.
6. Skyrim lands it on him through its own hit code from that mob's stand-in, so his armour rating, blocking (only when
   facing the attacker), perks and resistances, hit reaction, stagger, blood and sounds work the Skyrim way.
7. Death (4.12 items 5 and 10, DECIDED by the owner, November 22, 2026: the visited world's normal rules, no special
   visitor rule): Skyrim keeps him from dying while he visits (a Skyrim death reloads a save); when his health runs out,
   Minecraft's player dies the normal Minecraft way: death screen with Respawn, Minecraft's death message, respawn at the
   bed he set or else the world spawn, and Skyrim follows him there. Items always drop on death in Minecraft (his Skyrim
   items too), but that is not built yet (owner: later). Skyrim's fall damage stays for now.

Why this method: it uses each game's own rules for its own side (principle 17, sample first, no rebuilt combat maths), and
the hard parts are already solved once in the other direction (stand-ins, the event ring, landing hits through native hit
code, death while visiting). The alternative, working out his hits in Minecraft from Skyrim's animation events (when a
swing lands) and copying Skyrim's damage formula, would rebuild perks, criticals, sneak multipliers, spells and projectiles
by hand: rejected for this reason.

## Steps (each tested by the owner)

1. **6d-1 stand-ins:** the mob table, and invisible stand-ins in Skyrim that follow the mobs. Test: look at a zombie (from
   Minecraft's window): Skyrim's crosshair shows "Zombie"; Shift+J shows the stand-ins (as it shows the terrain boxes).
2. **6d-2 his melee and bow:** his hits on stand-ins become Minecraft damage. Test: kill a zombie with a sword, a power
   attack and an arrow; it flashes, is knocked back, dies and drops its items; the enemy health bar goes down.
3. **6d-3 their attacks on him:** mob damage lands through Skyrim's hit code; his death rule. Test: let a zombie hit him
   (health bar drops, armour helps, blocking helps from the front), a skeleton shoot him, a creeper explode.
4. **6d-4 spells and shouts:** fire, frost and shock spells and area effects on stand-ins (burning mobs set on fire in
   Minecraft, frost slows), Unrelenting Force through the same path as other hits. Spell visuals in Minecraft come later
   with the effect player (postponed by the owner).

## Open questions and risks (UNVERIFIED until built)

- **The stand-in actor:** which base record (our plugin, made by the importer with Mutagen, adds one invisible NPC with no
  dialogue, in a hostile faction so hits are never crimes); whether a hidden actor (3D culled) still takes melee and
  projectile hits (its collision stays, rendering is off: expected to work); how many can exist cheaply (a few dozen near
  him).
- **Sizes:** Skyrim actors scale evenly, so wide mobs (spiders) and small ones (chickens) are approximate.
- **Balance (OPEN for the owner):** with the shares used for Steve, an iron sword (about 8 damage in Skyrim) does 1.6 of a
  zombie's 20 health in Minecraft (12 hits). The share rule may need a combat multiplier per direction; to tune by feel.
- **Multiplayer:** stand-ins are per player (each player's own Skyrim), as Steve's are; other players see the mob's
  Minecraft reaction.
- **Knockback on him:** Minecraft's knockback would move the Minecraft player, which follows Skyrim; Skyrim's own stagger
  is used instead (PROPOSED).

## Crash investigation (November 22, 2026; owner: research before more changes)

**What happened:** plugins 0.87 to 0.90 crashed six times in the owner's tests, always the same way (Crash Logger: access
violation at SkyrimSE.exe+0783642 in `MovementControllerNPC`, with our "Minecraft mob" stand-in as the actor), within
seconds of the first stand-ins appearing. Switching their AI off at once (0.88), placing them the Papyrus way and blocking
their movement (0.89), and waiting for their 3D and physics body before moving them (0.90) changed nothing. 0.90's log shows
three stand-ins made, ready within two frames, and following their mobs for about a second before the crash.

**Cause found (measured in our own log, November 22):** our visit code does not run on Skyrim's main thread. The plugin was
loaded on thread 8872 (the main thread), which also runs our frame-end code (pose sender, interface). Everything driven by our
keyboard-input listener, which is all of the visit (terrain boxes, water, moving him each frame, the stand-ins), ran on six
different threads in one session: Skyrim delivers input events on its worker threads. So the stand-ins were made and moved
while Skyrim's own threads were updating the same characters: a race, which fits a crash in their movement code every time.
It also explains old oddities (dev-notes 27: stray terrain boxes when placed while he walked, "suspected: a race").

**What others do (web research):** SKSE plugins do engine work (placing objects, changing the scene) only on the game's main
thread, usually by queueing it with SKSE's task interface (`SKSE::GetTaskInterface()->AddTask`); a known crash in another
plugin came from two threads racing to build the same part of a character, fixed by moving that work to the main thread.
Sources: https://github.com/ModiLogist/TheNewGentleman/issues/18,
https://github.com/EricRowles/in-their-shoes-mod/issues/15, https://github.com/absol89/TiltedEvolutionScriptFixes/pull/14.

**Is the stand-in approach still right?** Yes (PROPOSED): placing hidden actors is ordinary Skyrim modding (summons, multiplayer
mods' remote players are actors), and nothing in the reports points at the actors themselves, only at when and where we touch
them. The alternative (boxes for projectiles, melee from swing events) loses Skyrim's own melee and stays the fallback.

**Fix (DECIDED by the owner, November 22: "go ahead"; built in plugin 0.91):** move all of the visit's engine work onto the main thread: the input listener only notes that
a frame happened, and the work (terrain boxes, water, moving him, the stand-ins) runs once per frame on the main thread
(SKSE's task queue, or a hook on a main-thread update). The input injection itself stays where it is (it must run right after
each device's poll). Then retest the stand-ins, and recheck the terrain, water and his movement (they move to the main thread too).
