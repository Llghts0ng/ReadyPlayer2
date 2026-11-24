// Step 6d-1 (plan: docs/research/dragonborn-combat-in-minecraft.md, confirmed by the owner, November 20, 2026): the mirror of
// Steve's combat. Minecraft lists the mobs near the visiting Dragonborn every tick (the mob table in the avatar link); here
// each gets an invisible stand-in actor at the same place in the space cell, so Skyrim's own combat can hit it with its own
// reach, timing, perks, arrows and spells (his hits reach Minecraft in step 6d-2).
//
// A stand-in is our plugin's plain NPC (RP2_MinecraftMobStandIn, made by the importer): it never acts by itself (AI off) and
// is moved, turned and sized to its mob every frame; it carries the mob's name and its health share, so Skyrim's own
// crosshair name and enemy health bar show the Minecraft mob. Its body is hidden (not drawn; its collision stays, so hits
// still land), shown with the terrain boxes (Shift+J) for tests.
//
// Step 6d-2, his hits: Skyrim decides the hit, Minecraft decides what it does. A stand-in has a big health pool that never
// regenerates, so every point Skyrim's combat takes off it (with his perks, sneak and power attacks, arrows and Skyrim's
// difficulty already applied) is measured here each frame. Skyrim's hit event on it says what kind of hit it was; the loss
// goes to Minecraft as Skyrim damage (PushInput kDragonHit), and Minecraft's server applies it to the mob with him as the
// attacker (hurt flash, knockback, death, drops, kill credit). The stand-in's health then follows the mob's again.

#include "McMobs.h"

#include <array>
#include <mutex>
#include <unordered_set>

#include "AvatarLink.h"
#include "DragonbornControls.h"
#include "McBlockCollision.h"
#include "McSpace.h"
#include "SteveCombat.h"

