// Step 5e-4, Minecraft movement (master design principle 5, changed by the owner November 15, 2026: the avatar keeps its
// home game's movement, the visited world sets terrain and collision). While Steve is shown in Skyrim and Minecraft's
// player stands in the "away" dimension (a trip), Minecraft moves him with its own physics against Skyrim's collision
// (SkyrimCollision.cpp), and Skyrim's player is a puppet put where Minecraft has him every frame. The Skyrim player stays
// in the world, so NPC detection, triggers, quests and projectiles keep working.
//
// Adapted from SkyCraft's skse/src/Game.cpp (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT
// License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later. Kept: the teleport handshake
// (Skyrim decides where he is after doors, loads and fast travel; Minecraft waits there until Skyrim's ground has
// arrived), the puppet itself, Skyrim taking him over for furniture, horses and kill moves, Minecraft's crouch as Skyrim's
// sneak, the interpolation of Minecraft's 20-a-second physics ticks on Skyrim's own frame clock, and the water grid. Left out:
// combat, digging, camera driving (our SteveCamera.cpp), diagnostics.

#include "StevePuppet.h"

#include "AvatarLink.h"
#include "AvatarRender.h"
#include "McSpace.h"
#include "SkyrimCollision.h"
#include "SteveCombat.h"
#include "SteveGround.h"
#include "SteveSounds.h"
#include "SteveGrab.h"

namespace StevePuppet
{
	namespace
	{
		constexpr float kRadToDeg = 57.2957795f;
		constexpr float kSkyrimTeleportThreshold = 300.0f;  // units; bigger jumps are Skyrim moving the player itself
		constexpr float kSettleSeconds = 1.5f;              // Havok bodies stream in for a moment after a load

		// Main thread only (the player's update).
		AvatarLink::McVisit gMc{};
		std::uint32_t       gTeleportSeq = [] {  // starts somewhere new each run, so an old acknowledgement never matches
            LARGE_INTEGER t;
            ::QueryPerformanceCounter(&t);
            return static_cast<std::uint32_t>(t.QuadPart) | 1u;
		}();
		bool          gTeleportPending = true;
		float         gHoldMismatch = 0.0f;
		std::uint32_t gWorldId = 0;
		std::uint32_t gEpoch = 0;
		RE::NiPoint3  gLastSetPos{};
		bool          gHaveLastSet = false;
		float         gSettle = 2.0f;
		bool          gWanted = false;

		std::atomic_bool gDriving{ false };
		std::atomic_bool gSneaking{ false };
		std::mutex       gFeetLock;
		RE::NiPoint3     gFeet{};

		// Minecraft's ticks on our clock (SkyCraft's method). Minecraft ticks exactly every tickMs but stamps each tick a
		// little late and noisily, so the stamps are locked to that rhythm, and we render just far enough in the past
		// that the next tick has always arrived: pure interpolation between ticks, never extrapolation.
		struct Tick
		{
			AvatarLink::McVisit s;
			std::int64_t        at;     // when it happened (QPC), on the locked rhythm
			int                 slots;  // ticks since the one before (2 or more: we missed one)
		};
		std::deque<Tick>       gTicks;
		std::int64_t           gLastFrameQpc = 0;
		int                    gStampOutliers = 0;
		double                 gRenderDelayMs = 10.0;
		std::array<double, 40> gTickDue{};  // the last 2 s: how late each tick was when we first saw it, ms
		std::size_t            gTickDueNext = 0;
		bool                   gTickDueInit = false;

