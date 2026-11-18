// Step 5d, the Dragonborn in Minecraft (master design principle 5: the visited world sets the terrain, the avatar keeps
// its home game's movement). Skyrim's own movement must walk him over Minecraft's terrain, so Minecraft's solid blocks
// have to be solid ground in Skyrim's physics.
//
// Method (owner's decision, November 18, 2026, option A; master design section 16): Minecraft's blocks become REAL
// collision objects in Skyrim, so Skyrim treats them like any rock: its own ground check, jumping, landing, and later
// arrows, items and bodies. The first method, invisible planes added to Havok's character proxy (adapted from SkyCraft's
// DigPhysics.cpp), held characters up but Skyrim's ground check never accepted them; it was removed after the real
// blocks passed (owner's test, November 18: "It worked this time"). See git history before this change for that code.
//
// TEST (TEMPORARY, J key): builds or removes a structure of real stone blocks in front of the player: four one-block
// steps up to a floating 13 x 13 platform with a 2 x 2 hole, a pillar and a wall. Each block is the importer's stone
// block (BlockTest; sampled Minecraft texture, its own box collision), one placed object per block. Later the blocks come
// from Minecraft (around the Dragonborn's place there), merged into fewer, larger shapes.

#include "McBlockCollision.h"

#include "BlockTest.h"
#include "McSpace.h"
#include "SteveControls.h"

namespace McBlockCollision
{
	namespace
	{
		constexpr std::uint32_t kTestKey = 0x24;  // J (DirectInput scan code)

		// The test structure, in Minecraft block cells.
		struct Blocks
		{
			int                       x0 = 0, y0 = 0, z0 = 0, sx = 0, sy = 0, sz = 0;
			std::vector<std::uint8_t> solid;
			int                       platformTop = 0;  // Minecraft y of the platform's top
		};
		std::unique_ptr<Blocks>               gTestBlocks;  // main thread only (input events)
		std::vector<RE::ObjectRefHandle>      gShown, gPending;
		std::chrono::steady_clock::time_point gPlacedAt;

		void Show(RE::PlayerCharacter* a_player, RE::TESObjectSTAT* a_stone, int a_x, int a_y, int a_z)
		{
			auto ref = a_player->PlaceObjectAtMe(a_stone, false);  // not persistent: not kept in the save
			if (!ref) return;
			ref->SetAngle({ 0.0f, 0.0f, 0.0f });
			ref->SetPosition(McSpace::McToSky(a_x + 0.5, a_y + 0.5, a_z + 0.5));  // the stone mesh is centred on its origin
			ref->Update3DPosition(true);
			gShown.push_back(ref->GetHandle());
			gPending.push_back(ref->GetHandle());
		}

		// Logs once every placed block has its 3D, and with it its collision, loaded (owner's test: 224 blocks in 44 ms).
		void FinishShown()
		{
			if (gPending.empty()) return;
			std::erase_if(gPending, [](const RE::ObjectRefHandle& a_handle) {
				auto ref = a_handle.get();
				return !ref || ref->Get3D() != nullptr;
			});
			if (!gPending.empty()) return;
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - gPlacedAt).count();
			SKSE::log::info("Block physics test: {} real blocks loaded with their own collision, {} ms after placing", gShown.size(), ms);
		}

		void RemoveShown()
		{
			for (const auto& handle : gShown) {
				if (auto ref = handle.get()) {
					ref->Disable();
					ref->SetDelete(true);
				}
			}
			gShown.clear();
			gPending.clear();
		}

