// Pose-streaming go/no-go test (master design 4.4 item 1a; section 12, step 5a). TEMPORARY SCAFFOLDING.
//
// The question: can the plugin keep the parked character animating while Skyrim is in the background,
// drive his animations from outside, and read his whole skeleton pose every frame? If yes, the home
// game can animate an avatar that another game draws (pose streaming). If no, the method changes.
//
// The U key starts (or stops) a 60-second run. During the run:
//  - the background frame cap is lifted (plugin.cpp asks WantsFullRate());
//  - every 3 seconds the next action is sent to the character's animation graph, from outside, the way
//    a visited world would ask for one: draw weapon, attack, power attack, walk in place, stop and
//    sheathe, stand idle; then the cycle repeats. Each action logs whether the graph accepted it;
//  - after every update of the character, the plugin reads every skeleton bone ("NPC ..." nodes of the
//    third-person body), relative to the skeleton's root, and compares it with the previous frame;
//  - once a second it logs: updates per second, how many frames the pose changed, how far the right hand
//    and the left foot moved, the bone count, the cost of reading the pose, and whether Skyrim was in
//    the background or in first person at the time.
// Moving bones while Skyrim is in the background means the test passed.

#include "PoseTest.h"

namespace PoseTest
{
	namespace
	{
		constexpr std::uint32_t kTestKey = 0x16;  // U (DirectInput scan code)
		constexpr double        kRunSeconds = 60.0;
		constexpr double        kActionSeconds = 3.0;
		constexpr float         kWalkSpeed = 120.0f;  // graph "Speed" while walking in place (Skyrim units per second)

		using Clock = std::chrono::steady_clock;

		std::atomic_bool gRunning{ false };
		Clock::time_point gStart;
		int gAction = -1;
		bool gWalking = false;

		struct Bone
		{
			const char*  name;
			RE::NiPoint3 pos;  // relative to the skeleton root
		};
		std::vector<Bone> gLast;  // the previous frame's pose

		// One second of results.
		struct Second
		{
			int      updates = 0;
			int      changed = 0;     // updates in which some bone moved
			float    handPath = 0.0f;  // how far the right hand moved, in Skyrim units
			float    footPath = 0.0f;  // how far the left foot moved
			std::size_t bones = 0;
			double   readMicros = 0.0;
			Clock::time_point began = Clock::now();
		} gSecond;

		bool InBackground()
		{
			DWORD process = 0;
			::GetWindowThreadProcessId(::GetForegroundWindow(), &process);
			return process != ::GetCurrentProcessId();
		}

		bool Send(RE::PlayerCharacter* player, const char* event)
		{
			const bool accepted = player->NotifyAnimationGraph(event);
			SKSE::log::info("PoseTest: sent \"{}\" to the animation graph: {}", event, accepted ? "accepted" : "REFUSED");
			return accepted;
		}

		void StartAction(RE::PlayerCharacter* player, int action)
		{
			gWalking = false;
			switch (action) {
			case 0:
				SKSE::log::info("PoseTest: action: draw weapon");
				player->DrawWeaponMagicHands(true);
				break;
			case 1:
				SKSE::log::info("PoseTest: action: attack");
				Send(player, "attackStart");
				break;
			case 2:
				SKSE::log::info("PoseTest: action: power attack");
				Send(player, "attackPowerStartInPlace");
				break;
			case 3:
				SKSE::log::info("PoseTest: action: walk in place (graph Speed {} each frame)", kWalkSpeed);
				Send(player, "moveStart");
				gWalking = true;
				break;
			case 4:
				SKSE::log::info("PoseTest: action: stop and sheathe");
				player->SetGraphVariableFloat("Speed", 0.0f);
				Send(player, "moveStop");
				player->DrawWeaponMagicHands(false);
				break;
			default:
				SKSE::log::info("PoseTest: action: stand idle");
				break;
			}
		}

