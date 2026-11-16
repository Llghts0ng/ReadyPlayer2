// Steve-block feasibility test (master design section 12, step 1). TEMPORARY SCAFFOLDING:
// test keys stand in for Steve's input and hotbar, which arrive with the bridge.
//   K: place a stone block. If the crosshair is on one of our blocks, the new block goes against the
//      face you look at (so blocks stack up, down, and sideways, as in Minecraft); otherwise it goes
//      two blocks ahead at foot level.
//   L: remove the block the crosshair is on.
// Blocks sit on a 1-meter (70-unit) grid. The block is the Static RP2_MC_Stone (local form 0x800) in
// ReadyPlayer2.esl, which the importer generates with Minecraft's sampled stone texture.

#include "BlockTest.h"
#include "SteveControls.h"

namespace BlockTest
{
	namespace
	{
		constexpr std::uint32_t kPlaceKey = 0x25;   // K (DirectInput scan code)
		constexpr std::uint32_t kRemoveKey = 0x26;  // L
		constexpr float kBlock = 70.0f;             // one Minecraft block = 1 meter = about 70 Skyrim units
		constexpr float kReach = 6.0f;              // how far the crosshair reaches, in blocks
		constexpr RE::FormID kStoneLocalId = 0x800;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";

		// A grid cell. Cell (i, j, k) holds a block centered at (i*70, j*70, k*70 + 35); our cube mesh is
		// centered on its origin, so a block in cell k has its bottom at k*70.
		struct Cell
		{
			int i, j, k;
			bool operator==(const Cell&) const = default;
		};

		RE::NiPoint3 CenterOf(const Cell& c) { return { c.i * kBlock, c.j * kBlock, c.k * kBlock + kBlock / 2.0f }; }
		Cell CellOf(const RE::NiPoint3& center)
		{
			return { static_cast<int>(std::lround(center.x / kBlock)), static_cast<int>(std::lround(center.y / kBlock)),
				static_cast<int>(std::lround((center.z - kBlock / 2.0f) / kBlock)) };
		}

		RE::TESObjectSTAT* StoneBlockForm()
		{
			static RE::TESObjectSTAT* stone = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectSTAT>(kStoneLocalId, kPlugin);
			return stone;
		}

