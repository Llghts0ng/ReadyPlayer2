# Ability format, version 0.2

*Status: PROPOSED. The first piece of the common language (master design 4.3). Machine-checkable
version: [ability.schema.json](ability.schema.json).*

An **ability** is something an avatar can do in any world, described without reference to any one
game. Each game's adapter turns it into native behavior, scaled and limited by that world's rules
(master design 4.2). Versions 0.1 and 0.2 cover exactly what the Dragonborn's shout needs; later
versions add effects as abilities need them.

Ability files are data that the project ships or samples, so they are JSON. Messages sent between
running programs (hub, Nexus, adapters) are a separate part of the protocol and will use Protobuf
(master design 4.1).

## Units

All numbers use these neutral units. Adapters convert them.

| Quantity | Unit | Minecraft adapter |
| --- | --- | --- |
| Distance | meters | 1 block = 1 meter |
| Angle | degrees | as is |
| Time | seconds | 20 ticks = 1 second |
| Damage | share of a **standard character's** full health in the host world (0.1 = 10%) | standard player health is 20 (10 hearts), so 0.1 = 2 health = 1 heart |
| Push | speed in meters per second, given to the target at the moment of the hit | divided by 20, because Minecraft speeds are blocks per tick |

Using a share of health means damage feels the same relative to each world: 10% of a Minecraft
player's health and 10% of a standard Skyrim character's health (master design 4.12).

## Structure

```
ability
├── format         "readyplayer2.ability/0.2"
├── id             short machine name, e.g. "force_shout"
├── display_name   what players see
├── voice          optional: the avatar's spoken lines (see "Voice")
└── words[]        one or more stages; holding the ability key longer reaches later words
    ├── name             what players see for this word
    ├── charge_seconds   how long the key must be held to reach this word (first word: 0)
    ├── cooldown_seconds wait before the ability can be used again after this word fires
    ├── target           which things the word affects
    │   ├── shape          "cone" (the only shape in 0.1): in front of the user
    │   ├── range_m        how far the cone reaches
    │   └── angle_degrees  the cone's full width
    ├── sounds[]         sound names to play when the word fires (see "Sounds")
    └── effects[]        what happens to each target (see "Effects")
```

A word fires when the key is released, or by itself once the last word is reached. The adapter
decides timing and hits on its server, so every player sees the same result.

## Effects (the vocabulary)

| `type` | Fields | Meaning |
| --- | --- | --- |
| `damage` | `share` | Hurts the target by this share of a standard character's health. |
| `knockback` | `speed_mps`, `lift_mps` | Pushes the target away from the user at this speed, plus this upward speed. Adapters may reduce the push for distant targets. |

Planned for later versions, not yet defined: `spawn_object`, `remove_object`, `apply_status`
(master design 4.3).

**Conditions.** In 0.1 an effect in a file always applies. Sampled abilities can carry
per-target conditions from their source game (for example Skyrim's "target is immune to strong
pushes"). For now those are evaluated inside the adapter that samples them (master design 8.2). A
game-neutral way to write conditions is an open item for version 0.2.

## Sounds

A sound is a name in the host game's sound naming scheme, for example
`minecraft:entity.wind_charge.wind_burst`, or a sampled sound such as
`rp2skyrim:vocshoutfxunrelentingforcethundera` that the importer placed in the player's cache.
Every player in a session owns every game used in it (master design principle 16), so every player
has every sampled sound; there are no fallback sounds. A game-neutral sound reference is an open
item for a later version.

## Voice

Optional. The avatar's spoken lines, as sound names (see "Sounds"):

| Field | Played when |
| --- | --- |
| `tap` | the ability fires on its first word |
| `charge` | the user keeps holding past the first word |
| `release` | the ability fires after charging; an object keyed by the number of words reached, from `"2"` |

Example from a sampled Skyrim shout: `tap` is "FUS!", `charge` is the drawn-out "FUS...", and
`release` holds "RO!" for 2 words and "RO DAH!" for 3. Which voice is used (for example a male or
female voice) belongs to the avatar, not the ability, so adapters pick the lines for the avatar's
voice when they build the ability.

## Example

An example ability ([examples/force_shout.json](examples/force_shout.json)). It is a test file only;
real shouts come from sampled game data:

```json
{
	"format": "readyplayer2.ability/0.2",
	"id": "force_shout",
	"display_name": "Force Shout",
	"words": [
		{
			"name": "Force",
			"charge_seconds": 0,
			"cooldown_seconds": 5,
			"target": { "shape": "cone", "range_m": 10, "angle_degrees": 70 },
			"sounds": ["minecraft:entity.ender_dragon.growl", "minecraft:entity.wind_charge.wind_burst"],
			"effects": [
				{ "type": "damage", "share": 0.1 },
				{ "type": "knockback", "speed_mps": 50, "lift_mps": 10 }
			]
		}
	]
}
```

## Where this is used

- `content/abilities/*.json`: game-neutral abilities shipped with the project (none yet).
- The Minecraft adapter's Skyrim translator produces the same structure in memory from a sampled
  shout (`adapters/minecraft/.../sampling/SkyrimShoutTranslator.java`).

## Changes

- 0.1 (2026-11-13): first version, covering one multi-word shout.
- 0.2 (2026-11-13): optional `voice` (tap, charge, release lines).
