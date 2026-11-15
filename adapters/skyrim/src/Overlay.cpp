// Step 5e-1: Minecraft's HUD and menus over Skyrim. Adapted from SkyCraft's Overlay.cpp
// (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License; see third_party/skycraft.md.
// Changes for Ready Player-2 are GPL-3.0-or-later.
//
// While Steve is shown, Minecraft draws only its HUD and screens (hotbar, hearts, hunger, crosshair, inventory, chat)
// on a transparent background and sends that picture through the avatar link (OverlayExporter.java). Here it is drawn
// over Skyrim's finished frame, just before Present, so it sits on top of everything, Skyrim's own HUD included.
// Minecraft's crosshair and attack indicator are drawn with Minecraft's own "invert" blend against Skyrim's picture,
// in a pass of their own, so they stay visible on any background as in Minecraft. While a Minecraft screen is open,
// the pointer is drawn here too (Minecraft's window is not on screen, so it cannot draw the system pointer).
// Not drawn while a Skyrim menu is open (journal, map, console).

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>

#include "AvatarLink.h"
#include "Overlay.h"
#include "SteveControls.h"

namespace Overlay
{
	namespace
	{
		ID3D11Device*             gDevice = nullptr;
		ID3D11DeviceContext*      gContext = nullptr;
		ID3D11Texture2D*          gTexture = nullptr;
		ID3D11ShaderResourceView* gSrv = nullptr;
		UINT                      gTexW = 0, gTexH = 0;
		ID3D11VertexShader*       gVs = nullptr;
		ID3D11PixelShader*        gPs = nullptr;
		ID3D11PixelShader*        gPsInvert = nullptr;
		ID3D11BlendState*         gBlend = nullptr;
		ID3D11BlendState*         gInvertBlend = nullptr;
		ID3D11SamplerState*       gSampler = nullptr;
		ID3D11RasterizerState*    gRaster = nullptr;
		ID3D11DepthStencilState*  gDepth = nullptr;
		ID3D11Buffer*             gParams = nullptr;
		bool                      gHaveFrame = false;
		bool                      gFlipY = true;
		bool                      gInitFailed = false;

		struct alignas(16) Params
		{
			float cursor[2];
			float viewport[2];
			float cursorOn;
			float flipY;
			float pad[2];
			float invertRect[4];  // back-buffer pixels x0, y0, x1, y1 (empty: none)
		};

		constexpr char kShader[] = R"(
cbuffer Params : register(b0) { float2 cursor; float2 viewport; float cursorOn; float flipY; float2 pad; float4 invertRect; };
Texture2D overlay : register(t0);
SamplerState samp : register(s0);
struct VSOut { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
VSOut VSMain(uint id : SV_VertexID) {
	VSOut o;
	float2 uv = float2((id << 1) & 2, id & 2);
	o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
	o.uv = uv;
	return o;
}
bool InInvertRect(float2 p) { return all(p >= invertRect.xy) && all(p < invertRect.zw); }
float4 Overlay(float2 uv) {
	if (flipY > 0.5) uv.y = 1 - uv.y;
	return overlay.Sample(samp, uv);   // premultiplied alpha, straight from Minecraft
}
// Minecraft's crosshair and attack indicator: Minecraft's invert blend (out = src * (1 - dst) + dst * (1 - src)).
float4 PSInvert(VSOut i) : SV_Target {
	if (!InInvertRect(i.pos.xy)) discard;
	return float4(Overlay(i.uv).rgb, 0);
}
float4 PSMain(VSOut i) : SV_Target {
	if (InInvertRect(i.pos.xy)) return 0;
	float4 c = Overlay(i.uv);
	if (cursorOn > 0.5) {
		float2 p = i.pos.xy - cursor;
		if (p.x >= 0 && p.y >= 0 && p.y < 18 && p.x <= p.y * 0.6) {
			bool edge = p.x < 1.5 || p.x > p.y * 0.6 - 1.5 || p.y > 16.5;
			c = float4(edge ? float3(0, 0, 0) : float3(1, 1, 1), 1);
		}
	}
	return c;
}
)";

