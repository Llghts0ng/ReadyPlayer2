// Step 5e-1 follow-up (owner's test, November 15, 2026: Steve's third-person view in Skyrim was far more zoomed in
// than Minecraft's). While Steve is shown and Skyrim's camera is in third person, the camera is put where
// Minecraft's F5 camera would be: 4 blocks straight back from Steve's eyes along the look direction, no shoulder
// offset, pulled in when something is in the way (Minecraft's Camera.getMaxZoom does the same against blocks; here
// a ray against Skyrim's world). Skyrim's own look direction (the mouse) is kept.
//
// The hook after PlayerCamera::Update follows SkyCraft's Game.cpp (MIT; third_party/skycraft.md): the function is
// called directly, so its call sites are found in the game's code and redirected. When Minecraft's movement comes
// (step 5e-4) the camera will follow Minecraft's own eye and camera mode, as in SkyCraft.

#include "SteveCamera.h"

#include "AvatarRender.h"
#include "SteveGrab.h"
#include "StevePuppet.h"

namespace SteveCamera
{
	namespace
	{
		constexpr float kUnitsPerBlock = 70.0f;
		constexpr float kDistanceBlocks = 4.0f;         // Minecraft's third-person camera distance
		constexpr float kEyeBlocks = 1.62f;             // Minecraft player's eye height
		constexpr float kSneakEyeBlocks = 1.27f;        // ... while sneaking
		constexpr float kWallMarginUnits = 0.1f * 70.0f;  // Minecraft keeps the camera 0.1 block off what it hits

		// How far back the camera can go before Skyrim's world is in the way (Skyrim units).
		float FreeDistance(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_from, const RE::NiPoint3& a_to)
		{
			auto* cell = a_player->GetParentCell();
			auto* world = cell ? cell->GetbhkWorld() : nullptr;
			const float full = a_from.GetDistance(a_to);
			if (!world) return full;
			RE::bhkPickData pick{};
			const float     s = RE::bhkWorld::GetWorldScale();
			pick.rayInput.from = RE::hkVector4(a_from.x * s, a_from.y * s, a_from.z * s, 0.0f);
			pick.rayInput.to = RE::hkVector4(a_to.x * s, a_to.y * s, a_to.z * s, 0.0f);
			// The camera's collision layer, in the player's own group so the player's body is not hit.
			RE::CFilter filter{};
			a_player->GetCollisionFilterInfo(filter);
			RE::CFilter rayFilter{};
			rayFilter.SetSystemGroup(filter.GetSystemGroup());
			rayFilter.SetCollisionLayer(RE::COL_LAYER::kCameraPick);
			pick.rayInput.filterInfo = rayFilter;
			{
				RE::BSReadLockGuard lock(world->worldLock);
				world->PickObject(pick);
			}
			if (!pick.rayOutput.HasHit()) return full;
			return std::max(0.0f, pick.rayOutput.hitFraction * full - kWallMarginUnits);
		}

		// Moves the camera root to a_pos (SkyCraft's way: the root's translation, local too when its parent is the world
		// origin, Skyrim's cached camera position, then the transform pushed down to the render camera).
		void MoveRoot(RE::PlayerCamera* a_camera, RE::NiNode* a_root, const RE::NiPoint3& a_pos)
		{
			if (!a_root->parent || a_root->parent->world.translate.Length() < 0.001f) a_root->local.translate = a_pos;
			a_root->world.translate = a_pos;
			a_camera->GetRuntimeData2().pos = a_pos;
			RE::NiUpdateData update{};
			a_root->UpdateDownwardPass(update, 0);
		}

		// Step 5e-4 (owner's test: jumping in first person bobbed the view wrongly). While Minecraft moves Steve, Skyrim
		// still animates its hidden body (jumping, falling), and its first-person camera rides that body's head. As in
		// Minecraft, the view now rides at Steve's eye height above Minecraft's feet instead; the eye height eases when he
		// crouches or stands up, as Minecraft's camera does (half the gap each tick).
		void PlaceFirstPerson(RE::PlayerCamera* a_camera)
		{
			static float eye = kEyeBlocks;
			static auto  last = std::chrono::steady_clock::now();
			const auto   now = std::chrono::steady_clock::now();
			const float  dt = std::min(0.1f, std::chrono::duration<float>(now - last).count());
			last = now;
			RE::NiPoint3 feet;
			if (!AvatarRender::SteveShown() || !a_camera->cameraRoot || !a_camera->IsInFirstPerson() || !StevePuppet::Feet(feet)) {
				eye = kEyeBlocks;
				return;
			}
			const float target = StevePuppet::McSneaking() ? kSneakEyeBlocks : kEyeBlocks;
			eye += (target - eye) * std::min(1.0f, 1.0f - std::pow(0.5f, dt * 20.0f));
			feet.z += eye * kUnitsPerBlock;
			MoveRoot(a_camera, a_camera->cameraRoot.get(), feet);
		}

