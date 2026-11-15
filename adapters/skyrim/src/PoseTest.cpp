// Pose-streaming go/no-go test (master design 4.4 item 1a; section 12, step 5a). TEMPORARY SCAFFOLDING.
//
// The question: can the plugin keep the parked character animating while Skyrim is in the background,
// drive his animations from outside, and read his whole skeleton pose every frame? If yes, the home
// game can animate an avatar that another game draws (pose streaming). If no, the method changes.
//
// The U key starts (or stops) a 189-second run. During the run:
//  - the background frame cap is lifted (plugin.cpp asks WantsFullRate());
//  - every 3 seconds the next action is sent from outside, the way a visited world would ask for one:
//    draw weapon, attack, power attack, walk, run, stop and sheathe, stand idle; then the cycle repeats.
//    Attacks are animation graph events (each logs whether the graph accepted it). Walking and running
//    use Skyrim's own auto-move, so the character really moves (setting the graph's "Speed" from outside
//    did not move the legs, owner's test 1: Skyrim recomputes it from movement every frame). After
//    walking and running he is put back on the spot where the walk began;
//  - after every update of the character, the plugin reads every skeleton bone ("NPC ..." nodes of the
//    third-person body), relative to the skeleton's root, and compares it with the previous frame;
//  - once a second it logs: updates per second, how many frames the pose changed, how far the right hand,
//    the left foot, and the character himself moved, the bone count, the cost of reading the pose, and
//    whether Skyrim was in the background or in first person at the time.
// Moving bones while Skyrim is in the background means the test passed (owner's test 1: passed for
// attacks; walking failed with the "Speed" method).

#include "PoseTest.h"
#include "SteveControls.h"

namespace PoseTest
{
	namespace
	{
		constexpr std::uint32_t kTestKey = 0x16;  // U (DirectInput scan code)
		constexpr int           kActions = 7;
		constexpr double        kActionSeconds = 3.0;
		constexpr double        kRunSeconds = kActions * kActionSeconds * 9;  // nine cycles, long enough for scripts/measure.cmd

		using Clock = std::chrono::steady_clock;

		std::atomic_bool  gRunning{ false };
		Clock::time_point gStart;
		int               gAction = -1;
		bool              gMoving = false;
		bool              gRunningGait = false;
		bool              gWasRunning = false;  // the player's own walk/run toggle, restored afterwards
		RE::NiPoint3      gWalkStart;

		struct Bone
		{
			const char*  name;
			RE::NiPoint3 pos;  // relative to the skeleton root
		};
		std::vector<Bone> gLast;  // the previous frame's pose
		RE::NiPoint3      gLastPosition;
		bool              gNamesLogged = false;

		// One second of results.
		struct Second
		{
			int               updates = 0;
			int               changed = 0;      // updates in which some bone moved
			float             handPath = 0.0f;  // how far the right hand moved, in Skyrim units
			float             footPath = 0.0f;  // how far the left foot moved
			float             bodyPath = 0.0f;  // how far the character moved in the cell
			std::size_t       bones = 0;
			double            readMicros = 0.0;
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

		// Skyrim's own auto-move: the same as the player pressing the Auto Move key.
		void SetAutoMove(bool on, bool run)
		{
			auto* controls = RE::PlayerControls::GetSingleton();
			if (!controls) return;
			controls->data.autoMove = on;
			controls->data.running = on ? run : gWasRunning;
		}

		void StopMoving(RE::PlayerCharacter* player)
		{
			if (!gMoving) return;
			gMoving = false;
			SetAutoMove(false, false);
			player->SetPosition(gWalkStart, true);  // true: move the physics capsule too
		}

		void StartAction(RE::PlayerCharacter* player, int action)
		{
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
				SKSE::log::info("PoseTest: action: walk (auto-move)");
				if (auto* controls = RE::PlayerControls::GetSingleton()) gWasRunning = controls->data.running;
				gWalkStart = player->GetPosition();
				gMoving = true;
				gRunningGait = false;
				break;
			case 4:
				SKSE::log::info("PoseTest: action: run (auto-move)");
				gRunningGait = true;
				break;
			case 5:
				SKSE::log::info("PoseTest: action: stop, back to the start spot, and sheathe");
				StopMoving(player);
				player->DrawWeaponMagicHands(false);
				break;
			default:
				SKSE::log::info("PoseTest: action: stand idle");
				break;
			}
		}

