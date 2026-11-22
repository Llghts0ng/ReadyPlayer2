// Step 6d-1 (plan: docs/research/dragonborn-combat-in-minecraft.md, confirmed by the owner, November 20, 2026): the mirror of
// Steve's combat. Minecraft lists the mobs near the visiting Dragonborn every tick (the mob table in the avatar link); here
// each gets an invisible stand-in actor at the same place in the space cell, so Skyrim's own combat can hit it with its own
// reach, timing, perks, arrows and spells (his hits reach Minecraft in step 6d-2).
//
// A stand-in is our plugin's plain NPC (RP2_MinecraftMobStandIn, made by the importer): it never acts by itself (AI off) and
// is moved, turned and sized to its mob every frame; it carries the mob's name and its health share, so Skyrim's own
// crosshair name and enemy health bar show the Minecraft mob. Its body is hidden (not drawn; its collision stays, so hits
// still land), shown with the terrain boxes (Shift+J) for tests.

#include "McMobs.h"

#include <unordered_set>

#include "AvatarLink.h"
#include "McBlockCollision.h"

namespace McMobs
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr RE::FormID       kStandInLocalId = 0xE00;  // importer: MobStandIn.StandInId
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";
		constexpr float            kHumanHeightBlocks = 1.8f;  // a scale-1 Skyrim person is about 1.8 blocks tall
		constexpr int              kCreatePerFrame = 4;

		struct StandIn
		{
			RE::ObjectRefHandle ref;
			std::string         name;
			bool                setUp = false;  // AI off, name and size given (once its 3D has loaded)
			bool                ready = false;  // its 3D and physics body exist: it may be moved
			int                 waitFrames = 0;
		};
		std::unordered_map<std::int32_t, StandIn> gStandIns;
		std::vector<AvatarLink::McMob>            gMobs;
		Clock::time_point                         gNextReport{};
		int                                       gCreated = 0, gRemoved = 0, gRefused = 0;

		RE::TESNPC* Base()
		{
			static RE::TESNPC* base = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESNPC>(kStandInLocalId, kPlugin);
			return base;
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

		// A spare stand-in, enabled again, or nullptr when there is none.
		RE::Actor* TakeSpare()
		{
			while (!gSpare.empty()) {
				auto handle = gSpare.back();
				gSpare.pop_back();
				auto  ref = handle.get();
				auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
				if (!actor) continue;  // gone with its cell
				actor->Enable(false);
				++gReused;
				return actor;
			}
			return nullptr;
		}

		// The stand-in's health share follows its mob's, so Skyrim's enemy health bar shows the Minecraft mob's health. Never
		// below 1 point (it must not die by Skyrim's rules; Minecraft decides deaths).
		void FollowHealth(RE::Actor* a_actor, const AvatarLink::McMob& a_mob)
		{
			auto*       av = a_actor->AsActorValueOwner();
			const float max = av->GetPermanentActorValue(RE::ActorValue::kHealth);
			if (max <= 0.0f || a_mob.maxHealth <= 0.0f) return;
			const float target = std::max(1.0f, max * std::clamp(a_mob.health / a_mob.maxHealth, 0.0f, 1.0f));
			const float now = av->GetActorValue(RE::ActorValue::kHealth);
			if (target > now + 0.01f) av->RestoreActorValue(RE::ActorValue::kHealth, target - now);
			else if (target < now - 0.01f) av->DamageActorValue(RE::ActorValue::kHealth, now - target);
		}
	}

	void Update(RE::PlayerCharacter* a_player)
	{
		AvatarLink::ReadMobs(gMobs);  // when nothing new could be read, the last list stays
		auto* base = Base();
		if (!base) {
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
				RE::Actor* made = TakeSpare();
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
				actor->SetScale(std::clamp(mob.height / kHumanHeightBlocks, 0.2f, 4.0f));
			}
			if (auto* node = actor->Get3D()) node->CullNode(!show);
			FollowHealth(actor, mob);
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
			SKSE::log::info("Minecraft mobs, last 5 s: {} near him ({}), {} stand-ins, {} spare; {} made, {} reused, {} put aside, {} refused", gMobs.size(), names.empty() ? "none" : names,
				gStandIns.size(), gSpare.size(), std::exchange(gCreated, 0), std::exchange(gReused, 0), std::exchange(gRemoved, 0), std::exchange(gRefused, 0));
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