		// Our blocks near the player, by grid cell.
		std::vector<std::pair<Cell, RE::TESObjectREFR*>> NearbyBlocks(RE::PlayerCharacter* player)
		{
			std::vector<std::pair<Cell, RE::TESObjectREFR*>> blocks;
			auto* stone = StoneBlockForm();
			RE::TES::GetSingleton()->ForEachReferenceInRange(player, (kReach + 4.0f) * kBlock, [&](RE::TESObjectREFR* ref) {
				if (ref && ref->GetBaseObject() == stone && !ref->IsDisabled()) blocks.emplace_back(CellOf(ref->GetPosition()), ref);
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return blocks;
		}

		struct Aim
		{
			std::optional<Cell> hit;          // the block the crosshair is on
			std::optional<Cell> before;       // the empty cell just in front of the face that was hit
			RE::TESObjectREFR*  hitRef = nullptr;
		};

		// Walks the camera's line of sight through the grid, one cell at a time (Amanatides-Woo), and stops
		// at the first cell holding one of our blocks.
		Aim Raycast(RE::PlayerCharacter* player)
		{
			Aim aim;
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!camera || !camera->cameraRoot) return aim;
			const auto& world = camera->cameraRoot->world;
			const RE::NiPoint3 origin = world.translate;
			RE::NiPoint3 dir{ world.rotate.entry[0][1], world.rotate.entry[1][1], world.rotate.entry[2][1] };  // camera forward (+Y)
			const float len = dir.Length();
			if (len < 1e-4f) return aim;
			dir = dir / len;

			const auto blocks = NearbyBlocks(player);
			auto occupant = [&](const Cell& c) -> RE::TESObjectREFR* {
				for (const auto& [cell, ref] : blocks)
					if (cell == c) return ref;
				return nullptr;
			};

			// Grid space: cell (i, j, k) spans [i-0.5, i+0.5) x [j-0.5, j+0.5) x [k, k+1).
			float g[3] = { origin.x / kBlock + 0.5f, origin.y / kBlock + 0.5f, origin.z / kBlock };
			float d[3] = { dir.x, dir.y, dir.z };
			int   c[3] = { static_cast<int>(std::floor(g[0])), static_cast<int>(std::floor(g[1])), static_cast<int>(std::floor(g[2])) };
			int   step[3];
			float tMax[3], tDelta[3];
			for (int a = 0; a < 3; ++a) {
				step[a] = d[a] > 0 ? 1 : -1;
				tDelta[a] = d[a] != 0 ? std::abs(1.0f / d[a]) : std::numeric_limits<float>::infinity();
				const float boundary = d[a] > 0 ? (c[a] + 1 - g[a]) : (g[a] - c[a]);
				tMax[a] = d[a] != 0 ? boundary * tDelta[a] : std::numeric_limits<float>::infinity();
			}
			Cell previous{ c[0], c[1], c[2] };
			float t = 0.0f;
			while (t <= kReach) {
				const Cell current{ c[0], c[1], c[2] };
				if (auto* ref = occupant(current)) {
					aim.hit = current;
					aim.hitRef = ref;
					if (!(previous == current)) aim.before = previous;
					return aim;
				}
				previous = current;
				const int a = tMax[0] < tMax[1] ? (tMax[0] < tMax[2] ? 0 : 2) : (tMax[1] < tMax[2] ? 1 : 2);
				t = tMax[a];
				c[a] += step[a];
				tMax[a] += tDelta[a];
			}
			return aim;
		}

		// Fallback when not aiming at a block: two blocks ahead, at foot level.
		Cell FootCell(RE::PlayerCharacter* player)
		{
			const float yaw = player->data.angle.z;
			const RE::NiPoint3 pos = player->GetPosition();
			return { static_cast<int>(std::lround((pos.x + std::sin(yaw) * 2.0f * kBlock) / kBlock)),
				static_cast<int>(std::lround((pos.y + std::cos(yaw) * 2.0f * kBlock) / kBlock)),
				static_cast<int>(std::floor(pos.z / kBlock)) };
		}

		void Place()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* stone = StoneBlockForm();
			if (!player || !stone) {
				SKSE::log::error("Block test: stone block not found in {} (run the importer)", kPlugin);
				return;
			}
			const Aim aim = Raycast(player);
			const Cell cell = aim.before ? *aim.before : FootCell(player);
			const auto at = CenterOf(cell);
			auto ref = player->PlaceObjectAtMe(stone, true);  // persistent, so it is saved
			if (!ref) {
				SKSE::log::error("Block test: placing failed");
				return;
			}
			ref->SetAngle({ 0.0f, 0.0f, 0.0f });
			ref->SetPosition(at);
			ref->Update3DPosition(true);  // move the drawn block too (outdoors it stayed invisible until reload)
			SKSE::log::info("Block test: placed stone {:08X} in cell ({}, {}, {}) {}", ref->GetFormID(), cell.i, cell.j, cell.k,
				aim.before ? "against the block in view" : "two blocks ahead at foot level");
		}

		void Remove()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) return;
			const Aim aim = Raycast(player);
			if (!aim.hitRef) {
				SKSE::log::info("Block test: no stone block under the crosshair");
				return;
			}
			SKSE::log::info("Block test: removed stone {:08X} in cell ({}, {}, {})", aim.hitRef->GetFormID(), aim.hit->i, aim.hit->j, aim.hit->k);
			aim.hitRef->Disable();
			aim.hitRef->SetDelete(true);
		}

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!events) return RE::BSEventNotifyControl::kContinue;
				auto* ui = RE::UI::GetSingleton();
				if (ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *events; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || !SteveControls::ForSkyrim(button)) continue;
					if (button->GetIDCode() == kPlaceKey) Place();
					else if (button->GetIDCode() == kRemoveKey) Remove();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
			input->AddEventSink(&sink);
			SKSE::log::info("Block test ready: K places a stone block (against the block in view), L removes the block in view ({})",
				StoneBlockForm() ? "stone found" : "STONE NOT FOUND");
		}
	}
}

namespace BlockTest
{
	RE::TESObjectSTAT* StoneBlock() { return StoneBlockForm(); }
}
