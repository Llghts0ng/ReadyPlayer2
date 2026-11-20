// Step 5d-6a: see GlbWriter.h. Uses nlohmann-json (MIT) for the glTF JSON, DirectXTex (MIT) to decode DDS textures and
// stb_image_write (MIT or public domain) to write PNG. The glTF binary container (a 12-byte header, a JSON chunk and a
// binary chunk) is written here directly: it is a few lines, and the result is checked with a glTF validator
// (scripts\gltf-check.cmd) in scripts/glb-writer-check.

#include <Windows.h>

#include <DirectXTex.h>
#include <nlohmann/json.hpp>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>

#include "GlbWriter.h"

namespace Glb
{
	namespace
	{
		using json = nlohmann::json;

		constexpr int kFloat = 5126, kUShort = 5123, kUInt = 5125;
		constexpr int kArrayBuffer = 34962, kElementArrayBuffer = 34963;

		struct Builder
		{
			std::vector<std::uint8_t> bin;
			json                      views = json::array();
			json                      accessors = json::array();

			int View(const void* a_data, std::size_t a_bytes, int a_target)
			{
				while (bin.size() % 4) bin.push_back(0);
				json view = { { "buffer", 0 }, { "byteOffset", bin.size() }, { "byteLength", a_bytes } };
				if (a_target) view["target"] = a_target;
				const auto* p = static_cast<const std::uint8_t*>(a_data);
				bin.insert(bin.end(), p, p + a_bytes);
				views.push_back(view);
				return static_cast<int>(views.size() - 1);
			}

			template <class T>
			int Accessor(const std::vector<T>& a_data, int a_componentType, const char* a_type, int a_perElement, int a_target,
				bool a_minMax = false)
			{
				const int view = View(a_data.data(), a_data.size() * sizeof(T), a_target);
				json      acc = { { "bufferView", view }, { "componentType", a_componentType },
					     { "count", a_data.size() / a_perElement }, { "type", a_type } };
				if (a_minMax) {
					std::vector<double> lo(a_perElement, std::numeric_limits<double>::max());
					std::vector<double> hi(a_perElement, std::numeric_limits<double>::lowest());
					for (std::size_t i = 0; i < a_data.size(); ++i) {
						lo[i % a_perElement] = (std::min)(lo[i % a_perElement], double(a_data[i]));
						hi[i % a_perElement] = (std::max)(hi[i % a_perElement], double(a_data[i]));
					}
					acc["min"] = lo;
					acc["max"] = hi;
				}
				accessors.push_back(acc);
				return static_cast<int>(accessors.size() - 1);
			}
		};

		json Matrix(const float a_m[16])
		{
			json out = json::array();
			for (int i = 0; i < 16; ++i) out.push_back(a_m[i]);
			return out;
		}

		void AppendU32(std::vector<std::uint8_t>& a_out, std::uint32_t a_value)
		{
			for (int i = 0; i < 4; ++i) a_out.push_back(static_cast<std::uint8_t>(a_value >> (8 * i)));
		}
	}

	void CleanWeights(std::uint16_t a_joints[4], float a_weights[4])
	{
		for (int i = 0; i < 4; ++i) {
			if (!(a_weights[i] > 0.0f)) a_weights[i] = 0.0f;  // also NaN
			for (int k = 0; k < i; ++k) {
				if (a_weights[k] > 0.0f && a_weights[i] > 0.0f && a_joints[k] == a_joints[i]) {
					a_weights[k] += a_weights[i];
					a_weights[i] = 0.0f;
				}
			}
		}
		float sum = a_weights[0] + a_weights[1] + a_weights[2] + a_weights[3];
		if (sum <= 0.0f) {
			a_weights[0] = 1.0f;
			a_weights[1] = a_weights[2] = a_weights[3] = 0.0f;
			sum = 1.0f;
		}
		for (int i = 0; i < 4; ++i) {
			a_weights[i] /= sum;
			if (a_weights[i] == 0.0f) a_joints[i] = 0;
		}
	}

