// Step 5e-2, combat at Minecraft's pace (master design 4.12). Adapted from SkyCraft's skse/src/Combat.cpp
// (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md.
// Changes for Ready Player-2 are GPL-3.0-or-later.
//
// While Minecraft moves Steve in Skyrim (StevePuppet::Driving):
// - Skyrim's people near him are listed for Minecraft (the actor table), which places an invisible stand-in for each, so
//   Minecraft's own combat (attack cooldown, critical hits, sweeps, enchantments, bows) can hit them. What it hits comes
//   back as events and lands through Skyrim's own melee hit code: the hit reaction and stagger, blood, pain sounds, the
//   enemy health bar, crime when it is a citizen, kill credit.
// - Hits on Skyrim's player (his hidden body, which follows Steve) are refunded every frame and sent to Minecraft, which
//   applies them to Steve's Minecraft health with Minecraft's armour, shield and hurt rules.
// - Skyrim cannot kill its player meanwhile (essential). When Steve's Minecraft health runs out, Skyrim, the visited world,
//   decides his death (4.12 item 5): he returns to where he arrived (4.12 item 7, PROPOSED), with no save reload.
// Damage crosses as a share of a standard character's health (4.12 item 1): 20 in Minecraft, 100 in Skyrim (PROPOSED).
// Left out of SkyCraft's file for now: lava and fire blocks, explosions, Skyrim skill training, arrows stuck in people.

#include "SteveCombat.h"

#include "AvatarLink.h"
#include "AvatarRender.h"
#include "McMobs.h"
#include "McSpace.h"
#include "StevePuppet.h"

namespace SteveCombat
{
	namespace
	{
		constexpr float kSkyrimPerMinecraftDamage = 5.0f;  // 100 / 20: standard health in Skyrim and in Minecraft (4.12)
		constexpr float kActorRange = 48.0f * static_cast<float>(McSpace::kUnitsPerBlock);  // stand-ins exist this far out
		constexpr float kHitMemorySeconds = 0.35f;  // how long a hit event can explain a health drop
		constexpr float kDotFlushSeconds = 0.5f;    // magic and other damage over time is sent in batches

		// ---- what hit the player ----------------------------------------------------------------
		struct RecentHit
		{
			RE::FormID           attacker{ 0 };
			AvatarLink::HurtKind kind{ AvatarLink::kHurtMelee };
			std::int32_t         flags{ 0 };
			float                age{ 99.0f };
		};
		RecentHit  gLastHit;            // from TESHitEvent (kind, power attack)
		RE::FormID gLastDamager = 0;    // from HandleHealthDamage
		float      gLastDamagerAge = 99.0f;

		struct PendingHurt
		{
			RE::FormID           attacker{ 0 };
			AvatarLink::HurtKind kind{ AvatarLink::kHurtOther };
			float                damage{ 0.0f };
			float                age{ 0.0f };
		};
		PendingHurt gDot;  // magic and unexplained damage, added up

		bool gActive = false;
		bool gEssentialSet = false;
		bool gHealthPrimed = false;

		// Where Steve arrived in Skyrim this visit (the first frame Minecraft moved him): where a visitor's death returns him.
		struct Spot
		{
			bool           valid = false;
			RE::FormID     cell = 0, worldspace = 0;
			RE::NiPoint3   pos, angle;
		};
		Spot gArrival;

