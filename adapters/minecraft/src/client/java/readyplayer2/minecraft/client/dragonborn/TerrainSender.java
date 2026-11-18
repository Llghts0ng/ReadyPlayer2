package readyplayer2.minecraft.client.dragonborn;

import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.shapes.VoxelShape;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.List;

import static readyplayer2.minecraft.client.avatar.AvatarProto.*;

/**
 * Step 5d-7a (docs/research/minecraft-terrain-in-skyrim.md; plan confirmed by the owner, November 18, 2026): Minecraft's
 * terrain for the Dragonborn, whom Skyrim moves by its own rules. When Skyrim asks (its terrain request number changes),
 * sends the chunk sections around our player (the owner's idea: Minecraft's own chunks): his section column and the 8
 * around it, from one section below his feet to two above. Each block's real collision boxes come from Minecraft
 * ({@code BlockState.getCollisionShape}): slabs, stairs and fences keep their shapes, flowers and grass have none. Full
 * blocks are merged into large boxes (greedy box merging: a flat field becomes one box), so Skyrim places few objects.
 */
public final class TerrainSender {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/Terrain");
	private static int lastRequest;

	private TerrainSender() {}

	/** Client thread, end of every tick. */
	public static void endTick(Minecraft client) {
		int request = AvatarLink.terrainRequest();
		if (request == 0 || request == lastRequest) return;
		LocalPlayer player = client.player;
		ClientLevel level = client.level;
		if (player == null || level == null) return;
		lastRequest = request;
		send(request, level, player);
	}

