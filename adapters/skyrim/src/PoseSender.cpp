// Step 5d-3: Skyrim's pose sender, the first one of the shared method (protocol/avatar-link.md, master design 4.4
// item 1b). While Minecraft draws the Dragonborn (it sets the link's wantPose), every frame:
//  - walks the player's third-person skeleton (every named node under the actor's 3D root, the same tree step 5a read);
//  - turns each node's world transform into the character's model space (relative to the 3D root, which stands where
//    the character stands and faces where it faces), then into glTF axes and metres: Skyrim (x, y, z) -> (-x, z, y) / 70;
//  - writes translation, rotation (quaternion) and scale per bone into the link's pose slot, with the bone names
//    whenever the list changes (a new skeleton version).
// Minecraft matches the names to the joints of the .glb the importer built (same names: Skyrim's own) and poses the body.
// Nothing here knows about Minecraft: any drawer that reads the shared pose format can use it.

#include "PoseSender.h"
#include "AvatarLink.h"
#include "DragonbornExporter.h"

namespace PoseSender
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr float kUnitsPerMetre = 70.0f;
		// Skyrim to glTF: component i of the glTF vector is kSign[i] * the Skyrim component kPerm[i].
		constexpr int   kPerm[3] = { 0, 2, 1 };
		constexpr float kSign[3] = { -1.0f, 1.0f, 1.0f };

		std::atomic_bool         gSending{ false };
		std::vector<std::string> gNames, gScratchNames;
		std::vector<AvatarLink::PoseBone> gBones;
		std::uint32_t            gVersion = 0;
		std::uint32_t            gFrame = 0;
		Clock::time_point        gReportStart = Clock::now();
		int                      gSent = 0;
		double                   gMicros = 0.0;

		void Collect(RE::NiAVObject* a_obj, std::vector<RE::NiAVObject*>& a_out)
		{
			auto* node = a_obj ? a_obj->AsNode() : nullptr;
			if (!node || a_out.size() >= AvatarLink::kMaxPoseBones) return;
			const char* name = node->name.c_str();
			if (name && name[0]) a_out.push_back(node);
			for (auto& child : node->GetChildren()) {
				if (child) Collect(child.get(), a_out);
			}
		}

		AvatarLink::PoseBone ToShared(const RE::NiTransform& a_root, const RE::NiTransform& a_bone)
		{
			// Model space: root^-1 * bone (Skyrim's transforms: rotate, then scale, then translate; column vectors).
			const auto  toRoot = a_root.rotate.Transpose();
			const float rootScale = a_root.scale != 0.0f ? a_root.scale : 1.0f;
			const auto  rot = toRoot * a_bone.rotate;
			const auto  pos = (toRoot * (a_bone.translate - a_root.translate)) / rootScale;

			AvatarLink::PoseBone out{};
			out.tx = kSign[0] * pos[kPerm[0]] / kUnitsPerMetre;
			out.ty = kSign[1] * pos[kPerm[1]] / kUnitsPerMetre;
			out.tz = kSign[2] * pos[kPerm[2]] / kUnitsPerMetre;
			out.scale = a_bone.scale / rootScale;

			// The same rotation in glTF axes: m[i][j] = sign[i] * sign[j] * rot[perm[i]][perm[j]].
			float m[3][3];
			for (int i = 0; i < 3; ++i) {
				for (int j = 0; j < 3; ++j) m[i][j] = kSign[i] * kSign[j] * rot.entry[kPerm[i]][kPerm[j]];
			}
			// Rotation matrix to quaternion (Shepperd's method).
			float       qx, qy, qz, qw;
			const float trace = m[0][0] + m[1][1] + m[2][2];
			if (trace > 0.0f) {
				const float s = std::sqrt(trace + 1.0f) * 2.0f;
				qw = 0.25f * s;
				qx = (m[2][1] - m[1][2]) / s;
				qy = (m[0][2] - m[2][0]) / s;
				qz = (m[1][0] - m[0][1]) / s;
			} else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
				const float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
				qw = (m[2][1] - m[1][2]) / s;
				qx = 0.25f * s;
				qy = (m[0][1] + m[1][0]) / s;
				qz = (m[0][2] + m[2][0]) / s;
			} else if (m[1][1] > m[2][2]) {
				const float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
				qw = (m[0][2] - m[2][0]) / s;
				qx = (m[0][1] + m[1][0]) / s;
				qy = 0.25f * s;
				qz = (m[1][2] + m[2][1]) / s;
			} else {
				const float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
				qw = (m[1][0] - m[0][1]) / s;
				qx = (m[0][2] + m[2][0]) / s;
				qy = (m[1][2] + m[2][1]) / s;
				qz = 0.25f * s;
			}
			const float len = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
			if (len > 1e-6f) {
				qx /= len; qy /= len; qz /= len; qw /= len;
			} else {
				qx = qy = qz = 0.0f; qw = 1.0f;
			}
			out.qx = qx; out.qy = qy; out.qz = qz; out.qw = qw;
			return out;
		}
	}

	bool WantsFullRate() { return gSending.load(std::memory_order_relaxed); }

	void Frame()
	{
		const bool want = AvatarLink::PoseWanted();
		if (want != gSending.load(std::memory_order_relaxed)) {
			gSending = want;
			SKSE::log::info("Pose sender: Minecraft {} the Dragonborn's pose", want ? "wants" : "no longer wants");
		}
		if (!want) return;
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* root = player ? player->Get3D(false) : nullptr;  // the third-person body, also in first person
		if (!root) return;

		const auto start = Clock::now();
		std::vector<RE::NiAVObject*> nodes;
		nodes.reserve(128);
		Collect(root, nodes);

		gScratchNames.clear();
		for (auto* n : nodes) gScratchNames.emplace_back(n->name.c_str());
		const bool newSkeleton = gScratchNames != gNames;
		if (newSkeleton) {
			gNames.swap(gScratchNames);
			++gVersion;
			SKSE::log::info("Pose sender: skeleton version {}, {} bones (root \"{}\")", gVersion, gNames.size(), root->name.c_str());
			if (gVersion <= 3) {  // which bones the live skeleton has (owner's test: no fingers or toes arrived)
				std::string list;
				for (const auto& n : gNames) list += (list.empty() ? "" : " | ") + n;
				SKSE::log::info("Pose sender: bones: {}", list);
			}
		}

		gBones.resize(nodes.size());
		for (std::size_t i = 0; i < nodes.size(); ++i) gBones[i] = ToShared(root->world, nodes[i]->world);
		const double time = std::chrono::duration<double>(start.time_since_epoch()).count();
		DragonbornExporter::Frame(root, nodes);  // step 5d-6a: his real look, when it changes
		std::uint32_t revision = 0;
		std::string   path;
		DragonbornExporter::Newest(revision, path);
		AvatarLink::WritePose(gVersion, newSkeleton ? &gNames : nullptr, gBones.data(), static_cast<std::uint32_t>(gBones.size()), ++gFrame, time,
			revision, path);

		gMicros += std::chrono::duration<double, std::micro>(Clock::now() - start).count();
		++gSent;
		if (Clock::now() - gReportStart >= std::chrono::seconds(10)) {
			SKSE::log::info("Pose sender: {} poses in 10 s, {} bones, {:.1f} microseconds each", gSent, gNames.size(),
				gSent ? gMicros / gSent : 0.0);
			gSent = 0;
			gMicros = 0.0;
			gReportStart = Clock::now();
		}
	}
}