		template <class T>
		void SafeRelease(T*& a_ptr)
		{
			if (a_ptr) {
				a_ptr->Release();
				a_ptr = nullptr;
			}
		}

		bool Compile(const char* a_entry, const char* a_target, ID3DBlob** a_out)
		{
			ID3DBlob*  errors = nullptr;
			const auto hr = D3DCompile(kShader, sizeof(kShader) - 1, "rp2_overlay", nullptr, nullptr, a_entry, a_target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, a_out, &errors);
			if (FAILED(hr)) {
				SKSE::log::error("HUD overlay: shader {} failed: {}", a_entry, errors ? static_cast<const char*>(errors->GetBufferPointer()) : "?");
				SafeRelease(errors);
				return false;
			}
			SafeRelease(errors);
			return true;
		}

		bool InitResources(IDXGISwapChain* a_swapChain)
		{
			if (gDevice) return true;
			if (gInitFailed || FAILED(a_swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&gDevice)))) {
				gInitFailed = true;
				return false;
			}
			gDevice->GetImmediateContext(&gContext);

			ID3DBlob *vsBlob = nullptr, *psBlob = nullptr, *psInvertBlob = nullptr;
			if (!Compile("VSMain", "vs_5_0", &vsBlob) || !Compile("PSMain", "ps_5_0", &psBlob) || !Compile("PSInvert", "ps_5_0", &psInvertBlob)) {
				SafeRelease(vsBlob);
				SafeRelease(psBlob);
				gInitFailed = true;
				return false;
			}
			gDevice->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &gVs);
			gDevice->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &gPs);
			gDevice->CreatePixelShader(psInvertBlob->GetBufferPointer(), psInvertBlob->GetBufferSize(), nullptr, &gPsInvert);
			SafeRelease(vsBlob);
			SafeRelease(psBlob);
			SafeRelease(psInvertBlob);

			D3D11_BLEND_DESC bd{};
			bd.RenderTarget[0].BlendEnable = TRUE;
			bd.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
			bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
			bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
			bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
			bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			gDevice->CreateBlendState(&bd, &gBlend);
			bd.RenderTarget[0].SrcBlend = D3D11_BLEND_INV_DEST_COLOR;  // Minecraft's BlendFunction.INVERT
			bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_COLOR;
			bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
			bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
			gDevice->CreateBlendState(&bd, &gInvertBlend);

			D3D11_SAMPLER_DESC sd{};
			sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;  // crisp pixels, as Minecraft draws them
			sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
			sd.MaxLOD = D3D11_FLOAT32_MAX;
			gDevice->CreateSamplerState(&sd, &gSampler);

			D3D11_RASTERIZER_DESC rd{};
			rd.FillMode = D3D11_FILL_SOLID;
			rd.CullMode = D3D11_CULL_NONE;
			rd.DepthClipEnable = TRUE;
			gDevice->CreateRasterizerState(&rd, &gRaster);

			D3D11_DEPTH_STENCIL_DESC dd{};
			gDevice->CreateDepthStencilState(&dd, &gDepth);  // no depth test, no stencil

			D3D11_BUFFER_DESC cbd{};
			cbd.ByteWidth = sizeof(Params);
			cbd.Usage = D3D11_USAGE_DYNAMIC;
			cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			gDevice->CreateBuffer(&cbd, nullptr, &gParams);

			const bool ok = gVs && gPs && gPsInvert && gBlend && gInvertBlend && gSampler && gRaster && gDepth && gParams;
			SKSE::log::info("HUD overlay: {}", ok ? "ready" : "could not be set up");
			gInitFailed = !ok;
			return ok;
		}

		bool EnsureTexture(UINT a_w, UINT a_h)
		{
			if (gTexture && gTexW == a_w && gTexH == a_h) return true;
			SafeRelease(gSrv);
			SafeRelease(gTexture);
			D3D11_TEXTURE2D_DESC td{};
			td.Width = a_w;
			td.Height = a_h;
			td.MipLevels = 1;
			td.ArraySize = 1;
			td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DYNAMIC;
			td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			if (FAILED(gDevice->CreateTexture2D(&td, nullptr, &gTexture)) || FAILED(gDevice->CreateShaderResourceView(gTexture, nullptr, &gSrv))) {
				SKSE::log::error("HUD overlay: could not make a {}x{} texture", a_w, a_h);
				return false;
			}
			gTexW = a_w;
			gTexH = a_h;
			SKSE::log::info("HUD overlay: Minecraft's HUD arrives at {}x{}", a_w, a_h);
			return true;
		}

		void UploadLatestFrame()
		{
			const AvatarLink::OverlaySlotHeader* hdr = nullptr;
			const std::uint8_t*                  src = nullptr;
			if (!AvatarLink::AcquireOverlay(hdr, src)) return;
			if (hdr->width == 0 || hdr->height == 0 || hdr->width > AvatarLink::kMaxOverlayW || hdr->height > AvatarLink::kMaxOverlayH) return;
			if (!EnsureTexture(hdr->width, hdr->height)) return;
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (FAILED(gContext->Map(gTexture, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
			const auto rowBytes = hdr->width * 4;
			auto*      dst = static_cast<std::uint8_t*>(mapped.pData);
			if (mapped.RowPitch == rowBytes) {
				std::memcpy(dst, src, std::size_t(rowBytes) * hdr->height);
			} else {
				for (UINT y = 0; y < hdr->height; ++y) std::memcpy(dst + std::size_t(y) * mapped.RowPitch, src + std::size_t(y) * rowBytes, rowBytes);
			}
			gContext->Unmap(gTexture, 0);
			gFlipY = (hdr->flags & 1) != 0;
			gHaveFrame = true;
		}
	}

	void Draw(void* a_swapChain)
	{
		auto*                swapChain = static_cast<IDXGISwapChain*>(a_swapChain);
		DXGI_SWAP_CHAIN_DESC desc{};
		if (SUCCEEDED(swapChain->GetDesc(&desc))) {
			// Minecraft sizes its window (and so its HUD) to Skyrim's picture.
			AvatarLink::SetViewport(desc.BufferDesc.Width, desc.BufferDesc.Height);
			SteveControls::SetViewport(static_cast<int>(desc.BufferDesc.Width), static_cast<int>(desc.BufferDesc.Height));
		}
		if (!SteveControls::Active()) {
			gHaveFrame = false;  // an old picture must not flash up next time
			return;
		}
		if (!InitResources(swapChain)) return;
		UploadLatestFrame();
		if (!gHaveFrame) return;

		ID3D11Texture2D* backBuffer = nullptr;
		if (FAILED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer)))) return;
		ID3D11RenderTargetView* rtv = nullptr;
		const auto              hr = gDevice->CreateRenderTargetView(backBuffer, nullptr, &rtv);
		D3D11_TEXTURE2D_DESC    bbDesc{};
		backBuffer->GetDesc(&bbDesc);
		SafeRelease(backBuffer);
		if (FAILED(hr)) {
			static bool logged = false;
			if (!logged) {
				logged = true;
				SKSE::log::error("HUD overlay: cannot draw onto Skyrim's picture (format {})", static_cast<int>(bbDesc.Format));
			}
			return;
		}

		// Save the pipeline state we touch, and put it back after (SkyCraft's method).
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
		ID3D11SamplerState*       oldSampler = nullptr;
		ID3D11Buffer*             oldCb = nullptr;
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
		gContext->PSGetSamplers(0, 1, &oldSampler);
		gContext->PSGetConstantBuffers(0, 1, &oldCb);

		bool                     invert = false;
		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(gContext->Map(gParams, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
			auto*       p = static_cast<Params*>(mapped.pData);
			const float sx = gTexW ? float(bbDesc.Width) / float(gTexW) : 1.0f;
			int         cx = 0, cy = 0;
			SteveControls::Cursor(cx, cy);  // already in back-buffer pixels
			p->cursor[0] = float(cx);
			p->cursor[1] = float(cy);
			p->viewport[0] = float(bbDesc.Width);
			p->viewport[1] = float(bbDesc.Height);
			p->cursorOn = SteveControls::ScreenOpen() ? 1.0f : 0.0f;
			p->flipY = gFlipY ? 1.0f : 0.0f;
			// Around the middle, where Minecraft puts its crosshair (15 GUI pixels) and the attack indicator under it.
			const auto  flags = AvatarLink::McFlags();
			const auto  scale = AvatarLink::McGuiScale();
			const float g = float(scale) * sx;
			const float mx = float(bbDesc.Width) * 0.5f, my = float(bbDesc.Height) * 0.5f;
			invert = (flags & AvatarLink::kMcCrosshair) != 0 && scale > 0;
			p->invertRect[0] = invert ? mx - 12.0f * g : 0.0f;
			p->invertRect[1] = invert ? my - 12.0f * g : 0.0f;
			p->invertRect[2] = invert ? mx + 12.0f * g : 0.0f;
			p->invertRect[3] = invert ? my + 28.0f * g : 0.0f;
			gContext->Unmap(gParams, 0);
		}

		D3D11_VIEWPORT vp{ 0, 0, float(bbDesc.Width), float(bbDesc.Height), 0, 1 };
		const float    factor[4]{};
		gContext->OMSetRenderTargets(1, &rtv, nullptr);
		gContext->OMSetBlendState(gBlend, factor, 0xFFFFFFFF);
		gContext->OMSetDepthStencilState(gDepth, 0);
		gContext->RSSetState(gRaster);
		gContext->RSSetViewports(1, &vp);
		gContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		gContext->IASetInputLayout(nullptr);
		gContext->VSSetShader(gVs, nullptr, 0);
		gContext->PSSetShader(gPs, nullptr, 0);
		gContext->PSSetShaderResources(0, 1, &gSrv);
		gContext->PSSetSamplers(0, 1, &gSampler);
		gContext->PSSetConstantBuffers(0, 1, &gParams);
		gContext->Draw(3, 0);
		if (invert) {
			gContext->OMSetBlendState(gInvertBlend, factor, 0xFFFFFFFF);
			gContext->PSSetShader(gPsInvert, nullptr, 0);
			gContext->Draw(3, 0);
		}

		gContext->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, oldDsv);
		gContext->OMSetBlendState(oldBlend, oldFactor, oldMask);
		gContext->OMSetDepthStencilState(oldDepth, oldStencil);
		gContext->RSSetState(oldRaster);
		gContext->RSSetViewports(oldVpCount, oldVps);
		gContext->IASetPrimitiveTopology(oldTopo);
		gContext->IASetInputLayout(oldLayout);
		gContext->VSSetShader(oldVs, nullptr, 0);
		gContext->PSSetShader(oldPs, nullptr, 0);
		gContext->PSSetShaderResources(0, 1, &oldSrv);
		gContext->PSSetSamplers(0, 1, &oldSampler);
		gContext->PSSetConstantBuffers(0, 1, &oldCb);
		for (auto*& r : oldRtv) SafeRelease(r);
		SafeRelease(oldDsv);
		SafeRelease(oldBlend);
		SafeRelease(oldRaster);
		SafeRelease(oldDepth);
		SafeRelease(oldLayout);
		SafeRelease(oldVs);
		SafeRelease(oldPs);
		SafeRelease(oldSrv);
		SafeRelease(oldSampler);
		SafeRelease(oldCb);
		SafeRelease(rtv);
	}
}
