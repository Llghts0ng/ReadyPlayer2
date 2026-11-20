// Step 6c-1: the Dragonborn's Skyrim interface over Minecraft (plan: docs/research/skyrim-interface-in-minecraft.md,
// DECIDED by the owner, November 20, 2026).
//
// An overlay: while he visits Minecraft, Skyrim's interface (every Scaleform menu, the HUD included) is drawn into a
// see-through texture of our own instead of onto Skyrim's screen, and that picture goes to Minecraft, which lays it over
// its own frame (SkyrimInterface.java). Skyrim's window is behind Minecraft's then, so nothing is lost on Skyrim's side.
//
// How: every menu draws itself with its Scaleform movie's Display() (entry 0x26 of the movie's function table), one
// function for all of Skyrim's movies. That function is intercepted (Microsoft Detours, MIT), read at runtime from the HUD's
// own movie, so no address is hard-coded. While it runs, any screen-sized render target Skyrim binds (the screen) is
// swapped for ours, both the one bound when Display() starts and any bound inside it (ID3D11DeviceContext::
// OMSetRenderTargets, intercepted too, only acts inside Display()). Drawn over full transparency, Scaleform's usual blending
// gives colour already multiplied by its transparency (premultiplied), the form Minecraft draws (UNVERIFIED: the check
// below writes one frame to a PNG and logs what its transparency looks like).
//
// The picture is copied to the CPU through three staging textures, reading the one filled two frames earlier, so Skyrim
// never waits for the graphics card.
//
// The skills menu (its stars) and the map are drawn partly in 3D and cover the screen: while one is open, Skyrim's whole frame is
// sent instead (6c-2 fix). The item menus' turning 3D item (Inventory3DManager::Render) is drawn into our picture too (6c-3). The compass and the activation prompt stay: the space cell holds nothing to point at or activate, and
// Skyrim's north is Minecraft's north (Skyrim y is Minecraft -z).

#include "SkyrimInterface.h"

#include <d3d11.h>
#include <detours/detours.h>
#include <dxgi.h>
#include <ShlObj.h>

#include "AvatarLink.h"
#include "DragonbornControls.h"
#include "GlbWriter.h"

