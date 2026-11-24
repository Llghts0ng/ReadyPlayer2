package readyplayer2.minecraft.client.dragonborn;

import readyplayer2.minecraft.client.avatar.AvatarLink;

/**
 * Blends the visiting Dragonborn's place, and Skyrim's camera place, between Skyrim's last two frames, so Minecraft's
 * faster frames show smooth movement (owner, November 24, 2026: with Skyrim at about 57 fps he looked choppy only when
 * falling fast after a jump: Minecraft's ~120 frames showed each of Skyrim's places twice). The shown place trails the
 * newest by at most one Skyrim frame (about 17 ms). Facing and camera direction are not blended, so turning with the
 * mouse is not delayed. A jump of more than 4 blocks (a teleport, a respawn) is shown at once.
 */
public final class VisitSmoothing {
	private static final double SNAP_BLOCKS = 4.0;
	private static AvatarLink.DragonVisit prev, next;
	private static long nextAt;
	private static double intervalMs = 17;

	private VisitSmoothing() {}

	/** The visit to show this frame, blended; null while there is none. Called from the render thread. */
	public static AvatarLink.DragonVisit smooth(AvatarLink.DragonVisit v) {
		if (v == null || !v.active()) {
			prev = next = null;
			return v;
		}
		long now = System.nanoTime();
		if (next == null || v.frame() != next.frame()) {
			if (next != null) {
				double gap = (now - nextAt) / 1e6;
				if (gap < 200) intervalMs += (Math.min(gap, 100) - intervalMs) * 0.1;  // Skyrim's frame time, smoothed
				prev = gap < 200 ? next : v;  // after a long pause, start again without blending
			} else prev = v;
			next = v;
			nextAt = now;
		}
		if (prev == next || far(prev.x(), prev.y(), prev.z(), next.x(), next.y(), next.z())) return next;
		double a = Math.min(1.0, (now - nextAt) / 1e6 / Math.max(1.0, intervalMs));
		boolean cams = prev.hasCamera() && next.hasCamera() && !far(prev.camX(), prev.camY(), prev.camZ(), next.camX(), next.camY(), next.camZ());
		return new AvatarLink.DragonVisit(next.flags(), next.frame(),
				lerp(prev.x(), next.x(), a), lerp(prev.y(), next.y(), a), lerp(prev.z(), next.z(), a),
				next.yaw(), next.pitch(), next.camYaw(), next.camPitch(), next.skyrimKeys(),
				cams ? lerp(prev.camX(), next.camX(), a) : next.camX(),
				cams ? lerp(prev.camY(), next.camY(), a) : next.camY(),
				cams ? lerp(prev.camZ(), next.camZ(), a) : next.camZ());
	}

	private static double lerp(double from, double to, double a) {
		return from + (to - from) * a;
	}

	private static boolean far(double x1, double y1, double z1, double x2, double y2, double z2) {
		double dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
		return dx * dx + dy * dy + dz * dz > SNAP_BLOCKS * SNAP_BLOCKS;
	}
}
