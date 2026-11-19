package readyplayer2.minecraft.client.dragonborn;

import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.status.ChunkStatus;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.shapes.VoxelShape;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;
import readyplayer2.minecraft.client.avatar.AvatarLink;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Set;

import static readyplayer2.minecraft.client.avatar.AvatarProto.*;

/**
 * Step 5d-7 (docs/research/minecraft-terrain-in-skyrim.md; plan confirmed by the owner, November 18, 2026): Minecraft's
 * terrain for the Dragonborn, whom Skyrim moves by its own rules. When Skyrim asks (its terrain request number changes),
 * sends the chunk sections around our player (the owner's idea: Minecraft's own chunks): his section column and the 8
 * around it, from two sections below his feet to two above. Each block's real collision boxes come from Minecraft
 * ({@code BlockState.getCollisionShape}): slabs, stairs and fences keep their shapes, flowers and grass have none. Full
 * blocks are merged into large boxes (greedy box merging: a flat field becomes one box), so Skyrim places few objects.
 * <p>
 * Step 5d-7c (keeping up): after the answer, while he is there, sections that come into range as he walks are sent, sections
 * left far behind are dropped ({@code REN_TERRAIN_DROP}), and a section is sent again when one of its blocks changes
 * ({@code ClientLevel.sendBlockUpdated}) or its chunk arrives from the server ({@code onChunkLoaded}); see
 * {@code TerrainChangeMixin}. Nothing is rescanned unless it changed (one section takes about half a millisecond).
 */
public final class TerrainSender {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/Terrain");
	/** Sections sent around his: 1 to each side, 2 below and 2 above his feet's section. */
	private static final int RANGE_XZ = 1, BELOW = 2, ABOVE = 2;
	/** Dropped only once a section is one more section away than that, so walking along a border does not resend it. */
	private static final int KEEP_EXTRA = 1;
	/** At most this many sections built and sent in one tick (a ring of new ones is 15). */
	private static final int MAX_PER_TICK = 16;
	/** Streaming stops if Skyrim's visit has not started this long after the request (J cancelled, or Skyrim gone). */
	private static final long START_TIMEOUT_MS = 15_000;

	private static int lastRequest;
	private static boolean streaming, visitSeen;
	private static long requestTime;
	/** Sections Skyrim holds now, with a hash of the boxes it was sent (a change that keeps the shapes is not resent). */
	private static final Map<Long, Integer> sent = new HashMap<>();
	/** Sections whose blocks changed since they were sent (or whose chunk was not loaded yet). */
	private static final Set<Long> dirty = new HashSet<>();
	// For the log, every 5 seconds while streaming.
	private static int newSent, resent, unchanged, dropped;
	private static long lastReport;

	private TerrainSender() {}

	/** Client thread, end of every tick. */
	public static void endTick(Minecraft client) {
		LocalPlayer player = client.player;
		ClientLevel level = client.level;
		int request = AvatarLink.terrainRequest();
		if (request != 0 && request != lastRequest && player != null && level != null) {
			lastRequest = request;
			answer(request, level, player);
			return;
		}
		if (streaming) keepUp(level, player);
	}

	/** {@code TerrainChangeMixin}: a block changed in our level (by us, the server, or a chunk packet). */
	public static void blockChanged(BlockPos pos) {
		if (streaming) dirty.add(key(pos.getX() >> 4, pos.getY() >> 4, pos.getZ() >> 4));
	}

	/** {@code TerrainChangeMixin}: a whole chunk arrived (or was replaced) from the server. */
	public static void chunkLoaded(int cx, int cz) {
		if (!streaming) return;
		for (long k : sent.keySet())
			if (keyX(k) == cx && keyZ(k) == cz) dirty.add(k);
	}