		// Minecraft's feet this frame, interpolated between its last ticks.
		McSpace::Vec InterpolatedFeet()
		{
			McSpace::Vec feet{ gMc.curX, gMc.curY, gMc.curZ };
			if (gMc.tickQpc == 0 || gMc.tickMs <= 0.0f) return feet;
			static const std::int64_t freq = [] { LARGE_INTEGER f; ::QueryPerformanceFrequency(&f); return f.QuadPart; }();
			const double       qpcPerMs = double(freq) / 1000.0;
			const std::int64_t period = std::max<std::int64_t>(1, std::llround(double(gMc.tickMs) * qpcPerMs));
			LARGE_INTEGER      now;
			::QueryPerformanceCounter(&now);
			if (gTicks.empty() || gTicks.back().s.tickQpc != gMc.tickQpc) {
				if (!gTicks.empty() && gMc.tickQpc < gTicks.back().s.tickQpc) gTicks.clear();  // Minecraft restarted
				Tick tick{ gMc, gMc.tickQpc, 1 };
				if (!gTicks.empty()) {
					auto&              last = gTicks.back();
					const std::int64_t n = std::llround(double(gMc.tickQpc - last.at) / double(period));
					const std::int64_t err = gMc.tickQpc - (last.at + n * period);
					if (n == 0 && last.slots >= 2) {
						// Two ticks in one Minecraft frame, both seen: the first belongs a tick earlier.
						last.at -= period;
						last.slots -= 1;
						tick.at = last.at + period;
					} else if (n >= 1 && n <= 10 && std::abs(err) < period * 3 / 10) {
						tick.at = last.at + n * period + err / 16;  // the rhythm is exact; the stamps are noisy
						tick.slots = static_cast<int>(n);
						gStampOutliers = 0;
					} else if (n <= 10 && ++gStampOutliers < 3) {
						tick.slots = static_cast<int>(std::max<std::int64_t>(n, 1));
						tick.at = last.at + tick.slots * period;  // one odd stamp (a hitch): keep the rhythm
					} else {
						gStampOutliers = 0;  // lost the rhythm (a pause): start again from this stamp
					}
				}
				if (gLastFrameQpc != 0) {
					if (!gTickDueInit) {
						gTickDue.fill(gRenderDelayMs - 1.0);
						gTickDueInit = true;
					}
					const double dueMs = double(gLastFrameQpc - tick.at) / qpcPerMs;
					if (dueMs < 30.0) gTickDue[gTickDueNext++ % gTickDue.size()] = dueMs;
				}
				gTicks.push_back(tick);
				if (gTicks.size() > 8) gTicks.pop_front();
			}
			// The delay follows how late ticks have been lately: grows slowly, shrinks more slowly still.
			const double frameMs = gLastFrameQpc != 0 ? double(now.QuadPart - gLastFrameQpc) / qpcPerMs : 0.0;
			gLastFrameQpc = now.QuadPart;
			if (gTickDueInit) {
				const double target = std::clamp(*std::ranges::max_element(gTickDue) + 1.0, 4.0, 30.0);
				const double dt = std::min(frameMs, 100.0) / 1000.0;
				gRenderDelayMs = target > gRenderDelayMs ? std::min(target, gRenderDelayMs + 20.0 * dt) : std::max(target, gRenderDelayMs - 2.0 * dt);
			}
			const std::int64_t renderQpc = now.QuadPart - std::llround(gRenderDelayMs * qpcPerMs);
			std::size_t        i = 0;
			for (std::size_t k = gTicks.size(); k-- > 0;) {
				if (gTicks[k].at <= renderQpc) {
					i = k;
					break;
				}
			}
			const Tick&  tick = gTicks[i];
			const Tick*  next = i + 1 < gTicks.size() ? &gTicks[i + 1] : nullptr;
			const double ticks = double(renderQpc - tick.at) / double(period);
			const double t = std::clamp(ticks, 0.0, 1.0);
			const auto&  s = tick.s;
			feet = { s.prevX + (s.curX - s.prevX) * t, s.prevY + (s.curY - s.prevY) * t, s.prevZ + (s.curZ - s.prevZ) * t };
			if (ticks > 1.0 && next) {
				// Past this tick's end and the next one we have starts later: Minecraft ran one we never saw.
				const auto&  n = next->s;
				const double gap = double(next->at - (tick.at + period));
				const double u = gap > 0.0 ? std::clamp(double(renderQpc - (tick.at + period)) / gap, 0.0, 1.0) : 1.0;
				feet = { s.curX + (n.prevX - s.curX) * u, s.curY + (n.prevY - s.curY) * u, s.curZ + (n.prevZ - s.curZ) * u };
			}
			return feet;
		}

		// Times Skyrim takes the player over: furniture (chairs, beds, crafting stations), horses, kill moves and
		// Skyrim's own special cameras. Minecraft lets go meanwhile and picks him up again wherever Skyrim leaves him.
		const char* SkyrimTakeover(RE::PlayerCharacter* a_player)
		{
			if (a_player->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) return "furniture";
			if (a_player->IsOnMount()) return "riding";
			if (a_player->IsInKillMove()) return "kill move";
			if (auto* camera = RE::PlayerCamera::GetSingleton(); camera && camera->currentState) {
				switch (camera->currentState->id) {
				case RE::CameraState::kFurniture:
				case RE::CameraState::kAnimated:
				case RE::CameraState::kBleedout:
				case RE::CameraState::kDragon:
				case RE::CameraState::kMount:
				case RE::CameraState::kVATS:
					return "Skyrim's camera";
				default:
					break;
				}
			}
			// SkyCraft also checks a raw "AI driven" byte for scripted scenes; left out here (an offset for one game
			// version, UNVERIFIED on ours).
			return nullptr;
		}