		class HitSink final : public RE::BSTEventSink<RE::TESHitEvent>
		{
		public:
			static HitSink* Get()
			{
				static HitSink sink;
				return &sink;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
			{
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (!a_event || !player || a_event->target.get() != player || !gActive) return RE::BSEventNotifyControl::kContinue;
				RecentHit hit;
				hit.attacker = a_event->cause ? a_event->cause->GetFormID() : 0;
				hit.age = 0.0f;
				if (a_event->projectile != 0) {
					hit.kind = AvatarLink::kHurtProjectile;
				} else if (auto* source = RE::TESForm::LookupByID(a_event->source)) {
					switch (source->GetFormType()) {
					case RE::FormType::Spell:
					case RE::FormType::Enchantment:
					case RE::FormType::Scroll:
					case RE::FormType::Ingredient:
					case RE::FormType::AlchemyItem:
						hit.kind = AvatarLink::kHurtMagic;
						break;
					default:
						hit.kind = AvatarLink::kHurtMelee;
						break;
					}
				}
				if (a_event->flags.any(RE::TESHitEvent::Flag::kPowerAttack)) hit.flags |= AvatarLink::kHurtPowerAttack;
				if (a_event->flags.any(RE::TESHitEvent::Flag::kHitBlocked)) hit.flags |= AvatarLink::kHurtBlockedInSkyrim;
				gLastHit = hit;
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		// Skyrim's damage path calls this on the victim with the attacker; only "who" is needed.
		struct HandleHealthDamageHook
		{
			static void thunk(RE::Actor* a_this, RE::Actor* a_attacker, float a_damage)
			{
				func(a_this, a_attacker, a_damage);
				if (a_attacker && a_attacker != a_this) {
					gLastDamager = a_attacker->GetFormID();
					gLastDamagerAge = 0.0f;
				}
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		const char* KindName(AvatarLink::HurtKind a_kind)
		{
			switch (a_kind) {
			case AvatarLink::kHurtMelee: return "melee";
			case AvatarLink::kHurtProjectile: return "projectile";
			case AvatarLink::kHurtMagic: return "magic";
			default: return "other";
			}
		}

		void SendHurt(AvatarLink::HurtKind a_kind, float a_damage, RE::FormID a_attacker, std::int32_t a_flags)
		{
			if (a_damage <= 0.01f) return;
			AvatarLink::PushInput(AvatarLink::InputType::kHurt, static_cast<std::uint16_t>(a_kind), static_cast<std::int32_t>(a_damage * 100.0f),
				static_cast<std::int32_t>(a_attacker), a_flags);
			SKSE::log::info("Steve combat: hit by {:08X} for {:.1f} Skyrim damage ({}{}) -> {:.1f} Minecraft", a_attacker, a_damage, KindName(a_kind),
				(a_flags & AvatarLink::kHurtPowerAttack) ? ", power attack" : "", a_damage / kSkyrimPerMinecraftDamage);
		}

		void SetEssential(RE::PlayerCharacter* a_player, bool a_on)
		{
			if (a_on == gEssentialSet) return;
			auto& flags = a_player->GetActorRuntimeData().boolFlags;
			if (a_on) flags.set(RE::Actor::BOOL_FLAGS::kEssential);
			else flags.reset(RE::Actor::BOOL_FLAGS::kEssential);
			gEssentialSet = a_on;
		}

		// Minecraft owns Steve's health: Skyrim's damage to its player is refunded here and sent to Minecraft.
		void BridgePlayerDamage(RE::PlayerCharacter* a_player, float a_delta)
		{
			auto*       av = a_player->AsActorValueOwner();
			const float max = a_player->GetActorValueMax(RE::ActorValue::kHealth);
			const float cur = av->GetActorValue(RE::ActorValue::kHealth);
			const float deficit = max - cur;
			gLastHit.age += a_delta;
			gLastDamagerAge += a_delta;
			if (!gHealthPrimed) {
				// Whatever damage the save had before Minecraft took over is not a new hit.
				gHealthPrimed = true;
				if (deficit > 0.0f) av->RestoreActorValue(RE::ActorValue::kHealth, deficit);
				return;
			}
			if (deficit > 0.01f) {
				av->RestoreActorValue(RE::ActorValue::kHealth, deficit);
				RE::FormID           attacker = 0;
				AvatarLink::HurtKind kind = AvatarLink::kHurtOther;
				std::int32_t         flags = 0;
				if (gLastHit.age < kHitMemorySeconds) {
					attacker = gLastHit.attacker;
					kind = gLastHit.kind;
					flags = gLastHit.flags;
					gLastHit.age = 99.0f;  // one hit event explains one health drop
				} else if (gLastDamagerAge < kHitMemorySeconds) {
					attacker = gLastDamager;
					kind = AvatarLink::kHurtMagic;  // damage over time from someone (spells, poison)
				}
				if (kind == AvatarLink::kHurtMelee || kind == AvatarLink::kHurtProjectile) {
					SendHurt(kind, deficit, attacker, flags);
				} else {
					gDot.attacker = attacker ? attacker : gDot.attacker;
					gDot.kind = kind;
					gDot.damage += deficit;
				}
			}
			gDot.age += a_delta;
			if (gDot.age >= kDotFlushSeconds) {
				SendHurt(gDot.kind, gDot.damage, gDot.attacker, 0);
				gDot = PendingHurt{};
			}
		}

		void WriteActorTable(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_steve)
		{
			static std::vector<AvatarLink::ActorRecord> records;
			static std::size_t                          lastCount = 0;
			records.clear();
			if (auto* lists = RE::ProcessLists::GetSingleton()) {
				for (auto& handle : lists->highActorHandles) {
					auto  actorPtr = handle.get();
					auto* actor = actorPtr.get();
					if (!actor || actor == a_player || actor->IsDisabled() || !actor->Is3DLoaded() || actor->IsGhost() || actor->IsDead()) continue;
					const auto pos = actor->GetPosition();
					if (pos.GetDistance(a_steve) > kActorRange) continue;
					AvatarLink::ActorRecord r{};
					r.formId = actor->GetFormID();
					r.flags = (actor->IsHostileToActor(a_player) ? AvatarLink::kActorHostile : 0u) | (actor->IsEssential() ? AvatarLink::kActorEssential : 0u) |
					          (actor->IsInCombat() ? AvatarLink::kActorInCombat : 0u);
					const auto mc = McSpace::SkyToMc(pos);
					r.x = static_cast<float>(mc.x);
					r.y = static_cast<float>(mc.y);
					r.z = static_cast<float>(mc.z);
					r.yaw = McSpace::HeadingToMcYaw(actor->GetAngleZ());
					const float k = 1.0f / static_cast<float>(McSpace::kUnitsPerBlock);
					r.height = std::clamp(actor->GetHeight() * k, 0.3f, 12.0f);
					r.width = std::clamp(actor->GetBoundRadius() * 2.0f * k, 0.3f, 6.0f);
					const float maxHealth = actor->GetActorValueMax(RE::ActorValue::kHealth);
					r.healthFrac = maxHealth > 0.0f ? std::clamp(actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kHealth) / maxHealth, 0.0f, 1.0f) : 0.0f;
					r.level = static_cast<std::uint16_t>(actor->GetLevel());
					if (const char* name = actor->GetDisplayFullName()) strncpy_s(r.name, name, _TRUNCATE);
					records.push_back(r);
					if (records.size() >= AvatarLink::kMaxActors) break;
				}
			}
			AvatarLink::WriteActors(records.data(), static_cast<std::uint32_t>(records.size()));
			if (records.size() != lastCount) {
				SKSE::log::info("Steve combat: {} Skyrim people near Steve sent to Minecraft", records.size());
				lastCount = records.size();
			}
		}

		// ---- Skyrim's own hit code -------------------------------------------------------------------
		// ID 38627 is Skyrim's melee "HitFrame" handler: it builds a HitData (constructor 43995) and hands it to ID 38586,
		// which applies the hit to the victim: damage, blocking, hit reactions and stagger, pain voice, the hit event
		// (crime, quests, the enemy health bar), kill credit. Minecraft's hits go through the same function (SkyCraft).
		using ProcessHitFn = void(RE::Actor*, RE::HitData&);
		using HitDataCtorFn = RE::HitData*(RE::HitData*);
		ProcessHitFn*  gProcessHit = nullptr;
		HitDataCtorFn* gHitDataCtor = nullptr;

		void ResolveHitPipeline()
		{
			if (!REL::Module::IsAE()) {
				SKSE::log::info("Steve combat: not Skyrim AE; Minecraft hits use plain damage");
				return;
			}
			// Only trust the address if the game's own melee code really calls it.
			const auto   site = REL::ID(38627).address() + 0x4A8;
			const auto*  code = reinterpret_cast<const std::uint8_t*>(site);
			const auto   target = REL::ID(38586).address();
			std::int32_t rel = 0;
			std::memcpy(&rel, code + 1, 4);
			if (code[0] != 0xE8 || site + 5 + rel != target) {
				SKSE::log::warn("Steve combat: Skyrim's melee call site does not match this game version; Minecraft hits use plain damage");
				return;
			}
			gProcessHit = reinterpret_cast<ProcessHitFn*>(target);
			gHitDataCtor = reinterpret_cast<HitDataCtorFn*>(REL::ID(43995).address());
			SKSE::log::info("Steve combat: Minecraft hits go through Skyrim's own hit code");
		}

		// A Skyrim weapon standing in for the Minecraft one (from the player's own Skyrim.esm): its impact set gives the
		// blood and the impact sound.
		RE::TESObjectWEAP* StandInWeapon(std::uint32_t a_weapon)
		{
			RE::FormID id = 0;
			switch (a_weapon) {
			case AvatarLink::kWeaponBlade: id = 0x00012EB7; break;   // Iron Sword
			case AvatarLink::kWeaponAxe: id = 0x00013790; break;     // Iron War Axe
			case AvatarLink::kWeaponPierce: id = 0x0001397E; break;  // Iron Dagger
			case AvatarLink::kWeaponArrow: id = 0x00013985; break;   // Hunting Bow
			default: id = 0x00013982; break;                         // Iron Mace (fists, tools, anything else)
			}
			return RE::TESForm::LookupByID<RE::TESObjectWEAP>(id);
		}

		RE::NiAVObject* HitNode(RE::Actor* a_actor)
		{
			auto* root = a_actor->Get3D();
			if (!root) return nullptr;
			for (const char* name : { "NPC Spine2 [Spn2]", "NPC Spine1 [Spn1]", "NPC Spine [Spn0]", "NPC Pelvis [Pelv]" }) {
				if (auto* node = root->GetObjectByName(name)) return node;
			}
			return root;
		}

		// ---- Minecraft's knockback and red hurt flash on the people Steve hits (owner, November 15) -------------------
		// Minecraft knocks a mob back by setting its speed (LivingEntity.knockback: half its old speed plus `strength` blocks
		// per tick away from the attacker, and a hop of up to 0.4 if on the ground), then air drag (0.91 per tick) and gravity
		// (0.08, then 0.98 drag) slow it. The same flight is worked out here and handed to Skyrim's character physics as a push
		// over that time (Actor::ApplyCurrent; one Havok unit is about 70 Skyrim units, one block), so walls still stop them.
		// Minecraft's knockback resistance is replaced by size: up to 2.5 blocks tall full push, 4 blocks or taller (giants,
		// mammoths, dragons) none (PROPOSED). Horizontal only: the hop is not shown yet.
		void Knockback(RE::Actor* a_actor, float a_dirX, float a_dirZ, float a_strength)
		{
			const float heightBlocks = a_actor->GetHeight() / static_cast<float>(McSpace::kUnitsPerBlock);
			const float resistance = std::clamp((heightBlocks - 2.5f) / 1.5f, 0.0f, 1.0f);
			const float s = a_strength * (1.0f - resistance);
			const float len = std::sqrt(a_dirX * a_dirX + a_dirZ * a_dirZ);
			if (s < 0.01f || len < 1e-4f) return;
			double vx = s, vy = std::min(0.4, double(s)), x = 0.0, y = 0.0;
			int    ticks = 0;
			do {
				x += vx;
				y += vy;
				vy = (vy - 0.08) * 0.98;
				vx *= 0.91;
				++ticks;
			} while (y > 0.0 && ticks < 40);
			const float seconds = ticks * 0.05f;
			const float speed = static_cast<float>(x) / seconds;  // blocks (Havok units) per second
			// Minecraft (x, z) -> Skyrim (x, -y).
			const RE::hkVector4 velocity(a_dirX / len * speed, -a_dirZ / len * speed, 0.0f, 0.0f);
			const bool          ok = a_actor->ApplyCurrent(seconds, velocity);
			SKSE::log::info("Steve combat: knockback on {} ({:.1f} blocks tall): {:.2f} blocks over {:.2f} s{}", a_actor->GetDisplayFullName(), heightBlocks,
				x, seconds, ok ? "" : " (Skyrim refused the push)");
		}

		// Minecraft's red hurt flash (10 ticks; a 30% red mix in Minecraft) as Skyrim's own effect-shader fill colour, the
		// one CommonLib's NiAVObject::TintScenegraph sets. Only for hits by Steve.
		constexpr float kFlashSeconds = 0.5f;
		struct Flash
		{
			RE::BSTSmartPointer<RE::BSEffectShaderData> data;
			float                                       left = 0.0f;
		};
		std::unordered_map<RE::FormID, Flash> gFlashes;

		void SetTint(RE::Actor* a_actor, Flash& a_flash)
		{
			auto* root = a_actor->Get3D();
			auto* state = RE::BSGraphics::State::GetSingleton();
			if (!root || !state) return;
			const auto& white = state->GetRuntimeData().defaultTextureWhite;  // NiPointer, as CommonLib's TintScenegraph uses it
			if (!a_flash.data) {
				a_flash.data.reset(new RE::BSEffectShaderData());
				a_flash.data->baseTexture = white;
			}
			RE::BSVisit::TraverseScenegraphGeometries(root, [&](RE::BSGeometry* a_geometry) -> RE::BSVisit::BSVisitControl {
				auto* prop = a_geometry->GetGeometryRuntimeData().shaderProperty.get();
				if (prop && prop->AcceptsEffectData()) {
					auto* current = prop->effectData.get();
					// Leave Skyrim's own effects (fire, spells) alone, as TintScenegraph does.
					if (!current || current == a_flash.data.get() || current->baseTexture.get() == white.get()) prop->SetEffectShaderData(a_flash.data);
				}
				return RE::BSVisit::BSVisitControl::kContinue;
			});
		}

		void FlashRed(RE::Actor* a_actor)
		{
			auto& flash = gFlashes[a_actor->GetFormID()];
			SetTint(a_actor, flash);  // every hit: the body may have been reloaded since the last one
			if (flash.data) flash.data->fillColor = RE::NiColorA(1.0f, 0.0f, 0.0f, 0.5f);
			flash.left = kFlashSeconds;
		}

		void UpdateFlashes(float a_delta)
		{
			for (auto it = gFlashes.begin(); it != gFlashes.end();) {
				auto& flash = it->second;
				flash.left -= a_delta;
				if (flash.left > 0.0f) {
					++it;
					continue;
				}
				if (flash.data) flash.data->fillColor = RE::NiColorA(0.0f, 0.0f, 0.0f, 0.0f);  // stays attached, invisible
				it = gFlashes.erase(it);
			}
		}

		// A Minecraft hit on a stand-in, delivered the way a Skyrim weapon would land.
		void ApplyHit(RE::PlayerCharacter* a_player, const AvatarLink::McEvent& a_ev)
		{
			auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_ev.formId);
			if (!actor || actor->IsDead()) return;
			const float damage = a_ev.a * kSkyrimPerMinecraftDamage;
			const bool  crit = (a_ev.flags & AvatarLink::kHitCritical) != 0;
			const bool  projectile = (a_ev.flags & AvatarLink::kHitProjectile) != 0;
			// No Skyrim stagger (owner, November 15: a crit only does Minecraft's extra damage, already in a_ev.a); the push is
			// Minecraft's knockback instead (Knockback below). Skyrim's small hit flinch stays.
			auto*       weapon = StandInWeapon(a_ev.weapon);
			auto*       node = HitNode(actor);
			RE::NiPoint3 hitPos = node ? node->world.translate : actor->GetPosition() + RE::NiPoint3{ 0.0f, 0.0f, actor->GetHeight() * 0.6f };
			RE::NiPoint3 dir = hitPos - a_player->GetPosition();
			dir.z = 0.0f;
			dir = dir.Length() > 1e-3f ? dir / dir.Length() : RE::NiPoint3{ 0.0f, 1.0f, 0.0f };

			if (gProcessHit && damage > 0.0f) {
				alignas(16) std::array<std::byte, sizeof(RE::HitData)> storage{};
				auto* hit = reinterpret_cast<RE::HitData*>(storage.data());
				gHitDataCtor(hit);
				hit->Populate(a_player, actor, nullptr);
				hit->weapon = weapon;
				hit->hitPosition = hitPos;
				hit->hitDirection = dir;
				hit->totalDamage = damage;
				hit->physicalDamage = damage;
				hit->resistedPhysicalDamage = 0.0f;
				hit->resistedTypedDamage = 0.0f;
				hit->sneakAttackBonus = 1.0f;
				hit->bonusHealthDamageMult = 1.0f;
				hit->stagger = 0.0f;
				hit->pushBack = 0.0f;
				hit->skill = RE::ActorValue::kNone;  // Steve trains no Skyrim skills (open question, PROGRESS.md)
				hit->flags.reset(RE::HitData::Flag::kPowerAttack, RE::HitData::Flag::kCritical, RE::HitData::Flag::kSneakAttack,
					RE::HitData::Flag::kMeleeAttack);
				if (!projectile) hit->flags.set(RE::HitData::Flag::kMeleeAttack);
				gProcessHit(actor, *hit);
			} else if (damage > 0.0f) {
				actor->DoDamage(damage, a_player, true);
			}
			if (damage > 0.0f && !actor->IsDead()) {
				Knockback(actor, a_ev.b, a_ev.c, a_ev.d);
				FlashRed(actor);
			}
			// Blood and the weapon-on-flesh sound, like a Skyrim blade connecting.
			if (auto* impacts = RE::BGSImpactManager::GetSingleton(); impacts && weapon && weapon->impactDataSet && node && damage > 0.0f) {
				RE::NiPoint3 pick = dir;
				impacts->PlayImpactEffect(actor, weapon->impactDataSet, node->name.c_str(), pick, 128.0f, false, false);
			}
			if (!actor->IsDead() && !actor->IsPlayerTeammate() && !actor->IsInCombat()) actor->StartCombat(a_player);
			SKSE::log::info("Steve combat: hit {} ({:08X}, level {}) for {:.1f} Minecraft -> {:.0f} Skyrim damage, push {:.2f}{}{}{}", actor->GetDisplayFullName(),
				a_ev.formId, actor->GetLevel(), a_ev.a, damage, a_ev.d, crit ? ", critical" : "", projectile ? ", projectile" : "", actor->IsDead() ? ", killed" : "");
		}

		void RememberArrival(RE::PlayerCharacter* a_player)
		{
			auto* cell = a_player->GetParentCell();
			if (!cell) return;
			auto* ws = a_player->GetWorldspace();
			gArrival.valid = true;
			gArrival.cell = cell->GetFormID();
			gArrival.worldspace = ws ? ws->GetFormID() : 0;
			gArrival.pos = a_player->GetPosition();
			gArrival.angle = a_player->data.angle;
			SKSE::log::info("Steve combat: arrival spot remembered ({:.0f}, {:.0f}, {:.0f} in {:08X})", gArrival.pos.x, gArrival.pos.y, gArrival.pos.z, gArrival.cell);
		}

		// Steve's Minecraft health ran out here: Skyrim decides his death (4.12 item 5). The visitor's death (4.12 item 7,
		// PROPOSED): fights against him end and he is back where he arrived; no save is reloaded (the world is the
		// Dragonborn's own). Minecraft has already put his health back and kept his Minecraft items (principle 7).
		void VisitorDied(RE::PlayerCharacter* a_player, RE::FormID a_killer)
		{
			auto* killer = a_killer ? RE::TESForm::LookupByID<RE::Actor>(a_killer) : nullptr;
			SKSE::log::info("Steve combat: Steve died in Skyrim (killed by {}); back to his arrival spot", killer ? killer->GetDisplayFullName() : "no one");
			if (auto* lists = RE::ProcessLists::GetSingleton()) lists->StopCombatAndAlarmOnActor(a_player, false);
			if (!gArrival.valid) {
				SKSE::log::warn("Steve combat: no arrival spot remembered; Steve stays where he is");
				return;
			}
			auto* cell = RE::TESForm::LookupByID<RE::TESObjectCELL>(gArrival.cell);
			auto* ws = gArrival.worldspace ? RE::TESForm::LookupByID<RE::TESWorldSpace>(gArrival.worldspace) : nullptr;
			if (!cell) {
				SKSE::log::warn("Steve combat: the arrival cell {:08X} is gone; Steve stays where he is", gArrival.cell);
				return;
			}
			// Skyrim moves the player; the puppet sees the jump and Minecraft follows (StevePuppet's teleport handshake).
			// TESObjectREFR::MoveTo_Impl (private in CommonLib; same address it uses).
			using MoveToFn = void (*)(RE::TESObjectREFR*, const RE::ObjectRefHandle&, RE::TESObjectCELL*, RE::TESWorldSpace*, const RE::NiPoint3&,
				const RE::NiPoint3&);
			static REL::Relocation<MoveToFn> moveTo{ RELOCATION_ID(56227, 56626) };
			moveTo(a_player, RE::ObjectRefHandle(), cell, ws, gArrival.pos, gArrival.angle);
		}
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
		HandleHealthDamageHook::func = vtbl.write_vfunc(0x104, HandleHealthDamageHook::thunk);
		if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) events->AddEventSink<RE::TESHitEvent>(HitSink::Get());
		ResolveHitPipeline();
		SKSE::log::info("Steve combat ready: on a trip, Minecraft's combat decides Steve's hits and his health");
	}