	bool Write(const Model& a_model, const std::filesystem::path& a_file, std::string& a_error)
	{
		if (a_model.joints.empty() || a_model.primitives.empty()) {
			a_error = "nothing to write (no joints or no meshes)";
			return false;
		}
		Builder b;
		json    gltf;
		gltf["asset"] = { { "version", "2.0" }, { "generator", "Ready Player-2 (Skyrim exporter)" },
			{ "extras", { { "rp2", { { "game", a_model.game }, { "skeleton", a_model.skeleton }, { "built_by", a_model.builtBy } } } } } };

		// Nodes: the joints first (same order as Model::joints), then one node holding the skinned mesh.
		json nodes = json::array();
		json sceneNodes = json::array();
		for (std::size_t j = 0; j < a_model.joints.size(); ++j) {
			const auto& joint = a_model.joints[j];
			json        node = { { "name", joint.name }, { "matrix", Matrix(joint.local) } };
			json        children = json::array();
			for (std::size_t c = 0; c < a_model.joints.size(); ++c) {
				if (a_model.joints[c].parent == static_cast<int>(j)) children.push_back(c);
			}
			if (!children.empty()) node["children"] = children;
			nodes.push_back(node);
			if (joint.parent < 0) sceneNodes.push_back(j);
		}

		std::vector<float> ibm;
		for (const auto& joint : a_model.joints) ibm.insert(ibm.end(), joint.inverseBind, joint.inverseBind + 16);
		json skinJoints = json::array();
		for (std::size_t j = 0; j < a_model.joints.size(); ++j) skinJoints.push_back(j);
		json skin = { { "joints", skinJoints }, { "inverseBindMatrices", b.Accessor(ibm, kFloat, "MAT4", 16, 0) } };
		if (sceneNodes.size() == 1) skin["skeleton"] = sceneNodes[0];

		json primitives = json::array();
		for (const auto& p : a_model.primitives) {
			const std::size_t n = p.positions.size() / 3;
			if (n == 0 || p.indices.empty() || p.normals.size() != n * 3 || p.uvs.size() != n * 2 || p.joints.size() != n * 4 ||
				p.weights.size() != n * 4 || (!p.colors.empty() && p.colors.size() != n * 4)) {
				a_error = "mesh \"" + p.name + "\" has arrays of different lengths";
				return false;
			}
			for (auto index : p.indices) {
				if (index >= n) {
					a_error = "mesh \"" + p.name + "\" has a triangle index past its vertices";
					return false;
				}
			}
			json attributes = {
				{ "POSITION", b.Accessor(p.positions, kFloat, "VEC3", 3, kArrayBuffer, true) },
				{ "NORMAL", b.Accessor(p.normals, kFloat, "VEC3", 3, kArrayBuffer) },
				{ "TEXCOORD_0", b.Accessor(p.uvs, kFloat, "VEC2", 2, kArrayBuffer) },
				{ "JOINTS_0", b.Accessor(p.joints, kUShort, "VEC4", 4, kArrayBuffer) },
				{ "WEIGHTS_0", b.Accessor(p.weights, kFloat, "VEC4", 4, kArrayBuffer) },
			};
			if (!p.colors.empty()) attributes["COLOR_0"] = b.Accessor(p.colors, kFloat, "VEC4", 4, kArrayBuffer);
			json primitive = { { "attributes", attributes }, { "indices", b.Accessor(p.indices, kUInt, "SCALAR", 1, kElementArrayBuffer) },
				{ "mode", 4 }, { "extras", { { "name", p.name } } } };
			if (p.material >= 0) primitive["material"] = p.material;
			primitives.push_back(primitive);
		}
		nodes.push_back({ { "name", "body" }, { "mesh", 0 }, { "skin", 0 } });
		sceneNodes.push_back(nodes.size() - 1);

		json images = json::array(), textures = json::array();
		for (const auto& png : a_model.images) {
			images.push_back({ { "bufferView", b.View(png.data(), png.size(), 0) }, { "mimeType", "image/png" } });
			textures.push_back({ { "source", textures.size() }, { "sampler", 0 } });
		}

		json materials = json::array();
		for (const auto& m : a_model.materials) {
			json pbr = { { "metallicFactor", 0.0 }, { "roughnessFactor", 1.0 } };
			if (m.image >= 0) pbr["baseColorTexture"] = { { "index", m.image } };
			json rp2 = { { "alpha", m.blend ? "blend" : m.cutout ? "cutout" : "opaque" }, { "double_sided", m.doubleSided } };
			json material = { { "name", m.name }, { "pbrMetallicRoughness", pbr }, { "doubleSided", m.doubleSided } };
			if (m.blend) {
				material["alphaMode"] = "BLEND";
			} else if (m.cutout) {
				material["alphaMode"] = "MASK";
				material["alphaCutoff"] = m.cutoff;
				rp2["cutoff"] = m.cutoff;
			}
			if (!m.tint.empty()) rp2["tint"] = m.tint;
			material["extras"] = { { "rp2", rp2 } };
			materials.push_back(material);
		}

		gltf["scene"] = 0;
		gltf["scenes"] = json::array({ { { "nodes", sceneNodes } } });
		gltf["nodes"] = nodes;
		gltf["skins"] = json::array({ skin });
		gltf["meshes"] = json::array({ { { "name", "body" }, { "primitives", primitives } } });
		if (!materials.empty()) gltf["materials"] = materials;
		if (!images.empty()) {
			gltf["images"] = images;
			gltf["textures"] = textures;
			gltf["samplers"] = json::array({ { { "magFilter", 9729 }, { "minFilter", 9987 }, { "wrapS", 10497 }, { "wrapT", 10497 } } });
		}
		while (b.bin.size() % 4) b.bin.push_back(0);
		gltf["accessors"] = b.accessors;
		gltf["bufferViews"] = b.views;
		gltf["buffers"] = json::array({ { { "byteLength", b.bin.size() } } });

		std::string text = gltf.dump();
		while (text.size() % 4) text.push_back(' ');

		std::vector<std::uint8_t> out;
		out.reserve(28 + text.size() + b.bin.size());
		AppendU32(out, 0x46546C67);  // "glTF"
		AppendU32(out, 2);
		AppendU32(out, static_cast<std::uint32_t>(12 + 8 + text.size() + 8 + b.bin.size()));
		AppendU32(out, static_cast<std::uint32_t>(text.size()));
		AppendU32(out, 0x4E4F534A);  // "JSON"
		out.insert(out.end(), text.begin(), text.end());
		AppendU32(out, static_cast<std::uint32_t>(b.bin.size()));
		AppendU32(out, 0x004E4942);  // "BIN"
		out.insert(out.end(), b.bin.begin(), b.bin.end());

		std::error_code ec;
		std::filesystem::create_directories(a_file.parent_path(), ec);
		auto temp = a_file;
		temp += ".part";
		{
			std::ofstream file(temp, std::ios::binary | std::ios::trunc);
			if (!file) {
				a_error = "cannot write " + temp.string();
				return false;
			}
			file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
			if (!file) {
				a_error = "writing " + temp.string() + " failed";
				return false;
			}
		}
		std::filesystem::rename(temp, a_file, ec);
		if (ec) {
			a_error = "cannot rename to " + a_file.string() + ": " + ec.message();
			return false;
		}
		return true;
	}

