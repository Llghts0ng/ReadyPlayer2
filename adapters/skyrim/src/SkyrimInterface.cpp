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
#include <d3dcompiler.h>
#include <DirectXPackedVector.h>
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

		// Step 6c-3: the item menus' 3D item, drawn into a picture of its own, then laid onto ours (CompositeItem).
		ID3D11Texture2D*          gItemTex = nullptr;
		ID3D11RenderTargetView*   gItemRtv = nullptr;
		ID3D11ShaderResourceView* gItemSrv = nullptr;
		ID3D11Resource*           gBackBuffer = nullptr;  // the swap chain's picture this frame (compared only, not owned)
		int                       gInItem = 0;
		bool                      gItemDrawn = false;  // something went into the item picture this frame

		void ReleaseTargets()
		{
			SafeRelease(gItemSrv);
			SafeRelease(gItemRtv);
			SafeRelease(gItemTex);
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

		bool IsBackBuffer(ID3D11RenderTargetView* a_rtv)
		{
			if (!a_rtv || !gBackBuffer) return false;
			ID3D11Resource* resource = nullptr;
			a_rtv->GetResource(&resource);
			const bool back = resource == gBackBuffer;
			if (resource) resource->Release();
			return back;
		}

		// Step 6c-3 diagnostics: every target the item's drawing binds, logged once per visit.
		std::vector<std::string> gItemBindTexts;
		std::vector<int>         gItemBindDraws;  // draw calls while that target was bound
		int                      gItemBindCount = 0;
		bool                     gItemBindsLogged = false;

		std::vector<std::string> gItemBindSizes;  // sizes (vertices or indices) of the draws while that target was bound
		std::string              gLastItemBinds;  // the last item drawing's binds and draws, for the inventory check

		std::string ItemBindsText()
		{
			std::string text;
			for (std::size_t i = 0; i < gItemBindTexts.size(); ++i) {
				text += std::format("{}[{}, {} draws{}{}]", text.empty() ? "" : " ", gItemBindTexts[i], i < gItemBindDraws.size() ? gItemBindDraws[i] : 0,
					i < gItemBindSizes.size() && !gItemBindSizes[i].empty() ? " of sizes " : "", i < gItemBindSizes.size() ? gItemBindSizes[i] : "");
			}
			return text;
		}

		void NoteItemDraw(UINT a_size, const char* a_kind = "")
		{
			if (gInItem == 0 || gItemBindDraws.empty()) return;  // recorded for every item drawing (logged once per light scheme)
			if (++gItemBindDraws.back() <= 12) gItemBindSizes.back() += std::format("{}{}{}", gItemBindSizes.back().empty() ? "" : ",", a_kind, a_size);
		}

		// The item picture is bound in place of these (this bind's own targets), while the item's geometry pass runs.
		ID3D11RenderTargetView* gItemOrig[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
		ID3D11RenderTargetView* gItemSwapped[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
		UINT                    gItemTargets = 0;
		ID3D11DepthStencilView* gItemDsv = nullptr;
		bool                    gItemSwapNow = false;
		bool                    gItemPhaseDone = false;  // inside Render: a pass onto another surface has begun (0.85)
		constexpr UINT          kFullScreenDraw = 6;  // a full-screen quad: 3 to 6 corners (owner's test of 0.77: Skyrim's sky)

		using DrawIndexedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
		using DrawFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
		DrawIndexedFn gDrawIndexed = nullptr;
		DrawFn        gDraw = nullptr;

		// Inside the item's geometry pass, a full-screen draw (Skyrim filling the scene's empty parts with its sky) goes to
		// Skyrim's own target, not to the item picture; the item's real geometry (hundreds of corners) goes to the item picture.
		// Step 6c-3 diagnostics (owner's test of 0.78): the item is not drawn inside Render; its one full-screen draw pastes an
		// image made earlier. Once, at the inventory check, every image that draw reads is listed and saved as a PNG.
		std::filesystem::path CheckFile(const char* a_name);
		bool                  gDumpItemInputs = false;

		void DumpTexture(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_tex, const D3D11_TEXTURE2D_DESC& a_desc, const std::string& a_name)
		{
			const auto f = a_desc.Format;
			const bool rgba8 = f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_R8G8B8A8_TYPELESS;
			const bool bgra8 = f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_TYPELESS;
			const bool half4 = f == DXGI_FORMAT_R16G16B16A16_FLOAT || f == DXGI_FORMAT_R16G16B16A16_TYPELESS;
			const bool rg8 = f == DXGI_FORMAT_R8G8_UNORM || f == DXGI_FORMAT_R8G8_TYPELESS;
			if ((!rgba8 && !bgra8 && !half4 && !rg8) || a_desc.SampleDesc.Count != 1) return;
			D3D11_TEXTURE2D_DESC sd{};
			sd.Width = a_desc.Width;
			sd.Height = a_desc.Height;
			sd.MipLevels = 1;
			sd.ArraySize = 1;
			sd.Format = f;
			sd.SampleDesc.Count = 1;
			sd.Usage = D3D11_USAGE_STAGING;
			sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			ID3D11Texture2D* staging = nullptr;
			if (FAILED(gDevice->CreateTexture2D(&sd, nullptr, &staging))) return;
			a_ctx->CopySubresourceRegion(staging, 0, 0, 0, 0, a_tex, 0, nullptr);
			D3D11_MAPPED_SUBRESOURCE m{};
			if (FAILED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
				staging->Release();
				return;
			}
			Glb::Rgba image;
			image.width = sd.Width;
			image.height = sd.Height;
			image.pixels.resize(std::size_t(sd.Width) * sd.Height * 4);
			std::uint64_t seen = 0, alphaZero = 0, alphaFull = 0;
			for (UINT y = 0; y < sd.Height; ++y) {
				const auto* row = static_cast<const std::uint8_t*>(m.pData) + std::size_t(y) * m.RowPitch;
				for (UINT x = 0; x < sd.Width; ++x) {
					auto* o = &image.pixels[(std::size_t(y) * sd.Width + x) * 4];
					if (half4) {
						const auto* h = reinterpret_cast<const std::uint16_t*>(row) + x * 4;
						for (int c = 0; c < 4; ++c) o[c] = static_cast<std::uint8_t>(std::clamp(DirectX::PackedVector::XMConvertHalfToFloat(h[c]), 0.0f, 1.0f) * 255.0f + 0.5f);
					} else if (rg8) {
						o[0] = row[x * 2];
						o[1] = row[x * 2 + 1];
						o[2] = 0;
						o[3] = 255;
					} else {
						std::memcpy(o, row + x * 4, 4);
						if (bgra8) std::swap(o[0], o[2]);
					}
					if (o[0] | o[1] | o[2]) ++seen;
					if (o[3] == 0) ++alphaZero;
					if (o[3] == 255) ++alphaFull;
				}
			}
			a_ctx->Unmap(staging, 0);
			staging->Release();
			std::vector<std::uint8_t> png;
			std::string               error;
			const auto                path = CheckFile(a_name.c_str());
			if (Glb::EncodePng(image, false, png, error)) {
				std::ofstream out(path, std::ios::binary);
				out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
			}
			SKSE::log::info("Skyrim interface:   saved {} ({} pixels with colour, alpha 0 in {}, alpha full in {})", path.filename().string(), seen, alphaZero, alphaFull);
		}

		void DumpItemInputs(ID3D11DeviceContext* a_ctx)
		{
			static int draw = 0;  // every draw of the drawing being examined: files item-input-d<draw>-<slot>.png
			++draw;
			SKSE::log::info("Skyrim interface: draw {} of the item drawing (writing to the {}):", draw, gItemSwapNow ? "item picture" : "target Skyrim bound");
			constexpr int kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;  // all 128 (0.79 looked at 8: no item there)
			ID3D11ShaderResourceView* srvs[kSlots] = {};
			a_ctx->PSGetShaderResources(0, kSlots, srvs);
			for (int i = 0; i < kSlots; ++i) {
				if (!srvs[i]) continue;
				ID3D11Resource* resource = nullptr;
				srvs[i]->GetResource(&resource);
				ID3D11Texture2D* texture = nullptr;
				if (resource && SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture)))) {
					D3D11_TEXTURE2D_DESC desc{};
					texture->GetDesc(&desc);
					SKSE::log::info("Skyrim interface: the item paste reads slot {}: {:X} {}x{} format {}, {} mips, bind flags {:X}{}", i,
						reinterpret_cast<std::uintptr_t>(resource) & 0xFFFFFF, desc.Width, desc.Height, static_cast<int>(desc.Format), desc.MipLevels, desc.BindFlags,
						resource == gBackBuffer ? " (the screen)" : "");
					DumpTexture(a_ctx, texture, desc, std::format("item-input-d{}-{}.png", draw, i));
					texture->Release();
				}
				if (resource) resource->Release();
				srvs[i]->Release();
			}
			if (gItemDsv) {
				ID3D11Resource* resource = nullptr;
				gItemDsv->GetResource(&resource);
				ID3D11Texture2D* texture = nullptr;
				if (resource && SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture)))) {
					D3D11_TEXTURE2D_DESC desc{};
					texture->GetDesc(&desc);
					SKSE::log::info("Skyrim interface: the item paste's depth target: {}x{} format {}, bind flags {:X}", desc.Width, desc.Height,
						static_cast<int>(desc.Format), desc.BindFlags);
					texture->Release();
				}
				if (resource) resource->Release();
			} else {
				SKSE::log::info("Skyrim interface: the item paste has no depth target");
			}
		}

		template <class F>
		void ItemDraw(ID3D11DeviceContext* a_this, UINT a_size, F&& a_draw, const char* a_kind = "")
		{
			NoteItemDraw(a_size, a_kind);
			if (gInItem > 0 && gDumpItemInputs) DumpItemInputs(a_this);  // every draw of the examined drawing
			// (0.78 to 0.84 sent draws of 6 corners or fewer back to the screen; since 0.85 the bind rule alone decides, so a
			// spell's sparks, small squares, are kept.)
			a_draw();
		}
		void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_this, UINT a_count, UINT a_start, INT a_base)
		{
			ItemDraw(a_this, a_count, [&] { gDrawIndexed(a_this, a_count, a_start, a_base); });
		}
		void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* a_this, UINT a_count, UINT a_start)
		{
			ItemDraw(a_this, a_count, [&] { gDraw(a_this, a_count, a_start); });
		}
		// The other draw kinds (0.79 counted only the two above), marked in the log: "i" instanced, "x" indirect.
		using DrawIndexedInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
		using DrawInstancedFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
		using DrawIndirectFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Buffer*, UINT);
		DrawIndexedInstancedFn gDrawIndexedInstanced = nullptr;
		DrawInstancedFn        gDrawInstanced = nullptr;
		DrawIndirectFn         gDrawIndexedIndirect = nullptr, gDrawInstancedIndirect = nullptr;
		void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* a_this, UINT a_count, UINT a_instances, UINT a_start, INT a_base, UINT a_startInstance)
		{
			ItemDraw(a_this, a_count, [&] { gDrawIndexedInstanced(a_this, a_count, a_instances, a_start, a_base, a_startInstance); }, "i");
		}
		void STDMETHODCALLTYPE HookedDrawInstanced(ID3D11DeviceContext* a_this, UINT a_count, UINT a_instances, UINT a_start, UINT a_startInstance)
		{
			ItemDraw(a_this, a_count, [&] { gDrawInstanced(a_this, a_count, a_instances, a_start, a_startInstance); }, "i");
		}
		void STDMETHODCALLTYPE HookedDrawIndexedIndirect(ID3D11DeviceContext* a_this, ID3D11Buffer* a_args, UINT a_offset)
		{
			ItemDraw(a_this, 9999, [&] { gDrawIndexedIndirect(a_this, a_args, a_offset); }, "x");
		}
		void STDMETHODCALLTYPE HookedDrawInstancedIndirect(ID3D11DeviceContext* a_this, ID3D11Buffer* a_args, UINT a_offset)
		{
			ItemDraw(a_this, 9999, [&] { gDrawInstancedIndirect(a_this, a_args, a_offset); }, "x");
		}

		void NoteItemBind(ID3D11RenderTargetView* a_rtv, UINT a_count, bool a_swapped)
		{
			if (gItemBindCount >= 24) return;
			++gItemBindCount;
			std::string what = "none";
			if (a_rtv) {
				ID3D11Resource* resource = nullptr;
				a_rtv->GetResource(&resource);
				ID3D11Texture2D* texture = nullptr;
				if (resource && SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture)))) {
					D3D11_TEXTURE2D_DESC desc{};
					texture->GetDesc(&desc);
					what = std::format("{:X} {}x{} format {}{}", reinterpret_cast<std::uintptr_t>(resource) & 0xFFFFFF, desc.Width, desc.Height,
						static_cast<int>(desc.Format), resource == gBackBuffer ? " (the screen)" : "");
					texture->Release();
				}
				if (resource) resource->Release();
			}
			gItemBindTexts.push_back(std::format("{} targets: {}{}", a_count, what, a_swapped ? ", to the item picture" : ""));
			gItemBindDraws.push_back(0);
			gItemBindSizes.emplace_back();
		}

		void STDMETHODCALLTYPE HookedSetTargets(ID3D11DeviceContext* a_this, UINT a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv)
		{
			// Inside the item's drawing (Inventory3DManager::Render), measured with an item loaded (0.81): Skyrim draws the item's
			// geometry straight onto the screen, binding the screen plus a second target (one draw of 3,057 indices for the fur
			// boots, reading the boots' own textures); then screen-wide passes read the screen (now with the item) and the depth
			// buffer, write to other screen-sized targets (one of them fills Skyrim's sky), and paste the result back onto the
			// screen. So only multi-target binds of the screen go to the item picture, and in them only real geometry (ItemDraw
			// sends full-screen draws of 6 corners or fewer to the screen). Owner's tests 0.75 to 0.78: taking the other passes
			// brought in Skyrim's whole world view, its world backdrop, a helper image, or its sky.
			if (gInItem > 0 && gCapturing && a_this == gContext && a_count >= 1 && a_rtvs) {
				// From the first bind until the first pass onto another surface, every bind of the screen: the solid model (screen
				// plus a second target) and the effect passes after it (spells and shouts: fire, sparks; owner, November 20). The
				// passes onto other surfaces that follow fill Skyrim's sky and paste the scene back (owner's tests 0.75 to 0.78).
				if (a_rtvs[0] && !IsBackBuffer(a_rtvs[0])) gItemPhaseDone = true;
				const bool swap = !gItemPhaseDone && IsBackBuffer(a_rtvs[0]) && gItemRtv;
				NoteItemBind(a_rtvs[0], a_count, swap);
				gItemSwapNow = swap;
				if (swap) {
					const UINT n = std::min<UINT>(a_count, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT);
					for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) gItemOrig[i] = gItemSwapped[i] = i < n ? a_rtvs[i] : nullptr;
					gItemSwapped[0] = gItemRtv;
					gItemTargets = n;
					gItemDsv = a_dsv;
					gItemDrawn = true;
					return gSetTargets(a_this, n, gItemSwapped, a_dsv);
				}
				return gSetTargets(a_this, a_count, a_rtvs, a_dsv);
			}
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
		std::atomic_uint32_t gItemRenders{ 0 };

		void HookedRenderItem(RE::Inventory3DManager* a_this)
		{
			++gItemRenders;
			if (!gCapturing || gFullFrame || !gItemRtv || !gContext) return gRenderItem(a_this);
			// The target bound now counts as a bind too (it may be the scene the item is drawn into).
			ID3D11RenderTargetView* before[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
			ID3D11DepthStencilView* dsv = nullptr;
			gContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, before, &dsv);
			// Each item drawing is recorded afresh (until the inventory check logs one, when an item has surely loaded).
			gItemBindTexts.clear();
			gItemBindDraws.clear();
			gItemBindSizes.clear();
			gItemBindCount = 0;
			const auto& models = a_this->GetRuntimeData().loadedModels;
			const bool  hasItem = !models.empty() && models[0].spModel;
			gItemPhaseDone = false;  // a new drawing: the screen binds come first
			++gInItem;
			HookedSetTargets(gContext, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, before, dsv);
			// No sub-pixel camera shift (TAA jitter) for the item: Skyrim smooths that shift away in a later pass we do not take, so
			// the item shook a little in Minecraft and stood still in Skyrim (owner's test of 0.83). Put back afterwards.
			auto* state = RE::BSGraphics::State::GetSingleton();
			float halton[2][8] = {};
			if (state) {
				std::memcpy(halton, state->GetRuntimeData().haltonSequence, sizeof(halton));
				std::memset(state->GetRuntimeData().haltonSequence, 0, sizeof(halton));
			}
			gRenderItem(a_this);
			if (state) std::memcpy(state->GetRuntimeData().haltonSequence, halton, sizeof(halton));
			--gInItem;
			gItemSwapNow = false;
			gDumpItemInputs = false;
			gSetTargets(gContext, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, before, dsv);  // what Skyrim had bound
			for (auto*& rtv : before) SafeRelease(rtv);
			SafeRelease(dsv);
			// Step 6c-3 diagnostics: once per visit, from the first drawing with an item model loaded (0.79 and 0.80 logged at a
			// fixed second after the inventory opened, before an item was chosen).
			// Since 0.85, also once per light scheme (items, and spells and shouts, which are drawn as effects).
			static std::set<int> loggedSchemes;
			const int            scheme = static_cast<int>(a_this->currentLightScheme);
			if (hasItem && !loggedSchemes.contains(scheme)) {
				loggedSchemes.insert(scheme);
				gLastItemBinds = ItemBindsText();
				SKSE::log::info("Skyrim interface: first drawing with a model loaded ({}) bound: {}",
					scheme == static_cast<int>(RE::INTERFACE_LIGHT_SCHEME::kInventoryMagic) ? "spells and shouts" : std::format("light scheme {}", scheme),
					gLastItemBinds);
			}
			if (hasItem && !gItemBindsLogged) {
				gItemBindsLogged = true;
				if (!gItemChecked) gWantItemCheck = true;  // and the check picture from this moment
			}
		}

		// Laying the item picture onto ours, with Skyrim's own alpha (since 0.85): solid objects come out solid, glows add light.
		// Values above 1 are clamped.
		constexpr char kItemShader[] = R"(
