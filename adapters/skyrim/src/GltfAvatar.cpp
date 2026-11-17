// Step 5d-5: Skyrim's drawer for the shared avatar method (protocol/avatar-link.md sections 1, 2 and 4; master design
// 4.4 item 1b). Draws any character from its appearance file (glTF) posed by its pose stream, without knowing which game
// it comes from. First user: Steve, with Minecraft's pose sender (StevePoseSender.java) and the importer's steve.glb.
//
//  - Minecraft announces the appearance file's path and revision with each pose; when they change, the file is loaded
//    with cgltf (MIT) and its PNG textures decoded with stb_image.
//  - Pose bones are matched to the file's joints by name once per skeleton version; joints the pose lacks keep their
//    rest pose.
//  - Every frame the mesh is skinned on the CPU (up to 4 bones per vertex) into the same batches, vertices and
//    textures that Steve's streamed triangles use, so AvatarRender.cpp draws it with the code it already has.
// TEMPORARY: the N key switches between this and the streamed triangles, to compare them (AvatarRender.cpp).

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

#include "GltfAvatar.h"

namespace GltfAvatar
{
	namespace
	{
		using Mat = std::array<float, 16>;  // column-major, as glTF
		constexpr std::uint32_t kTextureBase = 0x7F000000;  // texture ids that never meet Minecraft's streamed ones
		constexpr std::uint32_t kSolidFlags = 1 | 8 | (7 << 4);  // as AvatarExporter.java's SOLID: cutout, full detail

		struct Part
		{
			std::uint32_t                texture = 0;
			std::vector<float>           positions;  // 3 per vertex
			std::vector<float>           uvs;        // 2 per vertex
			std::vector<std::uint16_t>   joints;     // 4 per vertex
			std::vector<float>           weights;    // 4 per vertex
			std::vector<std::uint32_t>   colors;     // RGBA8 per vertex, from COLOR_0 (dye and tint colours; white without)
			std::vector<std::uint32_t>   indices;
		};

		struct Model
		{
			std::string              path;
			std::uint32_t            revision = 0;
			std::vector<std::string> jointNames;
			std::vector<Mat>         inverseBind;
			std::vector<Mat>         rest;  // each joint's matrix in model space at rest (inverse of its bind matrix)
			std::vector<int>         parent;          // nearest ancestor that is a joint, or -1
			std::vector<Mat>         restFromParent;  // rest pose relative to that parent (or in model space without one)
			std::vector<std::size_t> parentsFirst;    // joint order with parents before children
			std::vector<Part>        parts;
			std::unordered_map<std::uint32_t, AvatarLink::Texture> textures;
		};

		std::mutex                                             gLock;  // guards the mesh shared with the drawing
		bool                                                   gOn = false;
		std::unique_ptr<Model>                                 gModel;
		std::string                                            gFailedPath;
		AvatarLink::McPose                                     gPose;
		std::uint32_t                                          gMappedVersion = 0;
		std::vector<int>                                       gJointToBone;
		std::vector<AvatarLink::Batch>                         gBatches;
		std::vector<AvatarLink::Vertex>                        gVertices;
		std::uint32_t                                          gTextureVersion = 0;
		std::uint32_t                                          gLastFrame = 0;

		Mat Multiply(const Mat& a, const Mat& b)
		{
			Mat r{};
			for (int c = 0; c < 4; ++c)
				for (int row = 0; row < 4; ++row) {
					float s = 0.0f;
					for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
					r[c * 4 + row] = s;
				}
			return r;
		}

		Mat FromBone(const AvatarLink::PoseBone& b)
		{
			const float x = b.qx, y = b.qy, z = b.qz, w = b.qw, s = b.scale;
			return Mat{
				s * (1 - 2 * (y * y + z * z)), s * (2 * (x * y + z * w)), s * (2 * (x * z - y * w)), 0,
				s * (2 * (x * y - z * w)), s * (1 - 2 * (x * x + z * z)), s * (2 * (y * z + x * w)), 0,
				s * (2 * (x * z + y * w)), s * (2 * (y * z - x * w)), s * (1 - 2 * (x * x + y * y)), 0,
				b.tx, b.ty, b.tz, 1 };
		}