	bool DecodeDds(const std::vector<std::uint8_t>& a_dds, Rgba& a_out, std::string& a_error)
	{
		DirectX::TexMetadata  meta{};
		DirectX::ScratchImage loaded;
		HRESULT hr = DirectX::LoadFromDDSMemory(a_dds.data(), a_dds.size(), DirectX::DDS_FLAGS_NONE, &meta, loaded);
		if (FAILED(hr)) {
			a_error = "not a readable DDS file (error " + std::to_string(hr) + ")";
			return false;
		}
		const DirectX::Image* image = loaded.GetImage(0, 0, 0);
		if (!image) {
			a_error = "the DDS file has no picture";
			return false;
		}
		DirectX::ScratchImage decoded, converted;
		if (DirectX::IsCompressed(image->format)) {
			hr = DirectX::Decompress(*image, DXGI_FORMAT_R8G8B8A8_UNORM, decoded);
			if (FAILED(hr)) {
				a_error = "cannot decode the DDS format " + std::to_string(int(image->format)) + " (error " + std::to_string(hr) + ")";
				return false;
			}
			image = decoded.GetImage(0, 0, 0);
		}
		if (image->format != DXGI_FORMAT_R8G8B8A8_UNORM) {
			hr = DirectX::Convert(*image, DXGI_FORMAT_R8G8B8A8_UNORM, DirectX::TEX_FILTER_DEFAULT, DirectX::TEX_THRESHOLD_DEFAULT, converted);
			if (FAILED(hr)) {
				a_error = "cannot convert the DDS format " + std::to_string(int(image->format)) + " (error " + std::to_string(hr) + ")";
				return false;
			}
			image = converted.GetImage(0, 0, 0);
		}
		a_out.width = static_cast<std::uint32_t>(image->width);
		a_out.height = static_cast<std::uint32_t>(image->height);
		a_out.pixels.resize(std::size_t(a_out.width) * a_out.height * 4);
		for (std::uint32_t y = 0; y < a_out.height; ++y) {
			std::memcpy(a_out.pixels.data() + std::size_t(y) * a_out.width * 4, image->pixels + std::size_t(y) * image->rowPitch, std::size_t(a_out.width) * 4);
		}
		return true;
	}

