# Files added to the Skyrim install

Ready Player-2 tests Skyrim in a **separate test copy** at `C:\Games\Skyrim RP2` (Skyrim 1.6.1170, master
design 7.4). The owner's Steam install (`C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition`)
is never changed. To remove everything, delete the `C:\Games\Skyrim RP2` folder. Files added to the test
copy on top of the Steam files are listed here.

Settings files changed outside the game folder are listed in `docs/PROGRESS.md` (the
`bAlwaysActive` change, with backups).

| Date | File (relative to the Skyrim folder) | From | Why |
| --- | --- | --- | --- |
| 2026-11-14 | All Steam files | Copy of the Steam install (189 files, 19.3 GB) | Separate test copy (master design 7.4) |
| 2026-11-14 | 46 files overwritten in the copy only | Steam depots 489831, 489832, 489833 (manifests 8442952117333549665, 8042843504692938467, 1914580699073641964) | Downgrade to 1.6.1170 with Bethesda's own files |
| 2026-11-14 | `skse64_loader.exe` | skse.silverlock.org skse64_2_02_06.7z | SKSE 2.2.6: starts Skyrim with SKSE |
| 2026-11-14 | `skse64_1_6_1170.dll` | skse.silverlock.org skse64_2_02_06.7z | SKSE 2.2.6 for 1.6.1170 |
| 2026-11-14 | `Data\SKSE\Plugins\ReadyPlayer2.dll` | adapters/skyrim/build | Our plugin (adapters/skyrim) |
| 2026-11-14 | `steam_appid.txt` | Written by Claude | Lets Skyrim start outside Steam's library (content: 489830) |
| 2026-11-14 | `Data/SKSE/Plugins/versionlib-1-6-1170-0.bin` | Address Library All in One 13 (Nexus 32444, owner's download) | Address Library data for 1.6.1170 |
| 2026-11-14 | `Data/SKSE/Plugins/versionlib-1-6-1170-0-1.bin` | Same download | Second 1.6.1170 variant some plugins look for |
| 2026-11-14 | 124 files under `Data\Scripts\` (SKSE's compiled scripts and `Source\` copies) | skse.silverlock.org skse64_2_02_06.7z | SKSE 2.2.6 script support |

All SKSE script files added under `Data\Scripts\`:

- `Data\Scripts\activemagiceffect.pex`
- `Data\Scripts\actor.pex`
- `Data\Scripts\actorbase.pex`
- `Data\Scripts\actorvalueinfo.pex`
- `Data\Scripts\alias.pex`
- `Data\Scripts\ammo.pex`
- `Data\Scripts\apparatus.pex`
- `Data\Scripts\armor.pex`
- `Data\Scripts\armoraddon.pex`
- `Data\Scripts\art.pex`
- `Data\Scripts\book.pex`
- `Data\Scripts\camera.pex`
- `Data\Scripts\cell.pex`
- `Data\Scripts\colorcomponent.pex`
- `Data\Scripts\colorform.pex`
- `Data\Scripts\combatstyle.pex`
- `Data\Scripts\constructibleobject.pex`
- `Data\Scripts\defaultobjectmanager.pex`
- `Data\Scripts\enchantment.pex`
- `Data\Scripts\equipslot.pex`
- `Data\Scripts\faction.pex`
- `Data\Scripts\flora.pex`
- `Data\Scripts\form.pex`
- `Data\Scripts\formlist.pex`
- `Data\Scripts\formtype.pex`
- `Data\Scripts\game.pex`
- `Data\Scripts\gamedata.pex`
- `Data\Scripts\headpart.pex`
- `Data\Scripts\ingredient.pex`
- `Data\Scripts\input.pex`
- `Data\Scripts\keyword.pex`
- `Data\Scripts\leveledactor.pex`
- `Data\Scripts\leveleditem.pex`
- `Data\Scripts\leveledspell.pex`
- `Data\Scripts\location.pex`
- `Data\Scripts\magiceffect.pex`
- `Data\Scripts\math.pex`
- `Data\Scripts\modevent.pex`
- `Data\Scripts\netimmerse.pex`
- `Data\Scripts\objectreference.pex`
- `Data\Scripts\outfit.pex`
- `Data\Scripts\perk.pex`
- `Data\Scripts\potion.pex`
- `Data\Scripts\quest.pex`
- `Data\Scripts\race.pex`
- `Data\Scripts\scroll.pex`
- `Data\Scripts\shout.pex`
- `Data\Scripts\skse.pex`
- `Data\Scripts\soulgem.pex`
- `Data\Scripts\sound.pex`
- `Data\Scripts\sounddescriptor.pex`
- `Data\Scripts\spawnertask.pex`
- `Data\Scripts\spell.pex`
- `Data\Scripts\stringutil.pex`
- `Data\Scripts\textureset.pex`
- `Data\Scripts\treeobject.pex`
- `Data\Scripts\ui.pex`
- `Data\Scripts\uicallback.pex`
- `Data\Scripts\utility.pex`
- `Data\Scripts\weapon.pex`
- `Data\Scripts\weather.pex`
- `Data\Scripts\wornobject.pex`
- `Data\Scripts\Source\ActiveMagicEffect.psc`
- `Data\Scripts\Source\Actor.psc`
- `Data\Scripts\Source\ActorBase.psc`
- `Data\Scripts\Source\ActorValueInfo.psc`
- `Data\Scripts\Source\Alias.psc`
- `Data\Scripts\Source\Ammo.psc`
- `Data\Scripts\Source\Apparatus.psc`
- `Data\Scripts\Source\Armor.psc`
- `Data\Scripts\Source\ArmorAddon.psc`
- `Data\Scripts\Source\Art.psc`
- `Data\Scripts\Source\Book.psc`
- `Data\Scripts\Source\Camera.psc`
- `Data\Scripts\Source\Cell.psc`
- `Data\Scripts\Source\ColorComponent.psc`
- `Data\Scripts\Source\ColorForm.psc`
- `Data\Scripts\Source\CombatStyle.psc`
- `Data\Scripts\Source\ConstructibleObject.psc`
- `Data\Scripts\Source\DefaultObjectManager.psc`
- `Data\Scripts\Source\Enchantment.psc`
- `Data\Scripts\Source\EquipSlot.psc`
- `Data\Scripts\Source\Faction.psc`
- `Data\Scripts\Source\Flora.psc`
- `Data\Scripts\Source\Form.psc`
- `Data\Scripts\Source\FormList.psc`
- `Data\Scripts\Source\FormType.psc`
- `Data\Scripts\Source\Game.psc`
- `Data\Scripts\Source\GameData.psc`
- `Data\Scripts\Source\HeadPart.psc`
- `Data\Scripts\Source\Ingredient.psc`
- `Data\Scripts\Source\Input.psc`
- `Data\Scripts\Source\Keyword.psc`
- `Data\Scripts\Source\LeveledActor.psc`
- `Data\Scripts\Source\LeveledItem.psc`
- `Data\Scripts\Source\LeveledSpell.psc`
- `Data\Scripts\Source\Location.psc`
- `Data\Scripts\Source\MagicEffect.psc`
- `Data\Scripts\Source\Math.psc`
- `Data\Scripts\Source\ModEvent.psc`
- `Data\Scripts\Source\NetImmerse.psc`
- `Data\Scripts\Source\ObjectReference.psc`
- `Data\Scripts\Source\Outfit.psc`
- `Data\Scripts\Source\Perk.psc`
- `Data\Scripts\Source\Potion.psc`
- `Data\Scripts\Source\Quest.psc`
- `Data\Scripts\Source\Race.psc`
- `Data\Scripts\Source\Scroll.psc`
- `Data\Scripts\Source\Shout.psc`
- `Data\Scripts\Source\SKSE.psc`
- `Data\Scripts\Source\SoulGem.psc`
- `Data\Scripts\Source\Sound.psc`
- `Data\Scripts\Source\SoundDescriptor.psc`
- `Data\Scripts\Source\SpawnerTask.psc`
- `Data\Scripts\Source\Spell.psc`
- `Data\Scripts\Source\StringUtil.psc`
- `Data\Scripts\Source\TextureSet.psc`
- `Data\Scripts\Source\TreeObject.psc`
- `Data\Scripts\Source\UI.psc`
- `Data\Scripts\Source\UICallback.psc`
- `Data\Scripts\Source\Utility.psc`
- `Data\Scripts\Source\Weapon.psc`
- `Data\Scripts\Source\Weather.psc`
- `Data\Scripts\Source\WornObject.psc`
