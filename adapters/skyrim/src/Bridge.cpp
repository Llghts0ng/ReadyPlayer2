// Skyrim's end of the bridge (master design section 12, step 3; protocol/bridge.md): a WebSocket to the
// local hub at ws://127.0.0.1:47682/bridge, using IXWebSocket (BSD-3-Clause, from vcpkg, without TLS
// because the connection never leaves this PC). It connects once game data has loaded and tries again
// every five seconds while the hub is not running, so the games and the hub can start in any order.
//
// IXWebSocket calls us on its own thread; anything that touches the game is handed to Skyrim's main
// thread with an SKSE task.

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>

#include "Bridge.h"
#include "AvatarRender.h"
#include "LauncherStart.h"
#include "McBlockCollision.h"
#include "Travel.h"

namespace Bridge
{
	namespace
	{
		constexpr auto kHubUrl = "ws://127.0.0.1:47682/bridge";
		constexpr auto kProtocol = "0.2";

		using json = nlohmann::json;

		ix::WebSocket* gSocket = nullptr;  // lives as long as the game
		std::atomic_bool gConnected{ false };

		void Send(const json& message)
		{
			if (gSocket && gConnected) gSocket->sendText(message.dump());
		}

		std::string Name(const std::string& game)
		{
			if (game == "minecraft") return "Minecraft";
			if (game == "skyrim") return "Skyrim";
			if (game == "hub") return "Hub";
			return game;
		}

