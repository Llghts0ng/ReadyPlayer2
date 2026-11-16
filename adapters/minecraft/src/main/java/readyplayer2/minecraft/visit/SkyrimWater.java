// Adapted from SkyCraft's world/SkyWater.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT
// License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.visit;

import net.minecraft.core.BlockPos;
import net.minecraft.world.level.BlockGetter;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.material.FluidState;
import net.minecraft.world.level.material.Fluids;
import readyplayer2.minecraft.background.BackgroundMode;

/**
 * Step 5e-4: Skyrim's lakes, rivers and sea as Minecraft water while Steve visits Skyrim. Skyrim sends the water surface
 * over the 16 x 16 block columns around him (adapters/skyrim/src/StevePuppet.cpp); wherever the away dimension has air
 * below that surface, entities treat it as water, so Steve swims, floats, sinks slowly, runs out of air and drowns as in
 * Minecraft water. Only entity physics sees it; no blocks change.
 *
 * <p>The client fills it (SteveVisit); it lives here, in the common code, because the built-in server of a single-player
 * game works out air and drowning for its own copy of Steve and reads the same map. A real server has no Skyrim link,
 * so there Steve swims (his client moves him) but does not drown yet.
 */
public final class SkyrimWater {
	private record Grid(int originX, int originZ, int size, float[] surface) {}

	private static volatile Grid grid;

	private SkyrimWater() {}

	/** The client's latest copy of Skyrim's grid (a new array each time; never changed afterwards). */
	public static void set(int originX, int originZ, int size, float[] surface) {
		grid = new Grid(originX, originZ, size, surface);
	}

	public static void clear() {
		grid = null;
	}

	public static boolean active() {
		return grid != null;
	}

	/** Skyrim's water only exists in the away dimension. */
	public static boolean appliesTo(BlockGetter level) {
		return grid != null && level instanceof Level l && l.dimension().equals(BackgroundMode.AWAY);
	}

	/** Minecraft y of Skyrim's water surface over this column, or NaN where there is none. */
	public static double surfaceAt(int x, int z) {
		Grid g = grid;
		if (g == null) return Double.NaN;
		int dx = x - g.originX(), dz = z - g.originZ();
		if (dx < 0 || dz < 0 || dx >= g.size() || dz >= g.size()) return Double.NaN;
		float s = g.surface()[dz * g.size() + dx];
		return s < -1.0e20F ? Double.NaN : s;
	}

	/** How much of this block (0..1) is under Skyrim's water; 0 above the surface. */
	public static float depthIn(BlockPos pos) {
		double s = surfaceAt(pos.getX(), pos.getZ());
		if (Double.isNaN(s)) return 0.0F;
		double h = s - pos.getY();
		return h < 0.02 ? 0.0F : (float) Math.min(1.0, h);
	}

	/** True if Skyrim's water reaches up into this box of block cells (inclusive). */
	public static boolean anyIn(Level level, int x0, int y0, int z0, int x1, int y1, int z1) {
		if (!appliesTo(level)) return false;
		for (int x = x0; x <= x1; x++) {
			for (int z = z0; z <= z1; z++) {
				double s = surfaceAt(x, z);
				if (!Double.isNaN(s) && s > y0) return true;
			}
		}
		return false;
	}

	/** Skyrim's water in an otherwise empty (air) cell, as a Minecraft water source; null if none. */
	public static FluidState fluidAt(BlockGetter level, BlockPos pos) {
		if (!appliesTo(level) || depthIn(pos) <= 0.0F || !level.getBlockState(pos).isAir()) return null;
		return Fluids.WATER.getSource(false);
	}

	/** The exact water height in a cell only Skyrim fills (so floating matches its surface); -1 otherwise. */
	public static float substitutedHeight(BlockGetter level, BlockPos pos) {
		if (!appliesTo(level)) return -1.0F;
		float depth = depthIn(pos);
		if (depth <= 0.0F || !level.getFluidState(pos).isEmpty() || !level.getBlockState(pos).isAir()) return -1.0F;
		return depth;
	}
}
