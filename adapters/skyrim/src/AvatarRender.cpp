// Step 5b-2: Steve in Skyrim, first look (master design 4.4 item 1a; docs/research/avatar-rendering.md).
//
// Steve's body comes from his appearance file posed by Minecraft's pose stream (GltfAvatar.cpp, step 5d-5; the
// streamed triangles of the first look were removed in 5d-5c); his first-person arm still comes as triangles
// (AvatarLink.cpp). Here he is drawn
// inside Skyrim's own frame, right after Skyrim has drawn its 3D scene and before its post-processing (tone
// mapping, bloom, grading), depth-tested against Skyrim's depth buffer, at the player's feet and turned to the
// player's heading. The player's own third-person body is hidden (its meshes only; the skeleton keeps running,
// which Skyrim's camera and animation need).
//
// The hook point (after Main::RenderWorld in the frame function, Skyrim AE), the camera-relative matrix and the
// render-state backup are adapted from SkyCraft's WorldRender.cpp (MIT; third_party/skycraft.md).
// Lighting is simple for this first look (a fixed soft light); Skyrim's sun, shadows and fog come next, from
// SkyCraft's shader.
//
// TEMPORARY SCAFFOLDING: the Y key switches between the Dragonborn's body and Steve. Real trips will switch
// automatically.

#include <d3d11.h>
#include <d3dcompiler.h>

#include "AvatarLink.h"
#include "AvatarRender.h"
#include "GltfAvatar.h"
#include "SteveControls.h"
#include "StevePuppet.h"

namespace AvatarRender
{
	namespace
	{
		constexpr std::uint32_t kToggleKey = 0x15;  // Y (DirectInput scan code)
		constexpr float         kUnitsPerBlock = 70.0f;

		template <class T>
		void Release(T*& a_ptr)
		{
			if (a_ptr) {
				a_ptr->Release();
				a_ptr = nullptr;
			}
		}

		constexpr char kShader[] = R"(
cbuffer Frame : register(b0)
{
	row_major float4x4 viewProj;  // camera-relative Skyrim units -> clip
	float4 offset;                // camera-relative position of Steve's feet
	float4 rot0;                  // Minecraft (blocks, facing +Z) -> Skyrim (facing the player's heading)
	float4 rot1;
	float4 rot2;
	float4 light;                 // xyz: towards the light (Skyrim axes); w: brightness
};
Texture2D    skin : register(t0);
SamplerState pointSampler : register(s0);

struct VSIn
{
	float3 pos : POSITION;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	uint   light : TEXCOORD1;
	uint   flags : TEXCOORD2;
};
struct VSOut
{
	float4 pos : SV_Position;
	float2 uv : TEXCOORD0;
	float4 color : COLOR0;
	float3 rel : TEXCOORD1;
	nointerpolation uint flags : TEXCOORD2;
};

VSOut VSMain(VSIn i)
{
	VSOut o;
	float3 p = i.pos * 70.0;
	o.rel = offset.xyz + float3(dot(rot0.xyz, p), dot(rot1.xyz, p), dot(rot2.xyz, p));
	o.pos = mul(viewProj, float4(o.rel, 1.0));
	o.uv = i.uv;
	o.color = i.color;
	o.flags = i.flags;
	return o;
}

float4 PSMain(VSOut i) : SV_Target0
{
	float4 c = skin.Sample(pointSampler, i.uv) * i.color;
	if ((i.flags & 1) != 0 && c.a < 0.1) {
		discard;
	}
	// Lit by each face's own direction, like Minecraft's flat shading (either side of the face).
	float3 n = normalize(cross(ddx(i.rel), ddy(i.rel)));
	float  lit = 0.45 + 0.55 * abs(dot(n, light.xyz));
	return float4(c.rgb * lit * light.w, c.a);
}
)";

		struct Constants
		{
			float viewProj[4][4];
			float offset[4];
			float rot0[4], rot1[4], rot2[4];
			float light[4];
		};
		static_assert(sizeof(Constants) % 16 == 0);