		// Minecraft's field of view while it moves Steve, so sprinting widens the view as in Minecraft (owner's test: sprint
		// felt slow). Skyrim's setting is the horizontal angle of a 4:3 view, Minecraft's is vertical (SkyCraft's conversion).
		// Eased per frame, since Minecraft's value only changes 20 times a second.
		void ApplyMcFov(bool a_driving, float a_mcFov, float a_delta)
		{
			static bool  saved = false;
			static float savedFov = 0.0f, current = 0.0f;
			auto*        camera = RE::PlayerCamera::GetSingleton();
			if (!camera) return;
			auto& data = camera->GetRuntimeData2();
			if (!a_driving || a_mcFov < 1.0f) {
				if (saved) {
					data.worldFOV = savedFov;
					saved = false;
					SKSE::log::info("Steve puppet: Skyrim's own field of view back ({:.0f})", savedFov);
				}
				return;
			}
			const float half = std::clamp(a_mcFov, 10.0f, 170.0f) * 0.5f / kRadToDeg;
			const float target = 2.0f * std::atan(std::tan(half) * (4.0f / 3.0f)) * kRadToDeg;
			if (!saved) {
				savedFov = data.worldFOV;
				current = target;
				saved = true;
				SKSE::log::info("Steve puppet: field of view {:.0f} -> Minecraft's {:.0f} (vertical {:.0f})", savedFov, target, a_mcFov);
			}
			current += (target - current) * std::min(1.0f, a_delta * 20.0f);
			data.worldFOV = current;
		}

		// Minecraft's crouch is Skyrim's sneak, so NPC detection, the stealth eye, sneak attacks and the Sneak skill follow
		// it. Skyrim sneaks through its ActionSneak action, as its own Sneak key does (PlayerControls::DoAction, AE 42350).
		void SyncSneak(RE::PlayerCharacter* a_player, bool a_mcSneaking, float a_delta)
		{
			static float retry = 0.0f;
			retry -= a_delta;
			const auto* state = a_player->AsActorState();
			if (state->actorState1.sneaking == a_mcSneaking || retry > 0.0f || a_player->IsDead() || a_player->IsOnMount() || state->IsSwimming()) return;
			auto* controls = RE::PlayerControls::GetSingleton();
			if (!controls || !REL::Module::IsAE()) return;
			using DoActionFn = bool (*)(RE::PlayerControls*, RE::DEFAULT_OBJECT, std::int32_t);
			static const auto doAction = reinterpret_cast<DoActionFn>(REL::ID(42350).address());
			doAction(controls, RE::DEFAULT_OBJECT::kActionSneak, 2);
			retry = 0.3f;  // the animation may refuse (mid-jump); try again in a moment
		}

		// Skyrim's water surface over the block columns around Steve, so Minecraft swims, floats and drowns in Skyrim's
		// lakes and rivers (SkyCraft's WriteWaterGrid). Like SkyCraft, the cell's own lookup is used: SkyCraft found
		// TES::GetWaterHeight missing from the 1.7 address library.
		void WriteWaterGrid(RE::PlayerCharacter* a_player, const McSpace::Vec& a_centre)
		{
			auto* tes = RE::TES::GetSingleton();
			auto* cell = a_player->GetParentCell();
			if (!tes || !cell) return;
			static AvatarLink::WaterGrid grid{};
			constexpr int                kSize = AvatarLink::kWaterGridSize;
			grid.originX = int(std::floor(a_centre.x)) - kSize / 2;
			grid.originZ = int(std::floor(a_centre.z)) - kSize / 2;
			grid.worldId = gWorldId;
			const float probeZ = float(a_centre.y * McSpace::kUnitsPerBlock);
			int         wet = 0;
			for (int dz = 0; dz < kSize; ++dz) {
				for (int dx = 0; dx < kSize; ++dx) {
					auto pos = McSpace::McToSky(grid.originX + dx + 0.5, a_centre.y, grid.originZ + dz + 0.5);
					pos.z = probeZ;
					auto* columnCell = cell->IsInteriorCell() ? cell : tes->GetCell(pos);
					float h = -std::numeric_limits<float>::max();
					if (columnCell) columnCell->GetWaterHeight(pos, h);
					const bool water = std::isfinite(h) && h > -1.0e6f;  // no water reads as a huge negative height (or NaN)
					grid.surface[dz * kSize + dx] = water ? float(h / McSpace::kUnitsPerBlock) : AvatarLink::kNoWater;
					wet += water;
				}
			}
			AvatarLink::WriteWaterGrid(grid);
			static int lastWet = -1;
			if ((wet > 0) != (lastWet > 0)) {
				SKSE::log::info("Steve puppet: {} ({} of {} columns around Steve; surface at Minecraft y {:.2f}, Steve's feet at {:.2f})",
					wet ? "Skyrim water near Steve" : "no Skyrim water near Steve", wet, kSize * kSize,
					grid.surface[(kSize / 2) * kSize + kSize / 2], a_centre.y);
			}
			lastWet = wet;
		}