	private static void send(int request, ClientLevel level, LocalPlayer player) {
		long started = System.nanoTime();
		checkFullBlocks = 0;
		checkMergedVolume = 0;
		BlockPos feet = player.blockPosition();
		int sx = feet.getX() >> 4, sy = feet.getY() >> 4, sz = feet.getZ() >> 4;
		ByteBuffer start = ByteBuffer.allocate(48).order(ByteOrder.LITTLE_ENDIAN);
		start.putInt(request).putInt(sx * 16).putInt(sy * 16).putInt(sz * 16);
		start.putDouble(player.getX()).putDouble(player.getY()).putDouble(player.getZ()).putFloat(player.getYRot()).putInt(0).flip();
		if (!AvatarLink.writeRender(REN_TERRAIN_START, start, null)) {
			LOG.warn("Terrain: could not send to Skyrim (link full or closed)");
			return;
		}
		int sections = 0, boxes = 0, maxBoxes = 0;
		for (int cy = sy - 1; cy <= sy + 2; cy++) {
			if (cy < level.getMinSectionY() || cy > level.getMaxSectionY()) continue;
			for (int cz = sz - 1; cz <= sz + 1; cz++)
				for (int cx = sx - 1; cx <= sx + 1; cx++) {
					if (!level.hasChunk(cx, cz)) continue;
					List<short[]> list = sectionBoxes(level, cx, cy, cz);
					ByteBuffer msg = ByteBuffer.allocate(16 + 12 * list.size()).order(ByteOrder.LITTLE_ENDIAN);
					msg.putInt(cx).putInt(cy).putInt(cz).putInt(list.size());
					for (short[] b : list)
						for (short v : b) msg.putShort(v);
					msg.flip();
					if (!AvatarLink.writeRender(REN_TERRAIN_SECTION, msg, null)) {
						LOG.warn("Terrain: section ({}, {}, {}) could not be sent", cx, cy, cz);
						continue;
					}
					sections++;
					boxes += list.size();
					maxBoxes = Math.max(maxBoxes, list.size());
				}
		}
		ByteBuffer end = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN);
		end.putInt(request).putInt(sections).flip();
		AvatarLink.writeRender(REN_TERRAIN_END, end, null);
		LOG.info("Terrain: sent {} sections around ({}, {}, {}) as {} boxes (at most {} in one section) in {} ms (merge differences {}, expected 0)", sections,
			feet.getX(), feet.getY(), feet.getZ(), boxes, maxBoxes, (System.nanoTime() - started) / 1_000_000, checkFullBlocks - checkMergedVolume);
	}

	/** One section's collision as boxes in sixteenths of a block, relative to its lowest corner. Public for tests. */
	public static List<short[]> sectionBoxes(ClientLevel level, int cx, int cy, int cz) {
		List<short[]> out = new ArrayList<>();
		boolean[] full = new boolean[16 * 16 * 16];
		BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
		int bx = cx * 16, by = cy * 16, bz = cz * 16;
		for (int y = 0; y < 16; y++)
			for (int z = 0; z < 16; z++)
				for (int x = 0; x < 16; x++) {
					pos.set(bx + x, by + y, bz + z);
					BlockState state = level.getBlockState(pos);
					if (state.isAir()) continue;
					VoxelShape shape = state.getCollisionShape(level, pos);
					if (shape.isEmpty()) continue;
					if (Block.isShapeFullBlock(shape)) {
						full[index(x, y, z)] = true;
						continue;
					}
					for (AABB box : shape.toAabbs()) {
						out.add(new short[] { s16(x + box.minX), s16(y + box.minY), s16(z + box.minZ), s16(x + box.maxX), s16(y + box.maxY), s16(z + box.maxZ) });
					}
				}
		int partial = out.size();
		int fullBlocks = 0;
		for (boolean f : full)
			if (f) fullBlocks++;
		mergeFull(full, out);
		int merged = 0;
		for (int i = partial; i < out.size(); i++) {
			short[] b = out.get(i);
			merged += (b[3] - b[0]) / 16 * ((b[4] - b[1]) / 16) * ((b[5] - b[2]) / 16);
		}
		checkFullBlocks += fullBlocks;
		checkMergedVolume += merged;
		return out;
	}

	private static long checkFullBlocks, checkMergedVolume;

	/**
	 * Game test (check-all.ps1): the sections a request would send around {@code at}, with a merge check (the merged boxes
	 * must hold exactly the full blocks) and whether the game test's slab (3 west, 3 north) and fence (3 west, 3 south)
	 * kept their shapes (a box half a block high, and one 1.5 blocks high).
	 */
	public static String testCheck(ClientLevel level, BlockPos at) {
		checkFullBlocks = 0;
		checkMergedVolume = 0;
		int sx = at.getX() >> 4, sy = at.getY() >> 4, sz = at.getZ() >> 4, sections = 0, boxes = 0;
		boolean slab = false, fence = false;
		for (int cy = sy - 1; cy <= sy + 2; cy++)
			for (int cz = sz - 1; cz <= sz + 1; cz++)
				for (int cx = sx - 1; cx <= sx + 1; cx++) {
					if (cy < level.getMinSectionY() || cy > level.getMaxSectionY() || !level.hasChunk(cx, cz)) continue;
					List<short[]> list = sectionBoxes(level, cx, cy, cz);
					sections++;
					boxes += list.size();
					for (short[] b : list) {
						int x = cx * 16 + Math.floorDiv(b[0], 16), y = cy * 16 + Math.floorDiv(b[1], 16), z = cz * 16 + Math.floorDiv(b[2], 16);
						if (x == at.getX() - 3 && y == at.getY() && z == at.getZ() - 3 && b[1] % 16 == 0 && b[4] - b[1] == 8) slab = true;
						if (x == at.getX() - 3 && y == at.getY() && z == at.getZ() + 3 && b[4] - b[1] == 24) fence = true;
					}
				}
		return String.format("%d sections, %d boxes; full blocks %d, in merged boxes %d (merge differences %d); slab box %s; fence box %s", sections, boxes,
			checkFullBlocks, checkMergedVolume, checkFullBlocks - checkMergedVolume, slab ? "found" : "MISSING", fence ? "found" : "MISSING");
	}

	/** Greedy box merging of full blocks: grow along x, then z, then y, while every block inside is full. */
	static void mergeFull(boolean[] full, List<short[]> out) {
		for (int y = 0; y < 16; y++)
			for (int z = 0; z < 16; z++)
				for (int x = 0; x < 16; x++) {
					if (!full[index(x, y, z)]) continue;
					int x1 = x + 1;
					while (x1 < 16 && full[index(x1, y, z)]) x1++;
					int z1 = z + 1;
					while (z1 < 16 && rowFull(full, x, x1, y, z1)) z1++;
					int y1 = y + 1;
					while (y1 < 16 && layerFull(full, x, x1, y1, z, z1)) y1++;
					for (int yy = y; yy < y1; yy++)
						for (int zz = z; zz < z1; zz++)
							for (int xx = x; xx < x1; xx++) full[index(xx, yy, zz)] = false;
					out.add(new short[] { (short) (x * 16), (short) (y * 16), (short) (z * 16), (short) (x1 * 16), (short) (y1 * 16), (short) (z1 * 16) });
				}
	}

	private static boolean rowFull(boolean[] full, int x0, int x1, int y, int z) {
		for (int x = x0; x < x1; x++)
			if (!full[index(x, y, z)]) return false;
		return true;
	}

	private static boolean layerFull(boolean[] full, int x0, int x1, int y, int z0, int z1) {
		for (int z = z0; z < z1; z++)
			if (!rowFull(full, x0, x1, y, z)) return false;
		return true;
	}

	private static int index(int x, int y, int z) {
		return (y * 16 + z) * 16 + x;
	}

	private static short s16(double blocks) {
		return (short) Math.round(blocks * 16.0);
	}
}
