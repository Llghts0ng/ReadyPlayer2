#pragma once

#include <functional>

// Skyrim's end of the avatar link (step 5b; master design 4.4 item 1a). See AvatarLink.cpp.
namespace AvatarLink
{
	// SkyCraft's layout (MIT; third_party/skycraft.md): a batch is one texture's run of triangles.
	struct Batch
	{
		std::uint32_t texture;  // 0: Minecraft's block/item atlas (not sent yet), else a Texture id
		std::uint32_t first;    // first vertex
		std::uint32_t count;    // vertices, a multiple of 3
		std::uint32_t flags;    // bit 0: translucent
	};
	struct Vertex
	{
		float         x, y, z;  // Minecraft blocks relative to Steve's feet, Minecraft axes (Y up), facing +Z
		float         u, v;
		std::uint32_t color;  // RGBA8
		std::uint32_t light;  // Minecraft block light (low byte) and sky light (next byte), 0-15
		std::uint32_t flags;  // bit 0: cutout (alpha test)
	};
	static_assert(sizeof(Vertex) == 32);
	struct Texture
	{
		std::uint32_t             width = 0, height = 0;
		std::uint32_t             version = 0;  // changes whenever new pixels arrive for this id
		std::vector<std::uint8_t> rgba;
	};

	void Start();  // after game data loads: creates the shared memory Minecraft opens
	void Frame();  // once per frame: heartbeat, then read everything Minecraft sent
	void SetWanted(bool a_want);  // tells Minecraft whether to capture Steve (only while Skyrim shows him)
	// How Skyrim moves him and where its camera looks (headings in degrees clockwise from +Y; pitch positive down):
	// Minecraft animates his walk, crouch, head and body turn from it by its own rules (5c).
	enum MotionFlags : std::uint32_t { kSneaking = 1, kAttacking = 2, kSwimming = 4, kFirstPerson = 8 };
	void SetMotion(float a_speed, std::uint32_t a_flags, float a_lookYaw, float a_lookPitch, float a_moveYaw);
	// His body heading as Minecraft's rules turn it; false while Minecraft is not animating him from Skyrim.
	bool MinecraftBodyYaw(float& a_out);
	void CountAttack();                        // a swing started in Skyrim: Minecraft swings once
	void ChooseHotbarSlot(std::uint32_t a_slot);  // a hotbar key (0-8) pressed in Skyrim

	// Steve's first-person hand this frame (Minecraft view space), under the link's lock.
	void WithHand(const std::function<void(const std::vector<Batch>&, const std::vector<Vertex>&,
			const std::unordered_map<std::uint32_t, Texture>&)>& a_use);

	// Steve's latest frame, under the link's lock. Textures only ever grow (ids are not reused).
	void WithAvatar(const std::function<void(const std::vector<Batch>&, const std::vector<Vertex>&,
			const std::unordered_map<std::uint32_t, Texture>&)>& a_use);
}
