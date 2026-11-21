// Step 5d-6a: Skyrim's live exporter, the mirror of Minecraft's SteveExporter.java (protocol/avatar-link.md sections 1,
// 2 and 4; master design 4.4 item 1b: your own avatar is exported by your home game, exactly as it shows it).
//
// Twice a second, while Minecraft wants the Dragonborn's pose, the visible shapes under the player's third-person 3D are
// listed (body, hands, feet, sculpted face, hair, eyes, worn armour, weapons). When that list (or a shape's texture)
// changes and then holds still for one more check, a new appearance file is made:
//  - on the main thread (the game's objects may only be read there): every shape's vertices are copied from Skyrim's
//    own CPU copy (the skin partition's vertex buffer; the face's morphed positions from BSDynamicTriShape), skinned
//    into the character's model space in today's pose (Skyrim: vertex = sum of weight x bone world x skin-to-bone, as
//    the importer, dev-notes pitfall 2) and turned into glTF axes and metres; the texture files are read through
//    Skyrim's own file loading (loose files and archives, so modded textures work);
//  - on a worker thread: textures decoded and written as PNG (GlbWriter, DirectXTex), then the .glb is written to
//    %LOCALAPPDATA%\ReadyPlayer2\cache\skyrim\avatar\live\dragonborn-live-<session>-<n>.glb.
// The file's bind pose is the pose at that moment (each joint's inverse bind matrix matches it), so the drawer needs no
// rest pose from Skyrim's skeleton file. Its joints are the pose stream's bones (same nodes), matched by name.
// The newest file's path and revision go with every pose (AvatarLink::WritePose); Minecraft loads it when they change.
//
// Not yet (5d-6b): the face's painted tint (skin tone, make-up, warpaint) is drawn by Skyrim into a texture on the
// graphics card; for now the face uses the race's face texture. Hair takes its colour as a vertex colour (multiply,
// close to Skyrim's hair shader, UNVERIFIED). Skin tint, normal maps and specular: later.

#include "DragonbornExporter.h"
#include "GlbWriter.h"

#include <d3d11.h>
#include <DirectXPackedVector.h>
#include <DirectXTex.h>
#include <nlohmann/json.hpp>
#include <ShlObj.h>

