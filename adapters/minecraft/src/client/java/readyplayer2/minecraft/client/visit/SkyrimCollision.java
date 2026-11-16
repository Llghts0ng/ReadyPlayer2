// Adapted from SkyCraft's world/SkyCollision.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later: only Skyrim's exact
// triangles are kept (what Steve collides with); SkyCraft's 1/8-block voxels for other entities and digging are not
// sent yet (step 5e-5 and later).
package readyplayer2.minecraft.client.visit;

import static java.lang.foreign.ValueLayout.*;
import static readyplayer2.minecraft.client.avatar.AvatarProto.*;

import java.lang.foreign.MemorySegment;
import java.util.List;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import net.minecraft.core.BlockPos;
import net.minecraft.world.phys.AABB;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.avatar.AvatarLink;

/**
 * Step 5e-4: Skyrim's world geometry around Steve, as Minecraft sees it. Skyrim streams its collision as triangles in
 * regions of 8x8x8 blocks (adapters/skyrim/src/SkyrimCollision.cpp); Minecraft's own movement then collides with them
 * (SkyrimCollider, EntityCollideMixin).
 */
public final class SkyrimCollision {
	/** Skyrim streams regions as cubes of this many blocks. Must match the Skyrim side. */
	public static final int REGION_SIZE = 8;
	private static final long REGION_HEADER_BYTES = 32, TRI_BYTES = 40;

	private static final ConcurrentHashMap<Long, SkyTri[]> TRIS = new ConcurrentHashMap<>();
	private static final Set<Long> KNOWN_REGIONS = ConcurrentHashMap.newKeySet();
	private static volatile int epoch = -1;
	private static Thread consumer;

	private SkyrimCollision() {}

	/** Adds every Skyrim triangle whose bounds overlap the box. */
	public static void trianglesNear(AABB box, List<SkyTri> out) {
		if (TRIS.isEmpty()) return;
		int rx0 = Math.floorDiv((int) Math.floor(box.minX), REGION_SIZE), rx1 = Math.floorDiv((int) Math.floor(box.maxX), REGION_SIZE);
		int ry0 = Math.floorDiv((int) Math.floor(box.minY), REGION_SIZE), ry1 = Math.floorDiv((int) Math.floor(box.maxY), REGION_SIZE);
		int rz0 = Math.floorDiv((int) Math.floor(box.minZ), REGION_SIZE), rz1 = Math.floorDiv((int) Math.floor(box.maxZ), REGION_SIZE);
		for (int rx = rx0; rx <= rx1; rx++) {
			for (int ry = ry0; ry <= ry1; ry++) {
				for (int rz = rz0; rz <= rz1; rz++) {
					SkyTri[] tris = TRIS.get(BlockPos.asLong(rx, ry, rz));
					if (tris == null) continue;
					for (SkyTri t : tris) {
						if (t.maxX >= box.minX && t.minX <= box.maxX && t.maxY >= box.minY && t.minY <= box.maxY && t.maxZ >= box.minZ && t.minZ <= box.maxZ) {
							out.add(t);
						}
					}
				}
			}
		}
	}

	/** True once Skyrim has sent the region holding this block (even if it was empty). */
	public static boolean isKnown(int x, int y, int z) {
		return KNOWN_REGIONS.contains(BlockPos.asLong(Math.floorDiv(x, REGION_SIZE), Math.floorDiv(y, REGION_SIZE), Math.floorDiv(z, REGION_SIZE)));
	}

	/** True if any Skyrim geometry lies within {@code depth} blocks below the feet at (x, y, z). */
	public static boolean hasGroundBelow(double x, double y, double z, int depth) {
		List<SkyTri> tris = new java.util.ArrayList<>();
		trianglesNear(new AABB(x - 1.5, y - depth, z - 1.5, x + 1.5, y + 1.0, z + 1.5), tris);
		return !tris.isEmpty();
	}

	/** Skyrim has described its world around Steve. */
	public static boolean active() {
		return !KNOWN_REGIONS.isEmpty();
	}

	public static int triangleCount() {
		int n = 0;
		for (SkyTri[] t : TRIS.values()) n += t.length;
		return n;
	}

	/** Starts reading the collision ring (once; a daemon thread, idle when Skyrim sends nothing). */
	public static synchronized void startConsumer() {
		if (consumer != null) return;
		consumer = new Thread(SkyrimCollision::consumeLoop, "Ready Player-2 Skyrim collision");
		consumer.setDaemon(true);
		consumer.start();
	}

	private static void consumeLoop() {
		while (true) {
			try {
				if (!drainOnce()) Thread.sleep(2);
			} catch (InterruptedException e) {
				return;
			} catch (Throwable t) {
				ReadyPlayer2.LOGGER.error("Skyrim collision: reading failed", t);
				try {
					Thread.sleep(500);
				} catch (InterruptedException e) {
					return;
				}
			}
		}
	}

	private static boolean drainOnce() {
		MemorySegment s = AvatarLink.segment();
		if (s == null) return false;
		long head = AvatarLink.collisionHead();
		long tail = AvatarLink.collisionTail();
		if (tail >= head) return false;
		long data = OFF_COLLISION_RING + CR_DATA;
		while (tail < head) {
			long pos = tail % CR_DATA_BYTES;
			int type = s.get(JAVA_INT, data + pos);
			int payloadBytes = s.get(JAVA_INT, data + pos + 4);
			if (type == COL_PAD) {
				tail += CR_DATA_BYTES - pos;
				continue;
			}
			long payload = data + pos + 8;
			switch (type) {
				case COL_CLEAR -> clear(s.get(JAVA_INT, payload));
				case COL_TRIS -> readTris(s, payload);
				default -> ReadyPlayer2.LOGGER.warn("Skyrim collision: unknown message {}", type);
			}
			tail += (8 + payloadBytes + 7) & ~7L;
		}
		AvatarLink.setCollisionTail(tail);
		return true;
	}

	private static void clear(int newEpoch) {
		TRIS.clear();
		KNOWN_REGIONS.clear();
		epoch = newEpoch;
		ReadyPlayer2.LOGGER.info("Skyrim collision: cleared (epoch {})", newEpoch);
	}

	private static void readTris(MemorySegment s, long p) {
		int minX = s.get(JAVA_INT, p);
		int minY = s.get(JAVA_INT, p + 4);
		int minZ = s.get(JAVA_INT, p + 8);
		int msgEpoch = s.get(JAVA_INT, p + 24);
		int count = s.get(JAVA_INT, p + 28);
		if (epoch == -1) {
			epoch = msgEpoch;  // we started while Skyrim was already sending
			ReadyPlayer2.LOGGER.info("Skyrim collision: joined epoch {} already in progress", msgEpoch);
		}
		if (msgEpoch != epoch) return;  // from before a world change
		SkyTri[] tris = new SkyTri[count];
		float[] v = new float[9];
		int kept = 0;
		long e = p + REGION_HEADER_BYTES;
		for (int i = 0; i < count; i++, e += TRI_BYTES) {
			for (int k = 0; k < 9; k++) v[k] = s.get(JAVA_FLOAT, e + k * 4L);
			SkyTri t = new SkyTri(v, 0, s.get(JAVA_INT, e + 36));
			if (!t.degenerate()) tris[kept++] = t;
		}
		long region = BlockPos.asLong(Math.floorDiv(minX, REGION_SIZE), Math.floorDiv(minY, REGION_SIZE), Math.floorDiv(minZ, REGION_SIZE));
		TRIS.put(region, java.util.Arrays.copyOf(tris, kept));
		KNOWN_REGIONS.add(region);
	}
}