		void BuildTest(RE::PlayerCharacter* a_player)
		{
			auto* stone = BlockTest::StoneBlock();
			if (!stone) {
				SKSE::log::warn("Block physics test: the stone block was not found (run the importer); no blocks placed");
				return;
			}
			const auto feet = McSpace::SkyToMc(a_player->GetPosition());
			const int  fx = int(std::floor(feet.x)), fy = int(std::floor(feet.y + 0.01)), fz = int(std::floor(feet.z));
			// The way he faces, snapped to a Minecraft axis. Skyrim heading h: forward (sin h, cos h) -> Minecraft (sin h, -cos h).
			const float h = a_player->data.angle.z;
			const float fwdX = std::sin(h), fwdZ = -std::cos(h);
			int         dx = 0, dz = 0;
			if (std::fabs(fwdX) > std::fabs(fwdZ)) dx = fwdX > 0 ? 1 : -1;
			else dz = fwdZ > 0 ? 1 : -1;
			const int lx = -dz, lz = dx;  // sideways

			constexpr int kDepth = 18, kHalfWidth = 6, kHeight = 7;
			auto          blocks = std::make_unique<Blocks>();
			const int     ax = fx + dx * kDepth + lx * kHalfWidth, bx = fx - lx * kHalfWidth;
			const int     az = fz + dz * kDepth + lz * kHalfWidth, bz = fz - lz * kHalfWidth;
			blocks->x0 = std::min({ fx, ax, bx, fx + dx * kDepth - lx * kHalfWidth });
			blocks->z0 = std::min({ fz, az, bz, fz + dz * kDepth - lz * kHalfWidth });
			blocks->y0 = fy;
			blocks->sx = std::abs(dx) * kDepth + std::abs(lx) * 2 * kHalfWidth + 1;
			blocks->sz = std::abs(dz) * kDepth + std::abs(lz) * 2 * kHalfWidth + 1;
			blocks->sy = kHeight;
			blocks->solid.assign(std::size_t(blocks->sx) * blocks->sy * blocks->sz, 0);
			blocks->platformTop = fy + 4;
			auto set = [&](int a_f, int a_l, int a_y, bool a_solid) {
				const int x = fx + dx * a_f + lx * a_l - blocks->x0, z = fz + dz * a_f + lz * a_l - blocks->z0, y = a_y - blocks->y0;
				if (x < 0 || y < 0 || z < 0 || x >= blocks->sx || y >= blocks->sy || z >= blocks->sz) return;
				blocks->solid[(std::size_t(y) * blocks->sz + z) * blocks->sx + x] = a_solid ? 1 : 0;
			};
			for (int i = 1; i <= 4; ++i)  // four steps, one block each, three wide
				for (int l = -1; l <= 1; ++l)
					for (int y = fy; y < fy + i; ++y) set(i, l, y, true);
			for (int f = 5; f <= 17; ++f)  // the platform, one block thick, top at fy + 4
				for (int l = -6; l <= 6; ++l) set(f, l, fy + 3, true);
			for (int f = 10; f <= 11; ++f)  // a 2 x 2 hole
				for (int l = 0; l <= 1; ++l) set(f, l, fy + 3, false);
			for (int y = fy + 4; y <= fy + 6; ++y) set(8, -4, y, true);  // a pillar, 3 high
			for (int l = -6; l <= 6; ++l)                                // a wall at the far edge, 2 high
				for (int y = fy + 4; y <= fy + 5; ++y) set(17, l, y, true);

			const auto start = std::chrono::steady_clock::now();
			for (int y = 0; y < blocks->sy; ++y)
				for (int z = 0; z < blocks->sz; ++z)
					for (int x = 0; x < blocks->sx; ++x)
						if (blocks->solid[(std::size_t(y) * blocks->sz + z) * blocks->sx + x]) Show(a_player, stone, blocks->x0 + x, blocks->y0 + y, blocks->z0 + z);
			gPlacedAt = std::chrono::steady_clock::now();
			const auto placeMs = std::chrono::duration<double, std::milli>(gPlacedAt - start).count();
			SKSE::log::info("Block physics test: real test blocks built at Minecraft ({}, {}, {}), facing ({}, {}), placed in {:.1f} ms: steps up to a "
							"platform (top at y {}) with a hole, a pillar and a wall",
				fx, fy, fz, dx, dz, placeMs, blocks->platformTop);
			gTestBlocks = std::move(blocks);
			FinishShown();
		}

		void Report()
		{
			static auto next = std::chrono::steady_clock::now();
			const auto  now = std::chrono::steady_clock::now();
			if (now < next) return;
			next = now + std::chrono::seconds(5);
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!gTestBlocks || !player) return;
			const auto feet = McSpace::SkyToMc(player->GetPosition());
			auto*      controller = player->GetCharController();
			const bool standing = controller && controller->flags.any(RE::CHARACTER_FLAGS::kSupport);
			SKSE::log::info("Block physics test, last 5 s: player feet at y {:.2f} ({:+.2f} from the platform top), {} "
							"(expected: 'standing' whenever the feet are on a block, so he can jump again)",
				feet.y, feet.y - gTestBlocks->platformTop, standing ? "standing" : "in the air");
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				Report();
				FinishShown();
				if (!a_events) return RE::BSEventNotifyControl::kContinue;
				auto* ui = RE::UI::GetSingleton();
				if (ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *a_events; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kTestKey ||
						!SteveControls::ForSkyrim(button))
						continue;
					if (gTestBlocks) {
						gTestBlocks.reset();
						RemoveShown();
						SKSE::log::info("Block physics test: test blocks removed");
					} else if (auto* player = RE::PlayerCharacter::GetSingleton()) {
						BuildTest(player);
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Block physics ready (test: J builds or removes real test blocks)");
	}
}
