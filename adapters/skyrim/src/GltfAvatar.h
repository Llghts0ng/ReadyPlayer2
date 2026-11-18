#pragma once

#include <functional>

#include "AvatarLink.h"

// Step 5d-5: Skyrim's drawer for the shared avatar method (protocol/avatar-link.md). See GltfAvatar.cpp.
namespace GltfAvatar
{
	// Once per frame while Steve is shown: reads the pose, (re)loads the appearance file when it changes, skins the mesh.
	void Frame();
	// The newest skinned mesh (Minecraft blocks, facing +Z, feet at 0), in AvatarRender.cpp's batches and vertices.
	void WithMesh(const std::function<void(const std::vector<AvatarLink::Batch>&, const std::vector<AvatarLink::Vertex>&,
			const std::unordered_map<std::uint32_t, AvatarLink::Texture>&)>& a_use);
}
