#pragma once

// Step 5d-6a: Skyrim's live exporter (protocol/avatar-link.md section 2): writes the player's own character, exactly as
// Skyrim shows it (race, sculpted face, hair, worn armour, weapons), as an appearance file. See DragonbornExporter.cpp.
namespace DragonbornExporter
{
	// Main thread, every frame the pose is sent: a_root is the player's third-person 3D, a_bones the pose stream's bones
	// (the file's joints are the same nodes, so Minecraft matches them by name). Checks the look twice a second and
	// starts a new file when it has changed and held still.
	void Frame(RE::NiAVObject* a_root, const std::vector<RE::NiAVObject*>& a_bones);

	// The newest finished file: its revision (0: none yet) and full path, sent with each pose.
	void Newest(std::uint32_t& a_revision, std::string& a_path);
}