namespace McMobs
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr RE::FormID       kStandInLocalId = 0xE00;          // importer: MobStandIn.StandInId (a person: villagers, traders)
		constexpr RE::FormID       kCreatureStandInLocalId = 0xE01;  // importer: MobStandIn.CreatureStandInId (a wolf: low, wide mobs)
		constexpr RE::FormID       kTallStandInLocalId = 0xE02;      // importer: MobStandIn.TallStandInId (a draugr: tall, narrow mobs)
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr int              kCreatePerFrame = 4;
		// Step 6d-2. The pool is far bigger than any one Skyrim hit, so a hit is measured in full and a stand-in never dies by
		// Skyrim's rules; its health bar still shows the mob's share, never below kHealthFloor (0.1%, so 1000 points: an empty
		// bar to the eye, and more than any single Skyrim hit). Owner's test of 0.97: with 10000 and 1%, a killed rabbit's bar
		// stayed partly full (it showed the mob's last health, and the mob left the table before its health reached 0).
		constexpr float kStandInHealth = 1000000.0f;
		constexpr float kHealthFloor = 0.001f;
		constexpr float kEventWaitSeconds = 0.25f;  // a health loss waits this long for its hit event
		constexpr float kHoldSeconds = 0.6f;        // after a hit, the bar is not raised again until Minecraft has answered
		constexpr float kAfterHitSeconds = 10.0f;   // a loss with no hit event counts (magic over time) this long after his hit

		struct StandIn
		{
			RE::ObjectRefHandle ref;
			std::string         name;
			bool                setUp = false;  // AI off, name and size given (once its 3D has loaded)
			bool                ready = false;  // its 3D and physics body exist: it may be moved
			int                 waitFrames = 0;
			float               naturalHeight = 0.0f;  // its height at scale 1, in Skyrim units (measured once its 3D has loaded)
			// Step 6d-2
			float lastHealth = -1.0f;  // what this code left it at last frame (-1: not measured yet)
			float pending = 0.0f;      // health lost, waiting for its hit event
			float pendingAge = 0.0f;
			float hold = 0.0f;
			float sinceHit = 99.0f;    // seconds since his last hit event on it
		};

		// Skyrim's hit events whose attacker is the player, noted for the next frame (the sink may run on another thread).
		struct HitNote
		{
			RE::FormID    target = 0;
			std::uint16_t kind = AvatarLink::kDragonMelee;
			std::uint16_t flags = 0;
		};
		std::mutex           gHitLock;
		std::vector<HitNote> gHitNotes;
		std::vector<HitNote> gHitsThisFrame;
		int                  gHitsSent = 0, gHitsDropped = 0;
		float                gDamageSent = 0.0f;

		class HitSink final : public RE::BSTEventSink<RE::TESHitEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
			{
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (!a_event || !player || !a_event->target || a_event->cause.get() != player) return RE::BSEventNotifyControl::kContinue;
				HitNote note;
				note.target = a_event->target->GetFormID();
				if (a_event->projectile != 0) {
					note.kind = AvatarLink::kDragonProjectile;
				} else if (auto* source = RE::TESForm::LookupByID(a_event->source)) {
					switch (source->GetFormType()) {
					case RE::FormType::Spell:
					case RE::FormType::Enchantment:
					case RE::FormType::Scroll:
					case RE::FormType::Ingredient:
					case RE::FormType::AlchemyItem:
						note.kind = AvatarLink::kDragonMagic;
						break;
					case RE::FormType::Weapon:
						// Owner's test of 0.97: arrows hit, but their events carried no projectile and were taken for melee.
						if (auto* weapon = source->As<RE::TESObjectWEAP>(); weapon && (weapon->IsBow() || weapon->IsCrossbow())) note.kind = AvatarLink::kDragonProjectile;
						break;
					default:
						break;
					}
				}
				if (a_event->flags.any(RE::TESHitEvent::Flag::kPowerAttack)) note.flags |= AvatarLink::kDragonPowerAttack;
				if (a_event->flags.any(RE::TESHitEvent::Flag::kSneakAttack)) note.flags |= AvatarLink::kDragonSneakAttack;
				if (a_event->flags.any(RE::TESHitEvent::Flag::kBashAttack)) note.flags |= AvatarLink::kDragonBash;
				std::lock_guard lock(gHitLock);
				if (gHitNotes.size() < 256) gHitNotes.push_back(note);
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		const char* KindName(std::uint16_t a_kind)
		{
			switch (a_kind) {
			case AvatarLink::kDragonMelee: return "melee";
			case AvatarLink::kDragonProjectile: return "projectile";
			case AvatarLink::kDragonMagic: return "magic";
			default: return "other";
			}
		}

		void SendHit(const AvatarLink::McMob& a_mob, std::uint16_t a_kind, std::uint16_t a_flags, float a_damage)
		{
			AvatarLink::PushInput(AvatarLink::InputType::kDragonHit, static_cast<std::uint16_t>(a_kind | (a_flags << 4)), a_mob.id,
				static_cast<std::int32_t>(a_damage * 100.0f), 0);
			++gHitsSent;
			gDamageSent += a_damage;
			SKSE::log::info("Minecraft mobs: he hit {} (id {}) for {:.1f} Skyrim damage ({}{}{}{}); its health {:.1f} of {:.1f}", a_mob.name, a_mob.id, a_damage,
				KindName(a_kind), (a_flags & AvatarLink::kDragonPowerAttack) ? ", power attack" : "", (a_flags & AvatarLink::kDragonSneakAttack) ? ", sneak attack" : "",
				(a_flags & AvatarLink::kDragonBash) ? ", bash" : "", a_mob.health, a_mob.maxHealth);
		}

		// Step 6d-2: what Skyrim's combat took off this stand-in since last frame, sent to Minecraft.
		void MeasureHits(RE::Actor* a_actor, StandIn& a_s, const AvatarLink::McMob& a_mob, float a_delta)
		{
			const float now = a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
			a_s.sinceHit += a_delta;
			if (a_s.lastHealth >= 0.0f && now < a_s.lastHealth - 0.01f) {
				if (a_s.pending <= 0.0f) a_s.pendingAge = 0.0f;
				a_s.pending += a_s.lastHealth - now;
			}
			const RE::FormID id = a_actor->GetFormID();
			const HitNote*   note = nullptr;
			for (const auto& n : gHitsThisFrame) {
				if (n.target == id) note = &n;  // the newest one this frame
			}
			if (note) a_s.sinceHit = 0.0f;
			if (a_s.pending <= 0.0f) return;
			a_s.pendingAge += a_delta;
			if (note) {
				SendHit(a_mob, note->kind, note->flags, a_s.pending);
			} else if (a_s.pendingAge < kEventWaitSeconds) {
				return;  // its hit event may come next frame
			} else if (a_s.sinceHit < kAfterHitSeconds) {
				SendHit(a_mob, AvatarLink::kDragonMagic, 0, a_s.pending);  // damage over time after his hit (spells, poison)
			} else {
				++gHitsDropped;
				SKSE::log::info("Minecraft mobs: {} (id {}) lost {:.1f} health with no hit from him; not sent", a_mob.name, a_mob.id, a_s.pending);
			}
			a_s.pending = 0.0f;
			a_s.hold = kHoldSeconds;
		}
		std::unordered_map<std::int32_t, StandIn> gStandIns;
		std::vector<AvatarLink::McMob>            gMobs;
		Clock::time_point                         gNextReport{};
		int                                       gCreated = 0, gRemoved = 0, gRefused = 0;

		// A person for villagers and traders (they can be talked to later; owner, November 22, 2026); for every other mob a
		// creature, so Skyrim shows no "Talk" prompt (owner's idea): a draugr for tall, narrow mobs, a wolf for low, wide ones
		// (owner's test of 0.98: a wolf scaled to a zombie's height was so long that swords hit it from far away).
		enum class Kind { kPerson, kTall, kWide };
		Kind KindOf(const AvatarLink::McMob& a_mob)
		{
			if (a_mob.flags & AvatarLink::kMobTalks) return Kind::kPerson;
			return a_mob.height >= 1.5f * a_mob.width ? Kind::kTall : Kind::kWide;
		}
		const char* KindName(Kind a_kind) { return a_kind == Kind::kPerson ? "person" : a_kind == Kind::kTall ? "draugr" : "wolf"; }
		RE::TESNPC* Base(Kind a_kind)
		{
			auto*              data = RE::TESDataHandler::GetSingleton();
			static RE::TESNPC* person = data->LookupForm<RE::TESNPC>(kStandInLocalId, kPlugin);
			static RE::TESNPC* wide = data->LookupForm<RE::TESNPC>(kCreatureStandInLocalId, kPlugin);
			static RE::TESNPC* tall = data->LookupForm<RE::TESNPC>(kTallStandInLocalId, kPlugin);
			return a_kind == Kind::kPerson ? person : a_kind == Kind::kTall ? tall : wide;
		}

		// Stand-ins are never deleted (owner's experiment, November 22, 2026, key N: disabling people is safe, but Disable plus
		// SetDelete crashed in their movement controller, the same crash as the visit's: a mob leaving range removed its
		// stand-in). A stand-in no longer needed is only disabled and kept here, and the next mob takes it again.
		std::vector<RE::ObjectRefHandle> gSpare;
		int                              gReused = 0;

		void Remove(StandIn& a_s)
		{
			if (auto ref = a_s.ref.get()) {
				ref->Disable();
				gSpare.push_back(a_s.ref);
			}
			++gRemoved;
		}

		// A spare stand-in made from a_base, enabled again, or nullptr when there is none.
		RE::Actor* TakeSpare(RE::TESNPC* a_base)
		{
			for (auto it = gSpare.begin(); it != gSpare.end();) {
				auto  ref = it->get();
				auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
				if (!actor || actor->IsDead()) {  // gone with its cell, or (never expected) killed by Skyrim: left alone
					it = gSpare.erase(it);
					continue;
				}
				if (actor->GetActorBase() != a_base) {
					++it;
					continue;
				}
				gSpare.erase(it);
				actor->Enable(false);
				++gReused;
				return actor;
			}
			return nullptr;
		}

		// The stand-in's health share follows its mob's, so Skyrim's enemy health bar shows the Minecraft mob's health. Never
		// below kHealthFloor (it must not die by Skyrim's rules; Minecraft decides deaths). Not raised while a hit is on its way
		// to Minecraft (a_hold), so the bar does not jump back up before the mob's new health arrives.
		void FollowHealth(RE::Actor* a_actor, const AvatarLink::McMob& a_mob, bool a_hold)
		{
			auto*       av = a_actor->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			if (max <= 0.0f || a_mob.maxHealth <= 0.0f) return;
			const float target = max * std::clamp(a_mob.health / a_mob.maxHealth, kHealthFloor, 1.0f);
			const float now = av->GetActorValue(RE::ActorValue::kHealth);
			if (target > now + 0.01f && !a_hold) av->RestoreActorValue(RE::ActorValue::kHealth, target - now);
			else if (target < now - 0.01f) av->DamageActorValue(RE::ActorValue::kHealth, now - target);
		}

		// Step 6d-2: the big pool, with no regeneration (a regenerating stand-in would hide small hits).
		void SetUpHealth(RE::Actor* a_actor)
		{
			auto* av = a_actor->AsActorValueOwner();
			av->SetBaseActorValue(RE::ActorValue::kHealth, kStandInHealth);
			av->SetBaseActorValue(RE::ActorValue::kHealRate, 0.0f);
			av->SetBaseActorValue(RE::ActorValue::kCombatHealthRegenMultiply, 0.0f);
		}

		// ---- Step 6d-3: Minecraft's hits on him, and his death -------------------------------------------------------------
		// Minecraft decides the hit (its mobs' attacks, hurt cooldown and difficulty; DragonbornCombat.java cancels its own damage
		// before armour and sends the rest here); Skyrim decides what it does to him: the hit comes from the attacker's stand-in
		// through Skyrim's own hit code (SteveCombat::ProcessHit), so his armour rating, blocking (only facing the attacker), perks,
		// hit reaction, stagger and sounds are Skyrim's. Damage crosses as a share of standard health (master design 4.12 item 1).
		// His death is Minecraft's (4.12 item 10, owner, November 22, 2026): Skyrim keeps him alive (essential; a Skyrim death
		// reloads a save), Minecraft's player dies the normal Minecraft way (death screen, message, respawn at his bed or the world
		// spawn), and McBlockCollision moves him there once Minecraft's player lives again.
		constexpr float kSkyrimPerMinecraftDamage = 5.0f;  // 100 / 20, as SteveCombat.cpp and SkyrimCombat.java
		constexpr float kKillerMemorySeconds = 3.0f;       // a hit this recent is what killed him
		constexpr float kFallMemorySeconds = 1.5f;         // in the air this recently, and no hit: Skyrim's fall damage killed him
		constexpr float kDeadTimeoutSeconds = 60.0f;       // no respawn from Minecraft in this long: he gets up anyway

		std::mutex                       gEventLock;
		std::vector<AvatarLink::McEvent> gEvents;
		bool                             gEssentialSet = false, gDead = false, gRespawnWaiting = false;
		float                            gDeadFor = 0.0f, gAirAge = 99.0f;
		std::atomic_bool                 gKillPending{ false };  // 1.0.7: his health would have run out (held at 1 instead)
		double                           gRespawnX = 0.0, gRespawnY = 0.0, gRespawnZ = 0.0;

		// 1.0.7 (option A, DECIDED, owner, November 23, 2026): during a visit Skyrim's health never reaches 0, so neither Skyrim's
		// own death or kneel (bleedout) nor Skyrim Together's death system (it reacts to bleedout: fade to black, respawn in Skyrim)
		// ever starts; Minecraft runs the death. He lies as a ragdoll (owner: "could we play the death ragdoll?") until Minecraft's
		// player respawns. Both hooks are function-table entries of the player (no Detours: none fit near Skyrim's code under
		// Skyrim Together). UNVERIFIED: that HandleHealthDamage runs before Skyrim's own check on the new health.
		struct HealthDamageHook
		{
			static void thunk(RE::PlayerCharacter* a_this, RE::Actor* a_attacker, float a_damage)
			{
				if (gEssentialSet) {
					auto*       av = a_this->AsActorValueOwner();
					const float health = av->GetActorValue(RE::ActorValue::kHealth);
					if (health < 1.0f) {
						av->RestoreActorValue(RE::ActorValue::kHealth, 1.0f - health);
						if (!gDead && !gKillPending.exchange(true)) {
							SKSE::log::info("Minecraft mobs: his health would run out ({:.1f} after {:.1f} damage); held at 1 for Minecraft's death", health, a_damage);
						}
					}
				}
				func(a_this, a_attacker, a_damage);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// While he lies dead in Minecraft, Skyrim does not stand him up; Revive does.
		struct GetUpHook
		{
			static void thunk(RE::PlayerCharacter* a_this)
			{
				if (gDead && gEssentialSet) return;
				func(a_this);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		void Ragdoll(RE::PlayerCharacter* a_player)
		{
			auto* process = a_player->GetActorRuntimeData().currentProcess;
			if (!process) return;
			process->KnockExplosion(a_player, a_player->GetPosition(), 0.0f);  // force 0: falls where he stands (as Skyrim Together does)
		}
		int                              gHurtsLanded = 0;
		float                            gHurtDamage = 0.0f;
		struct LastHurt
		{
			std::int32_t  mob = -1;
			std::uint16_t kind = AvatarLink::kHurtByOther;
			float         age = 99.0f;
		};
		LastHurt gLastHurt;

		const char* HurtName(std::uint32_t a_kind)
		{
			switch (a_kind) {
			case AvatarLink::kHurtByMelee: return "melee";
			case AvatarLink::kHurtByProjectile: return "projectile";
			case AvatarLink::kHurtByExplosion: return "explosion";
			case AvatarLink::kHurtByFire: return "fire";
			case AvatarLink::kHurtByMagic: return "magic";
			case AvatarLink::kHurtByFall: return "fall";
			default: return "other";
			}
		}

		void SetEssential(RE::PlayerCharacter* a_player, bool a_on)
		{
			if (a_on == gEssentialSet) {
				if (a_on) a_player->GetActorRuntimeData().boolFlags.set(RE::Actor::BOOL_FLAGS::kEssential);  // Skyrim may recompute it
				return;
			}
			// 1.0.2 (owner's test of 1.0.1: life state went Dying, then Dead): the actor's own flag is only a copy that Skyrim
			// recomputes from the base record, so it did not stop his death. The base record's flag is what Papyrus
			// ActorBase.SetEssential sets (death-alternative mods make the player kneel this way); its old value is put back.
			static bool baseWasEssential = false;
			auto*       base = a_player->GetActorBase();
			auto&       flags = a_player->GetActorRuntimeData().boolFlags;
			if (a_on) {
				if (base) {
					baseWasEssential = base->IsEssential();
					base->actorData.actorBaseFlags.set(RE::ACTOR_BASE_DATA::Flag::kEssential);
				}
				flags.set(RE::Actor::BOOL_FLAGS::kEssential);
			} else {
				if (base && !baseWasEssential) base->actorData.actorBaseFlags.reset(RE::ACTOR_BASE_DATA::Flag::kEssential);
				flags.reset(RE::Actor::BOOL_FLAGS::kEssential);
			}
			gEssentialSet = a_on;
			SKSE::log::info("Minecraft mobs: Skyrim's own death {} (essential {}; base record essential before: {})", a_on ? "off while he visits" : "back",
				a_on ? "on" : "off", baseWasEssential);
		}

		RE::Actor* StandInActor(std::int32_t a_mobId)
		{
			const auto it = gStandIns.find(a_mobId);
			if (it == gStandIns.end() || !it->second.ready) return nullptr;
			auto ref = it->second.ref.get();
			return ref ? ref->As<RE::Actor>() : nullptr;
		}

		std::string MobName(std::int32_t a_mobId)
		{
			for (const auto& mob : gMobs)
				if (mob.id == a_mobId) return mob.name;
			return a_mobId < 0 ? "nothing" : fmt::format("mob {}", a_mobId);
		}

		void LandHurt(RE::PlayerCharacter* a_player, const AvatarLink::McEvent& a_ev)
		{
			const float want = a_ev.a * kSkyrimPerMinecraftDamage;
			if (!(want > 0.0f)) return;
			const auto mobId = static_cast<std::int32_t>(a_ev.formId);
			const auto kind = a_ev.flags;
			gLastHurt = { mobId, static_cast<std::uint16_t>(kind), 0.0f };
			auto*       attacker = a_ev.formId != 0xFFFFFFFFu ? StandInActor(mobId) : nullptr;
			auto*       av = a_player->AsActorValueOwner();
			const float before = av->GetActorValue(RE::ActorValue::kHealth);
			const bool  physical = kind == AvatarLink::kHurtByMelee || kind == AvatarLink::kHurtByProjectile || kind == AvatarLink::kHurtByExplosion;
			if (attacker && physical && SteveCombat::HitCodeReady()) {
				// A Skyrim weapon stands in for the mob's attack (the player's own Skyrim.esm; as SteveCombat.cpp), so Skyrim works out
				// the hit as from a weapon: its armour and block reduction are kept, scaled to Minecraft's damage.
				const RE::FormID weaponId = kind == AvatarLink::kHurtByProjectile ? 0x00013985 : kind == AvatarLink::kHurtByExplosion ? 0x00013982 : 0x00012EB7;  // Hunting Bow, Iron Mace, Iron Sword
				auto*            weapon = RE::TESForm::LookupByID<RE::TESObjectWEAP>(weaponId);
				RE::InventoryEntryData entry(weapon, 1);
				alignas(16) std::array<std::byte, sizeof(RE::HitData)> storage{};
				auto* hit = reinterpret_cast<RE::HitData*>(storage.data());
				SteveCombat::ConstructHitData(hit);
				hit->Populate(attacker, a_player, weapon ? &entry : nullptr);
				const float raw = hit->physicalDamage, total = hit->totalDamage, resisted = hit->resistedPhysicalDamage;
				const float k = raw > 0.01f ? want / raw : 0.0f;
				if (k > 0.0f) {
					hit->physicalDamage = want;
					hit->totalDamage = total * k;
					hit->resistedPhysicalDamage = resisted * k;
					hit->reflectedDamage *= k;
				} else {
					hit->physicalDamage = hit->totalDamage = want;  // Skyrim worked out nothing to scale: Minecraft's damage as it is
				}
				hit->weapon = weapon;
				hit->sneakAttackBonus = 1.0f;
				hit->bonusHealthDamageMult = 1.0f;
				hit->flags.reset(RE::HitData::Flag::kCritical, RE::HitData::Flag::kSneakAttack, RE::HitData::Flag::kPowerAttack);
				if (kind == AvatarLink::kHurtByExplosion) {  // a blast cannot be blocked; armour still helps (4.12 item 3's example)
					hit->percentBlocked = 0.0f;
					hit->flags.reset(RE::HitData::Flag::kBlocked, RE::HitData::Flag::kBlockWithWeapon, RE::HitData::Flag::kBlockCandidate, RE::HitData::Flag::kMeleeAttack);
					hit->flags.set(RE::HitData::Flag::kExplosion);
				}
				const RE::NiPoint3 at = a_player->GetPosition() + RE::NiPoint3{ 0.0f, 0.0f, a_player->GetHeight() * 0.6f };
				RE::NiPoint3       dir = at - attacker->GetPosition();
				dir.z = 0.0f;
				dir = dir.Length() > 1e-3f ? dir / dir.Length() : RE::NiPoint3{ 0.0f, 1.0f, 0.0f };
				hit->hitPosition = at;
				hit->hitDirection = dir;
				const float blocked = hit->percentBlocked, stagger = hit->stagger, after = hit->totalDamage;
				SteveCombat::ProcessHit(a_player, *hit);
				SKSE::log::info("Minecraft mobs: {} hit him ({}) for {:.1f} Minecraft = {:.1f} Skyrim; Skyrim's hit code: weapon damage {:.1f}, after armour {:.1f} (scaled {:.1f}), "
					"blocked {:.0f}%{}, stagger {:.2f}; his health {:.1f} -> {:.1f}",
					MobName(mobId), HurtName(kind), a_ev.a, want, raw, total, after, blocked * 100.0f, hit->flags.any(RE::HitData::Flag::kBlocked) ? " (blocked)" : "", stagger,
					before, av->GetActorValue(RE::ActorValue::kHealth));
			} else {
				// Fire, lava, magic, or no stand-in for the attacker (out of range, or a creeper already gone): plain damage.
				// PROPOSED: fire and magic resistance with step 6d-4 (spells).
				a_player->DoDamage(want, attacker, true);
				SKSE::log::info("Minecraft mobs: {} hurt him ({}) for {:.1f} Minecraft = {:.1f} Skyrim, plain damage ({}); his health {:.1f} -> {:.1f}", MobName(mobId),
					HurtName(kind), a_ev.a, want, !physical ? "not a weapon hit" : !attacker ? "no stand-in for the attacker" : "Skyrim's hit code not found", before,
					av->GetActorValue(RE::ActorValue::kHealth));
			}
			++gHurtsLanded;
			gHurtDamage += want;
		}

		void Revive(RE::PlayerCharacter* a_player, const char* a_why)
		{
			auto*       av = a_player->AsActorValueOwner();
			const float max = a_player->GetActorValueMax(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			if (max > cur) av->RestoreActorValue(RE::ActorValue::kHealth, max - cur);
			SKSE::log::info("Minecraft mobs: he lives again ({}): health {:.1f} -> {:.1f}{}", a_why, cur, av->GetActorValue(RE::ActorValue::kHealth),
				a_player->AsActorState()->IsBleedingOut() ? "; still kneeling (Skyrim's bleedout) this frame" : "");
			const bool wasDead = gDead;
			gDead = false;
			gDeadFor = 0.0f;
			gKillPending = false;
			if (wasDead && a_player->IsInRagdollState()) GetUpHook::func(a_player);  // 1.0.7: up from his ragdoll
		}

		void Die(RE::PlayerCharacter* a_player)
		{
			std::int32_t  killer = -1;
			std::uint16_t cause = AvatarLink::kHurtByOther;
			if (gLastHurt.age < kKillerMemorySeconds) {
				killer = gLastHurt.mob;
				cause = gLastHurt.kind;
			} else if (gAirAge < kFallMemorySeconds) {
				cause = AvatarLink::kHurtByFall;  // Skyrim's fall damage (DECIDED, owner, November 19, 2026)
			}
			gDead = true;
			gDeadFor = 0.0f;
			gKillPending = false;
			Ragdoll(a_player);
			AvatarLink::PushInput(AvatarLink::InputType::kDragonDied, cause, killer);
			SKSE::log::info("Minecraft mobs: his health ran out ({}, killed by {}): Minecraft's death and respawn run now; he lies as a ragdoll until Minecraft's "
				"player lives again{} (life state {}, essential {}, ragdoll {})",
				HurtName(cause), MobName(killer), a_player->AsActorState()->IsBleedingOut() ? " (Skyrim's bleedout: NOT expected since 1.0.7)" : "",
				static_cast<int>(a_player->AsActorState()->GetLifeState()), a_player->IsEssential(), a_player->IsInRagdollState());
		}

		// Step 6d-3, each frame of the visit: Minecraft's events, then whether his health has run out.
		void UpdateHurt(RE::PlayerCharacter* a_player, float a_delta)
		{
			SetEssential(a_player, true);
			gAirAge = a_player->IsInMidair() ? 0.0f : gAirAge + a_delta;
			gLastHurt.age += a_delta;
			std::vector<AvatarLink::McEvent> events;
			{
				std::lock_guard lock(gEventLock);
				events.swap(gEvents);
			}
			for (const auto& ev : events) {
				if (ev.type == AvatarLink::kEvDragonHurt) {
					if (!gDead) LandHurt(a_player, ev);  // Minecraft's dead player is not hurt; nothing should come
				} else if (ev.type == AvatarLink::kEvDragonRespawned) {
					if (!gDead) {
						SKSE::log::info("Minecraft mobs: Minecraft says its player lives again, but he was not dead; ignored");
						continue;
					}
					gRespawnWaiting = true;
					gRespawnX = ev.a;
					gRespawnY = ev.b;
					gRespawnZ = ev.c;
					Revive(a_player, fmt::format("Minecraft's player respawned at ({:.1f}, {:.1f}, {:.1f})", ev.a, ev.b, ev.c).c_str());
				}
			}
			if (gDead) {
				gDeadFor += a_delta;
				if (gDeadFor > kDeadTimeoutSeconds) Revive(a_player, "no respawn from Minecraft in 60 s");
				return;
			}
			const float health = a_player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
			if (gKillPending || health <= 0.0f || a_player->AsActorState()->IsBleedingOut()) Die(a_player);
		}
	}

	void QueueEvent(const AvatarLink::McEvent& a_event)
	{
		std::lock_guard lock(gEventLock);
		if (gEvents.size() < 256) gEvents.push_back(a_event);
	}

	bool Dead() { return gDead; }

	bool TakeRespawn(double& a_x, double& a_y, double& a_z)
	{
		if (!gRespawnWaiting) return false;
		gRespawnWaiting = false;
		a_x = gRespawnX;
		a_y = gRespawnY;
		a_z = gRespawnZ;
		return true;
	}

	void EndVisit(RE::PlayerCharacter* a_player)
	{
		Clear();
		if (gDead) Revive(a_player, "the visit ended");
		gRespawnWaiting = false;
		SetEssential(a_player, false);
		std::lock_guard lock(gEventLock);
		gEvents.clear();
	}

	void Install()
	{
		static HitSink sink;
		if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) events->AddEventSink<RE::TESHitEvent>(&sink);
		REL::Relocation<std::uintptr_t> player{ RE::VTABLE_PlayerCharacter[0] };
		HealthDamageHook::func = player.write_vfunc(0x104, HealthDamageHook::thunk);  // Actor::HandleHealthDamage
		GetUpHook::func = player.write_vfunc(0xDE, GetUpHook::thunk);                // Actor::InitiateGetUpPackage
		SKSE::log::info("Minecraft mobs: his health is held above 0 during visits (Minecraft runs his death; he lies as a ragdoll until it respawns him)");
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		static Clock::time_point last = Clock::now();
		const auto               frameStart = Clock::now();
		const float              delta = std::clamp(std::chrono::duration<float>(frameStart - last).count(), 0.0f, 0.25f);
		last = frameStart;
		{
			std::lock_guard lock(gHitLock);
			gHitsThisFrame.swap(gHitNotes);
			gHitNotes.clear();
		}
		// 6d-2 polish (owner, November 22, 2026): his Activate key is Minecraft's Use too (doors, chests, beds, villagers). Sent
		// from here, the main thread, which is the input ring's only writer during a visit.
		static bool useHeld = false;
		if (const bool held = DragonbornControls::ActivateHeld(); held != useHeld) {
			useHeld = held;
			AvatarLink::PushInput(AvatarLink::InputType::kDragonUse, held ? 1 : 0);
			SKSE::log::info("Minecraft mobs: his Activate key {} (Minecraft's Use)", held ? "down" : "up");
		}
		// TEMPORARY diagnosis (owner's test of 0.97: the bow fires at once instead of drawing while held): his attack state
		// (bow draw, drawn, releasing) whenever it changes, to set beside the mouse button lines from DragonbornControls.
		static auto lastAttack = RE::ATTACK_STATE_ENUM::kNone;
		if (auto* state = a_player->AsActorState(); state && state->GetAttackState() != lastAttack) {
			SKSE::log::info("Minecraft mobs: his attack state {} -> {}", static_cast<int>(lastAttack), static_cast<int>(state->GetAttackState()));
			lastAttack = state->GetAttackState();
		}
		AvatarLink::ReadMobs(gMobs);  // when nothing new could be read, the last list stays
		UpdateHurt(a_player, delta);  // step 6d-3: Minecraft's hits on him, his death and respawn
		if (!Base(Kind::kPerson) || !Base(Kind::kTall) || !Base(Kind::kWide)) {
			static bool warned = false;
			if (!warned) {
				warned = true;
				SKSE::log::error("Minecraft mobs: the stand-in record is missing from {}; run the importer (--only blocks)", kPlugin);
			}
			return;
		}
		std::unordered_set<std::int32_t> seen;
		int                              created = 0;
		const bool                       show = McBlockCollision::BoxesVisible();
		for (const auto& mob : gMobs) {
			RE::NiPoint3 pos;
			if (!McBlockCollision::McToSpace(mob.x, mob.y, mob.z, pos)) return;  // not on Minecraft's terrain (yet)
			seen.insert(mob.id);
			const RE::NiPoint3 angle{ 0.0f, 0.0f, (mob.yaw - 180.0f) / 57.2957795f };  // McSpace::HeadingToMcYaw, inverted
			auto               it = gStandIns.find(mob.id);
			if (it == gStandIns.end()) {
				if (created >= kCreatePerFrame) continue;  // a few a frame; the rest next frames
				// Skyrim's own way of placing a person (Papyrus PlaceAtMe), which sets up its AI process and movement. Owner's tests of
				// 0.87 and 0.88: made with CreateReferenceAtLocation (our way for the terrain boxes), four crashes in the new stand-in's
				// movement controller while physics updated it, also with its AI off (dev-notes 45).
				auto*      base = Base(KindOf(mob));
				RE::Actor* made = TakeSpare(base);
				const bool reused = made != nullptr;
				if (!made) {
					const auto placed = a_player->PlaceObjectAtMe(base, false);
					made = placed ? placed->As<RE::Actor>() : nullptr;
				}
				if (!made) {
					++gRefused;
					continue;
				}
				made->EnableAI(false);
				// E on a stand-in started a conversation: it turned to face him and its movement code crashed (owner's test of 0.92).
				made->SetActivationBlocked(true);
				made->GetActorRuntimeData().boolFlags.set(RE::Actor::BOOL_FLAGS::kMovementBlocked, RE::Actor::BOOL_FLAGS::kDoNotShowOnStealthMeter);
				++created;
				if (!reused) ++gCreated;
				it = gStandIns.emplace(mob.id, StandIn{ made->GetHandle(), mob.name, false }).first;
				SKSE::log::info("Minecraft mobs: stand-in {} for {} (id {})", reused ? "reused" : "made", mob.name, mob.id);
			}
			auto ref = it->second.ref.get();
			auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
			if (!actor) continue;
			// It never moves or acts by itself, every frame: AI off and movement blocked (Papyrus SetDontMove's flag), so its movement
			// controller has nothing to work out in the space cell, which has no navmesh.
			if (actor->IsAIEnabled()) actor->EnableAI(false);
			actor->GetActorRuntimeData().boolFlags.set(RE::Actor::BOOL_FLAGS::kMovementBlocked, RE::Actor::BOOL_FLAGS::kDoNotShowOnStealthMeter);
			// Moved only once its 3D and its physics body exist (owner's tests of 0.87 to 0.89: five crashes in the new stand-in's
			// movement controller within seconds of it being made; every version moved it the frame it was made, before Skyrim had
			// built its body). Until then it stays where it was placed.
			if (!actor->Is3DLoaded() || !actor->GetCharController()) {
				++it->second.waitFrames;
				continue;
			}
			if (!it->second.ready) {
				it->second.ready = true;
				SKSE::log::info("Minecraft mobs: stand-in for {} ready after {} frames; it now follows its mob", mob.name, it->second.waitFrames);
			}
			actor->SetPosition(pos, true);
			actor->SetAngle(angle);
			if (!it->second.setUp && actor->Is3DLoaded()) {
				it->second.setUp = true;
				actor->SetDisplayName(RE::BSFixedString(mob.name), true);
				// Sized to fit inside its mob's Minecraft hitbox (owner's test of 0.98: hits landed from far away), by its own size at
				// scale 1: as tall as the mob, unless its longest side would then pass the mob's width by more than a quarter (a
				// wolf is long; Minecraft's hitboxes are square).
				const float scaleNow = actor->GetScale();
				const float k = scaleNow > 0.0f ? 1.0f / scaleNow : 1.0f;
				const auto  lo = actor->GetBoundMin(), hi = actor->GetBoundMax();
				it->second.naturalHeight = actor->GetHeight() * k;
				const float naturalLong = std::max(hi.x - lo.x, hi.y - lo.y) * k;
				const float units = static_cast<float>(McSpace::kUnitsPerBlock);
				const float natural = it->second.naturalHeight > 1.0f ? it->second.naturalHeight : 126.0f;  // 126: a person, 1.8 blocks
				float       scale = mob.height * units / natural;
				if (naturalLong > 1.0f) scale = std::min(scale, mob.width * 1.25f * units / naturalLong);
				scale = std::clamp(scale, 0.1f, 6.0f);
				actor->SetScale(scale);
				SKSE::log::info("Minecraft mobs: {} stand-in for {}: {:.0f} tall and {:.0f} long at scale 1; scale {:.2f} for a {:.2f} x {:.2f} block mob",
					KindName(KindOf(mob)), mob.name, it->second.naturalHeight, naturalLong, scale, mob.width, mob.height);
				SetUpHealth(actor);
			}
			if (auto* node = actor->Get3D()) node->CullNode(!show);
			auto& s = it->second;
			MeasureHits(actor, s, mob, delta);
			s.hold = std::max(0.0f, s.hold - delta);
			FollowHealth(actor, mob, s.hold > 0.0f);
			s.lastHealth = actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth);
		}
		for (auto it = gStandIns.begin(); it != gStandIns.end();) {
			if (seen.contains(it->first)) {
				++it;
				continue;
			}
			Remove(it->second);
			it = gStandIns.erase(it);
		}
		if (Clock::now() >= gNextReport) {
			gNextReport = Clock::now() + std::chrono::seconds(5);
			std::string names;
			for (const auto& mob : gMobs) {
				if (names.size() > 200) break;
				names += (names.empty() ? "" : ", ") + std::string(mob.name);
			}
			SKSE::log::info("Minecraft mobs, last 5 s: {} near him ({}), {} stand-ins, {} spare; {} made, {} reused, {} put aside, {} refused; {} hits sent ({:.1f} Skyrim damage), {} losses not sent",
				gMobs.size(), names.empty() ? "none" : names, gStandIns.size(), gSpare.size(), std::exchange(gCreated, 0), std::exchange(gReused, 0), std::exchange(gRemoved, 0),
				std::exchange(gRefused, 0), std::exchange(gHitsSent, 0), std::exchange(gDamageSent, 0.0f), std::exchange(gHitsDropped, 0));
		}
	}

	void Clear()
	{
		for (auto& [id, s] : gStandIns) Remove(s);
		if (!gStandIns.empty()) SKSE::log::info("Minecraft mobs: {} stand-ins disabled and kept for reuse (the visit ended)", gStandIns.size());
		gStandIns.clear();
		gMobs.clear();
		gRemoved = 0;
	}
}
