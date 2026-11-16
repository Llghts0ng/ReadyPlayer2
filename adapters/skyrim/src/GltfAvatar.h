#pragma once

#include <functional>

#include "AvatarLink.h"

// Step 5d-5: Skyrim's drawer for the shared avatar method (protocol/avatar-link.md). See GltfAvatar.cpp.
namespace GltfAvatar
{
	void Frame();      // once per frame: reads the pose, (re)loads the appearance file when it changes, skins the mesh
	void Toggle();     // TEMPORARY test switch (N key in AvatarRender.cpp): new method on or off
	bool Active();     // switched on, and a mesh is ready
	// The newest skinned mesh, in the same form as Steve's streamed triangles (Minecraft blocks, facing +Z, feet at 0).
	void WithMesh(const std::function<void(const std::vector<AvatarLink::Batch>&, const std::vector<AvatarLink::Vertex>&,
			const std::unordered_map<std::uint32_t, AvatarLink::Texture>&)>& a_use);
}
