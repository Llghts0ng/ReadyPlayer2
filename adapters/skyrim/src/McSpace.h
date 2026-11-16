#pragma once

// Skyrim space <-> Minecraft space (step 5e-4). SkyCraft's mapping (MIT; third_party/skycraft.md): 1 Minecraft block is
// 70 Skyrim units (Steve is 1.8 blocks tall, a Skyrim character about 128 units). Skyrim is Z up with +Y north;
// Minecraft is Y up with -Z north.
namespace McSpace
{
	constexpr double kUnitsPerBlock = 70.0;

	struct Vec
	{
		double x, y, z;
	};

	inline Vec SkyToMc(const RE::NiPoint3& a_p)
	{
		return { a_p.x / kUnitsPerBlock, a_p.z / kUnitsPerBlock, -a_p.y / kUnitsPerBlock };
	}

	inline RE::NiPoint3 McToSky(double a_x, double a_y, double a_z)
	{
		return { float(a_x * kUnitsPerBlock), float(-a_z * kUnitsPerBlock), float(a_y * kUnitsPerBlock) };
	}

	// Skyrim heading (radians, 0 north, clockwise) <-> Minecraft yaw (degrees, 0 south).
	inline float HeadingToMcYaw(float a_heading) { return a_heading * 57.2957795f + 180.0f; }
}