	bool HitCodeReady() { return gProcessHit && gHitDataCtor; }
	void ConstructHitData(RE::HitData* a_out) { gHitDataCtor(a_out); }
	void ProcessHit(RE::Actor* a_victim, RE::HitData& a_hit) { gProcessHit(a_victim, a_hit); }

	void Update(RE::PlayerCharacter* a_player, float a_delta)
	{
		UpdateFlashes(a_delta);
		if (!AvatarRender::SteveShown()) gArrival.valid = false;  // a new visit starts when Steve is shown again
		const bool active = StevePuppet::Driving() && !a_player->IsDead();
		if (active != gActive) {
			SKSE::log::info("Steve combat {}", active ? "on: Minecraft decides hits and health" : "off: Skyrim's own combat");
			gActive = active;
			gHealthPrimed = false;
			gDot = PendingHurt{};
			gLastHit = RecentHit{};
			if (active && !gArrival.valid) RememberArrival(a_player);
		}
		if (!active) {
			SetEssential(a_player, false);
			AvatarLink::WriteActors(nullptr, 0);
			AvatarLink::McEvent ev;
			while (AvatarLink::PopEvent(ev)) {  // stale hits must not land when Minecraft takes over again
				if (ev.type == AvatarLink::kEvDragonHurt || ev.type == AvatarLink::kEvDragonRespawned) McMobs::QueueEvent(ev);  // step 6d-3: his, not Steve's
			}
			return;
		}
		// Skyrim cannot kill its player while Minecraft decides: one huge hit knocks him down for a moment instead.
		SetEssential(a_player, true);
		RE::NiPoint3 steve;
		if (!StevePuppet::Feet(steve)) steve = a_player->GetPosition();
		WriteActorTable(a_player, steve);
		AvatarLink::McEvent ev;
		while (AvatarLink::PopEvent(ev)) {
			switch (ev.type) {
			case AvatarLink::kEvHitActor: ApplyHit(a_player, ev); break;
			case AvatarLink::kEvVisitorDied: VisitorDied(a_player, ev.formId); break;
			case AvatarLink::kEvDragonHurt:
			case AvatarLink::kEvDragonRespawned: McMobs::QueueEvent(ev); break;
			default: break;
			}
		}
		// Minecraft's air decides drowning (SkyrimWater); Skyrim's own breath for its hidden body would add a second drowning.
		// underWaterTimer is taken to be that breath clock (UNVERIFIED: the log line below shows it climbing under water).
		auto& underWater = a_player->GetActorRuntimeData().underWaterTimer;
		static bool loggedBreath = false;
		if (underWater > 0.0f && !loggedBreath) {
			loggedBreath = true;
			SKSE::log::info("Steve combat: Skyrim's under-water timer started ({:.2f} s); held at 0 from now on (Minecraft's air decides drowning)", underWater);
		}
		underWater = 0.0f;
		BridgePlayerDamage(a_player, a_delta);
	}
}