		// Every "NPC ..." node under the third-person body, with its position relative to the root.
		void ReadPose(RE::NiAVObject* body, std::vector<Bone>& out, std::size_t* allNodes)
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
				if (allNodes) ++*allNodes;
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

		// Once per run: which bones were found, and how many nodes the skeleton has in all.
		void LogBoneNames(RE::NiAVObject* body)
		{
			std::vector<Bone> bones;
			std::size_t all = 0;
			ReadPose(body, bones, &all);
			std::string names;
			for (const auto& b : bones) {
				if (!names.empty()) names += ", ";
				names += b.name;
			}
			SKSE::log::info("PoseTest: {} nodes under the skeleton root, {} named \"NPC ...\": {}", all, bones.size(), names);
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
				"PoseTest: {} updates/s, pose changed in {}, right hand moved {:.1f}, left foot moved {:.1f}, character moved {:.1f}, "
				"{} bones ({} bytes raw per frame), read {:.0f} us avg; Skyrim in {}, {} person, cell {}",
				s.updates, s.changed, s.handPath, s.footPath, s.bodyPath, s.bones, s.bones * 28, s.updates ? s.readMicros / s.updates : 0.0,
				InBackground() ? "BACKGROUND" : "front", camera && camera->IsInFirstPerson() ? "first" : "third",
				cell && cell->GetFullName() && *cell->GetFullName() ? cell->GetFullName() : cell ? cell->GetFormEditorID() : "none");
			s = Second{};
		}

		void Stop(RE::PlayerCharacter* player, const char* why)
		{
			gRunning = false;
			if (player) StopMoving(player);
			gLast.clear();
			SKSE::log::info("PoseTest: run ended ({}); background frame cap back on", why);
		}

		// Runs on the main thread after each update of the player character.
		void AfterUpdate(RE::PlayerCharacter* player)
		{
			if (!gRunning) return;
			const double elapsed = std::chrono::duration<double>(Clock::now() - gStart).count();
			if (elapsed >= kRunSeconds) {
				Stop(player, "189 seconds");
				return;
			}
			const int action = static_cast<int>(elapsed / kActionSeconds) % kActions;
			if (action != gAction) {
				gAction = action;
				StartAction(player, action);
			}
			if (gMoving) SetAutoMove(true, gRunningGait);  // every frame, in case the game clears it

			auto* body = player->Get3D(false);  // the third-person body, also when the camera is in first person
			if (body && !gNamesLogged) {
				LogBoneNames(body);
				gNamesLogged = true;
			}
			const auto t0 = Clock::now();
			static std::vector<Bone> now;
			if (body) ReadPose(body, now, nullptr); else now.clear();
			auto& s = gSecond;
			s.readMicros += std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
			++s.updates;
			s.bones = now.size();
			const auto position = player->GetPosition();
			if (!gLast.empty() && now.size() == gLast.size()) {
				bool changed = false;
				for (std::size_t i = 0; i < now.size() && !changed; ++i) changed = now[i].pos.GetDistance(gLast[i].pos) > 0.01f;
				if (changed) ++s.changed;
				s.handPath += Moved(now, "NPC R Hand [RHnd]");
				s.footPath += Moved(now, "NPC L Foot [Lft ]");
				const float step = position.GetDistance(gLastPosition);
				if (step < 50.0f) s.bodyPath += step;  // ignore the jump back to the start spot
			}
			gLast = now;
			gLastPosition = position;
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
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || !SteveControls::ForSkyrim(button) || button->GetIDCode() != kTestKey) continue;
					if (gRunning) {
						Stop(RE::PlayerCharacter::GetSingleton(), "U pressed");
					} else {
						gStart = Clock::now();
						gAction = -1;
						gLast.clear();
						gNamesLogged = false;
						gSecond = Second{};
						gRunning = true;
						SKSE::log::info("PoseTest: run started (189 seconds, background frame cap lifted)");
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
		SKSE::log::info("Pose test ready: U runs the 189-second pose-streaming test");
	}
}