		Mat Invert(const Mat& m)  // general 4x4 inverse (rest poses are only computed once per load)
		{
			Mat inv{};
			inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
			inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
			inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
			inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
			inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
			inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
			inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
			inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
			inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
			inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
			inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
			inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
			inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
			inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
			inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
			inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
			float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
			if (std::abs(det) < 1e-12f) return Mat{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
			for (auto& v : inv) v /= det;
			return inv;
		}

		std::uint32_t LoadTexture(cgltf_texture* a_texture, Model& a_model, std::unordered_map<cgltf_image*, std::uint32_t>& a_ids)
		{
			if (!a_texture || !a_texture->image) return 0;
			auto* image = a_texture->image;
			if (auto it = a_ids.find(image); it != a_ids.end()) return it->second;
			const auto* view = image->buffer_view;
			if (!view || !view->buffer || !view->buffer->data) return 0;
			int w = 0, h = 0, channels = 0;
			const auto* bytes = static_cast<const stbi_uc*>(view->buffer->data) + view->offset;
			stbi_uc* pixels = stbi_load_from_memory(bytes, static_cast<int>(view->size), &w, &h, &channels, 4);
			if (!pixels) return 0;
			const std::uint32_t id = kTextureBase + static_cast<std::uint32_t>(a_ids.size()) + 1;
			AvatarLink::Texture t;
			t.width = static_cast<std::uint32_t>(w);
			t.height = static_cast<std::uint32_t>(h);
			t.version = ++gTextureVersion;  // a reload must replace what the drawing cached under this id
			t.rgba.assign(pixels, pixels + std::size_t(w) * h * 4);
			stbi_image_free(pixels);
			a_model.textures[id] = std::move(t);
			a_ids[image] = id;
			return id;
		}

		std::unique_ptr<Model> Load(const std::string& a_path, std::uint32_t a_revision)
		{
			cgltf_options options{};
			cgltf_data*   data = nullptr;
			if (cgltf_parse_file(&options, a_path.c_str(), &data) != cgltf_result_success) return nullptr;
			std::unique_ptr<cgltf_data, decltype(&cgltf_free)> guard(data, cgltf_free);
			if (cgltf_load_buffers(&options, data, a_path.c_str()) != cgltf_result_success || data->skins_count == 0) return nullptr;

			auto        model = std::make_unique<Model>();
			const auto& skin = data->skins[0];
			model->path = a_path;
			model->revision = a_revision;
			for (cgltf_size j = 0; j < skin.joints_count; ++j) {
				model->jointNames.emplace_back(skin.joints[j]->name ? skin.joints[j]->name : "");
				Mat ibm{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
				if (skin.inverse_bind_matrices) cgltf_accessor_read_float(skin.inverse_bind_matrices, j, ibm.data(), 16);
				model->inverseBind.push_back(ibm);
				model->rest.push_back(Invert(ibm));
			}
			// Each joint's nearest joint ancestor, for joints the pose does not include (they follow it).
			const cgltf_size jointCount = skin.joints_count;
			model->parent.assign(jointCount, -1);
			for (cgltf_size j = 0; j < jointCount; ++j) {
				for (const cgltf_node* n = skin.joints[j]->parent; n && model->parent[j] < 0; n = n->parent) {
					for (cgltf_size k = 0; k < jointCount; ++k) {
						if (skin.joints[k] == n) {
							model->parent[j] = static_cast<int>(k);
							break;
						}
					}
				}
			}
			std::vector<int> depth(jointCount, 0);
			for (cgltf_size j = 0; j < jointCount; ++j) {
				for (int p = model->parent[j]; p >= 0 && depth[j] <= static_cast<int>(jointCount); p = model->parent[p]) ++depth[j];
				const int p = model->parent[j];
				model->restFromParent.push_back(p < 0 ? model->rest[j] : Multiply(Invert(model->rest[p]), model->rest[j]));
				model->parentsFirst.push_back(j);
			}
			std::stable_sort(model->parentsFirst.begin(), model->parentsFirst.end(), [&](std::size_t a, std::size_t b) { return depth[a] < depth[b]; });
			std::unordered_map<cgltf_image*, std::uint32_t> imageIds;
			for (cgltf_size m = 0; m < data->meshes_count; ++m) {
				for (cgltf_size p = 0; p < data->meshes[m].primitives_count; ++p) {
					const auto& prim = data->meshes[m].primitives[p];
					if (prim.type != cgltf_primitive_type_triangles) continue;
					const cgltf_accessor *pos = nullptr, *uv = nullptr, *joints = nullptr, *weights = nullptr, *color = nullptr;
					for (cgltf_size a = 0; a < prim.attributes_count; ++a) {
						const auto& attr = prim.attributes[a];
						if (attr.type == cgltf_attribute_type_color && attr.index == 0) color = attr.data;
						else if (attr.type == cgltf_attribute_type_position) pos = attr.data;
						else if (attr.type == cgltf_attribute_type_texcoord && attr.index == 0) uv = attr.data;
						else if (attr.type == cgltf_attribute_type_joints && attr.index == 0) joints = attr.data;
						else if (attr.type == cgltf_attribute_type_weights && attr.index == 0) weights = attr.data;
					}
					if (!pos || !joints || !weights) continue;
					Part part;
					const cgltf_size n = pos->count;
					part.positions.resize(n * 3);
					part.uvs.assign(n * 2, 0.0f);
					part.joints.resize(n * 4);
					part.weights.resize(n * 4);
					part.colors.assign(n, 0xFFFFFFFF);
					for (cgltf_size v = 0; v < n; ++v) {
						if (color) {
							float c[4]{ 1, 1, 1, 1 };
							cgltf_accessor_read_float(color, v, c, cgltf_num_components(color->type));
							auto b = [](float f) { return static_cast<std::uint32_t>(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
							part.colors[v] = b(c[0]) | (b(c[1]) << 8) | (b(c[2]) << 16) | (b(c[3]) << 24);
						}
						cgltf_accessor_read_float(pos, v, &part.positions[v * 3], 3);
						if (uv) cgltf_accessor_read_float(uv, v, &part.uvs[v * 2], 2);
						cgltf_uint jt[4]{};
						cgltf_accessor_read_uint(joints, v, jt, 4);
						for (int k = 0; k < 4; ++k) part.joints[v * 4 + k] = static_cast<std::uint16_t>(jt[k]);
						cgltf_accessor_read_float(weights, v, &part.weights[v * 4], 4);
					}
					if (prim.indices) {
						part.indices.resize(prim.indices->count);
						for (cgltf_size i = 0; i < prim.indices->count; ++i) part.indices[i] = static_cast<std::uint32_t>(cgltf_accessor_read_index(prim.indices, i));
					} else {
						part.indices.resize(n);
						for (cgltf_size i = 0; i < n; ++i) part.indices[i] = static_cast<std::uint32_t>(i);
					}
					if (prim.material && prim.material->has_pbr_metallic_roughness)
						part.texture = LoadTexture(prim.material->pbr_metallic_roughness.base_color_texture.texture, *model, imageIds);
					model->parts.push_back(std::move(part));
				}
			}
			return model;
		}

		// Matches the pose's bones to the model's joints by name (protocol/avatar-link.md section 6).
		void MapJoints()
		{
			std::unordered_map<std::string, int> byName;
			for (std::size_t i = 0; i < gPose.names.size(); ++i) byName[gPose.names[i]] = static_cast<int>(i);
			gJointToBone.assign(gModel->jointNames.size(), -1);
			int matched = 0;
			for (std::size_t j = 0; j < gModel->jointNames.size(); ++j) {
				if (auto it = byName.find(gModel->jointNames[j]); it != byName.end()) {
					gJointToBone[j] = it->second;
					++matched;
				}
			}
			gMappedVersion = gPose.skeletonVersion;
			SKSE::log::info("Shared avatar drawer: pose skeleton version {}, {} bones; {} of the model's {} joints matched",
				gPose.skeletonVersion, gPose.names.size(), matched, gJointToBone.size());
		}

		void Skin()
		{
			// Each joint's matrix: from the pose, or (joints the pose lacks) following its nearest parent joint with its rest
			// offset, so fingers move with the hand (protocol/avatar-link.md section 6). Parents first.
			std::vector<Mat> world(gModel->jointNames.size());
			for (const auto j : gModel->parentsFirst) {
				const int b = j < gJointToBone.size() ? gJointToBone[j] : -1;
				const int p = gModel->parent[j];
				if (b >= 0 && b < static_cast<int>(gPose.bones.size())) world[j] = FromBone(gPose.bones[b]);
				else if (p >= 0) world[j] = Multiply(world[p], gModel->restFromParent[j]);
				else world[j] = gModel->rest[j];
			}
			std::vector<Mat> skinning(world.size());
			for (std::size_t j = 0; j < skinning.size(); ++j) skinning[j] = Multiply(world[j], gModel->inverseBind[j]);
			std::vector<AvatarLink::Batch>  batches;
			std::vector<AvatarLink::Vertex> vertices;
			// Minecraft's red hurt flash (overlay flag 1), as the streamed triangles show it (AvatarExporter.java): green and
			// blue at 55 percent. Its white flash (flag 2) would glow, but this mesh is drawn at full light already.
			const bool hurt = (gPose.overlay & 1) != 0;
			for (const auto& part : gModel->parts) {
				const std::uint32_t first = static_cast<std::uint32_t>(vertices.size());
				for (const auto index : part.indices) {
					const float* p = &part.positions[index * 3];
					float        out[3]{};
					for (int k = 0; k < 4; ++k) {
						const float w = part.weights[index * 4 + k];
						const auto  j = part.joints[index * 4 + k];
						if (w <= 0.0f || j >= skinning.size()) continue;
						const Mat& m = skinning[j];
						for (int r = 0; r < 3; ++r) out[r] += w * (m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r]);
					}
					AvatarLink::Vertex v{};
					v.x = out[0], v.y = out[1], v.z = out[2];
					v.u = part.uvs[index * 2], v.v = part.uvs[index * 2 + 1];
					std::uint32_t c = index < part.colors.size() ? part.colors[index] : 0xFFFFFFFF;
					if (hurt) {
						const std::uint32_t g = ((c >> 8) & 0xFF) * 55 / 100, b = ((c >> 16) & 0xFF) * 55 / 100;
						c = (c & 0xFF0000FF) | (g << 8) | (b << 16);
					}
					v.color = c;
					v.light = 0x0F0F;  // full block and sky light (Skyrim's lighting comes later, as for streamed Steve)
					v.flags = kSolidFlags;
					vertices.push_back(v);
				}
				const std::uint32_t count = static_cast<std::uint32_t>(vertices.size()) - first;
				if (count) batches.push_back({ part.texture, first, count - count % 3, 0 });
			}
			// Self-check, once per loaded model: a standing Steve is about 1.9 blocks from feet to hat (protocol/avatar-link.md).
			static const Model* checked = nullptr;
			if (checked != gModel.get() && !vertices.empty()) {
				checked = gModel.get();
				float lo = vertices[0].y, hi = vertices[0].y;
				for (const auto& v : vertices) lo = (std::min)(lo, v.y), hi = (std::max)(hi, v.y);
				SKSE::log::info("Shared avatar drawer: check: first skinned mesh from {:.2f} to {:.2f} blocks high (standing Steve: about 0 to 1.9)", lo, hi);
			}
			std::lock_guard lock(gLock);
			gBatches.swap(batches);
			gVertices.swap(vertices);
		}
	}

	void Toggle()
	{
		gOn = !gOn;
		SKSE::log::info("Shared avatar drawer: {} (N key)", gOn ? "ON: Steve drawn from his appearance file and pose" : "off: streamed triangles");
	}

	bool Active()
	{
		std::lock_guard lock(gLock);
		return gOn && gModel && !gVertices.empty();
	}

	void Frame()
	{
		if (!gOn) return;
		if (!AvatarLink::ReadMcPose(gPose) || gPose.appearancePath.empty()) return;
		if (!gModel || gModel->path != gPose.appearancePath || gModel->revision != gPose.appearanceRevision) {
			if (gFailedPath == gPose.appearancePath) return;
			const auto start = std::chrono::steady_clock::now();
			auto       model = Load(gPose.appearancePath, gPose.appearanceRevision);
			if (!model) {
				gFailedPath = gPose.appearancePath;
				SKSE::log::error("Shared avatar drawer: could not load {}", gPose.appearancePath);
				return;
			}
			std::size_t verts = 0;
			for (const auto& p : model->parts) verts += p.indices.size();
			SKSE::log::info("Shared avatar drawer: loaded {} (revision {}) in {} ms: {} joints, {} parts, {} vertices, {} textures",
				gPose.appearancePath, gPose.appearanceRevision,
				std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(),
				model->jointNames.size(), model->parts.size(), verts, model->textures.size());
			std::lock_guard lock(gLock);
			gModel = std::move(model);
			gMappedVersion = 0;
		}
		if (gPose.skeletonVersion != gMappedVersion) MapJoints();
		if (gPose.frame == gLastFrame) return;
		gLastFrame = gPose.frame;
		Skin();
	}

	void WithMesh(const std::function<void(const std::vector<AvatarLink::Batch>&, const std::vector<AvatarLink::Vertex>&,
			const std::unordered_map<std::uint32_t, AvatarLink::Texture>&)>& a_use)
	{
		std::lock_guard lock(gLock);
		if (!gModel) return;
		a_use(gBatches, gVertices, gModel->textures);
	}
}