namespace SkyrimInterface
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		// --- Interception ------------------------------------------------------------------------------------------
		using DisplayFn = void (*)(RE::GFxMovieView*);
		using SetTargetsFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
		DisplayFn    gDisplay = nullptr;
		SetTargetsFn gSetTargets = nullptr;
		bool         gHooked = false, gHookFailed = false;
		void*        gDisplayAddress = nullptr;

		// --- State (Skyrim's render thread) ----------------------------------------------------------------------
		std::atomic_bool        gCapturing{ false };  // the picture goes to Minecraft this frame
		int                     gInDisplay = 0;
		ID3D11Device*           gDevice = nullptr;
		ID3D11DeviceContext*    gContext = nullptr;
		ID3D11Texture2D*        gTexture = nullptr;
		ID3D11RenderTargetView* gRtv = nullptr;
		UINT                    gW = 0, gH = 0;
		DXGI_FORMAT             gFormat = DXGI_FORMAT_UNKNOWN;
		bool                    gBgra = false;
		constexpr int           kStaging = 3;
		ID3D11Texture2D*        gStaging[kStaging] = {};
		std::uint64_t           gStagingFrame[kStaging] = {};  // frame id copied into it (0: empty)
		bool                    gStagingOpaque[kStaging] = {};  // it holds Skyrim's whole frame (alpha made solid when shipped)
		std::atomic_bool        gFullFrame{ false };  // step 6c-2: a menu drawn partly in 3D covers the screen: send the whole frame
		std::uint64_t           gFrame = 0;
		std::uint64_t           gSwaps = 0, gSwapsLogged = 0, gShipped = 0;
		Clock::time_point       gCaptureStart{}, gLastReport{};
		bool                    gChecked = false;  // this visit's PNG check is written
		bool                    gItemChecked = false;  // step 6c-3: this visit's inventory check is written
		bool                    gWantItemCheck = false;
		Clock::time_point       gInventorySince{};

		template <class T>
		void SafeRelease(T*& a_ptr)
		{
			if (a_ptr) {
				a_ptr->Release();
				a_ptr = nullptr;
			}
		}

		void ReleaseTargets()
		{
			SafeRelease(gRtv);
			SafeRelease(gTexture);
			for (int i = 0; i < kStaging; ++i) {
				SafeRelease(gStaging[i]);
				gStagingFrame[i] = 0;
			}
			gW = gH = 0;
		}

		// A render target Skyrim draws its screen into: the same size as ours (the screen), and not ours.
		bool IsScreenTarget(ID3D11RenderTargetView* a_rtv)
		{
			if (!a_rtv || a_rtv == gRtv || !gTexture) return false;
			ID3D11Resource* resource = nullptr;
			a_rtv->GetResource(&resource);
			bool screen = false;
			if (resource) {
				ID3D11Texture2D* texture = nullptr;
				if (SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture)))) {
					D3D11_TEXTURE2D_DESC desc{};
					texture->GetDesc(&desc);
					screen = desc.Width == gW && desc.Height == gH && desc.SampleDesc.Count == 1;
					texture->Release();
				}
				resource->Release();
			}
			return screen;
		}

		void STDMETHODCALLTYPE HookedSetTargets(ID3D11DeviceContext* a_this, UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
		{
			if (gInDisplay > 0 && gCapturing && a_this == gContext && a_count >= 1 && a_rtvs && IsScreenTarget(a_rtvs[0])) {
				ID3D11RenderTargetView* swapped[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
				const UINT              n = std::min<UINT>(a_count, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT);
				for (UINT i = 0; i < n; ++i) swapped[i] = a_rtvs[i];
				swapped[0] = gRtv;
				++gSwaps;
				return gSetTargets(a_this, n, swapped, a_dsv);
			}
			return gSetTargets(a_this, a_count, a_rtvs, a_dsv);
		}

		// Runs a_draw with every screen-sized render target swapped for ours: the one bound now and any bound inside it.
		template <class F>
		void IntoOurPicture(F&& a_draw)
		{
			if (!gCapturing || gFullFrame || !gRtv || !gContext) return a_draw();  // whole frame: drawn on the screen as usual
			ID3D11RenderTargetView* before[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
			ID3D11DepthStencilView* dsv = nullptr;
			gContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, before, &dsv);
			const bool swap = IsScreenTarget(before[0]);
			if (swap) {
				ID3D11RenderTargetView* ours[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
				std::copy(std::begin(before), std::end(before), ours);
				ours[0] = gRtv;
				gSetTargets(gContext, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, ours, dsv);
				++gSwaps;
			}
			++gInDisplay;
			a_draw();
			--gInDisplay;
			// Put back what Skyrim had bound, so its own drawing afterwards is unchanged.
			gSetTargets(gContext, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, before, dsv);
			for (auto*& rtv : before) SafeRelease(rtv);
			SafeRelease(dsv);
		}

		void HookedDisplay(RE::GFxMovieView* a_this)
		{
			IntoOurPicture([&] { gDisplay(a_this); });
		}

		// Step 6c-3: the inventory's (and the other item menus') turning 3D item is drawn by Inventory3DManager::Render, by the
		// 3D renderer, not by a menu's movie; it goes into our picture too.
		using RenderItemFn = void (*)(RE::Inventory3DManager*);
		RenderItemFn         gRenderItem = nullptr;
		std::atomic_uint32_t gItemRenders{ 0 }, gItemSwaps{ 0 };

		void HookedRenderItem(RE::Inventory3DManager* a_this)
		{
			++gItemRenders;
			const auto swapsBefore = gSwaps;
			IntoOurPicture([&] { gRenderItem(a_this); });
			gItemSwaps += static_cast<std::uint32_t>(gSwaps - swapsBefore);
		}

		void Hook(IDXGISwapChain* a_swapChain)
		{
			if (gHooked || gHookFailed) return;
			auto* ui = RE::UI::GetSingleton();
			auto  hud = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
			if (!hud || !hud->uiMovie) return;  // try again next frame
			if (FAILED(a_swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&gDevice)))) {
				gHookFailed = true;
				SKSE::log::error("Skyrim interface: no graphics device; not caught");
				return;
			}
			gDevice->GetImmediateContext(&gContext);
			auto** movieTable = *reinterpret_cast<void***>(hud->uiMovie.get());
			auto** contextTable = *reinterpret_cast<void***>(gContext);
			gDisplayAddress = movieTable[0x26];
			gDisplay = reinterpret_cast<DisplayFn>(gDisplayAddress);
			gSetTargets = reinterpret_cast<SetTargetsFn>(contextTable[33]);  // ID3D11DeviceContext::OMSetRenderTargets
			DetourTransactionBegin();
			DetourUpdateThread(::GetCurrentThread());
			DetourAttach(reinterpret_cast<PVOID*>(&gDisplay), reinterpret_cast<PVOID>(&HookedDisplay));
			DetourAttach(reinterpret_cast<PVOID*>(&gSetTargets), reinterpret_cast<PVOID>(&HookedSetTargets));
			static REL::Relocation<RenderItemFn> renderItem{ RELOCATION_ID(50882, 51755) };  // Inventory3DManager::Render (CommonLib)
			gRenderItem = reinterpret_cast<RenderItemFn>(renderItem.address());
			DetourAttach(reinterpret_cast<PVOID*>(&gRenderItem), reinterpret_cast<PVOID>(&HookedRenderItem));
			const LONG result = DetourTransactionCommit();
			gHooked = result == NO_ERROR;
			gHookFailed = !gHooked;
			SKSE::log::info("Skyrim interface: menus' Display() at {:X} (SkyrimSE.exe+{:X}), the item menus' 3D item and OMSetRenderTargets intercepted: {}",
				reinterpret_cast<std::uintptr_t>(gDisplayAddress), reinterpret_cast<std::uintptr_t>(gDisplayAddress) - REL::Module::get().base(),
				gHooked ? "ok" : "FAILED");
		}

		// Our texture at the screen's size and format (the swap chain's picture).
		bool EnsureTargets(IDXGISwapChain* a_swapChain)
		{
			ID3D11Texture2D* back = nullptr;
			if (FAILED(a_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) return false;
			D3D11_TEXTURE2D_DESC backDesc{};
			back->GetDesc(&backDesc);
			back->Release();
			if (backDesc.Width > AvatarLink::kMaxOverlayW || backDesc.Height > AvatarLink::kMaxOverlayH) return false;
			if (gTexture && backDesc.Width == gW && backDesc.Height == gH) return true;
			ReleaseTargets();
			DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
			gBgra = false;
			switch (backDesc.Format) {
			case DXGI_FORMAT_R8G8B8A8_UNORM:
			case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
				format = backDesc.Format;
				break;
			case DXGI_FORMAT_B8G8R8A8_UNORM:
			case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
				format = backDesc.Format;
				gBgra = true;
				break;
			default:
				break;
			}
			D3D11_TEXTURE2D_DESC desc{};
			desc.Width = backDesc.Width;
			desc.Height = backDesc.Height;
			desc.MipLevels = 1;
			desc.ArraySize = 1;
			desc.Format = format;
			desc.SampleDesc.Count = 1;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET;
			if (FAILED(gDevice->CreateTexture2D(&desc, nullptr, &gTexture)) || FAILED(gDevice->CreateRenderTargetView(gTexture, nullptr, &gRtv))) {
				ReleaseTargets();
				return false;
			}
			desc.Usage = D3D11_USAGE_STAGING;
			desc.BindFlags = 0;
			desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			for (int i = 0; i < kStaging; ++i) {
				if (FAILED(gDevice->CreateTexture2D(&desc, nullptr, &gStaging[i]))) {
					ReleaseTargets();
					return false;
				}
			}
			gW = desc.Width;
			gH = desc.Height;
			gFormat = format;
			const float clear[4] = { 0, 0, 0, 0 };
			gContext->ClearRenderTargetView(gRtv, clear);
			SKSE::log::info("Skyrim interface: picture {}x{}, format {} (the screen's {})", gW, gH, static_cast<int>(format), static_cast<int>(backDesc.Format));
			return true;
		}

		std::filesystem::path CheckFile(const char* a_name)
		{
			PWSTR                 wide = nullptr;
			std::filesystem::path base;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &wide))) base = wide;
			CoTaskMemFree(wide);
			return base / "ReadyPlayer2" / "cache" / "skyrim" / a_name;
		}

		// Once per visit, about 3 seconds in: one frame to a PNG and what its transparency looks like. Premultiplied means no
		// colour channel above its alpha; "partly see-through" pixels are the soft edges and the shaded backgrounds.
		void Check(const std::uint8_t* a_rgba, UINT a_w, UINT a_h, const char* a_name)
		{
			std::uint64_t clear = 0, solid = 0, partial = 0, overAlpha = 0;
			for (std::uint64_t i = 0, n = std::uint64_t(a_w) * a_h; i < n; ++i) {
				const auto* p = a_rgba + i * 4;
				const auto  a = p[3];
				if (a == 0) {
					++clear;
					if (p[0] | p[1] | p[2]) ++overAlpha;
				} else if (a == 255) {
					++solid;
				} else {
					++partial;
					if (p[0] > a || p[1] > a || p[2] > a) ++overAlpha;
				}
			}
			SKSE::log::info("Skyrim interface check ({}): {}x{}: {} clear, {} solid, {} partly see-through pixels; {} with colour above "
							"their alpha (0 expected if premultiplied); {} screen targets swapped so far",
				a_name, a_w, a_h, clear, solid, partial, overAlpha, gSwaps);
			Glb::Rgba image;
			image.width = a_w;
			image.height = a_h;
			image.pixels.assign(a_rgba, a_rgba + std::uint64_t(a_w) * a_h * 4);
			std::vector<std::uint8_t> png;
			std::string               error;
			const auto                path = CheckFile(a_name);
			std::error_code           ec;
			std::filesystem::create_directories(path.parent_path(), ec);
			if (Glb::EncodePng(image, false, png, error)) {
				std::ofstream out(path, std::ios::binary);
				out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
				SKSE::log::info("Skyrim interface check: wrote {}", path.string());
			} else {
				SKSE::log::warn("Skyrim interface check: PNG failed: {}", error);
			}
		}

		// Menus whose movie draws with another function would be missing from the picture (UNVERIFIED that all share one).
		void ReportOtherMovies()
		{
			static std::set<std::string> reported;
			auto*                        ui = RE::UI::GetSingleton();
			if (!ui) return;
			for (auto& [name, entry] : ui->menuMap) {
				if (!entry.menu || !entry.menu->uiMovie) continue;
				auto** table = *reinterpret_cast<void***>(entry.menu->uiMovie.get());
				const std::string menu(name.c_str());
				if (reported.contains(menu)) continue;
				reported.insert(menu);
				if (table[0x26] == gDisplay || table[0x26] == gDisplayAddress) {
					SKSE::log::info("Skyrim interface: menu {} is caught", menu);
				} else {
					SKSE::log::warn("Skyrim interface: menu {} draws with another function ({:X}); it is missing from Minecraft's picture",
						menu, reinterpret_cast<std::uintptr_t>(table[0x26]));
				}
			}
		}

		// Copies a finished staging picture into the link's back slot (as RGBA) and publishes it.
		bool Ship(int a_index)
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (gContext->Map(gStaging[a_index], 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped) != S_OK) return false;
			auto* dst = AvatarLink::SkyUiBackSlot();
			if (dst) {
				const auto rowBytes = std::size_t(gW) * 4;
				for (UINT y = 0; y < gH; ++y) {
					const auto* src = static_cast<const std::uint8_t*>(mapped.pData) + std::size_t(y) * mapped.RowPitch;
					auto*       row = dst + y * rowBytes;
					std::memcpy(row, src, rowBytes);
					if (gStagingOpaque[a_index]) {
						for (std::size_t x = 3; x < rowBytes; x += 4) row[x] = 255;  // the screen's alpha means nothing
					}
					if (gBgra) {
						for (std::size_t x = 0; x < rowBytes; x += 4) std::swap(row[x], row[x + 2]);
					}
				}
				AvatarLink::PublishSkyUi(gW, gH, gStagingFrame[a_index]);
				++gShipped;
				if (!gChecked && Clock::now() - gCaptureStart > std::chrono::seconds(3)) {
					gChecked = true;
					Check(dst, gW, gH, "interface-check.png");
				}
				if (gWantItemCheck && !gStagingOpaque[a_index]) {
					gWantItemCheck = false;
					gItemChecked = true;
					SKSE::log::info("Skyrim interface: inventory 3D item: drawn {} times so far, {} screen targets swapped while drawing it",
						gItemRenders.load(), gItemSwaps.load());
					Check(dst, gW, gH, "interface-check-inventory.png");
				}
			}
			gContext->Unmap(gStaging[a_index], 0);
			gStagingFrame[a_index] = 0;
			return true;
		}
	}

	void Frame(IDXGISwapChain* a_swapChain)
	{
		Hook(a_swapChain);
		const bool want = gHooked && DragonbornControls::Visiting() && AvatarLink::MinecraftAlive();
		if (want != gCapturing) {
			if (want) {
				gCaptureStart = gLastReport = Clock::now();
				gChecked = gItemChecked = gWantItemCheck = false;
				gInventorySince = {};
				gSwaps = gSwapsLogged = gShipped = 0;
			}
			if (want) {
				SKSE::log::info("Skyrim interface: on: his HUD and menus go to Minecraft's window");
			} else {
				SKSE::log::info("Skyrim interface: off: Skyrim's own screen shows them again ({} pictures sent)", gShipped);
			}
		}
		if (!want) {
			gCapturing = false;
			return;
		}
		if (!EnsureTargets(a_swapChain)) {
			gCapturing = false;
			return;
		}
		// This frame's menus are in our texture. Ship the newest earlier copy the graphics card has finished (older ones are
		// dropped), then queue this frame's copy into a free staging texture (or the oldest), and clear for the next frame.
		if (gCapturing) {
			int order[kStaging] = { 0, 1, 2 };
			std::sort(std::begin(order), std::end(order), [](int a, int b) { return gStagingFrame[a] > gStagingFrame[b]; });
			for (int k = 0; k < kStaging; ++k) {
				const int i = order[k];
				if (gStagingFrame[i] == 0 || !Ship(i)) continue;
				for (int j = k + 1; j < kStaging; ++j) gStagingFrame[order[j]] = 0;  // older than the one shipped
				break;
			}
			int slot = order[kStaging - 1];  // the oldest, or a free one
			for (int i = 0; i < kStaging; ++i) {
				if (gStagingFrame[i] == 0) slot = i;
			}
			bool opaque = false;
			if (gFullFrame) {
				// The skills menu (its stars) and the map are drawn partly in 3D, outside the interface, and cover the screen:
				// send Skyrim's whole frame, menus included, while one is open (owner's test of 0.72: no skills in the menu).
				ID3D11Texture2D* back = nullptr;
				if (SUCCEEDED(a_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) {
					D3D11_TEXTURE2D_DESC desc{};
					back->GetDesc(&desc);
					if (desc.Format == gFormat && desc.SampleDesc.Count == 1) {
						gContext->CopyResource(gStaging[slot], back);
						opaque = true;
					}
					back->Release();
				}
			}
			if (!opaque) gContext->CopyResource(gStaging[slot], gTexture);
			gStagingFrame[slot] = ++gFrame;
			gStagingOpaque[slot] = opaque;
		}
		const float clear[4] = { 0, 0, 0, 0 };
		gContext->ClearRenderTargetView(gRtv, clear);
		gCapturing = true;
		// For the next frame: whole frame while a menu drawn partly in 3D is open.
		if (auto* ui = RE::UI::GetSingleton()) {
			// Step 6c-3 check: once per visit, a second after the inventory opens (its item has loaded by then).
			if (ui->IsMenuOpen(RE::InventoryMenu::MENU_NAME)) {
				if (gInventorySince == Clock::time_point{}) gInventorySince = Clock::now();
				if (!gItemChecked && Clock::now() - gInventorySince > std::chrono::seconds(1)) gWantItemCheck = true;
			} else {
				gInventorySince = {};
			}
			const bool full = ui->IsMenuOpen(RE::StatsMenu::MENU_NAME) || ui->IsMenuOpen(RE::MapMenu::MENU_NAME);
			if (full != gFullFrame) {
				gFullFrame = full;
				if (full) {
					SKSE::log::info("Skyrim interface: a full-screen 3D menu (skills or map) is open: sending Skyrim's whole frame");
				} else {
					SKSE::log::info("Skyrim interface: back to the interface alone");
				}
			}
		}

		const auto now = Clock::now();
		if (now - gLastReport > std::chrono::seconds(10)) {
			gLastReport = now;
			ReportOtherMovies();
			if (gSwaps == gSwapsLogged && !gFullFrame) SKSE::log::warn("Skyrim interface: no menu drew onto the screen in 10 s (nothing to send?)");
			gSwapsLogged = gSwaps;
		}
	}
}