namespace DragonbornExporter
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		using Mat = std::array<float, 16>;  // column-major, as glTF
		constexpr float kUnitsPerMetre = 70.0f;
		constexpr int   kPerm[3] = { 0, 2, 1 };  // Skyrim (x, y, z) -> glTF (-x, z, y) / 70, as PoseSender.cpp
		constexpr float kSign[3] = { -1.0f, 1.0f, 1.0f };
		constexpr auto  kCheckEvery = std::chrono::milliseconds(500);
		constexpr int   kKeepFiles = 3;

		std::mutex                 gLock;  // guards the fields below that the worker writes
		std::uint32_t              gRevision = 0;
		std::string                gPath;
		std::atomic_bool           gWorking{ false };
		std::deque<std::filesystem::path> gWritten;
		std::map<std::string, std::shared_ptr<const std::vector<std::uint8_t>>> gPngCache;  // texture key -> PNG

		Clock::time_point gLastCheck{};
		std::uint64_t     gExported = 0, gPending = 0;
		std::uint32_t     gNextRevision = 0;
		const std::string gSession = fmt::format("{:x}", std::chrono::system_clock::now().time_since_epoch().count() / 10'000'000);

		// --- Maths ---

		Mat ToGltf(const RE::NiTransform& a_t)
		{
			Mat m{};
			for (int i = 0; i < 3; ++i) {
				for (int j = 0; j < 3; ++j) m[j * 4 + i] = kSign[i] * kSign[j] * a_t.rotate.entry[kPerm[i]][kPerm[j]] * a_t.scale;
				m[12 + i] = kSign[i] * a_t.translate[kPerm[i]] / kUnitsPerMetre;
			}
			m[15] = 1.0f;
			return m;
		}

		Mat Mul(const Mat& a_a, const Mat& a_b)
		{
			Mat out{};
			for (int c = 0; c < 4; ++c) {
				for (int r = 0; r < 4; ++r) {
					float s = 0.0f;
					for (int k = 0; k < 4; ++k) s += a_a[k * 4 + r] * a_b[c * 4 + k];
					out[c * 4 + r] = s;
				}
			}
			return out;
		}

		Mat Invert(const Mat& a_m)  // affine: a 3x3 part and a translation
		{
			const float a = a_m[0], b = a_m[4], c = a_m[8], d = a_m[1], e = a_m[5], f = a_m[9], g = a_m[2], h = a_m[6], i = a_m[10];
			const float A = e * i - f * h, B = -(d * i - f * g), C = d * h - e * g;
			const float det = a * A + b * B + c * C;
			Mat         out{};
			if (std::abs(det) < 1e-12f) {
				out[0] = out[5] = out[10] = out[15] = 1.0f;
				return out;
			}
			const float k = 1.0f / det;
			const float r[3][3] = {
				{ A * k, -(b * i - c * h) * k, (b * f - c * e) * k },
				{ B * k, (a * i - c * g) * k, -(a * f - c * d) * k },
				{ C * k, -(a * h - b * g) * k, (a * e - b * d) * k },
			};
			for (int row = 0; row < 3; ++row) {
				for (int col = 0; col < 3; ++col) out[col * 4 + row] = r[row][col];
				out[12 + row] = -(r[row][0] * a_m[12] + r[row][1] * a_m[13] + r[row][2] * a_m[14]);
			}
			out[15] = 1.0f;
			return out;
		}

		// A Skyrim model-space point (units, Z up) in glTF axes and metres.
		void PointToGltf(const RE::NiPoint3& a_p, float* a_out)
		{
			for (int i = 0; i < 3; ++i) a_out[i] = kSign[i] * a_p[kPerm[i]] / kUnitsPerMetre;
		}

		void NormalToGltf(RE::NiPoint3 a_n, float* a_out)
		{
			const float len = std::sqrt(a_n.x * a_n.x + a_n.y * a_n.y + a_n.z * a_n.z);
			if (len > 1e-6f) a_n = a_n / len;
			else a_n = RE::NiPoint3(0.0f, 0.0f, 1.0f);
			for (int i = 0; i < 3; ++i) a_out[i] = kSign[i] * a_n[kPerm[i]];
		}

		// A triangle's face direction (glTF space, front faces counter-clockwise), not normalised: its length is twice its area.
		std::array<float, 3> FaceCross(const Glb::Primitive& a_prim, std::uint32_t a_a, std::uint32_t a_b, std::uint32_t a_c)
		{
			const float* p0 = &a_prim.positions[std::size_t(a_a) * 3];
			const float* p1 = &a_prim.positions[std::size_t(a_b) * 3];
			const float* p2 = &a_prim.positions[std::size_t(a_c) * 3];
			const float  e1[3] = { p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2] };
			const float  e2[3] = { p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2] };
			return { e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0] };
		}

		// How well the vertex normals agree with their triangles' faces: mean dot product, near +1 when they are right
		// (scripts/gltf-check prints the same number per material).
		float NormalAgreement(const Glb::Primitive& a_prim)
		{
			double sum = 0.0;
			int    count = 0;
			for (std::size_t t = 0; t + 2 < a_prim.indices.size(); t += 3) {
				auto f = FaceCross(a_prim, a_prim.indices[t], a_prim.indices[t + 1], a_prim.indices[t + 2]);
				const float len = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
				if (len < 1e-9f) continue;
				for (int k = 0; k < 3; ++k) {
					const float* n = &a_prim.normals[std::size_t(a_prim.indices[t + k]) * 3];
					sum += (n[0] * f[0] + n[1] * f[1] + n[2] * f[2]) / len;
					++count;
				}
			}
			return count ? float(sum / count) : 1.0f;
		}

		// Smooth normals from the shape itself: each vertex gets the area-weighted sum of its triangles' faces, shared by every
		// vertex at the same place (texture seams split vertices; without this they would show as lines).
		void SmoothNormals(Glb::Primitive& a_prim)
		{
			const std::size_t n = a_prim.positions.size() / 3;
			auto              key = [&](std::size_t v) {
                const float* p = &a_prim.positions[v * 3];
                auto         q = [](float x) { return std::int64_t(std::llround(double(x) * 20000.0)); };  // 0.05 mm
                return std::tuple(q(p[0]), q(p[1]), q(p[2]));
			};
			std::map<std::tuple<std::int64_t, std::int64_t, std::int64_t>, std::array<double, 3>> sums;
			for (std::size_t t = 0; t + 2 < a_prim.indices.size(); t += 3) {
				const auto f = FaceCross(a_prim, a_prim.indices[t], a_prim.indices[t + 1], a_prim.indices[t + 2]);
				for (int k = 0; k < 3; ++k) {
					auto& s = sums[key(a_prim.indices[t + k])];
					s[0] += f[0], s[1] += f[1], s[2] += f[2];
				}
			}
			for (std::size_t v = 0; v < n; ++v) {
				const auto   found = sums.find(key(v));
				std::array<double, 3> s = found != sums.end() ? found->second : std::array<double, 3>{ 0.0, 1.0, 0.0 };
				const double len = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
				if (len < 1e-12) s = { 0.0, 1.0, 0.0 };
				for (int k = 0; k < 3; ++k) a_prim.normals[v * 3 + k] = float(len < 1e-12 ? s[k] : s[k] / len);
			}
		}

		float Half(const std::uint8_t* a_p)
		{
			std::uint16_t h;
			std::memcpy(&h, a_p, 2);
			return DirectX::PackedVector::XMConvertHalfToFloat(h);
		}

		// --- Reading the character ---

		void CollectShapes(RE::NiAVObject* a_obj, std::vector<RE::BSGeometry*>& a_out, bool a_isRoot)
		{
			if (!a_obj || (!a_isRoot && a_obj->GetAppCulled())) return;  // the root itself may be hidden in first person
			if (auto* geom = a_obj->AsGeometry()) {
				auto& rd = geom->GetGeometryRuntimeData();
				if (netimmerse_cast<RE::BSLightingShaderProperty*>(rd.shaderProperty.get())) a_out.push_back(geom);  // not glow effects
				return;
			}
			if (auto* node = a_obj->AsNode()) {
				for (auto& child : node->GetChildren()) CollectShapes(child.get(), a_out, false);
			}
		}

		std::string DiffusePath(RE::BSGeometry* a_geom)
		{
			auto* prop = netimmerse_cast<RE::BSLightingShaderProperty*>(a_geom->GetGeometryRuntimeData().shaderProperty.get());
			auto* material = prop ? static_cast<RE::BSLightingShaderMaterialBase*>(prop->material) : nullptr;
			auto* set = material ? material->textureSet.get() : nullptr;
			const char* path = set ? set->GetTexturePath(RE::BSTextureSet::Texture::kDiffuse) : nullptr;
			std::string out = path ? path : "";
			std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return c == '/' ? '\\' : char(std::tolower(c)); });
			if (!out.empty() && !out.starts_with("textures\\") && !out.starts_with("data\\textures\\")) out = "textures\\" + out;
			if (out.starts_with("data\\")) out = out.substr(5);
			return out;
		}

		std::uint64_t Signature(const std::vector<RE::BSGeometry*>& a_shapes)
		{
			std::uint64_t h = 1469598103934665603ull;
			auto          mix = [&](std::uint64_t v) { h = (h ^ v) * 1099511628211ull; };
			for (auto* g : a_shapes) {
				mix(reinterpret_cast<std::uintptr_t>(g));
				if (auto* tri = g->AsTriShape()) mix(tri->GetTrishapeRuntimeData().vertexCount);
				mix(std::hash<std::string>{}(DiffusePath(g)));
			}
			return h;
		}

		bool ReadGameFile(const std::string& a_path, std::vector<std::uint8_t>& a_out)
		{
			// Skyrim's own file loading: loose files first, then the archives, as the game finds them.
			RE::BSResourceNiBinaryStream file(a_path);
			auto*                        s = file.good() ? file.stream.get() : nullptr;
			if (!s || s->totalSize == 0 || s->totalSize > 256u * 1024 * 1024) return false;
			a_out.resize(s->totalSize);
			std::uint64_t done = 0;
			while (done < a_out.size()) {
				std::uint64_t got = 0;
				if (s->DoRead(a_out.data() + done, a_out.size() - done, got) != RE::BSResource::ErrorCode::kNone || got == 0) break;
				done += got;
			}
			a_out.resize(done);
			return done > 0;
		}

		// A texture to make: the diffuse file, and how Skyrim colours it (step 5d-6b).
		struct Bake
		{
			enum Kind { kNone, kSkin, kFace } kind = kNone;
			float                     tint[3] = { 1.0f, 1.0f, 1.0f };  // kSkin: the skin colour
			std::vector<std::uint8_t> diffuseDds, tintDds, detailDds;  // kFace: the face's tint and detail pictures (DDS)
			std::string               key;                              // added to the texture's cache key
			bool                      opaque = true;
		};

		// Copies a texture from the graphics card (render thread only) as DDS bytes, with DirectXTex.
		bool CaptureGpuTexture(RE::NiSourceTexture* a_texture, std::vector<std::uint8_t>& a_dds, std::string& a_error)
		{
			auto* gpu = a_texture ? a_texture->rendererTexture : nullptr;
			auto* data = RE::BSGraphics::Renderer::GetRendererDataSingleton();
			if (!gpu || !gpu->texture || !data || !data->forwarder || !data->context) {
				a_error = "no texture on the graphics card";
				return false;
			}
			DirectX::ScratchImage image;
			HRESULT hr = DirectX::CaptureTexture(reinterpret_cast<ID3D11Device*>(data->forwarder), reinterpret_cast<ID3D11DeviceContext*>(data->context),
				reinterpret_cast<ID3D11Resource*>(gpu->texture), image);
			DirectX::Blob blob;
			if (SUCCEEDED(hr)) hr = DirectX::SaveToDDSMemory(image.GetImages(), image.GetImageCount(), image.GetMetadata(), DirectX::DDS_FLAGS_NONE, blob);
			if (FAILED(hr)) {
				a_error = fmt::format("copy failed (error {:#x})", std::uint32_t(hr));
				return false;
			}
			const auto* p = static_cast<const std::uint8_t*>(blob.GetBufferPointer());
			a_dds.assign(p, p + blob.GetBufferSize());
			return true;
		}

		struct Job
		{
			Glb::Model                                          model;
			std::vector<std::string>                            textureKeys;  // per model image: cache key
			std::vector<std::pair<std::string, Bake>>            ddsToDecode;  // key -> texture to make (not cached yet)
			std::filesystem::path                               file;
			std::uint32_t                                       revision = 0;
			std::string                                         debugJson;  // raw data for offline checks (first file of a session)
		};

		// One bone of one skin as bound (bone null when this skeleton lacks it), for bones a skeleton lacks (see AddShape).
		struct BindEntry
		{
			const RE::NiAVObject* bone;
			RE::NiTransform       skinToBone;
			const void*           skin;
		};

		bool SameBind(const RE::NiTransform& a_a, const RE::NiTransform& a_b)
		{
			if (a_a.translate.GetDistance(a_b.translate) > 0.01f) return false;
			for (int r = 0; r < 3; ++r)
				for (int c = 0; c < 3; ++c)
					if (std::abs(a_a.rotate.entry[r][c] - a_b.rotate.entry[r][c]) > 1e-3f) return false;
			return true;
		}

		struct ShapeReport
		{
			int shapes = 0, skipped = 0, vertices = 0, triangles = 0, localBones = 0, globalBones = 0, unmatchedBones = 0, missingBones = 0;
			std::string notes;
		};

		// Adds one shape to a_job's model. a_jointOf: node -> joint index (the pose stream's bones).
		void AddShape(RE::BSGeometry* a_geom, const RE::NiTransform& a_rootInv, const std::unordered_map<const RE::NiAVObject*, int>& a_jointOf,
			Job& a_job, std::map<std::string, int>& a_imageOf, ShapeReport& a_report, nlohmann::json* a_debug,
			const std::vector<BindEntry>& a_bindPool)
		{
			auto&       rd = a_geom->GetGeometryRuntimeData();
			const char* name = a_geom->name.c_str();
			std::string shapeName = name && name[0] ? name : "unnamed";
			auto        skip = [&](const char* a_why) {
                a_report.skipped++;
                a_report.notes += fmt::format(" [{}: {}]", shapeName, a_why);
			};

			auto jointFor = [&](const RE::NiAVObject* a_node) {
				for (auto* n = a_node; n; n = n->parent) {
					if (auto it = a_jointOf.find(n); it != a_jointOf.end()) return it->second;
				}
				return 0;
			};

			auto*                       skin = rd.skinInstance.get();
			auto*                       partition = skin ? skin->skinPartition.get() : nullptr;
			auto*                       skinData = skin ? skin->skinData.get() : nullptr;
			const std::uint8_t*         raw = nullptr;
			RE::BSGraphics::VertexDesc  desc = rd.vertexDesc;
			std::uint32_t               vertexCount = 0;
			std::vector<std::uint32_t>  indices;

			if (auto* tri = a_geom->AsTriShape()) vertexCount = tri->GetTrishapeRuntimeData().vertexCount;
			if (skin) {
				if (!partition || !skinData || partition->numPartitions == 0 || !partition->partitions[0].buffData ||
					!partition->partitions[0].buffData->rawVertexData) {
					return skip("skinned, but no vertex copy in its skin partition");
				}
				raw = partition->partitions[0].buffData->rawVertexData;
				desc = partition->partitions[0].vertexDesc;
				if (partition->vertexCount) vertexCount = partition->vertexCount;
			} else {
				if (!rd.rendererData || !rd.rendererData->rawVertexData || !rd.rendererData->rawIndexData) return skip("no vertex copy on the CPU");
				raw = rd.rendererData->rawVertexData;
				desc = rd.rendererData->vertexDesc;
				const auto triangles = a_geom->AsTriShape() ? a_geom->AsTriShape()->GetTrishapeRuntimeData().triangleCount : 0;
				for (std::uint32_t t = 0; t < std::uint32_t(triangles) * 3; ++t) indices.push_back(rd.rendererData->rawIndexData[t]);
			}
			// The sculpted face: Skyrim writes its morphed positions (4 floats per vertex) into its dynamic data; the rest
			// of each vertex is in the skin partition's copy, which then may have no positions at all.
			std::vector<float> dynamicPositions;
			if (auto* dyn = a_geom->AsDynamicTriShape()) {
				auto&               dd = dyn->GetDynamicTrishapeRuntimeData();
				RE::BSSpinLockGuard guard(dd.lock);
				if (vertexCount == 0) vertexCount = dd.dataSize / 16u;
				if (dd.dynamicData && vertexCount && dd.dataSize >= vertexCount * 16u) {
					dynamicPositions.resize(std::size_t(vertexCount) * 4);
					std::memcpy(dynamicPositions.data(), dd.dynamicData, dynamicPositions.size() * sizeof(float));
				}
			}
			const auto flags = desc.GetFlags();
			// The vertex size is Skyrim's own number in the description (in 4-byte steps). Not VertexDesc::GetSize(): it
			// counts 16 bytes for a position even when the position is 3 half floats (8 bytes), which most character
			// meshes use (owner's test of 0.61: every vertex after the first was read from the wrong place).
			std::uint64_t rawDesc = 0;
			static_assert(sizeof(desc) == sizeof(rawDesc));
			std::memcpy(&rawDesc, &desc, sizeof(rawDesc));  // its bits are private in CommonLib
			const std::uint32_t stride = static_cast<std::uint32_t>(rawDesc & 0xF) * 4;
			if (vertexCount == 0 || stride == 0 || (!(flags & RE::BSGraphics::Vertex::VF_VERTEX) && dynamicPositions.empty())) {
				a_report.skipped++;
				a_report.notes += fmt::format(" [{}: no vertices (count {}, flags {:#x}, size {}, {})]", shapeName, vertexCount,
					std::uint32_t(flags), stride, a_geom->AsDynamicTriShape() ? "face shape" : "plain shape");
				return;
			}
			bool                fullPrecision = (flags & RE::BSGraphics::Vertex::VF_FULLPREC) != 0;
			const auto          offPos = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_POSITION);
			const auto          offUv = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_TEXCOORD0);
			const auto          offNormal = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_NORMAL);
			const auto          offColor = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_COLOR);
			const auto          offSkin = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_SKINNING);
			const bool          hasUv = flags & RE::BSGraphics::Vertex::VF_UV, hasNormal = flags & RE::BSGraphics::Vertex::VF_NORMAL;
			const bool          hasColor = flags & RE::BSGraphics::Vertex::VF_COLORS, hasSkin = flags & RE::BSGraphics::Vertex::VF_SKINNED;
			// Where the position ends tells its size: the next attribute starts at byte 16 after 4 floats, at byte 8 after 4
			// half floats. Skyrim keeps 4 floats in memory although the flag says half (owner's test of 0.62: size 28 with
			// flags 0x1b; read as half floats, about half of every shape's vertices were impossible).
			{
				std::uint32_t next = stride;
				if (hasUv) next = (std::min)(next, offUv);
				if (hasNormal) next = (std::min)(next, offNormal);
				if (hasColor) next = (std::min)(next, offColor);
				if (hasSkin) next = (std::min)(next, offSkin);
				if (next >= 16) fullPrecision = true;
				else if (next == 8) fullPrecision = false;
			}

			if (a_debug) {  // TEMPORARY diagnostic (5d-6a): everything Skyrim gives for this shape, for offline checks
				auto hex = [](const void* a_p, std::size_t a_bytes) {
					static constexpr char digits[] = "0123456789abcdef";
					std::string out;
					if (!a_p) return out;
					out.reserve(a_bytes * 2);
					for (std::size_t k = 0; k < a_bytes; ++k) {
						const auto b = static_cast<const std::uint8_t*>(a_p)[k];
						out.push_back(digits[b >> 4]);
						out.push_back(digits[b & 15]);
					}
					return out;
				};
				auto transform = [](const RE::NiTransform& a_t) {
					nlohmann::json m = nlohmann::json::array();
					for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) m.push_back(a_t.rotate.entry[r][c]);
					m.push_back(a_t.translate.x), m.push_back(a_t.translate.y), m.push_back(a_t.translate.z), m.push_back(a_t.scale);
					return m;
				};
				nlohmann::json s = { { "name", shapeName }, { "dynamic", a_geom->AsDynamicTriShape() != nullptr }, { "vertexCount", vertexCount },
					{ "desc", fmt::format("{:016x}", rawDesc) }, { "stride", stride }, { "fullPrecision", fullPrecision },
					{ "vertices", hex(raw, std::size_t(vertexCount) * stride) }, { "skinned", skin != nullptr },
					{ "rigidToModel", transform(a_rootInv * a_geom->world) } };
				if (auto* tri = a_geom->AsTriShape()) s["triShapeTriangles"] = tri->GetTrishapeRuntimeData().triangleCount;
				if (!dynamicPositions.empty()) s["dynamic"] = dynamicPositions;
				if (skin) {
					auto* buf = partition->partitions[0].buffData;
					s["partitionVertexCount"] = partition->vertexCount;
					s["hasRawIndexData"] = buf->rawIndexData != nullptr;
					if (buf->rawIndexData && a_geom->AsTriShape()) {
						s["rawIndexData"] = hex(buf->rawIndexData, std::size_t(a_geom->AsTriShape()->GetTrishapeRuntimeData().triangleCount) * 6);
					}
					nlohmann::json parts = nlohmann::json::array();
					for (std::uint32_t p = 0; p < partition->numPartitions; ++p) {
						const auto& pa = partition->partitions[p];
						const std::size_t perVertex = std::size_t(pa.vertices) * pa.bonesPerVertex;
						parts.push_back({ { "vertices", pa.vertices }, { "triangles", pa.triangles }, { "numBones", pa.numBones },
							{ "strips", pa.strips }, { "bonesPerVertex", pa.bonesPerVertex }, { "sameBuffer", pa.buffData == buf },
							{ "desc", fmt::format("{:016x}", [&] { std::uint64_t d; std::memcpy(&d, &pa.vertexDesc, 8); return d; }()) },
							{ "bones", hex(pa.bones, std::size_t(pa.numBones) * 2) }, { "vertexMap", hex(pa.vertexMap, std::size_t(pa.vertices) * 2) },
							{ "weights", hex(pa.weights, perVertex * 4) }, { "bonePalette", hex(pa.bonePalette, perVertex) },
							{ "triList", hex(pa.triList, std::size_t(pa.triangles) * 6) } });
					}
					s["partitions"] = parts;
					nlohmann::json bones = nlohmann::json::array();
					for (std::uint32_t b = 0; b < skinData->GetBoneCount(); ++b) {
						auto* bone = skin->bones ? skin->bones[b] : nullptr;
						bones.push_back({ { "name", bone ? bone->name.c_str() : "" }, { "world", bone ? transform(bone->world) : nlohmann::json() },
							{ "skinToBone", transform(skinData->GetBoneDataSkinToBone(b)) } });
					}
					s["bones"] = bones;
					s["rootInv"] = transform(a_rootInv);
				}
				(*a_debug)["shapes"].push_back(s);
			}

			auto position = [&](std::uint32_t i) {
				if (!dynamicPositions.empty()) return RE::NiPoint3(dynamicPositions[i * 4], dynamicPositions[i * 4 + 1], dynamicPositions[i * 4 + 2]);
				const auto* v = raw + std::size_t(i) * stride + offPos;
				if (fullPrecision) {
					float p[3];
					std::memcpy(p, v, 12);
					return RE::NiPoint3(p[0], p[1], p[2]);
				}
				return RE::NiPoint3(Half(v), Half(v + 2), Half(v + 4));
			};
			auto normal = [&](std::uint32_t i) {
				if (!hasNormal) return RE::NiPoint3(0.0f, 0.0f, 1.0f);
				const auto* v = raw + std::size_t(i) * stride + offNormal;
				return RE::NiPoint3(v[0] / 255.0f * 2.0f - 1.0f, v[1] / 255.0f * 2.0f - 1.0f, v[2] / 255.0f * 2.0f - 1.0f);
			};

			// Which partition each vertex belongs to, and the triangles (skinned shapes keep them per partition).
			std::vector<std::int32_t> partOf(vertexCount, -1);
			int                       globalParts = 0, localParts = 0;
			if (skin) {
				for (std::uint32_t p = 0; p < partition->numPartitions; ++p) {
					const auto& part = partition->partitions[p];
					if (part.vertexMap) {
						for (std::uint32_t k = 0; k < part.vertices; ++k) {
							if (part.vertexMap[k] < vertexCount) partOf[part.vertexMap[k]] = std::int32_t(p);
						}
					}
				}
				// The whole shape's index list, as the graphics card draws it, when Skyrim keeps a copy (0.63 test: reading
				// the partitions' own lists gave a jagged face and sheets hanging from the shoulders).
				const auto* shared = partition->partitions[0].buffData;
				const auto  shapeTriangles = a_geom->AsTriShape() ? a_geom->AsTriShape()->GetTrishapeRuntimeData().triangleCount : 0;
				const bool fromList = shared->rawIndexData && shapeTriangles > 0;
				if (fromList) {
					for (std::uint32_t t = 0; t < std::uint32_t(shapeTriangles) * 3; ++t) indices.push_back(shared->rawIndexData[t]);
					a_report.notes += fmt::format(" [{}: triangles from the shape's index list]", shapeName);
				}
				for (std::uint32_t p = 0; p < partition->numPartitions && !fromList; ++p) {
					const auto& part = partition->partitions[p];
					if (!part.triList || part.strips) continue;
					// The indices are the shape's own (shared vertex buffer), in every partition: the 0.64 raw dump showed
					// every index inside the shape and partitions sharing vertices. The earlier guess (per partition, through
					// the vertex map when a vertex also belonged to another partition) joined far-apart vertices: the jagged
					// face and the flat blade between the boots (0.65 test).
					const bool global = true;
					globalParts++;
					for (std::uint32_t t = 0; t < std::uint32_t(part.triangles) * 3; ++t) {
						std::uint32_t index = part.triList[t];
						indices.push_back(index);
						if (global && index < vertexCount && partOf[index] < 0) partOf[index] = std::int32_t(p);
					}
				}
			}
			if (indices.empty()) return skip("no triangles");

			// Per skin bone: model space from skin space (rootInv x bone world x skin-to-bone), and its joint.
			std::vector<RE::NiTransform> boneToModel;
			std::vector<int>             boneJoint;
			if (skin) {
				const auto boneCount = skinData->GetBoneCount();
				std::vector<bool> missing(boneCount, false);
				for (std::uint32_t b = 0; b < boneCount; ++b) {
					auto* bone = skin->bones ? skin->bones[b] : nullptr;
					missing[b] = bone == nullptr;
					if (!bone) {
						boneToModel.emplace_back();
						boneJoint.push_back(0);
						continue;
					}
					boneToModel.push_back(a_rootInv * bone->world * skinData->GetBoneDataSkinToBone(b));
					if (!a_jointOf.contains(bone)) a_report.unmatchedBones++;
					boneJoint.push_back(jointFor(bone));
				}
				// Bones the mesh asks for that this skeleton lacks (the test copy's live skeleton has no finger, toe or forearm
				// twist bones, so they are null): their weight goes to the existing bone that sat nearest in the bind pose, so
				// those vertices move with it (0.64: without this, sheets to the feet). Candidates come from every mesh bound in
				// the same skin space (one bone with identical bind data in both; checked in the 0.66 dump: the hands and the
				// body share one, the cuirass and boots another), so meshes agree: the hands' own list holds only the hands,
				// and choosing within it tied their forearm twists to the hand, the body's to the forearm (0.66 test: the arm
				// did not connect at the wrist).
				std::set<const void*> sameSpace{ skin };
				for (const auto& mine : a_bindPool) {
					if (mine.skin != skin) continue;
					for (const auto& other : a_bindPool) {
						if (other.skin != skin && !sameSpace.contains(other.skin) && SameBind(mine.skinToBone, other.skinToBone)) sameSpace.insert(other.skin);
					}
				}
				int moved = 0;
				for (std::uint32_t b = 0; b < boneCount; ++b) {
					if (!missing[b]) continue;
					const auto            here = skinData->GetBoneDataSkinToBone(b).Invert().translate;
					float                 best = (std::numeric_limits<float>::max)();
					const RE::NiAVObject* nearest = nullptr;
					RE::NiTransform       nearestSkinToBone;
					for (const auto& e : a_bindPool) {
						if (!e.bone || !sameSpace.contains(e.skin)) continue;
						const float d = here.GetDistance(e.skinToBone.Invert().translate);
						if (d < best) best = d, nearest = e.bone, nearestSkinToBone = e.skinToBone;
					}
					if (nearest) {  // rigid with that bone as in the bind pose: rootInv x its world x its skin-to-bone
						boneToModel[b] = a_rootInv * nearest->world * nearestSkinToBone;
						boneJoint[b] = jointFor(nearest);
						moved++;
					}
				}
				a_report.missingBones += moved;
			}
			const RE::NiTransform rigidToModel = a_rootInv * a_geom->world;
			const int             rigidJoint = jointFor(a_geom->parent);

			// Bone indices in the vertices count within each partition's bone list (the usual SSE layout) or the skin's
			// whole list. Both are tried; the right one keeps the shape together (the wrong one scatters its vertices).
			// The partitions' own tables (per partition vertex: its shape vertex, bones and weights), when Skyrim keeps
			// them for every vertex: they say plainly which skin bone each weight belongs to.
			std::vector<std::uint16_t> tableBones;
			std::vector<float>         tableWeights;
			if (skin) {
				tableBones.assign(std::size_t(vertexCount) * 4, 0);
				tableWeights.assign(std::size_t(vertexCount) * 4, 0.0f);
				std::vector<bool> covered(vertexCount, false);
				bool              complete = true;
				for (std::uint32_t p = 0; p < partition->numPartitions && complete; ++p) {
					const auto& pa = partition->partitions[p];
					if (!pa.vertexMap || !pa.weights || !pa.bonePalette || !pa.bones || pa.bonesPerVertex == 0 || pa.bonesPerVertex > 4) {
						complete = false;
						break;
					}
					for (std::uint32_t k = 0; k < pa.vertices; ++k) {
						const auto vtx = pa.vertexMap[k];
						if (vtx >= vertexCount) continue;
						covered[vtx] = true;
						for (std::uint32_t j = 0; j < pa.bonesPerVertex; ++j) {
							const auto local = pa.bonePalette[std::size_t(k) * pa.bonesPerVertex + j];
							tableBones[std::size_t(vtx) * 4 + j] = local < pa.numBones ? pa.bones[local] : 0;
							tableWeights[std::size_t(vtx) * 4 + j] = pa.weights[std::size_t(k) * pa.bonesPerVertex + j];
						}
					}
				}
				if (complete) complete = std::all_of(covered.begin(), covered.end(), [](bool c) { return c; });
				if (!complete) {
					tableBones.clear();
					tableWeights.clear();
				}
				a_report.notes += fmt::format(" [{}: bone weights from {}]", shapeName, complete ? "the partition tables" : "the vertices");
			}
			const bool useTable = !tableBones.empty();

			auto skinVertex = [&](std::uint32_t i, bool a_local, std::uint16_t a_joints[4], float a_weights[4], RE::NiPoint3* a_pos, RE::NiPoint3* a_normal) {
				const auto* v = raw + std::size_t(i) * stride + offSkin;
				RE::NiPoint3 p{}, n{};
				const auto   src = position(i), srcN = normal(i);
				for (int k = 0; k < 4; ++k) {
					a_weights[k] = useTable ? tableWeights[std::size_t(i) * 4 + k] : Half(v + 2 * k);
					if (!(a_weights[k] > 0.0f && a_weights[k] <= 1.001f)) a_weights[k] = 0.0f;  // also NaN: never in the sum
					std::uint32_t bone = useTable ? tableBones[std::size_t(i) * 4 + k] : v[8 + k];
					if (a_local && !useTable) {
						const auto part = partOf[i] >= 0 ? partOf[i] : 0;
						const auto& pa = partition->partitions[part];
						bone = bone < pa.numBones && pa.bones ? pa.bones[bone] : 0;
					}
					if (bone >= boneToModel.size()) {
						a_weights[k] = 0.0f;
						bone = 0;
					}
					a_joints[k] = static_cast<std::uint16_t>(boneJoint.empty() ? 0 : boneJoint[bone]);
					if (a_weights[k] > 0.0f) {
						p += (boneToModel[bone] * src) * a_weights[k];
						n += (boneToModel[bone].rotate * srcN) * a_weights[k];
					}
				}
				const float sum = a_weights[0] + a_weights[1] + a_weights[2] + a_weights[3];
				*a_pos = sum > 0.0f ? p / sum : src;
				*a_normal = n;
			};
			bool local = true;
			if (skin && hasSkin && !useTable && partition->numPartitions > 1) {
				auto spread = [&](bool a_local) {
					RE::NiPoint3              centre{};
					std::vector<RE::NiPoint3> pts(vertexCount);
					std::uint16_t             j[4];
					float                     w[4];
					RE::NiPoint3              n;
					for (std::uint32_t i = 0; i < vertexCount; ++i) {
						skinVertex(i, a_local, j, w, &pts[i], &n);
						centre += pts[i];
					}
					centre = centre / float(vertexCount);
					float farthest = 0.0f;
					for (const auto& q : pts) farthest = (std::max)(farthest, q.GetDistance(centre));
					return farthest;
				};
				local = spread(true) <= spread(false);
			}
			(local ? a_report.localBones : a_report.globalBones)++;
			if (!dynamicPositions.empty()) {  // the face looked jagged in the 0.62 test: what Skyrim gives for it
				double moved = 0.0;
				int    compared = 0;
				if (flags & RE::BSGraphics::Vertex::VF_VERTEX) {
					const auto saved = std::move(dynamicPositions);
					dynamicPositions.clear();
					for (std::uint32_t i = 0; i < vertexCount; ++i, ++compared) {
						const auto file = position(i);
						moved += file.GetDistance(RE::NiPoint3(saved[i * 4], saved[i * 4 + 1], saved[i * 4 + 2]));
					}
					dynamicPositions = std::move(saved);
				}
				a_report.notes += fmt::format(" [face {}: {} vertices, data {} bytes, flags {:#x}, size {}, positions {}, {} partitions "
											  "(triangles: {} shape-wide, {} per partition), {} triangles, morph moves {:.2f} units on average]",
					shapeName, vertexCount, a_geom->AsDynamicTriShape()->GetDynamicTrishapeRuntimeData().dataSize, std::uint32_t(flags), stride,
					fullPrecision ? "floats" : "half floats", partition ? partition->numPartitions : 0, globalParts, localParts,
					indices.size() / 3, compared ? moved / compared : -1.0);
			}

			Glb::Primitive prim;
			prim.name = shapeName;
			prim.positions.resize(std::size_t(vertexCount) * 3);
			prim.normals.resize(std::size_t(vertexCount) * 3);
			prim.uvs.resize(std::size_t(vertexCount) * 2);
			prim.joints.resize(std::size_t(vertexCount) * 4);
			prim.weights.resize(std::size_t(vertexCount) * 4);
			for (std::uint32_t i = 0; i < vertexCount; ++i) {
				RE::NiPoint3  p, n;
				std::uint16_t j[4] = { 0, 0, 0, 0 };
				float         w[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
				if (skin && (hasSkin || useTable)) {
					skinVertex(i, local, j, w, &p, &n);
				} else {
					p = rigidToModel * position(i);
					n = rigidToModel.rotate * normal(i);
					j[0] = static_cast<std::uint16_t>(rigidJoint);
				}
				Glb::CleanWeights(j, w);
				PointToGltf(p, &prim.positions[i * 3]);
				NormalToGltf(n, &prim.normals[i * 3]);
				if (hasUv) {
					const auto* v = raw + std::size_t(i) * stride + offUv;
					prim.uvs[i * 2] = Half(v);
					prim.uvs[i * 2 + 1] = Half(v + 2);
				}
				for (int k = 0; k < 4; ++k) {
					prim.joints[i * 4 + k] = j[k];
					prim.weights[i * 4 + k] = w[k];
				}
			}
			// Safety net (owner's test of 0.61: misread vertices filled Minecraft's screen): a shape with any vertex that is
			// not a number or lies over 3 m from his feet was read wrongly, so it is left out and logged.
			int bad = 0;
			for (std::size_t k = 0; k < prim.positions.size(); k += 3) {
				const float x = prim.positions[k], y = prim.positions[k + 1], z = prim.positions[k + 2];
				if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || x * x + y * y + z * z > 9.0f) bad++;
			}
			if (bad > 0) {
				a_report.skipped++;
				a_report.notes += fmt::format(" [{}: {} of {} vertices impossible (flags {:#x}, size {}, {} partitions, bones {}); left out]",
					shapeName, bad, vertexCount, std::uint32_t(flags), stride, partition ? partition->numPartitions : 0,
					local ? "per partition" : "whole skin");
				return;
			}
			for (auto& index : indices) {
				if (index >= vertexCount) index = 0;  // a bad triangle becomes a dot rather than an error
			}
			prim.indices = std::move(indices);
			// Skyrim's skin (body, hands, head) is lit from a model-space normal map, so its vertices carry no usable normals
			// (owner's test with shaders, November 20, 2026: skin glowed, evenly lit; gltf-check: those shapes' normals agreed
			// with their faces about 0.0, the others 0.8 to 0.97). Such shapes get smooth normals made from their own shape.
			if (const float agree = NormalAgreement(prim); agree < 0.5f) {
				SmoothNormals(prim);
				a_report.notes += fmt::format(" [{}: Skyrim's normals unusable (agreement {:.2f}, normal flag {}); smooth normals made from its shape]",
					shapeName, agree, hasNormal ? "on" : "off");
			}

			// Material: texture, alpha, two-sided, hair colour and the mesh's own vertex colours.
			Glb::Material material;
			material.name = shapeName;
			if (auto* alpha = rd.alphaProperty.get()) {
				material.cutout = alpha->GetAlphaTesting();
				material.blend = !material.cutout && alpha->GetAlphaBlending();
				material.cutoff = alpha->alphaThreshold / 255.0f;
			}
			auto* prop = netimmerse_cast<RE::BSLightingShaderProperty*>(rd.shaderProperty.get());
			material.doubleSided = prop && prop->flags.any(RE::BSShaderProperty::EShaderPropertyFlag::kTwoSided);
			// Skyrim colours skin and hair in its shader (formulas: GlbWriter.h); other games cannot, so the colour is
			// baked in: skin and face into the texture (by the worker), hair as a vertex colour.
			float       hairTint[3] = { 1.0f, 1.0f, 1.0f };
			bool        hair = false;
			Bake        bake;
			if (auto* base = prop ? prop->material : nullptr) {
				const auto feature = base->GetFeature();
				if (feature == RE::BSShaderMaterial::Feature::kHairTint) {
					const auto& c = static_cast<RE::BSLightingShaderMaterialHairTint*>(base)->tintColor;
					hairTint[0] = c.red, hairTint[1] = c.green, hairTint[2] = c.blue;
					hair = true;
					material.tint = "hair";
				} else if (feature == RE::BSShaderMaterial::Feature::kFaceGenRGBTint) {
					const auto& c = static_cast<RE::BSLightingShaderMaterialFacegenTint*>(base)->tintColor;
					bake.kind = Bake::kSkin;
					bake.tint[0] = c.red, bake.tint[1] = c.green, bake.tint[2] = c.blue;
					bake.key = fmt::format("|skin {:.4f} {:.4f} {:.4f}", c.red, c.green, c.blue);
					material.tint = "skin";
				} else if (feature == RE::BSShaderMaterial::Feature::kFaceGen) {
					// The face's tint picture (skin tone, make-up, warpaint) is painted by Skyrim on the graphics card;
					// copied back here (render thread) with the detail picture.
					auto* face = static_cast<RE::BSLightingShaderMaterialFacegen*>(base);
					bake.kind = Bake::kFace;
					bake.key = fmt::format("|face {}", a_job.revision);
					std::string error;
					if (!CaptureGpuTexture(face->tintTexture.get(), bake.tintDds, error)) {
						a_report.notes += fmt::format(" [{}: face tint picture not read: {}]", shapeName, error);
						bake.kind = Bake::kNone;
						bake.key.clear();
					}
					if (bake.kind == Bake::kFace && !CaptureGpuTexture(face->detailTexture.get(), bake.detailDds, error)) {
						a_report.notes += fmt::format(" [{}: face detail picture not read: {}]", shapeName, error);
					}
					material.tint = "skin";
				}
			}
			// Vertex colours: hair takes its colour by how green they are (Skyrim's hair shader: lerp(1, hair colour, green));
			// other meshes with vertex colours switched on use them as they are.
			const bool useVertexColors = hasColor && prop && prop->flags.any(RE::BSShaderProperty::EShaderPropertyFlag::kVertexColors);
			if (useVertexColors || hair) {
				prim.colors.resize(std::size_t(vertexCount) * 4);
				for (std::uint32_t i = 0; i < vertexCount; ++i) {
					float c[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
					if (hasColor) {
						const auto* v = raw + std::size_t(i) * stride + offColor;
						for (int k = 0; k < 4; ++k) c[k] = v[k] / 255.0f;
					}
					for (int k = 0; k < 3; ++k) {
						prim.colors[i * 4 + k] = hair ? 1.0f + (hairTint[k] - 1.0f) * (hasColor ? c[1] : 1.0f) : c[k];
					}
					prim.colors[i * 4 + 3] = hair ? 1.0f : c[3];
				}
			}

			const std::string path = DiffusePath(a_geom);
			if (!path.empty()) {
				const bool        opaque = !material.cutout && !material.blend;
				const std::string key = path + (opaque ? "|opaque" : "|alpha") + bake.key;
				auto              found = a_imageOf.find(key);
				if (found == a_imageOf.end()) {
					bool cached;
					{
						std::scoped_lock lock(gLock);
						cached = gPngCache.contains(key);
					}
					std::vector<std::uint8_t> dds;
					if (cached || ReadGameFile(path, dds)) {
						if (!cached) {
							bake.diffuseDds = std::move(dds);
							bake.opaque = opaque;
							a_job.ddsToDecode.emplace_back(key, std::move(bake));
						}
						a_job.textureKeys.push_back(key);
						a_job.model.images.emplace_back();  // filled by the worker
						found = a_imageOf.emplace(key, int(a_job.model.images.size() - 1)).first;
					} else {
						a_report.notes += fmt::format(" [{}: texture {} not found]", shapeName, path);
					}
				}
				if (found != a_imageOf.end()) material.image = found->second;
			}
			a_job.model.materials.push_back(material);
			prim.material = int(a_job.model.materials.size() - 1);
			a_report.shapes++;
			a_report.vertices += int(vertexCount);
			a_report.triangles += int(prim.indices.size() / 3);
			a_job.model.primitives.push_back(std::move(prim));
		}

		std::filesystem::path Folder()
		{
			PWSTR                 wide = nullptr;
			std::filesystem::path base;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &wide))) base = wide;
			CoTaskMemFree(wide);
			return base / "ReadyPlayer2" / "cache" / "skyrim" / "avatar" / "live";
		}

		void Work(std::shared_ptr<Job> a_job)
		{
			const auto start = Clock::now();
			std::string problems;
			for (auto& [key, bake] : a_job->ddsToDecode) {
				Glb::Rgba                 image, tint, detail;
				std::vector<std::uint8_t> png;
				std::string               error;
				bool                      ok = Glb::DecodeDds(bake.diffuseDds, image, error);
				if (ok && bake.kind == Bake::kSkin) Glb::BakeSkinTint(image, bake.tint);
				if (ok && bake.kind == Bake::kFace) {
					std::string faceError;
					if (Glb::DecodeDds(bake.tintDds, tint, faceError)) {
						const bool hasDetail = !bake.detailDds.empty() && Glb::DecodeDds(bake.detailDds, detail, faceError);
						Glb::BakeFace(image, tint, hasDetail ? &detail : nullptr);
					} else {
						problems += fmt::format(" [{}: face tint picture: {}]", key, faceError);
					}
				}
				if (ok) ok = Glb::EncodePng(image, bake.opaque, png, error);
				if (ok) {
					std::scoped_lock lock(gLock);
					gPngCache[key] = std::make_shared<const std::vector<std::uint8_t>>(std::move(png));
				} else {
					problems += fmt::format(" [{}: {}]", key, error);
				}
			}
			{
				std::scoped_lock lock(gLock);
				for (std::size_t i = 0; i < a_job->textureKeys.size(); ++i) {
					if (auto it = gPngCache.find(a_job->textureKeys[i]); it != gPngCache.end()) a_job->model.images[i] = *it->second;
				}
			}
			// A texture that could not be decoded leaves its materials white.
			for (auto& m : a_job->model.materials) {
				if (m.image >= 0 && a_job->model.images[m.image].empty()) m.image = -1;
			}
			std::vector<std::vector<std::uint8_t>> images;
			std::vector<int>                       newIndex(a_job->model.images.size(), -1);
			for (std::size_t i = 0; i < a_job->model.images.size(); ++i) {
				if (a_job->model.images[i].empty()) continue;
				newIndex[i] = int(images.size());
				images.push_back(std::move(a_job->model.images[i]));
			}
			a_job->model.images = std::move(images);
			for (auto& m : a_job->model.materials) {
				if (m.image >= 0) m.image = newIndex[m.image];
			}

			std::string error;
			if (Glb::Write(a_job->model, a_job->file, error)) {
				std::error_code ec;
				if (!a_job->debugJson.empty()) {  // TEMPORARY diagnostic (5d-6a)
					auto          debugFile = a_job->file;
					std::ofstream out(debugFile.replace_extension(".debug.json"), std::ios::binary);
					out << a_job->debugJson;
				}
				const auto      bytes = std::filesystem::file_size(a_job->file, ec);
				SKSE::log::info("Exporter: wrote {} ({} KB, {} textures decoded) in {} ms{}", a_job->file.filename().string(), bytes / 1024,
					a_job->ddsToDecode.size(), std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count(),
					problems.empty() ? "" : "; problems:" + problems);
				std::scoped_lock lock(gLock);
				gRevision = a_job->revision;
				const auto utf8 = a_job->file.u8string();  // Minecraft reads the path as UTF-8
				gPath.assign(reinterpret_cast<const char*>(utf8.data()), utf8.size());
				gWritten.push_back(a_job->file);
				while (gWritten.size() > kKeepFiles) {
					std::filesystem::remove(gWritten.front(), ec);
					gWritten.pop_front();
				}
			} else {
				SKSE::log::error("Exporter: could not write {}: {}{}", a_job->file.filename().string(), error, problems);
			}
			gWorking = false;
		}

		void Export(RE::NiAVObject* a_root, const std::vector<RE::NiAVObject*>& a_bones, const std::vector<RE::BSGeometry*>& a_shapes)
		{
			const auto start = Clock::now();
			auto       job = std::make_shared<Job>();
			job->revision = ++gNextRevision;
			job->file = Folder() / fmt::format("dragonborn-live-{}-{}.glb", gSession, job->revision);
			job->model.skeleton = "skyrim-live";

			// Joints: the pose stream's bones, each under its nearest ancestor that is one too; bind pose = now.
			const RE::NiTransform                         rootInv = a_root->world.Invert();
			std::unordered_map<const RE::NiAVObject*, int> jointOf;
			std::vector<Mat>                               modelMat;
			for (std::size_t j = 0; j < a_bones.size(); ++j) {
				jointOf[a_bones[j]] = int(j);
				modelMat.push_back(ToGltf(rootInv * a_bones[j]->world));
			}
			for (std::size_t j = 0; j < a_bones.size(); ++j) {
				Glb::Joint joint;
				joint.name = a_bones[j]->name.c_str();
				for (auto* p = a_bones[j]->parent; p; p = p->parent) {
					if (auto it = jointOf.find(p); it != jointOf.end()) {
						joint.parent = it->second;
						break;
					}
				}
				const Mat local = joint.parent >= 0 ? Mul(Invert(modelMat[joint.parent]), modelMat[j]) : modelMat[j];
				const Mat inverse = Invert(modelMat[j]);
				std::copy(local.begin(), local.end(), joint.local);
				std::copy(inverse.begin(), inverse.end(), joint.inverseBind);
				job->model.joints.push_back(joint);
			}

			if (job->revision == 1) {  // TEMPORARY diagnostic (5d-6a): the skeleton file has 99 bones with fingers, the live one 50
				int total = 0;
				std::function<void(RE::NiAVObject*)> count = [&](RE::NiAVObject* a_obj) {
					if (!a_obj) return;
					total++;
					if (auto* n = a_obj->AsNode()) for (auto& child : n->GetChildren()) count(child.get());
				};
				count(a_root);
				std::string hand;
				for (auto* b : a_bones) {
					if (std::string_view(b->name.c_str()) != "NPC R Hand [RHnd]") continue;
					if (auto* n = b->AsNode()) {
						for (auto& child : n->GetChildren()) {
							if (!child) continue;
							const auto* rtti = child->GetRTTI();
							hand += fmt::format(" [{} '{}' {} children]", rtti ? rtti->GetName() : "?", child->name.c_str(),
								child->AsNode() ? child->AsNode()->GetChildren().size() : 0);
						}
					}
				}
				SKSE::log::info("Exporter: the player's 3D has {} objects in all; under the right hand:{}", total, hand);
			}
			std::map<std::string, int> imageOf;
			ShapeReport                report;
			nlohmann::json debug = { { "revision", job->revision }, { "shapes", nlohmann::json::array() } };
			const bool     dumping = job->revision == 1;  // TEMPORARY diagnostic (5d-6a): Skyrim's raw data, read offline
			// Every skin bone as bound, in every mesh (AddShape uses only the meshes bound in the same skin space), so bones a
			// skeleton lacks follow the same bone in every mesh.
			std::vector<BindEntry> bindPool;
			for (auto* g : a_shapes) {
				auto* skin = g->GetGeometryRuntimeData().skinInstance.get();
				auto* data = skin ? skin->skinData.get() : nullptr;
				if (!data || !skin->bones) continue;
				for (std::uint32_t b = 0; b < data->GetBoneCount(); ++b) {
					bindPool.push_back({ skin->bones[b], data->GetBoneDataSkinToBone(b), skin });
				}
			}
			for (auto* g : a_shapes) AddShape(g, rootInv, jointOf, *job, imageOf, report, dumping ? &debug : nullptr, bindPool);
			if (dumping) job->debugJson = debug.dump();
			SKSE::log::info("Exporter: revision {}: {} shapes ({} vertices, {} triangles), {} skipped, {} joints, {} textures ({} to decode); "
							"bone indices per partition in {} shapes, whole skin in {}; {} skin bones not in the pose (they follow a parent); {} bones this skeleton lacks (moved to the nearest bone); "
							"read in {} ms{}",
				job->revision, report.shapes, report.vertices, report.triangles, report.skipped, job->model.joints.size(), job->textureKeys.size(),
				job->ddsToDecode.size(), report.localBones, report.globalBones, report.unmatchedBones, report.missingBones,
				std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count(), report.notes);
			if (job->model.primitives.empty()) {
				SKSE::log::warn("Exporter: nothing to write");
				return;
			}
			gWorking = true;
			std::thread(Work, job).detach();  // detached: a thread object still running at exit would end Skyrim
		}
	}

	void Frame(RE::NiAVObject* a_root, const std::vector<RE::NiAVObject*>& a_bones)
	{
		const auto now = Clock::now();
		if (!a_root || a_bones.empty() || now - gLastCheck < kCheckEvery || gWorking) return;
		gLastCheck = now;
		std::vector<RE::BSGeometry*> shapes;
		CollectShapes(a_root, shapes, true);
		if (shapes.empty()) return;
		const auto signature = Signature(shapes);
		if (signature == gExported) {
			gPending = 0;
			return;
		}
		if (signature != gPending) {  // changed: wait one more check, so a look still being put on is not written
			gPending = signature;
			return;
		}
		gExported = signature;
		gPending = 0;
		Export(a_root, a_bones, shapes);
	}

	void Newest(std::uint32_t& a_revision, std::string& a_path)
	{
		std::scoped_lock lock(gLock);
		a_revision = gRevision;
		a_path = gPath;
	}
}