		void PerFrame(RE::PlayerCharacter* a_player, float a_delta)
		{
			auto*      ui = RE::UI::GetSingleton();
			const bool haveMc = AvatarLink::ReadMcVisit(gMc);
			auto*      cell = a_player->GetParentCell();
			const bool loading = !cell || !a_player->Is3DLoaded() || (ui && ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME));

			// Minecraft wants to move Steve (on a trip, Steve shown); a fresh start each time it begins.
			const bool wanted = haveMc && (gMc.flags & AvatarLink::kMcWantsToMove) && AvatarRender::SteveShown();
			if (wanted && !gWanted) {
				SKSE::log::info("Steve puppet: Minecraft is ready to move Steve; sending his place and Skyrim's ground");
				++gEpoch;
				SkyrimCollision::Reset(gEpoch);
				gTeleportPending = true;
				gSettle = 0.2f;
			}
			gWanted = wanted;

			// World identity: exterior worldspace or interior cell. A new world wipes Minecraft's collision.
			if (cell) {
				auto*      ws = a_player->GetWorldspace();
				const auto id = cell->IsInteriorCell() ? cell->GetFormID() : (ws ? ws->GetFormID() : cell->GetFormID());
				if (id != gWorldId) {
					SKSE::log::info("Steve puppet: world changed {:08X} -> {:08X}", gWorldId, id);
					gWorldId = id;
					++gEpoch;
					SkyrimCollision::Reset(gEpoch);
					gTeleportPending = true;
					gSettle = kSettleSeconds;
				}
			}

			// Skyrim moved the player itself (load door, fast travel, a script, loading a save).
			const auto current = a_player->GetPosition();
			if (loading) {
				gTeleportPending = true;
				gHaveLastSet = false;
				gSettle = kSettleSeconds;
			} else if (gHaveLastSet && current.GetDistance(gLastSetPos) > kSkyrimTeleportThreshold) {
				SKSE::log::info("Steve puppet: Skyrim moved the player ({:.0f} units); Minecraft follows", current.GetDistance(gLastSetPos));
				gTeleportPending = true;
				gHaveLastSet = false;
			}

			static const char* takeover = nullptr;
			const char*        takeoverNow = a_player->IsDead() ? nullptr : SkyrimTakeover(a_player);
			if ((takeoverNow != nullptr) != (takeover != nullptr)) {
				if (takeoverNow) SKSE::log::info("Steve puppet: Skyrim takes the player ({})", takeoverNow);
				else {
					SKSE::log::info("Steve puppet: Skyrim hands the player back");
					gTeleportPending = true;
				}
			}
			takeover = takeoverNow;
			if (gTeleportPending && !loading) {
				++gTeleportSeq;
				gTeleportPending = false;
			}

			// Minecraft holds Steve still after a teleport until Skyrim's ground has arrived around him. If it holds him
			// somewhere Skyrim's player is not, that ground never comes: send the place again.
			const bool arriving = wanted && !loading && gMc.teleportAck != gTeleportSeq && !takeover;
			if (arriving) {
				const auto   here = McSpace::SkyToMc(current);
				const double gap = std::sqrt((here.x - gMc.curX) * (here.x - gMc.curX) + (here.y - gMc.curY) * (here.y - gMc.curY) +
											 (here.z - gMc.curZ) * (here.z - gMc.curZ));
				gHoldMismatch = gap > 8.0 ? gHoldMismatch + a_delta : 0.0f;
				if (gHoldMismatch > 1.0f) {
					SKSE::log::info("Steve puppet: Minecraft is waiting {:.0f} blocks away from Skyrim's player; sending the place again", gap);
					gTeleportPending = true;
					gHoldMismatch = 0.0f;
				}
			} else {
				gHoldMismatch = 0.0f;
			}

