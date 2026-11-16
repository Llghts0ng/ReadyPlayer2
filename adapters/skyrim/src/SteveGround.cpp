// Step 5e-3, Steve's footsteps in Skyrim. Adapted from SkyCraft's skse/src/Dig.cpp (MaterialFor, LandMaterialAt,
// ModelPath, Contains) (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License; see
// third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
//
// Minecraft picks a footstep sound from the block under the player's feet; in Skyrim there is no Minecraft block there,
// only Skyrim's ground. So Skyrim says what it is: the material its own character physics uses for the Dragonborn's
// footsteps (bhkCharacterController::surfaceMaterial, about the hidden body that follows Steve), or failing that the land
// texture painted there, turned into the Minecraft block kind SkyCraft digs it into (grass, dirt, stone, snow, planks...).

#include "SteveGround.h"

namespace SteveGround
{
	namespace
	{
		bool StartsWith(const char* a_s, const char* a_prefix) { return _strnicmp(a_s, a_prefix, std::strlen(a_prefix)) == 0; }

		const char* ModelPath(RE::TESForm* a_base)
		{
			auto*       model = a_base ? a_base->As<RE::TESModel>() : nullptr;
			const char* path = model ? model->GetModel() : nullptr;
			if (!path) return "";
			if (StartsWith(path, "meshes\\") || StartsWith(path, "meshes/")) path += 7;
			return path;
		}

		bool Contains(const char* a_path, const char* a_part)
		{
			const std::size_t n = std::strlen(a_part);
			for (const char* p = a_path; *p; ++p) {
				if (_strnicmp(p, a_part, n) == 0) return true;
			}
			return false;
		}

		RE::MATERIAL_ID LandMaterialAt(float a_x, float a_y)
		{
			auto* tes = RE::TES::GetSingleton();
			auto* grid = tes ? tes->gridCells : nullptr;
			if (!grid || tes->interiorCell) return RE::MATERIAL_ID::kNone;
			constexpr float    kCell = 4096.0f, kQuad = 2048.0f, kSpacing = 128.0f;
			const int          cx = int(std::floor(a_x / kCell)), cy = int(std::floor(a_y / kCell));
			RE::TESObjectCELL* cell = nullptr;
			for (std::uint32_t i = 0; i < grid->length * grid->length && !cell; ++i) {
				auto* c = grid->cells[i];
				auto* ext = c ? c->GetCoordinates() : nullptr;
				if (ext && ext->cellX == cx && ext->cellY == cy) cell = c;
			}
			auto* land = cell ? cell->GetRuntimeData().cellLand : nullptr;
			auto* loaded = land ? land->loadedData : nullptr;
			if (!loaded) return RE::MATERIAL_ID::kNone;
			const float lx = a_x - cx * kCell, ly = a_y - cy * kCell;
			const int   quad = (lx >= kQuad ? 1 : 0) + (ly >= kQuad ? 2 : 0);
			const int   col = std::clamp(int(std::lround((lx - (quad & 1) * kQuad) / kSpacing)), 0, 16);
			const int   row = std::clamp(int(std::lround((ly - (quad >> 1) * kQuad) / kSpacing)), 0, 16);
			const int   vertex = row * 17 + col;
			// The layer painted most strongly over the quad's base texture there.
			RE::TESLandTexture* texture = loaded->defQuadTextures[quad];
			int                 best = 40;
			for (int layer = 0; layer < 6; ++layer) {
				const int weight = std::uint8_t(loaded->percents[quad][vertex][layer]);
				if (loaded->quadTextures[quad][layer] && weight > best) {
					best = weight;
					texture = loaded->quadTextures[quad][layer];
				}
			}
			if (!texture) return RE::MATERIAL_ID::kDirt;  // no texture of its own: Skyrim's default land texture (dirt)
			return texture->materialType ? texture->materialType->materialID : RE::MATERIAL_ID::kNone;
		}

		Material MaterialFor(RE::MATERIAL_ID a_material, RE::TESObjectREFR* a_ref)
		{
			using M = RE::MATERIAL_ID;
			const char* path = a_ref ? ModelPath(a_ref->GetBaseObject()) : "";
			const bool  treeish = Contains(path, "trees\\") || Contains(path, "trees/");
			auto        log = [&] {
				if (Contains(path, "aspen") || Contains(path, "birch")) return kBirchLog;
				if (Contains(path, "pine") || Contains(path, "snow") || Contains(path, "reach")) return kSpruceLog;
				return kOakLog;
			};
			switch (a_material) {
			case M::kGrass: return kGrass;
			case M::kDirt: return kDirt;
			case M::kMud: return kMud;
			case M::kSand: return kSand;
			case M::kGravel: return kGravel;
			case M::kSnow:
			case M::kSnowStairs: return kSnow;
			case M::kIce:
			case M::kIceForm: return kIce;
			case M::kStone:
			case M::kStoneHeavy:
			case M::kStoneStairs:
			case M::kStoneAsStairs:
			case M::kBoulderSmall:
			case M::kBoulderMedium:
			case M::kBoulderLarge:
			case M::kCeramicMedium: return kStone;
			case M::kStoneBroken:
			case M::kStoneStairsBroken: return kCobble;
			case M::kWood:
			case M::kWoodHeavy:
			case M::kWoodLight:
			case M::kWoodStairs:
			case M::kWoodAsStairs:
			case M::kBarrel:
			case M::kBasket:
			case M::kCarriageWheel: return treeish ? log() : kPlanks;
			case M::kMetalLight:
			case M::kMetalSolid:
			case M::kMetalHeavy:
			case M::kChainMetal:
			case M::kChain:
			case M::kPotsPans:
			case M::kSkinMetalLarge:
			case M::kSkinMetalSmall: return kMetal;
			case M::kGlass:
			case M::kGlassStairs:
			case M::kBottle:
			case M::kBottleSmall: return kGlass;
			case M::kOrganic:
			case M::kOrganicLarge: return treeish ? log() : kOrganic;
			case M::kCloth:
			case M::kCarpet: return kCloth;
			case M::kBone:
			case M::kBoneActor:
			case M::kDraugrSkeleton:
			case M::kSkinSkeleton: return kBone;
			case M::kWeb: return kWeb;
			case M::kAsh: return kAsh;
			case M::kNone: return kNone;
			default: return treeish ? log() : kStone;
			}
		}
	}

	Material Under(RE::PlayerCharacter* a_player)
	{
		auto*           controller = a_player->GetCharController();
		RE::MATERIAL_ID id = controller ? controller->surfaceMaterial : RE::MATERIAL_ID::kNone;
		const bool      fromController = id != RE::MATERIAL_ID::kNone;
		if (!fromController) {
			const auto pos = a_player->GetPosition();
			id = LandMaterialAt(pos.x, pos.y);
		}
		RE::TESObjectREFR* ref = nullptr;
		if (controller && controller->supportBody) {
			if (auto* collidable = controller->supportBody->GetCollidable()) ref = RE::TESHavokUtilities::FindCollidableRef(*collidable);
		}
		const auto material = MaterialFor(id, ref);
		static std::uint32_t lastId = 0xFFFFFFFF;
		if (static_cast<std::uint32_t>(id) != lastId) {
			lastId = static_cast<std::uint32_t>(id);
			SKSE::log::info("Steve ground: Skyrim material {:08X} ({}) -> Minecraft kind {}", lastId, fromController ? "Skyrim's footsteps" : "land texture",
				static_cast<std::uint32_t>(material));
		}
		return material;
	}
}