Texture2D item : register(t0);
float4 VSMain(uint id : SV_VertexID) : SV_Position {
	float2 uv = float2((id << 1) & 2, id & 2);
	return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float4 PSMain(float4 pos : SV_Position) : SV_Target {
	float4 s = item.Load(int3(pos.xy, 0));
	float3 c = saturate(s.rgb);
	// Skyrim's own coverage where it wrote one (soft edges, thin straps: owner's test of 0.82 showed them as hard dark
	// pixels); where it wrote none, any colour counts as solid.
	float a = saturate(s.a);  // Skyrim marks solid objects fully solid (0.84 check: 25,182 solid pixels, 12,017 with colour); glows
	                          // (fire, sparks) carry colour without solidity and add their light over Minecraft, as in Skyrim
	return float4(c, a);  // blended onto a cleared picture, the colour already carries its coverage
}
)";
		ID3D11VertexShader* gItemVs = nullptr;
		ID3D11PixelShader*  gItemPs = nullptr;
		ID3D11BlendState*   gItemBlend = nullptr;
		ID3D11RasterizerState*   gItemRaster = nullptr;
		ID3D11DepthStencilState* gItemDepth = nullptr;
		bool                gItemShaderFailed = false;

		bool ItemShader()
		{
			if (gItemVs && gItemPs) return true;
			if (gItemShaderFailed) return false;
			gItemShaderFailed = true;
			ID3DBlob *vs = nullptr, *ps = nullptr, *errors = nullptr;
			auto compile = [&](const char* a_entry, const char* a_target, ID3DBlob** a_out) {
				const bool ok = SUCCEEDED(D3DCompile(kItemShader, sizeof(kItemShader) - 1, "rp2_item", nullptr, nullptr, a_entry, a_target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, a_out, &errors));
				if (!ok) SKSE::log::error("Skyrim interface: item shader {} failed: {}", a_entry, errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?");
				SafeRelease(errors);
				return ok;
			};
			if (!compile("VSMain", "vs_5_0", &vs) || !compile("PSMain", "ps_5_0", &ps)) {
				SafeRelease(vs);
				SafeRelease(ps);
				return false;
			}
			gDevice->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &gItemVs);
			gDevice->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &gItemPs);
			SafeRelease(vs);
			SafeRelease(ps);
			D3D11_BLEND_DESC bd{};
			bd.RenderTarget[0].BlendEnable = TRUE;  // premultiplied "over", as the menus are
			bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
			bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
			bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
			bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
			bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			gDevice->CreateBlendState(&bd, &gItemBlend);
			D3D11_RASTERIZER_DESC rd{};
			rd.FillMode = D3D11_FILL_SOLID;
			rd.CullMode = D3D11_CULL_NONE;
			rd.DepthClipEnable = TRUE;
			gDevice->CreateRasterizerState(&rd, &gItemRaster);
			D3D11_DEPTH_STENCIL_DESC dd{};
			gDevice->CreateDepthStencilState(&dd, &gItemDepth);  // no depth test
			gItemShaderFailed = !(gItemVs && gItemPs && gItemBlend && gItemRaster && gItemDepth);
			return !gItemShaderFailed;
		}

		// At the end of the frame: the item picture onto ours, then cleared for the next frame. Skyrim's pipeline state is
		// saved and put back (as Overlay.cpp does).
		void CompositeItem()
		{
			if (!gItemDrawn || !gItemSrv || !ItemShader()) return;
			gItemDrawn = false;
			static bool dumped = false;  // once per Skyrim session: the item picture as Skyrim left it (colour and alpha)
			if (!dumped && gItemBindsLogged && gItemTex) {
				dumped = true;
				D3D11_TEXTURE2D_DESC desc{};
				gItemTex->GetDesc(&desc);
				SKSE::log::info("Skyrim interface: the item picture before it is laid on:");
				DumpTexture(gContext, gItemTex, desc, "item-picture.png");
			}
			ID3D11RenderTargetView*   oldRtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
			ID3D11DepthStencilView*   oldDsv = nullptr;
			ID3D11BlendState*         oldBlend = nullptr;
			float                     oldFactor[4]{};
			UINT                      oldMask = 0;
			ID3D11RasterizerState*    oldRaster = nullptr;
			ID3D11DepthStencilState*  oldDepth = nullptr;
			UINT                      oldStencil = 0;
			D3D11_VIEWPORT            oldVps[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
			UINT                      oldVpCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
			D3D11_PRIMITIVE_TOPOLOGY  oldTopo{};
			ID3D11InputLayout*        oldLayout = nullptr;
			ID3D11VertexShader*       oldVs = nullptr;
			ID3D11PixelShader*        oldPs = nullptr;
			ID3D11ShaderResourceView* oldSrv = nullptr;
			gContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, &oldDsv);
			gContext->OMGetBlendState(&oldBlend, oldFactor, &oldMask);
			gContext->RSGetState(&oldRaster);
			gContext->OMGetDepthStencilState(&oldDepth, &oldStencil);
			gContext->RSGetViewports(&oldVpCount, oldVps);
			gContext->IAGetPrimitiveTopology(&oldTopo);
			gContext->IAGetInputLayout(&oldLayout);
			gContext->VSGetShader(&oldVs, nullptr, nullptr);
			gContext->PSGetShader(&oldPs, nullptr, nullptr);
			gContext->PSGetShaderResources(0, 1, &oldSrv);

			D3D11_VIEWPORT vp{ 0, 0, float(gW), float(gH), 0, 1 };
			const float    factor[4]{};
			gSetTargets(gContext, 1, &gRtv, nullptr);
			gContext->OMSetBlendState(gItemBlend, factor, 0xFFFFFFFF);
			gContext->OMSetDepthStencilState(gItemDepth, 0);
			gContext->RSSetState(gItemRaster);
			gContext->RSSetViewports(1, &vp);
			gContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			gContext->IASetInputLayout(nullptr);
			gContext->VSSetShader(gItemVs, nullptr, 0);
			gContext->PSSetShader(gItemPs, nullptr, 0);
			gContext->PSSetShaderResources(0, 1, &gItemSrv);
			gContext->Draw(3, 0);
			ID3D11ShaderResourceView* none = nullptr;
			gContext->PSSetShaderResources(0, 1, &none);  // the item picture is a target again next frame

			gSetTargets(gContext, D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, oldDsv);
			gContext->OMSetBlendState(oldBlend, oldFactor, oldMask);
			gContext->OMSetDepthStencilState(oldDepth, oldStencil);
			gContext->RSSetState(oldRaster);
			gContext->RSSetViewports(oldVpCount, oldVps);
			gContext->IASetPrimitiveTopology(oldTopo);
			gContext->IASetInputLayout(oldLayout);
			gContext->VSSetShader(oldVs, nullptr, 0);
			gContext->PSSetShader(oldPs, nullptr, 0);
			gContext->PSSetShaderResources(0, 1, &oldSrv);
			for (auto*& r : oldRtv) SafeRelease(r);
			SafeRelease(oldDsv);
			SafeRelease(oldBlend);
			SafeRelease(oldRaster);
			SafeRelease(oldDepth);
			SafeRelease(oldLayout);
			SafeRelease(oldVs);
			SafeRelease(oldPs);
			SafeRelease(oldSrv);
			const float clear[4] = { 0, 0, 0, 0 };
			gContext->ClearRenderTargetView(gItemRtv, clear);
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
			// 1.0.3: one transaction per function, each logged (Skyrim Together's test: one shared transaction FAILED as a whole,
			// and the log could not say which function another mod had already taken). The first three are needed; the draw
			// calls are 6c-3 diagnostics only.
			const auto attach = [](PVOID* a_target, PVOID a_detour, const char* a_name) {
				const PVOID before = *a_target;
				DetourTransactionBegin();
				DetourUpdateThread(::GetCurrentThread());
				const LONG attached = DetourAttach(a_target, a_detour);
				const LONG result = attached == NO_ERROR ? DetourTransactionCommit() : (DetourTransactionAbort(), attached);
				if (result != NO_ERROR) {
					SKSE::log::error("Skyrim interface: {} at {:X} not intercepted (error {}; first bytes {:02X} {:02X} {:02X} {:02X} {:02X})", a_name,
						reinterpret_cast<std::uintptr_t>(before), result, static_cast<const std::uint8_t*>(before)[0], static_cast<const std::uint8_t*>(before)[1],
						static_cast<const std::uint8_t*>(before)[2], static_cast<const std::uint8_t*>(before)[3], static_cast<const std::uint8_t*>(before)[4]);
				}
				return result == NO_ERROR;
			};
			static REL::Relocation<RenderItemFn> renderItem{ RELOCATION_ID(50882, 51755) };  // Inventory3DManager::Render (CommonLib)
			gRenderItem = reinterpret_cast<RenderItemFn>(renderItem.address());
			bool ok = attach(reinterpret_cast<PVOID*>(&gDisplay), reinterpret_cast<PVOID>(&HookedDisplay), "the menus' Display()");
			if (!ok) {
				// 1.0.4: under Skyrim Together, Detours finds no free memory within 2 GB of Skyrim's code for its trampoline
				// (error 8). Display() is virtual, so the movies' function table is changed instead: no trampoline needed.
				REL::safe_write(reinterpret_cast<std::uintptr_t>(&movieTable[0x26]), reinterpret_cast<std::uintptr_t>(&HookedDisplay));
				ok = true;
				SKSE::log::info("Skyrim interface: the menus' Display() taken through the movies' function table instead");
			}
			ok = attach(reinterpret_cast<PVOID*>(&gSetTargets), reinterpret_cast<PVOID>(&HookedSetTargets), "OMSetRenderTargets") && ok;
			if (!attach(reinterpret_cast<PVOID*>(&gRenderItem), reinterpret_cast<PVOID>(&HookedRenderItem), "the item menus' 3D item")) {
				// 1.0.4: the same lack of memory; its calls are redirected instead, through SKSE's trampoline (set up near the
				// game's code at start, as SteveCamera does).
				const auto target = reinterpret_cast<std::uintptr_t>(gRenderItem);
				const auto text = REL::Module::get().segment(REL::Segment::textx);
				const auto base = text.address();
				const auto* code = reinterpret_cast<const std::uint8_t*>(base);
				// Calls (E8) and jumps (E9, a call at the end of another function). 1.0.5 took only calls: the magic menu's 3D spell
				// showed, the inventory's items did not (owner's test), so the inventory reaches it another way (UNVERIFIED: a jump).
				std::vector<std::pair<std::uintptr_t, bool>> sites;  // place, is a jump
				for (std::size_t i = 0; i + 5 <= text.size(); ++i) {
					if (code[i] != 0xE8 && code[i] != 0xE9) continue;
					std::int32_t rel;
					std::memcpy(&rel, code + i + 1, 4);
					if (base + i + 5 + static_cast<std::intptr_t>(rel) == target) sites.emplace_back(base + i, code[i] == 0xE9);
				}
				if (sites.empty() || sites.size() > 8) {
					SKSE::log::error("Skyrim interface: found {} calls and jumps to the item menus' 3D item (expected 1 to 8); the 3D item is not caught", sites.size());
					ok = false;
				} else {
					std::string where;
					for (const auto& [site, jump] : sites) {
						// gRenderItem stays the real function.
						if (jump) SKSE::GetTrampoline().write_branch<5>(site, &HookedRenderItem);
						else SKSE::GetTrampoline().write_call<5>(site, &HookedRenderItem);
						where += fmt::format(" {} at +{:X}", jump ? "jump" : "call", site - REL::Module::get().base());
					}
					SKSE::log::info("Skyrim interface: the item menus' 3D item taken at its {} call sites instead:{}", sites.size(), where);
				}
			}
			gDrawIndexed = reinterpret_cast<DrawIndexedFn>(contextTable[12]);  // ID3D11DeviceContext::DrawIndexed (6c-3 diagnostics)
			gDraw = reinterpret_cast<DrawFn>(contextTable[13]);                // ID3D11DeviceContext::Draw
			gDrawIndexedInstanced = reinterpret_cast<DrawIndexedInstancedFn>(contextTable[20]);  // ID3D11DeviceContext::DrawIndexedInstanced
			gDrawInstanced = reinterpret_cast<DrawInstancedFn>(contextTable[21]);                // DrawInstanced
			gDrawIndexedIndirect = reinterpret_cast<DrawIndirectFn>(contextTable[39]);           // DrawIndexedInstancedIndirect
			gDrawInstancedIndirect = reinterpret_cast<DrawIndirectFn>(contextTable[40]);         // DrawInstancedIndirect
			attach(reinterpret_cast<PVOID*>(&gDrawIndexed), reinterpret_cast<PVOID>(&HookedDrawIndexed), "DrawIndexed");
			attach(reinterpret_cast<PVOID*>(&gDraw), reinterpret_cast<PVOID>(&HookedDraw), "Draw");
			attach(reinterpret_cast<PVOID*>(&gDrawIndexedInstanced), reinterpret_cast<PVOID>(&HookedDrawIndexedInstanced), "DrawIndexedInstanced");
			attach(reinterpret_cast<PVOID*>(&gDrawInstanced), reinterpret_cast<PVOID>(&HookedDrawInstanced), "DrawInstanced");
			attach(reinterpret_cast<PVOID*>(&gDrawIndexedIndirect), reinterpret_cast<PVOID>(&HookedDrawIndexedIndirect), "DrawIndexedInstancedIndirect");
			attach(reinterpret_cast<PVOID*>(&gDrawInstancedIndirect), reinterpret_cast<PVOID>(&HookedDrawInstancedIndirect), "DrawInstancedIndirect");
			gHooked = ok;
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
			// Step 6c-3: the item picture, HDR like the 3D scene the item is drawn into.
			desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			desc.CPUAccessFlags = 0;
			if (FAILED(gDevice->CreateTexture2D(&desc, nullptr, &gItemTex)) || FAILED(gDevice->CreateRenderTargetView(gItemTex, nullptr, &gItemRtv)) ||
				FAILED(gDevice->CreateShaderResourceView(gItemTex, nullptr, &gItemSrv))) {
				ReleaseTargets();
				return false;
			}
			gW = desc.Width;
			gH = desc.Height;
			gFormat = format;
			const float clear[4] = { 0, 0, 0, 0 };
			gContext->ClearRenderTargetView(gRtv, clear);
			gContext->ClearRenderTargetView(gItemRtv, clear);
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
				// Our own function counts too: under Skyrim Together the table entry is ours (1.0.4).
				if (table[0x26] == gDisplay || table[0x26] == gDisplayAddress || table[0x26] == reinterpret_cast<void*>(&HookedDisplay)) {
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
					SKSE::log::info("Skyrim interface: inventory 3D item: drawn {} times so far; the last drawing bound: {}", gItemRenders.load(), gLastItemBinds);
					gItemBindsLogged = true;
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
				gChecked = gItemChecked = gWantItemCheck = gItemBindsLogged = false;
				gItemBindTexts.clear();
				gItemBindDraws.clear();
				gItemBindCount = 0;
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
		// The swap chain's picture, to tell the screen itself from Skyrim's other screen-sized targets (compared only).
		{
			ID3D11Texture2D* back = nullptr;
			if (SUCCEEDED(a_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) {
				gBackBuffer = back;
				back->Release();  // the swap chain keeps it alive
			}
		}
		// This frame's menus are in our texture (and the 3D item in its own picture: laid on now). Ship the newest earlier copy
		// the graphics card has finished (older ones are dropped), then queue this frame's copy into a free staging texture (or
		// the oldest), and clear for the next frame.
		if (gCapturing) CompositeItem();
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