		bool                     gShowSteve = false;
		bool                     gFailed = false;  // something could not be created: stay out of Skyrim's way
		ID3D11Device*            gDevice = nullptr;
		ID3D11VertexShader*      gVs = nullptr;
		ID3D11PixelShader*       gPs = nullptr;
		ID3D11InputLayout*       gLayout = nullptr;
		ID3D11Buffer*            gCb = nullptr;
		ID3D11Buffer*            gVb = nullptr;
		UINT                     gVbBytes = 0;
		ID3D11SamplerState*      gSampler = nullptr;
		ID3D11RasterizerState*   gRaster = nullptr;
		ID3D11DepthStencilState* gDepthStandard = nullptr;
		ID3D11DepthStencilState* gDepthReversed = nullptr;
		ID3D11DepthStencilState* gDepthNone = nullptr;  // the first-person hand: drawn over everything
		ID3D11BlendState*        gOpaque = nullptr;
		ID3D11BlendState*        gBlended = nullptr;
		struct GpuTexture
		{
			ID3D11ShaderResourceView* srv = nullptr;
			std::uint32_t             version = 0;
		};
		std::unordered_map<std::uint32_t, GpuTexture> gTextures;  // 0: the block and item atlas
		std::vector<RE::BSGeometry*>                                 gHidden;  // the player's meshes we hid

		// --- Skyrim's state, saved and put back exactly (adapted from SkyCraft's StateBackup) -----
		struct StateBackup
		{
			ID3D11RenderTargetView*   rtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
			ID3D11DepthStencilView*   dsv{};
			ID3D11BlendState*         blend{};
			float                     factor[4]{};
			UINT                      mask{};
			ID3D11RasterizerState*    raster{};
			ID3D11DepthStencilState*  depth{};
			UINT                      stencil{};
			D3D11_VIEWPORT            vps[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
			UINT                      vpCount{ D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE };
			D3D11_PRIMITIVE_TOPOLOGY  topo{};
			ID3D11InputLayout*        layout{};
			ID3D11Buffer*             vb{};
			UINT                      stride{}, offset{};
			ID3D11VertexShader*       vs{};
			ID3D11PixelShader*        ps{};
			ID3D11Buffer*             vsCb{};
			ID3D11Buffer*             psCb{};
			ID3D11SamplerState*       sampler{};
			static constexpr UINT     kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
			ID3D11ShaderResourceView* vsAll[kSlots]{};
			ID3D11ShaderResourceView* psAll[kSlots]{};
			ID3D11ShaderResourceView* csAll[kSlots]{};

			void Save(ID3D11DeviceContext* a_c)
			{
				a_c->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtv, &dsv);
				a_c->OMGetBlendState(&blend, factor, &mask);
				a_c->RSGetState(&raster);
				a_c->OMGetDepthStencilState(&depth, &stencil);
				a_c->RSGetViewports(&vpCount, vps);
				a_c->IAGetPrimitiveTopology(&topo);
				a_c->IAGetInputLayout(&layout);
				a_c->IAGetVertexBuffers(0, 1, &vb, &stride, &offset);
				a_c->VSGetShader(&vs, nullptr, nullptr);
				a_c->PSGetShader(&ps, nullptr, nullptr);
				a_c->VSGetConstantBuffers(0, 1, &vsCb);
				a_c->PSGetConstantBuffers(0, 1, &psCb);
				a_c->PSGetSamplers(0, 1, &sampler);
				a_c->VSGetShaderResources(0, kSlots, vsAll);
				a_c->PSGetShaderResources(0, kSlots, psAll);
				a_c->CSGetShaderResources(0, kSlots, csAll);
			}

