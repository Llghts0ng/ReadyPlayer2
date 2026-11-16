// Adapted from SkyCraft's client/SkyCollider.java (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol,
// MIT License; see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.visit;

import java.util.ArrayList;
import java.util.List;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;

/** Step 5e-4: runs Steve's movement through {@link TriCollider} against the Skyrim triangles near him. */
public final class SkyrimCollider {
	private SkyrimCollider() {}

	public static Vec3 collide(LocalPlayer player, Vec3 move) {
		AABB box = player.getBoundingBox();
		double step = player.maxUpStep();
		List<SkyTri> tris = new ArrayList<>();
		SkyrimCollision.trianglesNear(box.expandTowards(move).inflate(1.0, 1.0 + step, 1.0), tris);
		if (tris.isEmpty()) return move;
		double[] r = TriCollider.resolve(tris, (box.minX + box.maxX) * 0.5, box.minY, (box.minZ + box.maxZ) * 0.5, box.getXsize() * 0.5, box.getYsize(), step,
			player.onGround(), move.x, move.y, move.z);
		if (r[0] == move.x && r[1] == move.y && r[2] == move.z) return move;
		// The triangle pass can move him into a Minecraft block placed on the ground; collide that with blocks again.
		return Entity.collideBoundingBox(player, new Vec3(r[0], r[1], r[2]), box, player.level(), List.of());
	}

	/** Highest Skyrim surface at most {@code maxAbove} above the feet at (x, y, z), or NaN. */
	public static double groundAt(double x, double y, double z, double maxAbove) {
		List<SkyTri> tris = new ArrayList<>();
		SkyrimCollision.trianglesNear(new AABB(x - 1, y - 4, z - 1, x + 1, y + maxAbove + 1, z + 1), tris);
		return TriCollider.groundAt(tris, x, y, z, maxAbove);
	}
}
