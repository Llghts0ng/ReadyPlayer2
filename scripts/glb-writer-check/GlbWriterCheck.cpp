// Offline check of the Skyrim plugin's appearance-file writer (adapters/skyrim/src/GlbWriter.cpp, step 5d-6a), with no
// game: builds a two-bone box with a BC1 (DDS) texture, as Skyrim's exporter would hand it over, decodes the texture
// and writes a .glb. scripts\glb-writer-check.cmd then validates and draws it with scripts\gltf-check.cmd.
#include <Windows.h>

#include <DirectXTex.h>

#include <cstdio>
#include <cstring>

#include "../../adapters/skyrim/src/GlbWriter.h"

static void Identity(float* a_m)
{
	std::memset(a_m, 0, 16 * sizeof(float));
	a_m[0] = a_m[5] = a_m[10] = a_m[15] = 1.0f;
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		std::puts("usage: GlbWriterCheck <out.glb>");
		return 2;
	}
	// A 64 x 64 checker texture, compressed to BC1 and saved as DDS in memory (as Skyrim's files are).
	DirectX::ScratchImage source, compressed;
	source.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, 64, 64, 1, 1);
	const DirectX::Image* img = source.GetImage(0, 0, 0);
	for (int y = 0; y < 64; ++y) {
		for (int x = 0; x < 64; ++x) {
			std::uint8_t* p = img->pixels + y * img->rowPitch + x * 4;
			const bool    on = ((x / 8) + (y / 8)) % 2;
			p[0] = on ? 220 : 40, p[1] = on ? 120 : 40, p[2] = on ? 40 : 200, p[3] = 17;  // alpha 17: must become 255
		}
	}
	if (FAILED(DirectX::Compress(*img, DXGI_FORMAT_BC1_UNORM, DirectX::TEX_COMPRESS_DEFAULT, 0.5f, compressed))) return 3;
	DirectX::Blob blob;
	if (FAILED(DirectX::SaveToDDSMemory(compressed.GetImages(), compressed.GetImageCount(), compressed.GetMetadata(), DirectX::DDS_FLAGS_NONE, blob))) return 3;
	std::vector<std::uint8_t> dds(static_cast<const std::uint8_t*>(blob.GetBufferPointer()),
		static_cast<const std::uint8_t*>(blob.GetBufferPointer()) + blob.GetBufferSize());

	Glb::Model model;
	model.skeleton = "check";
	std::vector<std::uint8_t> png;
	std::uint32_t             w = 0, h = 0;
	std::string               error;
	if (!Glb::DdsToPng(dds, true, png, w, h, error)) {
		std::printf("FAIL: DDS to PNG: %s\n", error.c_str());
		return 1;
	}
	std::printf("DDS (%zu bytes, BC1) to PNG: %u x %u, %zu bytes\n", dds.size(), w, h, png.size());
	model.images.push_back(png);

	// Step 5d-6b: Skyrim's skin tint. Mid-grey skin with a mid-grey tint stays mid-grey (the neutral case); a warm tint
	// makes it warmer (more red than blue).
	{
		Glb::Rgba grey{ 1, 1, { 128, 128, 128, 255 } };
		const float neutral[3] = { 0.5f, 0.5f, 0.5f };
		Glb::BakeSkinTint(grey, neutral);
		Glb::Rgba warm{ 1, 1, { 128, 128, 128, 255 } };
		const float tan[3] = { 0.8f, 0.6f, 0.45f };
		Glb::BakeSkinTint(warm, tan);
		std::printf("Skin tint: grey with neutral tint -> %d %d %d (expected about 129 128 129); with a warm tint -> %d %d %d (red above blue)\n",
			grey.pixels[0], grey.pixels[1], grey.pixels[2], warm.pixels[0], warm.pixels[1], warm.pixels[2]);
		if (std::abs(grey.pixels[1] - 128) > 2 || warm.pixels[0] <= warm.pixels[2]) {
			std::puts("FAIL: skin tint");
			return 1;
		}
	}
	model.materials.push_back({ "box", 0, false, 0.5f, false, false, "" });

	// Joints: "Root" at the feet, "Top" 1 m up (its child). Bind pose = rest pose.
	Glb::Joint root, top;
	root.name = "Root";
	Identity(root.local);
	Identity(root.inverseBind);
	top.name = "Top";
	top.parent = 0;
	Identity(top.local);
	top.local[13] = 1.0f;
	Identity(top.inverseBind);
	top.inverseBind[13] = -1.0f;
	model.joints = { root, top };

	// A box 0.5 wide and 2 tall: the bottom 4 corners on Root, the top 4 on Top, the middle shared.
	Glb::Primitive box;
	box.name = "box";
	const float xs[2] = { -0.25f, 0.25f }, ys[3] = { 0.0f, 1.0f, 2.0f }, zs[2] = { -0.25f, 0.25f };
	for (int yi = 0; yi < 3; ++yi) {
		for (int zi = 0; zi < 2; ++zi) {
			for (int xi = 0; xi < 2; ++xi) {
				box.positions.insert(box.positions.end(), { xs[xi], ys[yi], zs[zi] });
				const float nx = xs[xi] * 4, nz = zs[zi] * 4, len = std::sqrt(nx * nx + nz * nz);
				box.normals.insert(box.normals.end(), { nx / len, 0.0f, nz / len });
				box.uvs.insert(box.uvs.end(), { float(xi + zi) / 2, float(yi) / 2 });
				std::uint16_t j[4] = { 0, 1, 1, 0 };  // a repeated joint, merged by CleanWeights
				float         wt[4] = { yi == 0 ? 2.0f : yi == 1 ? 1.0f : 0.0f, yi == 0 ? 0.0f : yi == 1 ? 0.5f : 1.0f, yi == 1 ? 0.5f : 0.0f, 0.0f };
				Glb::CleanWeights(j, wt);
				box.joints.insert(box.joints.end(), j, j + 4);
				box.weights.insert(box.weights.end(), wt, wt + 4);
			}
		}
	}
	auto v = [](int yi, int zi, int xi) { return std::uint32_t(yi * 4 + zi * 2 + xi); };
	for (int yi = 0; yi < 2; ++yi) {
		const std::uint32_t ring[4] = { v(yi, 0, 0), v(yi, 0, 1), v(yi, 1, 1), v(yi, 1, 0) };
		const std::uint32_t up[4] = { v(yi + 1, 0, 0), v(yi + 1, 0, 1), v(yi + 1, 1, 1), v(yi + 1, 1, 0) };
		for (int s = 0; s < 4; ++s) {
			const int n = (s + 1) % 4;
			box.indices.insert(box.indices.end(), { ring[s], up[n], ring[n], ring[s], up[s], up[n] });
		}
	}
	model.primitives.push_back(box);

	if (!Glb::Write(model, argv[1], error)) {
		std::printf("FAIL: write: %s\n", error.c_str());
		return 1;
	}
	std::printf("OK: wrote %s\n", argv[1]);
	return 0;
}