	private static void answer(int request, ClientLevel level, LocalPlayer player) {
		long started = System.nanoTime();
		checkFullBlocks = 0;
		checkMergedVolume = 0;
		sent.clear();
		dirty.clear();
		BlockPos feet = player.blockPosition();
		int sx = feet.getX() >> 4, sy = feet.getY() >> 4, sz = feet.getZ() >> 4;
		ByteBuffer start = ByteBuffer.allocate(48).order(ByteOrder.LITTLE_ENDIAN);
		// The anchor's height is the bottom of the world, not his section (owner's test of plugin 0.34: whenever his feet went
		// below the anchor, Skyrim threw him back to its space's centre, as if he had fallen out of the world, and he ended up
		// inside the ground). So every block is above Skyrim's height 0.
		start.putInt(request).putInt(sx * 16).putInt(level.getMinSectionY() * 16).putInt(sz * 16);
		start.putDouble(player.getX()).putDouble(player.getY()).putDouble(player.getZ()).putFloat(player.getYRot()).putInt(0).flip();
		if (!AvatarLink.writeRender(REN_TERRAIN_START, start, null)) {
			LOG.warn("Terrain: could not send to Skyrim (link full or closed)");
			streaming = false;
			return;
		}
		int sections = 0, boxes = 0, maxBoxes = 0;
		for (int cy = sy - BELOW; cy <= sy + ABOVE; cy++)
			for (int cz = sz - RANGE_XZ; cz <= sz + RANGE_XZ; cz++)
				for (int cx = sx - RANGE_XZ; cx <= sx + RANGE_XZ; cx++) {
					if (cy < level.getMinSectionY() || cy > level.getMaxSectionY()) continue;
					long k = key(cx, cy, cz);
					if (!loaded(level, cx, cz)) {
						dirty.add(k);  // sent by keepUp once its chunk is here
						continue;
					}
					List<short[]> list = sectionBoxes(level, cx, cy, cz);
					if (!sendSection(cx, cy, cz, list)) {
						dirty.add(k);
						continue;
					}
					sent.put(k, hash(list));
					sections++;
					boxes += list.size();
					maxBoxes = Math.max(maxBoxes, list.size());
				}
		ByteBuffer end = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN);
		end.putInt(request).putInt(sections).flip();
		AvatarLink.writeRender(REN_TERRAIN_END, end, null);
		streaming = true;
		visitSeen = false;
		requestTime = System.currentTimeMillis();
		lastReport = requestTime;
		newSent = resent = unchanged = dropped = 0;
		LOG.info("Terrain: sent {} sections around ({}, {}, {}) as {} boxes (at most {} in one section) in {} ms (merge differences {}, expected 0); now keeping up as he walks",
			sections, feet.getX(), feet.getY(), feet.getZ(), boxes, maxBoxes, (System.nanoTime() - started) / 1_000_000, checkFullBlocks - checkMergedVolume);
	}

	/** Step 5d-7c: new sections in range, far ones dropped, changed ones resent. */
	private static void keepUp(ClientLevel level, LocalPlayer player) {
		AvatarLink.DragonVisit v = AvatarLink.readDragonVisit();
		boolean active = v != null && v.active();
		if (active) visitSeen = true;
		if (level == null || player == null || (visitSeen && !active) || (!visitSeen && System.currentTimeMillis() - requestTime > START_TIMEOUT_MS)) {
			LOG.info("Terrain: stopped keeping up ({})", level == null || player == null ? "no world" : visitSeen ? "the Dragonborn left" : "his visit never started");
			streaming = false;
			sent.clear();
			dirty.clear();
			return;
		}
		// Where he is now: Skyrim's latest place for him (our player follows it once a tick).
		int bx = (int) Math.floor(active ? v.x() : player.getX()), by = (int) Math.floor(active ? v.y() : player.getY()), bz = (int) Math.floor(active ? v.z() : player.getZ());
		int sx = bx >> 4, sy = by >> 4, sz = bz >> 4;
		int budget = MAX_PER_TICK;

		// Far behind: drop.
		for (Iterator<Map.Entry<Long, Integer>> it = sent.entrySet().iterator(); it.hasNext();) {
			long k = it.next().getKey();
			int dx = keyX(k) - sx, dy = keyY(k) - sy, dz = keyZ(k) - sz;
			if (Math.abs(dx) <= RANGE_XZ + KEEP_EXTRA && Math.abs(dz) <= RANGE_XZ + KEEP_EXTRA && dy >= -BELOW - KEEP_EXTRA && dy <= ABOVE + KEEP_EXTRA) continue;
			ByteBuffer drop = ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN);
			drop.putInt(keyX(k)).putInt(keyY(k)).putInt(keyZ(k)).flip();
			if (!AvatarLink.writeRender(REN_TERRAIN_DROP, drop, null)) break;  // link full: next tick
			it.remove();
			dirty.remove(k);
			dropped++;
		}
		dirty.removeIf(k -> !sent.containsKey(k) && !wanted(k, sx, sy, sz));

		// Nearest first: his own section and those around it, then the changed ones.
		for (int ring = 0; ring <= Math.max(RANGE_XZ, Math.max(BELOW, ABOVE)) && budget > 0; ring++)
			for (int cy = sy - Math.min(ring, BELOW); cy <= sy + Math.min(ring, ABOVE) && budget > 0; cy++)
				for (int cz = sz - Math.min(ring, RANGE_XZ); cz <= sz + Math.min(ring, RANGE_XZ) && budget > 0; cz++)
					for (int cx = sx - Math.min(ring, RANGE_XZ); cx <= sx + Math.min(ring, RANGE_XZ) && budget > 0; cx++) {
						long k = key(cx, cy, cz);
						if (sent.containsKey(k) || cy < level.getMinSectionY() || cy > level.getMaxSectionY() || !loaded(level, cx, cz)) continue;
						List<short[]> list = sectionBoxes(level, cx, cy, cz);
						budget--;
						if (!sendSection(cx, cy, cz, list)) {
							budget = 0;
							break;
						}
						sent.put(k, hash(list));
						dirty.remove(k);
						newSent++;
					}
		for (Iterator<Long> it = dirty.iterator(); it.hasNext() && budget > 0;) {
			long k = it.next();
			Integer had = sent.get(k);
			if (had == null) continue;  // not sent yet: the loop above sends it when its chunk is loaded
			int cx = keyX(k), cy = keyY(k), cz = keyZ(k);
			if (!loaded(level, cx, cz)) continue;
			List<short[]> list = sectionBoxes(level, cx, cy, cz);
			budget--;
			int h = hash(list);
			if (h == had) {
				unchanged++;
				it.remove();
				continue;
			}
			if (!sendSection(cx, cy, cz, list)) break;
			sent.put(k, h);
			it.remove();
			resent++;
		}

		long now = System.currentTimeMillis();
		if (now - lastReport >= 5000) {
			lastReport = now;
			int waiting = 0;
			for (int cy = sy - BELOW; cy <= sy + ABOVE; cy++)
				for (int cz = sz - RANGE_XZ; cz <= sz + RANGE_XZ; cz++)
					for (int cx = sx - RANGE_XZ; cx <= sx + RANGE_XZ; cx++)
						if (cy >= level.getMinSectionY() && cy <= level.getMaxSectionY() && !sent.containsKey(key(cx, cy, cz))) waiting++;
			LOG.info("Terrain, last 5 s: {} new sections sent, {} changed sections resent ({} block changes kept the same shapes), {} dropped; Skyrim holds {} sections; he is in section ({}, {}, {}) (his own {}); {} sections in range not sent yet (chunk not loaded)",
				newSent, resent, unchanged, dropped, sent.size(), sx, sy, sz, sent.containsKey(key(sx, sy, sz)) ? "sent" : "NOT SENT", waiting);
			newSent = resent = unchanged = dropped = 0;
		}
	}

	private static boolean wanted(long k, int sx, int sy, int sz) {
		int dx = keyX(k) - sx, dy = keyY(k) - sy, dz = keyZ(k) - sz;
		return Math.abs(dx) <= RANGE_XZ && Math.abs(dz) <= RANGE_XZ && dy >= -BELOW && dy <= ABOVE;
	}

	/** {@code ClientLevel.hasChunk} is always true; the chunk cache knows whether the server has sent this column. */
	private static boolean loaded(ClientLevel level, int cx, int cz) {
		return level.getChunkSource().getChunk(cx, cz, ChunkStatus.FULL, false) != null;
	}

	private static boolean sendSection(int cx, int cy, int cz, List<short[]> list) {
		ByteBuffer msg = ByteBuffer.allocate(16 + 12 * list.size()).order(ByteOrder.LITTLE_ENDIAN);
		msg.putInt(cx).putInt(cy).putInt(cz).putInt(list.size());
		for (short[] b : list)
			for (short s : b) msg.putShort(s);
		msg.flip();
		if (AvatarLink.writeRender(REN_TERRAIN_SECTION, msg, null)) return true;
		LOG.warn("Terrain: section ({}, {}, {}) could not be sent (link full); tried again next tick", cx, cy, cz);
		return false;
	}

	private static int hash(List<short[]> list) {
		int h = list.size();
		for (short[] b : list) h = h * 31 + Arrays.hashCode(b);
		return h;
	}

	// Section key: 22 bits x, 20 bits y, 22 bits z (signed), like Minecraft's SectionPos.asLong.
	private static long key(int x, int y, int z) {
		return ((long) (x & 0x3FFFFF) << 42) | ((long) (z & 0x3FFFFF) << 20) | (y & 0xFFFFF);
	}

	private static int keyX(long k) {
		return (int) (k << 0 >> 42);
	}

	private static int keyY(long k) {
		return (int) (k << 44 >> 44);
	}

	private static int keyZ(long k) {
		return (int) (k << 22 >> 42);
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
	 * kept their shapes (a box half a block high, and one 1.5 blocks high). Also checks the section keys round-trip.
	 */
	public static String testCheck(ClientLevel level, BlockPos at) {
		checkFullBlocks = 0;
		checkMergedVolume = 0;
		int sx = at.getX() >> 4, sy = at.getY() >> 4, sz = at.getZ() >> 4, sections = 0, boxes = 0;
		boolean slab = false, fence = false;
		for (int cy = sy - BELOW; cy <= sy + ABOVE; cy++)
			for (int cz = sz - RANGE_XZ; cz <= sz + RANGE_XZ; cz++)
				for (int cx = sx - RANGE_XZ; cx <= sx + RANGE_XZ; cx++) {
					if (cy < level.getMinSectionY() || cy > level.getMaxSectionY() || !loaded(level, cx, cz)) continue;
					List<short[]> list = sectionBoxes(level, cx, cy, cz);
					sections++;
					boxes += list.size();
					for (short[] b : list) {
						int x = cx * 16 + Math.floorDiv(b[0], 16), y = cy * 16 + Math.floorDiv(b[1], 16), z = cz * 16 + Math.floorDiv(b[2], 16);
						if (x == at.getX() - 3 && y == at.getY() && z == at.getZ() - 3 && b[1] % 16 == 0 && b[4] - b[1] == 8) slab = true;
						if (x == at.getX() - 3 && y == at.getY() && z == at.getZ() + 3 && b[4] - b[1] == 24) fence = true;
					}
				}
		boolean keys = true;
		for (int[] t : new int[][] { { 0, 0, 0 }, { -1, -4, -1 }, { 123456, 19, -654321 }, { -2097152, -524288, 2097151 } }) {
			long k = key(t[0], t[1], t[2]);
			if (keyX(k) != t[0] || keyY(k) != t[1] || keyZ(k) != t[2]) keys = false;
		}
		return String.format("%d sections, %d boxes; full blocks %d, in merged boxes %d (merge differences %d); slab box %s; fence box %s; section keys %s", sections,
			boxes, checkFullBlocks, checkMergedVolume, checkFullBlocks - checkMergedVolume, slab ? "found" : "MISSING", fence ? "found" : "MISSING", keys ? "ok" : "WRONG");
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