		// Every "NPC ..." node under the third-person body, with its position relative to the root.
		void ReadPose(RE::NiAVObject* body, std::vector<Bone>& out)
		{
			out.clear();
			auto* root = body->GetObjectByName("NPC Root [Root]");
			if (!root) return;
			const auto& rw = root->world;
			const auto toRoot = rw.rotate.Transpose();
			const float scale = rw.scale != 0.0f ? rw.scale : 1.0f;
			std::vector<RE::NiAVObject*> stack{ root };
			while (!stack.empty()) {
				auto* obj = stack.back();
				stack.pop_back();
				const char* name = obj->name.c_str();
				if (name && std::strncmp(name, "NPC ", 4) == 0) {
					out.push_back({ name, (toRoot * (obj->world.translate - rw.translate)) / scale });
				}
				if (auto* node = obj->AsNode()) {
					for (auto& child : node->GetChildren()) {
						if (child) stack.push_back(child.get());
					}
				}
			}
		}

		float Moved(const std::vector<Bone>& now, const char* name)
		{
			if (now.size() != gLast.size()) return 0.0f;
			for (std::size_t i = 0; i < now.size(); ++i) {
				if (std::strcmp(now[i].name, name) == 0) return now[i].pos.GetDistance(gLast[i].pos);
			}
			return 0.0f;
		}

		void LogSecond(RE::PlayerCharacter* player)
		{
			auto& s = gSecond;
			auto* cell = player->GetParentCell();
			auto* camera = RE::PlayerCamera::GetSingleton();
			SKSE::log::info(
				"PoseTest: {} updates/s, pose changed in {}, right hand moved {:.1f}, left foot moved {:.1f}, {} bones ({} bytes raw per frame), "
				"read {:.0f} us avg; Skyrim in {}, {} person, cell {}",
				s.updates, s.changed, s.handPath, s.footPath, s.bones, s.bones * 28, s.updates ? s.readMicros / s.updates : 0.0,
				InBackground() ? "BACKGROUND" : "front", camera && camera->IsInFirstPerson() ? "first" : "third",
				cell && cell->GetFullName() && *cell->GetFullName() ? cell->GetFullName() : cell ? cell->GetFormEditorID() : "none");
			s = Second{};
		}

		void Stop(const char* why)
		{
			gRunning = false;
			gWalking = false;
			gLast.clear();
			if (auto* player = RE::PlayerCharacter::GetSingleton()) player->SetGraphVariableFloat("Speed", 0.0f);
			SKSE::log::info("PoseTest: run ended ({}); background frame cap back on", why);
		}

		// Runs on the main thread after each update of the player character.
		void AfterUpdate(RE::PlayerCharacter* player)
		{
			if (!gRunning) return;
			const double elapsed = std::chrono::duration<double>(Clock::now() - gStart).count();
			if (elapsed >= kRunSeconds) {
				Stop("60 seconds");
				return;
			}
			const int action = static_cast<int>(elapsed / kActionSeconds) % 6;
			if (action != gAction) {
				gAction = action;
				StartAction(player, action);
			}
			if (gWalking) player->SetGraphVariableFloat("Speed", kWalkSpeed);

			auto* body = player->Get3D(false);  // the third-person body, also when the camera is in first person
			const auto t0 = Clock::now();
			static std::vector<Bone> now;
			if (body) ReadPose(body, now); else now.clear();
			auto& s = gSecond;
			s.readMicros += std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
			++s.updates;
			s.bones = now.size();
			if (!gLast.empty() && now.size() == gLast.size()) {
				bool changed = false;
				for (std::size_t i = 0; i < now.size() && !changed; ++i) changed = now[i].pos.GetDistance(gLast[i].pos) > 0.01f;
				if (changed) ++s.changed;
				s.handPath += Moved(now, "NPC R Hand [RHnd]");
				s.footPath += Moved(now, "NPC L Foot [Lft ]");
			}
			gLast = now;
			if (Clock::now() - s.began >= std::chrono::seconds(1)) LogSecond(player);
		}

		struct PlayerUpdate
		{
			static void thunk(RE::PlayerCharacter* player, float delta)
			{
				func(player, delta);
				AfterUpdate(player);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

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
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || button->GetIDCode() != kTestKey) continue;
					if (gRunning) {
						Stop("U pressed");
					} else {
						gStart = Clock::now();
						gAction = -1;
						gLast.clear();
						gSecond = Second{};
						gRunning = true;
						SKSE::log::info("PoseTest: run started (60 seconds, background frame cap lifted)");
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	bool WantsFullRate() { return gRunning; }

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdate::func = vtable.write_vfunc(0xAD, PlayerUpdate::thunk);  // Actor::Update
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Pose test ready: U runs the 60-second pose-streaming test");
	}
}