			void Restore(ID3D11DeviceContext* a_c)
			{
				a_c->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtv, dsv);
				a_c->OMSetBlendState(blend, factor, mask);
				a_c->RSSetState(raster);
				a_c->OMSetDepthStencilState(depth, stencil);
				a_c->RSSetViewports(vpCount, vps);
				a_c->IASetPrimitiveTopology(topo);
				a_c->IASetInputLayout(layout);
				a_c->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
				a_c->VSSetShader(vs, nullptr, 0);
				a_c->PSSetShader(ps, nullptr, 0);
				a_c->VSSetConstantBuffers(0, 1, &vsCb);
				a_c->PSSetConstantBuffers(0, 1, &psCb);
				a_c->PSSetSamplers(0, 1, &sampler);
				a_c->VSSetShaderResources(0, kSlots, vsAll);
				a_c->PSSetShaderResources(0, kSlots, psAll);
				a_c->CSSetShaderResources(0, kSlots, csAll);
				for (auto* list : { vsAll, psAll, csAll }) {
					for (UINT k = 0; k < kSlots; ++k) {
						Release(list[k]);
					}
				}
				for (auto*& r : rtv) Release(r);
				Release(dsv), Release(blend), Release(raster), Release(depth), Release(layout), Release(vb), Release(vs), Release(ps),
					Release(vsCb), Release(psCb), Release(sampler);
			}
		};

		// --- Our resources, made once ------------------------------------------------------------
		bool Compile(const char* a_entry, const char* a_target, ID3DBlob** a_out)
		{
			ID3DBlob* errors = nullptr;
			const auto hr = D3DCompile(kShader, sizeof(kShader) - 1, "rp2_avatar", nullptr, nullptr, a_entry, a_target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, a_out, &errors);
			if (FAILED(hr)) {
				SKSE::log::error("Avatar drawing: shader {} did not compile: {}", a_entry, errors ? static_cast<const char*>(errors->GetBufferPointer()) : "no message");
			}
			Release(errors);
			return SUCCEEDED(hr);
		}

		bool CreateResources()
		{
			auto* data = RE::BSGraphics::Renderer::GetRendererDataSingleton();
			gDevice = data ? reinterpret_cast<ID3D11Device*>(data->forwarder) : nullptr;
			if (!gDevice) return false;
			ID3DBlob *vsCode = nullptr, *psCode = nullptr;
			if (!Compile("VSMain", "vs_5_0", &vsCode) || !Compile("PSMain", "ps_5_0", &psCode)) {
				Release(vsCode);
				return false;
			}
			gDevice->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &gVs);
			gDevice->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &gPs);
			const D3D11_INPUT_ELEMENT_DESC layout[] = {
				{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 1, DXGI_FORMAT_R32_UINT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
				{ "TEXCOORD", 2, DXGI_FORMAT_R32_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			};
			gDevice->CreateInputLayout(layout, 5, vsCode->GetBufferPointer(), vsCode->GetBufferSize(), &gLayout);
			Release(vsCode);
			Release(psCode);

			D3D11_BUFFER_DESC cb{};
			cb.ByteWidth = sizeof(Constants);
			cb.Usage = D3D11_USAGE_DYNAMIC;
			cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			gDevice->CreateBuffer(&cb, nullptr, &gCb);

			D3D11_SAMPLER_DESC sd{};
			sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;  // crisp pixels, like Minecraft
			sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
			sd.MaxLOD = D3D11_FLOAT32_MAX;
			gDevice->CreateSamplerState(&sd, &gSampler);

			D3D11_RASTERIZER_DESC rd{};
			rd.FillMode = D3D11_FILL_SOLID;
			rd.CullMode = D3D11_CULL_NONE;
			rd.DepthClipEnable = TRUE;
			gDevice->CreateRasterizerState(&rd, &gRaster);

			D3D11_DEPTH_STENCIL_DESC dd{};
			dd.DepthEnable = TRUE;
			dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
			dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
			gDevice->CreateDepthStencilState(&dd, &gDepthStandard);
			dd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;
			gDevice->CreateDepthStencilState(&dd, &gDepthReversed);
			dd.DepthEnable = FALSE;
			dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
			gDevice->CreateDepthStencilState(&dd, &gDepthNone);

			D3D11_BLEND_DESC bd{};
			bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			gDevice->CreateBlendState(&bd, &gOpaque);
			auto& rt = bd.RenderTarget[0];
			rt.BlendEnable = TRUE;
			rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
			rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
			rt.BlendOp = D3D11_BLEND_OP_ADD;
			rt.SrcBlendAlpha = D3D11_BLEND_ONE;
			rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
			rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
			gDevice->CreateBlendState(&bd, &gBlended);

			const bool ok = gVs && gPs && gLayout && gCb && gSampler && gRaster && gDepthStandard && gDepthReversed && gDepthNone && gOpaque && gBlended;
			SKSE::log::info("Avatar drawing: resources {}", ok ? "ready" : "FAILED");
			return ok;
		}

		ID3D11ShaderResourceView* TextureFor(std::uint32_t a_id, const std::unordered_map<std::uint32_t, AvatarLink::Texture>& a_textures)
		{
			auto src = a_textures.find(a_id);
			if (src == a_textures.end() || src->second.width == 0) return nullptr;
			auto& gpu = gTextures[a_id];
			if (gpu.version == src->second.version) return gpu.srv;  // up to date (null stays null: not retried)
			Release(gpu.srv);
			gpu.version = src->second.version;
			D3D11_TEXTURE2D_DESC td{};
			td.Width = src->second.width;
			td.Height = src->second.height;
			td.MipLevels = td.ArraySize = 1;
			td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_IMMUTABLE;
			td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			D3D11_SUBRESOURCE_DATA init{ src->second.rgba.data(), src->second.width * 4, 0 };
			ID3D11Texture2D*          tex = nullptr;
			ID3D11ShaderResourceView* srv = nullptr;
			if (SUCCEEDED(gDevice->CreateTexture2D(&td, &init, &tex))) gDevice->CreateShaderResourceView(tex, nullptr, &srv);
			Release(tex);
			gpu.srv = srv;
			return srv;
		}

		// The player's own meshes, third- and first-person: hidden while Steve is shown (only meshes; the skeletons
		// keep running, which Skyrim's camera and animation need).
		void HideBody(bool a_hide)
		{
			for (auto* mesh : gHidden) {
				if (mesh) mesh->SetAppCulled(false);
			}
			gHidden.clear();
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!a_hide || !player) return;
			for (bool firstPerson : { false, true }) {
				auto* root = player->Get3D(firstPerson);
				if (!root) continue;
				RE::BSVisit::TraverseScenegraphGeometries(root, [](RE::BSGeometry* a_mesh) {
					if (!a_mesh->GetAppCulled()) {
						a_mesh->SetAppCulled(true);
						gHidden.push_back(a_mesh);
					}
					return RE::BSVisit::BSVisitControl::kContinue;
				});
			}
		}

		// --- Drawing -----------------------------------------------------------------------------
		struct Targets
		{
			ID3D11DeviceContext*    context;
			ID3D11RenderTargetView* rtv;
			ID3D11DepthStencilView* dsv;
			UINT                    width, height;
		};

		// One mesh (the skinned body, or the hand from Minecraft) with constants k: solid batches first, then see-through ones.
		void DrawMesh(const Targets& a_t, const Constants& a_k, ID3D11DepthStencilState* a_depth, const std::vector<AvatarLink::Batch>& a_batches,
			const std::vector<AvatarLink::Vertex>& a_vertices, const std::unordered_map<std::uint32_t, AvatarLink::Texture>& a_textures)
		{
			if (a_batches.empty() || a_vertices.empty()) return;
			auto*      context = a_t.context;
			const UINT bytes = UINT(a_vertices.size() * sizeof(AvatarLink::Vertex));
			if (bytes > gVbBytes) {
				Release(gVb);
				D3D11_BUFFER_DESC vb{};
				vb.ByteWidth = std::max<UINT>(bytes * 2, 64 * 1024);
				vb.Usage = D3D11_USAGE_DYNAMIC;
				vb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
				vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
				gVbBytes = SUCCEEDED(gDevice->CreateBuffer(&vb, nullptr, &gVb)) ? vb.ByteWidth : 0;
				if (!gVbBytes) return;
			}
			StateBackup backup;
			backup.Save(context);
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (SUCCEEDED(context->Map(gVb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
				std::memcpy(mapped.pData, a_vertices.data(), bytes);
				context->Unmap(gVb, 0);
			}
			if (SUCCEEDED(context->Map(gCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
				std::memcpy(mapped.pData, &a_k, sizeof(a_k));
				context->Unmap(gCb, 0);
			}
			D3D11_VIEWPORT vp{ 0.0f, 0.0f, float(a_t.width), float(a_t.height), 0.0f, 1.0f };
			context->OMSetRenderTargets(1, &a_t.rtv, a_t.dsv);
			context->RSSetViewports(1, &vp);
			context->RSSetState(gRaster);
			context->OMSetDepthStencilState(a_depth, 0);
			context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
			context->IASetInputLayout(gLayout);
			const UINT stride = sizeof(AvatarLink::Vertex), zero = 0;
			context->IASetVertexBuffers(0, 1, &gVb, &stride, &zero);
			context->VSSetShader(gVs, nullptr, 0);
			context->PSSetShader(gPs, nullptr, 0);
			context->VSSetConstantBuffers(0, 1, &gCb);
			context->PSSetConstantBuffers(0, 1, &gCb);
			context->PSSetSamplers(0, 1, &gSampler);
			for (int pass = 0; pass < 2; ++pass) {
				const float none[4]{};
				context->OMSetBlendState(pass ? gBlended : gOpaque, none, 0xFFFFFFFF);
				for (const auto& b : a_batches) {
					if (((b.flags & 1) != 0) != (pass == 1)) continue;
					if (std::uint64_t(b.first) + b.count > a_vertices.size()) continue;
					auto* srv = TextureFor(b.texture, a_textures);
					if (!srv) continue;
					context->PSSetShaderResources(0, 1, &srv);
					context->Draw(b.count, b.first);
				}
			}
			backup.Restore(context);
		}

		// Step 5c: tell Minecraft how Skyrim moves him and where the camera looks, so Minecraft animates him by its
		// own rules: the walk from his speed, crouch, swim, swings, and how head and body turn (the head follows the
		// camera; the body lags behind, follows the movement, and is dragged when the head turns too far). Headings
		// are degrees clockwise from Skyrim's +Y; pitch is positive looking down. Returns his body heading (radians).
		float ReportMotion(RE::PlayerCharacter* a_player, const RE::NiPoint3& a_feet, const RE::NiPoint3& a_fwd, float a_bodyHeading, bool a_firstPerson)
		{
			static RE::NiPoint3 lastFeet = a_feet;
			static auto         lastTime = std::chrono::steady_clock::now();
			static float        speed = 0.0f, moveYaw = 0.0f;
			const auto          now = std::chrono::steady_clock::now();
			const float         dt = std::chrono::duration<float>(now - lastTime).count();
			if (dt > 0.0f) {
				const float dx = a_feet.x - lastFeet.x, dy = a_feet.y - lastFeet.y;
				const float step = std::sqrt(dx * dx + dy * dy);
				const float raw = step < 200.0f ? step / dt : 0.0f;  // ignore jumps (loading, teleport)
				speed += (raw - speed) * std::min(1.0f, dt * 10.0f);  // smooth over about 0.1 s
				if (step > 0.01f && step < 200.0f) moveYaw = std::atan2(dx, dy) * 57.29578f;
			}
			lastFeet = a_feet;
			lastTime = now;
			// The camera looks along its local X axis (as in SkyCraft's depth check).
			const float lookYaw = std::atan2(a_fwd.x, a_fwd.y) * 57.29578f;
			const float lookPitch = -std::asin(std::clamp(a_fwd.z, -1.0f, 1.0f)) * 57.29578f;
			auto*       state = a_player->AsActorState();
			const auto  attack = state ? state->GetAttackState() : RE::ATTACK_STATE_ENUM::kNone;
			// Each swing Skyrim starts, also within a quick combo, which never returns to "no attack" (owner's test 6).
			static auto lastAttack = RE::ATTACK_STATE_ENUM::kNone;
			const bool  swinging = attack == RE::ATTACK_STATE_ENUM::kSwing || attack == RE::ATTACK_STATE_ENUM::kBash ||
			                      attack == RE::ATTACK_STATE_ENUM::kBowReleasing;
			if (swinging && attack != lastAttack) AvatarLink::CountAttack();
			lastAttack = attack;
			std::uint32_t flags = 0;
			if (a_player->IsSneaking()) flags |= AvatarLink::kSneaking;
			if (attack != RE::ATTACK_STATE_ENUM::kNone) flags |= AvatarLink::kAttacking;
			if (state && state->IsSwimming()) flags |= AvatarLink::kSwimming;
			if (a_firstPerson) flags |= AvatarLink::kFirstPerson;
			AvatarLink::SetMotion(speed, flags, lookYaw, lookPitch, moveYaw);
			// While Minecraft animates him, its body heading (by Minecraft's rules) turns him here too.
			float mcBody = 0.0f;
			return AvatarLink::MinecraftBodyYaw(mcBody) ? mcBody / 57.29578f : a_bodyHeading;
		}

		void Draw()
		{
			if (!gShowSteve || gFailed) return;
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* camera = RE::Main::WorldRootCamera();
			auto* playerCamera = RE::PlayerCamera::GetSingleton();
			auto* data = RE::BSGraphics::Renderer::GetRendererDataSingleton();
			auto* renderer = RE::BSGraphics::Renderer::GetSingleton();
			if (!player || !camera || !data || !renderer) return;
			if (!gDevice && !CreateResources()) {
				gFailed = true;
				return;
			}
			const bool firstPerson = playerCamera && playerCamera->IsInFirstPerson();
			// Skyrim swaps the bodies' meshes when equipment or the camera changes: hide again now and then.
			static int rehide = 0;
			if (++rehide >= 30) {
				rehide = 0;
				HideBody(true);
			}

			auto& scene = data->renderTargets[RE::RENDER_TARGETS::kMAIN];
			auto& depth = renderer->GetDepthStencilData().depthStencils[RE::RENDER_TARGETS_DEPTHSTENCIL::kMAIN];
			auto* sceneTex = reinterpret_cast<ID3D11Texture2D*>(scene.texture);
			Targets t{ reinterpret_cast<ID3D11DeviceContext*>(data->context), reinterpret_cast<ID3D11RenderTargetView*>(scene.RTV),
				reinterpret_cast<ID3D11DepthStencilView*>(depth.views[0]), 0, 0 };
			if (!t.context || !t.rtv || !t.dsv || !sceneTex) return;
			D3D11_TEXTURE2D_DESC sd{};
			sceneTex->GetDesc(&sd);
			t.width = sd.Width, t.height = sd.Height;

			// Camera: Skyrim's own world->clip matrix, re-based on the camera position (SkyCraft's method).
			Constants k{};
			const auto& w2c = camera->GetRuntimeData().worldToCam;
			const auto  cam = camera->world.translate;
			for (int r = 0; r < 4; ++r) {
				for (int c = 0; c < 3; ++c) k.viewProj[r][c] = w2c[r][c];
				k.viewProj[r][3] = float(double(w2c[r][3]) + double(w2c[r][0]) * cam.x + double(w2c[r][1]) * cam.y + double(w2c[r][2]) * cam.z);
			}
			k.light[0] = 0.3f, k.light[1] = -0.4f, k.light[2] = 0.866f, k.light[3] = 1.0f;
			// Depth direction, from the matrix: is a near point's depth larger than a far one's?
			const RE::NiPoint3 fwd{ camera->world.rotate.entry[0][0], camera->world.rotate.entry[1][0], camera->world.rotate.entry[2][0] };
			auto ndcZ = [&](float a_dist) {
				const RE::NiPoint3 p = fwd * a_dist;
				const float z = k.viewProj[2][0] * p.x + k.viewProj[2][1] * p.y + k.viewProj[2][2] * p.z + k.viewProj[2][3];
				const float w = k.viewProj[3][0] * p.x + k.viewProj[3][1] * p.y + k.viewProj[3][2] * p.z + k.viewProj[3][3];
				return std::fabs(w) > 1e-6f ? z / w : 0.0f;
			};
			const bool reversed = ndcZ(100.0f) > ndcZ(10000.0f);

			// Where Skyrim puts the (hidden) third-person body: its root node's position and facing (owner's test 3).
			auto*              body = player->Get3D(false);
			RE::NiPoint3       feet = body ? body->world.translate : player->GetPosition();
			StevePuppet::Feet(feet);  // step 5e-4: while Minecraft moves him, exactly where Minecraft has him this frame
			const float        bodyHeading = body ? std::atan2(body->world.rotate.entry[0][1], body->world.rotate.entry[1][1]) : player->GetAngleZ();
			const float        h = ReportMotion(player, feet, fwd, bodyHeading, firstPerson);

			if (firstPerson) {
				// His first-person arm and held item, from Minecraft's view space (blocks; x right, y up, -z forward)
				// onto Skyrim's camera axes, drawn over everything as Minecraft draws its hand (owner's test 6).
				RE::NiPoint3 right{ fwd.y, -fwd.x, 0.0f };
				const float  len = std::sqrt(right.x * right.x + right.y * right.y);
				right = len > 1e-4f ? right / len : RE::NiPoint3{ 1.0f, 0.0f, 0.0f };
				const RE::NiPoint3 up{ right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x };
				k.rot0[0] = right.x, k.rot0[1] = up.x, k.rot0[2] = -fwd.x;
				k.rot1[0] = right.y, k.rot1[1] = up.y, k.rot1[2] = -fwd.y;
				k.rot2[0] = right.z, k.rot2[1] = up.z, k.rot2[2] = -fwd.z;
				AvatarLink::WithHand([&](const auto& a_batches, const auto& a_vertices, const auto& a_textures) {
					DrawMesh(t, k, gDepthNone, a_batches, a_vertices, a_textures);
				});
				return;
			}

			// Steve at the body's feet, turned to his body heading h (clockwise from +Y). Minecraft +Z faces Skyrim -Y,
			// so turn him half way round first: Skyrim local = (-x, z, y), then by h.
			const float ch = std::cos(h), sh = std::sin(h);
			k.offset[0] = feet.x - cam.x, k.offset[1] = feet.y - cam.y, k.offset[2] = feet.z - cam.z;
			k.rot0[0] = -ch, k.rot0[2] = sh;
			k.rot1[0] = sh, k.rot1[2] = ch;
			k.rot2[1] = 1.0f;
			// Step 5d-5: the shared method (appearance file and pose). Until the first pose and file arrive, nothing is drawn.
			GltfAvatar::WithMesh([&](const auto& a_batches, const auto& a_vertices, const auto& a_textures) {
				DrawMesh(t, k, reversed ? gDepthReversed : gDepthStandard, a_batches, a_vertices, a_textures);
			});
		}

		// Main::RenderWorld's call in the frame function: right after it, Skyrim's 3D scene is complete
		// and its post-processing has not run (SkyCraft's hook point).
		struct RenderWorldHook
		{
			static void thunk(bool a_unk)
			{
				func(a_unk);
				Draw();
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		class KeySink : public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!a_events) return RE::BSEventNotifyControl::kContinue;
				auto* ui = RE::UI::GetSingleton();
				if (ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::Console::MENU_NAME))) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *a_events; e; e = e->next) {
					auto* button = e->AsButtonEvent();
					// While a Minecraft screen is open the Y key is Minecraft's (typing in chat), not ours.
					if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown() || !SteveControls::ForSkyrim(button)) continue;
					if (button->GetIDCode() != kToggleKey) continue;
					gShowSteve = !gShowSteve;
					HideBody(gShowSteve);
					AvatarLink::SetWanted(gShowSteve);  // Minecraft only captures Steve while Skyrim shows him
					SKSE::log::info("Avatar drawing: {} (Y key)", gShowSteve ? "Steve's body shown in place of the player's" : "the player's own body is back");
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	bool SteveShown() { return gShowSteve; }

	void SetSteveShown(bool a_shown)
	{
		if (a_shown == gShowSteve) return;
		gShowSteve = a_shown;
		HideBody(gShowSteve);
		AvatarLink::SetWanted(gShowSteve);
		SKSE::log::info("Avatar drawing: {} (trip with Steve, launcher L2c)", gShowSteve ? "Steve's body shown in place of the player's" : "the player's own body is back");
	}

	void Install()
	{
		if (!REL::Module::IsAE()) {
			SKSE::log::warn("Avatar drawing: only set up for Skyrim AE (1.6 and later); Steve is not drawn");
			return;
		}
		// Find the frame function's call to Main::RenderWorld (Address Library ids, AE). SkyCraft found it at
		// +0x85E on Skyrim 1.7.104; on other AE versions (the owner's 1.6.1170) it sits elsewhere, so search the
		// function for a direct call (E8 + 32-bit offset) that lands on RenderWorld. Only reads code; changes
		// nothing unless exactly one such call is found.
		const auto func = REL::ID(36559).address();
		const auto target = REL::ID(107142).address();
		constexpr std::size_t kSearchBytes = 0x2000;
		std::vector<std::uintptr_t> calls;
		for (std::size_t i = 0; i + 5 <= kSearchBytes; ++i) {
			const auto* code = reinterpret_cast<const std::uint8_t*>(func + i);
			if (code[0] != 0xE8) continue;
			std::int32_t rel = 0;
			std::memcpy(&rel, code + 1, 4);
			if (func + i + 5 + static_cast<std::intptr_t>(rel) == target) calls.push_back(func + i);
		}
		if (calls.size() != 1) {
			SKSE::log::warn("Avatar drawing: found {} calls to Main::RenderWorld in the frame function (expected 1); Steve is not drawn", calls.size());
			return;
		}
		const auto site = calls[0];
		SKSE::log::info("Avatar drawing: Main::RenderWorld's call found at frame function +0x{:X}", site - func);
		SKSE::AllocTrampoline(256);  // also SteveCamera's hooks (up to 4 call sites)
		RenderWorldHook::func = SKSE::GetTrampoline().write_call<5>(site, RenderWorldHook::thunk);
		static KeySink sink;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) input->AddEventSink(&sink);
		SKSE::log::info("Avatar drawing ready: hooked after Main::RenderWorld; Y switches to Steve's body (third person)");
	}
}
