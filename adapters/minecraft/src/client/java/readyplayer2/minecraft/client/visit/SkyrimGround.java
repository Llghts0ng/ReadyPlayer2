// The block table is SkyCraft's world/SkyDig.materialState (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026
// chasmlol, MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.visit;

import net.minecraft.world.item.DyeColor;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import org.jspecify.annotations.Nullable;

/**
 * Step 5e-3, Steve's footsteps in Skyrim: Minecraft picks a footstep (and landing) sound from the block under the
 * player, but in Skyrim there is only air there. Skyrim says what Steve stands on (adapters/skyrim/src/SteveGround.cpp);
 * this turns it into the Minecraft block SkyCraft digs that ground into, and EntityStepSoundMixin uses it where Minecraft
 * found air. Only for sounds: no block is placed.
 */
public final class SkyrimGround {
	private static volatile int material;  // SteveGround::Material; 0 when unknown or Steve is not visiting

	private SkyrimGround() {}

	public static void set(int skyrimMaterial) {
		material = skyrimMaterial;
	}

	/** The block whose footsteps Steve should make, or null (nothing known). */
	public static @Nullable BlockState underSteve() {
		return switch (material) {
			case 0 -> null;
			case 1 -> Blocks.GRASS_BLOCK.defaultBlockState();
			case 2 -> Blocks.DIRT.defaultBlockState();
			case 4 -> Blocks.COBBLESTONE.defaultBlockState();
			case 5 -> Blocks.SNOW_BLOCK.defaultBlockState();
			case 6 -> Blocks.PACKED_ICE.defaultBlockState();
			case 7 -> Blocks.SAND.defaultBlockState();
			case 8 -> Blocks.GRAVEL.defaultBlockState();
			case 9 -> Blocks.MUD.defaultBlockState();
			case 10 -> Blocks.OAK_LOG.defaultBlockState();
			case 11 -> Blocks.SPRUCE_LOG.defaultBlockState();
			case 12 -> Blocks.BIRCH_LOG.defaultBlockState();
			case 13 -> Blocks.SPRUCE_PLANKS.defaultBlockState();
			case 14 -> Blocks.COPPER_BLOCK.waxed().unaffected().defaultBlockState();
			case 15 -> Blocks.GLASS.defaultBlockState();
			case 16 -> Blocks.MOSS_BLOCK.defaultBlockState();
			case 17 -> Blocks.WOOL.pick(DyeColor.BROWN).defaultBlockState();
			case 18 -> Blocks.BONE_BLOCK.defaultBlockState();
			case 19 -> Blocks.COBWEB.defaultBlockState();
			case 20 -> Blocks.CONCRETE_POWDER.pick(DyeColor.LIGHT_GRAY).defaultBlockState();
			default -> Blocks.STONE.defaultBlockState();  // 3 (stone) and anything newer
		};
	}
}
