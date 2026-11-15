// Steve-block feasibility test (master design section 12, step 1). TEMPORARY SCAFFOLDING:
// test keys stand in for Steve's input and hotbar, which arrive with the bridge.
//   K: place one stone block two blocks in front of the player, snapped to a 1-meter grid.
//   L: remove our block nearest to that spot.
// The block is the Static RP2_MC_Stone (local form 0x800) in ReadyPlayer2.esl, which the importer
// generates with Minecraft's sampled stone texture and a static box collision.

#include "BlockTest.h"

namespace BlockTest
{
	namespace
	{
		constexpr std::uint32_t kPlaceKey = 0x25;   // K (DirectInput scan code)
		constexpr std::uint32_t kRemoveKey = 0x26;  // L
		constexpr float kBlock = 70.0f;             // one Minecraft block = 1 meter = about 70 Skyrim units
		constexpr RE::FormID kStoneLocalId = 0x800;
		constexpr std::string_view kPlugin = "ReadyPlayer2.esl";

		RE::TESObjectSTAT* StoneBlock()
		{
			static RE::TESObjectSTAT* stone = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectSTAT>(kStoneLocalId, kPlugin);
			return stone;
		}

		// The grid cell two blocks in front of the player, at foot level. Our cube is centered on its
		// origin, so its center sits half a block above the grid floor.
		RE::NiPoint3 TargetCell(RE::PlayerCharacter* player)
		{
			const float yaw = player->data.angle.z;
			const RE::NiPoint3 pos = player->GetPosition();
			const float x = pos.x + std::sin(yaw) * 2.0f * kBlock;
			const float y = pos.y + std::cos(yaw) * 2.0f * kBlock;
			auto snap = [](float v) { return std::round(v / kBlock) * kBlock; };
			return { snap(x), snap(y), std::floor(pos.z / kBlock) * kBlock + kBlock / 2.0f };
		}

		void Place()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* stone = StoneBlock();
			if (!player || !stone) {
				SKSE::log::error("Block test: stone block not found in {} (run the importer)", kPlugin);
				return;
			}
			const auto at = TargetCell(player);
			auto ref = player->PlaceObjectAtMe(stone, true);  // persistent, so it is saved
			if (!ref) {
				SKSE::log::error("Block test: placing failed");
				return;
			}
			ref->SetAngle({ 0.0f, 0.0f, 0.0f });
			ref->SetPosition(at);
			SKSE::log::info("Block test: placed stone {:08X} at ({:.0f}, {:.0f}, {:.0f}) in cell {}", ref->GetFormID(), at.x, at.y, at.z,
				player->GetParentCell() ? player->GetParentCell()->GetFormEditorID() : "?");
		}

		void Remove()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* stone = StoneBlock();
			if (!player || !stone) return;
			const auto at = TargetCell(player);
			RE::TESObjectREFR* nearest = nullptr;
			float best = 3.0f * kBlock;
			RE::TES::GetSingleton()->ForEachReferenceInRange(player, 6.0f * kBlock, [&](RE::TESObjectREFR* ref) {
				if (ref && ref->GetBaseObject() == stone && !ref->IsDisabled()) {
					const float d = ref->GetPosition().GetDistance(at);
					if (d < best) {
						best = d;
						nearest = ref;
					}
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			if (!nearest) {
				SKSE::log::info("Block test: no stone block near the target spot");
				return;
			}
			SKSE::log::info("Block test: removed stone {:08X}", nearest->GetFormID());
			nearest->Disable();
			nearest->SetDelete(true);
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
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown()) continue;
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
			SKSE::log::info("Block test ready: K places a stone block, L removes it ({})", StoneBlock() ? "stone found" : "STONE NOT FOUND");
		}
	}
}
