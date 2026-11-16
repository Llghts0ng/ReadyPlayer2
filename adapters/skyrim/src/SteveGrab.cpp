// Owner's bug (step 5e-1 test 6, November 15, 2026): holding right click grabs an object, but it stays floating where
// it was instead of following Steve. Skyrim pulls a grabbed object with "mouse springs" (Havok actions that pull a point
// on the object towards a target point). Skyrim aims that target from its own player and camera; while Steve is shown
// the camera and the body Skyrim aims from are not where Steve is (UNVERIFIED which one breaks it; the log line below
// tells). Rather than guess, the target is set here every frame: Steve's eyes plus his look direction times the hold
// distance, the same rule as Skyrim's first-person grab.
//
// The hold distance is taken when the grab starts (object to Steve's eyes), kept between 1 and 3 blocks, because
// Skyrim's own grab distance is measured from its camera, which in third person is 4 blocks behind Steve.

#include "SteveGrab.h"

#include "AvatarRender.h"
#include "StevePuppet.h"

namespace SteveGrab
{
	namespace
	{
		constexpr float kUnitsPerBlock = 70.0f;
		constexpr float kEyeBlocks = 1.62f;
		constexpr float kSneakEyeBlocks = 1.27f;
		constexpr float kMinHold = 1.0f * kUnitsPerBlock;
		constexpr float kMaxHold = 3.0f * kUnitsPerBlock;

		RE::ObjectRefHandle gHeld;
		float               gHold = 2.0f * kUnitsPerBlock;

		bool Eye(RE::PlayerCharacter* a_player, RE::NiPoint3& a_out)
		{
			bool sneaking = a_player->IsSneaking();
			if (StevePuppet::Feet(a_out)) sneaking = StevePuppet::McSneaking();
			else if (auto* body = a_player->Get3D(false)) a_out = body->world.translate;
			else return false;
			a_out.z += (sneaking ? kSneakEyeBlocks : kEyeBlocks) * kUnitsPerBlock;
			return true;
		}
	}

	void Update(bool a_afterCamera)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) return;
		auto&      grab = player->GetPlayerRuntimeData().grabData;
		const auto ref = grab.grabbedObject.get();
		if (!ref || grab.grabSpring.empty() || !AvatarRender::SteveShown()) {
			gHeld = {};
			return;
		}

		auto* renderCamera = RE::Main::WorldRootCamera();
		RE::NiPoint3 eye;
		if (!renderCamera || !Eye(player, eye)) return;
		// The render camera looks along its local X (as in SteveCamera.cpp).
		const auto&        r = renderCamera->world.rotate;
		const RE::NiPoint3 forward{ r.entry[0][0], r.entry[1][0], r.entry[2][0] };

		if (grab.grabbedObject != gHeld) {
			gHeld = grab.grabbedObject;
			gHold = std::clamp(ref->GetPosition().GetDistance(eye), kMinHold, kMaxHold);
			SKSE::log::info("Steve grab: holding {:08X} {:.1f} blocks in front of Steve (Skyrim's own distance {:.1f} blocks, {} springs)",
				ref->GetFormID(), gHold / kUnitsPerBlock, grab.grabDistance / kUnitsPerBlock, grab.grabSpring.size());
		}

		const RE::NiPoint3 target = eye + forward * gHold;
		const float        scale = RE::bhkWorld::GetWorldScale();
		const RE::hkVector4 havokTarget(target.x * scale, target.y * scale, target.z * scale, 0.0f);

		// Once a second: where Skyrim itself was aiming (before this overwrite), to show which part of its aim was off.
		static auto last = std::chrono::steady_clock::now();
		const auto  now = std::chrono::steady_clock::now();
		bool        report = !a_afterCamera && now - last > std::chrono::seconds(1);
		if (report) last = now;

		auto* cell = player->GetParentCell();
		auto* world = cell ? cell->GetbhkWorld() : nullptr;
		if (!world) return;
		RE::BSWriteLockGuard lock(world->worldLock);
		for (auto& spring : grab.grabSpring) {
			auto* action = spring ? static_cast<RE::hkpMouseSpringAction*>(spring->referencedObject.get()) : nullptr;
			if (!action) continue;
			if (report) {
				float skyrim[4];
				_mm_storeu_ps(skyrim, action->mousePositionInWorld.quad);
				const RE::NiPoint3 aimed{ skyrim[0] / scale, skyrim[1] / scale, skyrim[2] / scale };
				SKSE::log::info("Steve grab: Skyrim aimed {:.1f} blocks from Steve's target ({:.1f} from his eyes); set to his target",
					aimed.GetDistance(target) / kUnitsPerBlock, aimed.GetDistance(eye) / kUnitsPerBlock);
				report = false;
			}
			action->mousePositionInWorld = havokTarget;
		}
	}
}