			const bool puppet = wanted && gMc.teleportAck == gTeleportSeq && !loading && !a_player->IsDead() && !takeover;
			if (puppet != gDriving.load()) SKSE::log::info("Steve puppet {}", puppet ? "on: Minecraft moves Steve" : "off: Skyrim moves the player");
			gDriving = puppet;
			gSneaking = puppet && (gMc.flags & AvatarLink::kMcSneaking) != 0;

			ApplyMcFov(puppet, gMc.fovDeg, a_delta);
			const auto feetMc = InterpolatedFeet();
			if (puppet) {
				SyncSneak(a_player, (gMc.flags & AvatarLink::kMcSneaking) != 0, a_delta);
				const auto pos = McSpace::McToSky(feetMc.x, feetMc.y, feetMc.z);
				a_player->SetPosition(pos, true);
				if (auto* controller = a_player->GetCharController()) {
					// Minecraft moves him; Skyrim keeps no momentum or fall damage of its own. Its gravity stays on so the
					// body keeps ground contact between our updates (Skyrim's AI does not melee a target in the air).
					controller->SetLinearVelocityImpl(RE::hkVector4(0.0f, 0.0f, 0.0f, 0.0f));
					controller->fallStartHeight = pos.z;
					controller->fallTime = 0.0f;
					if (gMc.flags & AvatarLink::kMcOnGround) {
						controller->context.currentState = RE::hkpCharacterStateType::kOnGround;
						controller->flags.set(RE::CHARACTER_FLAGS::kSupport);
					} else {
						controller->context.currentState = RE::hkpCharacterStateType::kInAir;
					}
				}
				gLastSetPos = pos;
				gHaveLastSet = true;
				std::scoped_lock lock(gFeetLock);
				gFeet = pos;
			}

			// Tell Minecraft where Skyrim's player is and where to put Steve after a teleport.
			AvatarLink::SkyVisit sky{};
			sky.flags = (cell ? AvatarLink::kSkyInGame : 0u) | (loading ? AvatarLink::kSkyLoading : 0u);
			sky.worldId = gWorldId;
			sky.collisionEpoch = gEpoch;
			sky.teleportSeq = gTeleportSeq;
			const auto skyMc = McSpace::SkyToMc(current);
			sky.x = skyMc.x, sky.y = skyMc.y, sky.z = skyMc.z;
			sky.yaw = McSpace::HeadingToMcYaw(a_player->data.angle.z);
			sky.pitch = a_player->data.angle.x * kRadToDeg;
			sky.groundMaterial = puppet ? SteveGround::Under(a_player) : 0u;  // step 5e-3: Minecraft's footsteps
			AvatarLink::WriteSkyVisit(sky);

			// Skyrim's ground around Steve, while Minecraft wants it.
			gSettle -= a_delta;
			if (wanted && !loading && cell && gSettle <= 0.0f) SkyrimCollision::Update(puppet ? feetMc : skyMc);

			// Skyrim's water around Steve, every third frame (as SkyCraft).
			static int waterFrame = 0;
			if (wanted && !loading && cell && ++waterFrame % 3 == 0) WriteWaterGrid(a_player, puppet ? feetMc : skyMc);
		}

		struct PlayerUpdateHook
		{
			static void thunk(RE::PlayerCharacter* a_this, float a_delta)
			{
				func(a_this, a_delta);
				try {
					PerFrame(a_this, a_delta);
					SteveCombat::Update(a_this, a_delta);
					SteveSounds::Update();
					SteveGrab::Update(false);
				} catch (const std::exception& e) {
					SKSE::log::error("Steve puppet: {}", e.what());
				}
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
	}

	void Install()
	{
		SkyrimCollision::Start();
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdateHook::func = vtable.write_vfunc(0xAD, PlayerUpdateHook::thunk);  // Actor::Update (after PoseTest's hook)
		SKSE::log::info("Steve puppet ready: on a trip, Minecraft's movement moves Steve over Skyrim's ground");
	}

	bool Driving() { return gDriving; }

	bool Feet(RE::NiPoint3& a_out)
	{
		if (!gDriving) return false;
		std::scoped_lock lock(gFeetLock);
		a_out = gFeet;
		return true;
	}

	bool McSneaking() { return gSneaking; }
}