		void Place(RE::PlayerCamera* a_camera)
		{
			PlaceFirstPerson(a_camera);
			if (!AvatarRender::SteveShown() || !a_camera->cameraRoot || !a_camera->IsInThirdPerson()) return;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* body = player ? player->Get3D(false) : nullptr;
			if (!body) return;
			auto* root = a_camera->cameraRoot.get();
			auto* renderCamera = RE::Main::WorldRootCamera();
			if (!renderCamera) return;
			// The look direction comes from the render camera (the NiCamera under the camera root), which looks along
			// its local X, as AvatarRender uses it. The root's own axes do not line up that way (SkyCraft found the
			// same; owner's test 2: using the root's X put the camera off to the side, circling the player). Push this
			// frame's rotation down to it first, so the direction is this frame's, not last frame's.
			{
				RE::NiUpdateData update{};
				root->UpdateDownwardPass(update, 0);
			}
			const auto&        r = renderCamera->world.rotate;
			const RE::NiPoint3 forward{ r.entry[0][0], r.entry[1][0], r.entry[2][0] };
			static bool logged = false;
			if (!logged) {
				logged = true;
				bool underRoot = false;
				for (auto* p = renderCamera->parent; p; p = p->parent) underRoot |= p == root;
				const auto& rr = root->world.rotate;
				const float dot = forward.x * rr.entry[0][0] + forward.y * rr.entry[1][0] + forward.z * rr.entry[2][0];
				SKSE::log::info("Steve camera: render camera {} the camera root; root X vs look direction {:.0f} degrees apart",
					underRoot ? "is under" : "is NOT under", std::acos(std::clamp(dot, -1.0f, 1.0f)) * 57.29578f);
			}
			RE::NiPoint3       eye = body->world.translate;
			bool               sneaking = player->IsSneaking();
			if (StevePuppet::Feet(eye)) sneaking = StevePuppet::McSneaking();  // step 5e-4: Minecraft's own feet and crouch
			eye.z += (sneaking ? kSneakEyeBlocks : kEyeBlocks) * kUnitsPerBlock;
			const RE::NiPoint3 wanted = eye - forward * (kDistanceBlocks * kUnitsPerBlock);
			const RE::NiPoint3 pos = eye - forward * FreeDistance(player, eye, wanted);
			MoveRoot(a_camera, root, pos);
		}

		struct PlayerCameraUpdateHook
		{
			static void thunk(RE::PlayerCamera* a_this)
			{
				func(a_this);
				Place(a_this);
				SteveGrab::Update(true);  // grabbed objects aim from where the camera now is
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
	}

	void Install()
	{
		const auto target = REL::Relocation<std::uintptr_t>{ RELOCATION_ID(49852, 50784) }.address();
		const auto text = REL::Module::get().segment(REL::Segment::textx);
		const auto base = text.address();
		const auto* code = reinterpret_cast<const std::uint8_t*>(base);
		std::vector<std::uintptr_t> sites;
		for (std::size_t i = 0; i + 5 <= text.size(); ++i) {
			if (code[i] != 0xE8) continue;
			std::int32_t rel;
			std::memcpy(&rel, code + i + 1, 4);
			if (base + i + 5 + static_cast<std::intptr_t>(rel) == target) sites.push_back(base + i);
		}
		if (sites.empty() || sites.size() > 4) {
			SKSE::log::warn("Steve camera: found {} calls to PlayerCamera::Update (expected 1 to 4); camera left as Skyrim's", sites.size());
			return;
		}
		for (const auto site : sites) PlayerCameraUpdateHook::func = SKSE::GetTrampoline().write_call<5>(site, PlayerCameraUpdateHook::thunk);
		SKSE::log::info("Steve camera ready ({} call sites): third person sits where Minecraft's would, 4 blocks back", sites.size());
	}
}