	bool EncodePng(const Rgba& a_image, bool a_opaque, std::vector<std::uint8_t>& a_png, std::string& a_error)
	{
		std::vector<std::uint8_t> rgba = a_image.pixels;
		if (a_opaque) {
			for (std::size_t i = 3; i < rgba.size(); i += 4) rgba[i] = 255;
		}
		a_png.clear();
		auto sink = [](void* a_context, void* a_data, int a_size) {
			auto*       out = static_cast<std::vector<std::uint8_t>*>(a_context);
			const auto* p = static_cast<const std::uint8_t*>(a_data);
			out->insert(out->end(), p, p + a_size);
		};
		const int w = static_cast<int>(a_image.width), h = static_cast<int>(a_image.height);
		if (w <= 0 || h <= 0 || !stbi_write_png_to_func(sink, &a_png, w, h, 4, rgba.data(), w * 4)) {
			a_error = "PNG writing failed";
			return false;
		}
		return true;
	}

	namespace
	{
		std::uint8_t ToByte(float a_v) { return static_cast<std::uint8_t>(std::lround(std::clamp(a_v, 0.0f, 1.0f) * 255.0f)); }

		// The texel of a_image at the same place as pixel (x, y) of a picture a_w x a_h (nearest).
		const std::uint8_t* SampleAt(const Rgba& a_image, std::uint32_t a_x, std::uint32_t a_y, std::uint32_t a_w, std::uint32_t a_h)
		{
			const std::uint32_t sx = (std::min)(a_image.width - 1, std::uint32_t((std::uint64_t(a_x) * a_image.width) / a_w));
			const std::uint32_t sy = (std::min)(a_image.height - 1, std::uint32_t((std::uint64_t(a_y) * a_image.height) / a_h));
			return a_image.pixels.data() + (std::size_t(sy) * a_image.width + sx) * 4;
		}
	}

	void BakeSkinTint(Rgba& a_base, const float a_tint[3])
	{
		static constexpr float c[3] = { 1.01171875f, 0.99609375f, 1.01171875f };
		for (std::size_t i = 0; i + 3 < a_base.pixels.size(); i += 4) {
			for (int k = 0; k < 3; ++k) {
				const float b = a_base.pixels[i + k] / 255.0f;
				const float t = a_tint[k] * b * 2.0f;
				a_base.pixels[i + k] = ToByte(c[k] * (b * b + (t - t * b)));
			}
		}
	}

	void BakeFace(Rgba& a_base, const Rgba& a_tint, const Rgba* a_detail)
	{
		if (a_tint.pixels.empty() || a_base.width == 0) return;
		static constexpr float offset[3] = { 0.00392156886f, 0.0f, 0.00392156886f };
		for (std::uint32_t y = 0; y < a_base.height; ++y) {
			for (std::uint32_t x = 0; x < a_base.width; ++x) {
				std::uint8_t*       p = a_base.pixels.data() + (std::size_t(y) * a_base.width + x) * 4;
				const std::uint8_t* tint = SampleAt(a_tint, x, y, a_base.width, a_base.height);
				const std::uint8_t* detail = a_detail && !a_detail->pixels.empty() ? SampleAt(*a_detail, x, y, a_base.width, a_base.height) : nullptr;
				for (int k = 0; k < 3; ++k) {
					const float b = p[k] / 255.0f;
					const float t = tint[k] / 255.0f * b * 2.0f;
					const float d = detail ? 3.984375f * (offset[k] + detail[k] / 255.0f) : 1.0f;
					p[k] = ToByte((b * b + (t - t * b)) * d);
				}
			}
		}
	}

	bool DdsToPng(const std::vector<std::uint8_t>& a_dds, bool a_opaque, std::vector<std::uint8_t>& a_png,
		std::uint32_t& a_width, std::uint32_t& a_height, std::string& a_error)
	{
		Rgba image;
		if (!DecodeDds(a_dds, image, a_error) || !EncodePng(image, a_opaque, a_png, a_error)) return false;
		a_width = image.width;
		a_height = image.height;
		return true;
	}
}