		// Shows a short line in the top-left corner (and always logs it).
		void Notify(std::string text)
		{
			SKSE::log::info("Bridge: {}", text);
			text = "[Bridge] " + text;
			SKSE::GetTaskInterface()->AddTask([text] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false); });
		}

		void SendTravelState(bool away)
		{
			Send({ { "type", "travel_state" }, { "to", "all" }, { "state", away ? "away" : "home" } });
		}

		// Runs on Skyrim's main thread.
		void HandleTravel(const std::string& direction, const std::string& from)
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player || !player->GetParentCell()) {
				Send({ { "type", "notice" }, { "to", from }, { "text", "No game is loaded in Skyrim yet; load a save first." } });
				SKSE::log::info("Bridge: travel {} asked by {}, but no game is loaded", direction, from);
				return;
			}
			const bool wantAway = direction == "away";
			if (wantAway == Travel::IsAway()) {
				Send({ { "type", "notice" }, { "to", from }, { "text", wantAway ? "The character is already away." : "The character is already home." } });
				return;
			}
			SKSE::log::info("Bridge: {} asked for travel {}", from, direction);
			wantAway ? Travel::Depart() : Travel::Return();
		}

		void Handle(const json& message)
		{
			const auto type = message.value("type", "");
			const auto from = message.value("from", "hub");
			if (type == "welcome") {
				std::string peers;
				for (const auto& p : message.value("peers", json::array())) peers += (peers.empty() ? "" : ", ") + Name(p.get<std::string>());
				SKSE::log::info("Bridge: connected to hub {}", message.value("hub_version", "?"));
				Notify(peers.empty() ? "Connected to the hub." : "Connected to the hub; also connected: " + peers + ".");
			} else if (type == "peer") {
				Notify(Name(message.value("game", "?")) + (message.value("connected", false) ? " connected." : " disconnected."));
			} else if (type == "notice") {
				Notify(Name(from) + ": " + message.value("text", ""));
			} else if (type == "travel") {
				const auto direction = message.value("direction", "");
				if (direction != "away" && direction != "back") {
					SKSE::log::warn("Bridge: travel with unknown direction '{}'", direction);
					return;
				}
				SKSE::GetTaskInterface()->AddTask([direction, from] { HandleTravel(direction, from); });
			} else if (type == "trip") {
				// Skyrim's safe home is the holding cell: depart = go there, arrive = come back.
				// Launcher L2c: "character" is who travels, picked in the launcher. The Dragonborn lives here: leaving takes him
				// onto Minecraft's terrain (as J does), arriving brings him home. Steve visits: arriving shows him in place
				// of Skyrim's character (as Y does), leaving hides him and parks that character in the holding cell.
				// No character (an older hub): the holding cell only, as in step 4a.
				const bool arrive = message.value("leg", "") == "arrive";
				const auto other = Name(message.value("other", "another world"));
				const auto character = message.value("character", "");
				SKSE::GetTaskInterface()->AddTask([arrive, other, character] {
					auto* player = RE::PlayerCharacter::GetSingleton();
					if (!player || !player->GetParentCell()) {
						SKSE::log::info("Bridge: trip leg ignored, no game is loaded");
						return;
					}
					SKSE::log::info("Bridge: trip with {}, {} {}", character.empty() ? "no character named" : character,
						arrive ? "arriving from" : "leaving for", other);
					if (character == "dragonborn") {
						if (arrive && Travel::IsAway()) Travel::Return();
						McBlockCollision::SetVisiting(!arrive);
					} else if (character == "steve") {
						if (arrive && Travel::IsAway()) Travel::Return();
						AvatarRender::SetSteveShown(arrive);
						if (!arrive && !Travel::IsAway()) Travel::Depart();
					} else if (arrive && Travel::IsAway()) Travel::Return();
					else if (!arrive && !Travel::IsAway()) Travel::Depart();
				});
				Notify(arrive ? "Arriving from " + other + "." : "Leaving for " + other + ".");
			} else if (type == "travel_state") {
				Notify(Name(from) + ": the character is " + (message.value("state", "") == "away" ? "away." : "home."));
			} else if (type == "background") {
				// Skyrim's background mode follows the window on its own in version 0.1 (bridge.md).
				SKSE::log::info("Bridge: {} asked for background {}; Skyrim follows its window instead", from,
					message.value("on", false) ? "on" : "off");
			} else if (type == "start") {
				// Launcher step L2b: load the save picked on the character screen (LauncherStart.cpp).
				// Launcher L4b-4: or make Steve's hidden visitor character first (no "save" then, "visitor" names its save).
				if (message.contains("visitor") && message["visitor"].is_string())
					LauncherStart::MakeVisitorWhenReady(message.value("visitor", ""), message.value("cell", "Riverwood"));
				else LauncherStart::LoadWhenReady(message.value("save", ""));
			} else if (type == "error") {
				Notify("Hub: " + message.value("text", ""));
			} else {
				SKSE::log::info("Bridge: ignored message: {}", message.dump());
			}
		}

		void OnMessage(const ix::WebSocketMessagePtr& msg)
		{
			static bool saidWaiting = false;
			switch (msg->type) {
			case ix::WebSocketMessageType::Open:
				gConnected = true;
				saidWaiting = false;
				Send({ { "type", "hello" }, { "game", "skyrim" }, { "adapter_version", SKSE::GetPluginVersion().string() }, { "protocol", kProtocol },
					{ "pid", ::GetCurrentProcessId() } });  // lets the hub find this window for trips
				SendTravelState(Travel::IsAway());
				break;
			case ix::WebSocketMessageType::Close:
				if (gConnected.exchange(false)) Notify("Lost the connection to the hub.");
				break;
			case ix::WebSocketMessageType::Error:
				if (gConnected.exchange(false)) Notify("Lost the connection to the hub.");
				if (!saidWaiting) {
					SKSE::log::info("Bridge: hub not reachable at {} ({}); trying again every 5 seconds", kHubUrl, msg->errorInfo.reason);
					saidWaiting = true;
				}
				break;
			case ix::WebSocketMessageType::Message: {
				const auto message = json::parse(msg->str, nullptr, false);
				if (message.is_discarded() || !message.is_object()) {
					SKSE::log::warn("Bridge: could not read a message from the hub: {}", msg->str);
				} else {
					Handle(message);
				}
				break;
			}
			default:
				break;
			}
		}
	}

	void Start()
	{
		ix::initNetSystem();
		gSocket = new ix::WebSocket();
		gSocket->setUrl(kHubUrl);
		gSocket->setPingInterval(15);
		gSocket->enableAutomaticReconnection();
		gSocket->setMinWaitBetweenReconnectionRetries(5000);
		gSocket->setMaxWaitBetweenReconnectionRetries(5000);
		gSocket->setOnMessageCallback(OnMessage);
		gSocket->start();
		SKSE::log::info("Bridge: connecting to the hub at {}", kHubUrl);
	}

	void ReportTravelState(bool away)
	{
		SendTravelState(away);
	}

	void ReportVisitorSaved(const std::string& save)
	{
		Send({ { "type", "visitor_saved" }, { "save", save } });
	}

	void ReportReady()
	{
		Send({ { "type", "ready" } });
	}

	void Portal(const std::string& destination)
	{
		if (!gConnected) {
			RE::SendHUDMessage::ShowHUDMessage("[Bridge] Not connected to the hub.", nullptr, false);
			return;
		}
		// Skyrim is in front now; Windows only lets the hub bring the destination forward with our permission.
		if (!::AllowSetForegroundWindow(ASFW_ANY)) SKSE::log::info("Bridge: Windows did not grant foreground permission");
		SKSE::log::info("Bridge: portal to {}", destination);
		Send({ { "type", "portal" }, { "destination", destination } });
	}
}
