#pragma once

// Step 5d-6a: writes an appearance file (glTF 2.0 binary, protocol/avatar-link.md section 4) from plain data, and turns
// Skyrim's DDS textures into PNG. Nothing here knows about Skyrim's objects, so it is checked offline
// (scripts/glb-writer-check). The Skyrim side that fills the data is DragonbornExporter.cpp.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Glb
{
	struct Joint
	{
		std::string name;
		int         parent = -1;       // index into Model::joints, or -1
		float       local[16]{};       // rest pose relative to the parent joint (model space without one), column-major
		float       inverseBind[16]{};  // inverse of the rest pose in model space, column-major
	};

	struct Material
	{
		std::string name;
		int         image = -1;  // index into Model::images, or -1 (white)
		bool        cutout = false;
		float       cutoff = 0.5f;
		bool        blend = false;
		bool        doubleSided = false;
		std::string tint;  // "", "skin" or "hair" (shared material flags, section 7)
	};

	struct Primitive
	{
		std::string                name;
		int                        material = -1;
		std::vector<float>         positions;  // 3 per vertex, model space, glTF axes, metres
		std::vector<float>         normals;    // 3 per vertex
		std::vector<float>         uvs;        // 2 per vertex
		std::vector<std::uint16_t> joints;     // 4 per vertex, indices into Model::joints
		std::vector<float>         weights;    // 4 per vertex, summing to 1
		std::vector<float>         colors;     // 4 per vertex (RGBA, 0 to 1), or empty
		std::vector<std::uint32_t> indices;    // 3 per triangle
	};

	struct Model
	{
		std::vector<Joint>                     joints;
		std::vector<std::vector<std::uint8_t>> images;  // PNG files
		std::vector<Material>                  materials;
		std::vector<Primitive>                 primitives;
		std::string                            game = "skyrim";
		std::string                            skeleton;
		std::string                            builtBy = "exporter";
	};

	// Writes a_model to a_file (through a temporary file, so a reader never sees half a file). Fills a_error on failure.
	bool Write(const Model& a_model, const std::filesystem::path& a_file, std::string& a_error);

	// Decodes a DDS file (any format DirectXTex reads, including BC1 to BC7) and writes its largest picture as PNG.
	// a_opaque: alpha set to 255 (Skyrim keeps other data in the alpha of textures that are not alpha tested).
	bool DdsToPng(const std::vector<std::uint8_t>& a_dds, bool a_opaque, std::vector<std::uint8_t>& a_png,
		std::uint32_t& a_width, std::uint32_t& a_height, std::string& a_error);

	// Step 5d-6b: a decoded picture (RGBA, 8 bits each, rows top to bottom).
	struct Rgba
	{
		std::uint32_t             width = 0, height = 0;
		std::vector<std::uint8_t> pixels;
	};
	bool DecodeDds(const std::vector<std::uint8_t>& a_dds, Rgba& a_out, std::string& a_error);
	bool EncodePng(const Rgba& a_image, bool a_opaque, std::vector<std::uint8_t>& a_png, std::string& a_error);

	// Skyrim's skin colouring, baked into the texture because other games cannot run Skyrim's shaders. Formulas as in
	// Skyrim's lighting shader (read in Community Shaders' Lighting.hlsl, which reproduces it; formulas only, no code taken):
	// skin tint (FACEGEN_RGB_TINT): c x (base^2 + 2 tint base (1 - base)), c = (1.01171875, 0.99609375, 1.01171875);
	// face (FACEGEN): (base^2 + 2 tintTexel base (1 - base)) x 3.984375 x (detailTexel + (1/255, 0, 1/255)).
	// Colours 0 to 1, in Skyrim's own (gamma) space; the tint and detail pictures are sampled at the same place (any size).
	void BakeSkinTint(Rgba& a_base, const float a_tint[3]);
	void BakeFace(Rgba& a_base, const Rgba& a_tint, const Rgba* a_detail);

	// Normalises weights to sum 1, merges repeated joints and gives empty slots joint 0 (what glTF validators expect).
	void CleanWeights(std::uint16_t a_joints[4], float a_weights[4]);
}
