package readyplayer2.minecraft.client.dragonborn;

import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.math.Axis;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.rendertype.RenderTypes;
import org.joml.Matrix4f;

/**
 * Draws the Dragonborn (step 5d-2): skins his body on the CPU every frame (each vertex moved by up to four bones,
 * weighted) and submits it through Minecraft's normal entity drawing, so it gets Minecraft's lighting, fog and hurt
 * flash, whatever graphics backend Minecraft uses. A few thousand vertices: well under a millisecond.
 *
 * <p>The pose is each joint's matrix in model space; {@link #rest()} uses the skeleton's rest pose until Skyrim streams
 * his real pose (step 5d-3).
 */
public final class DragonbornRenderer {
	private final DragonbornModel model;
	private final Matrix4f[] skinning;

	public DragonbornRenderer(DragonbornModel model) {
		this.model = model;
		this.skinning = new Matrix4f[model.jointNames.length];
		for (int j = 0; j < skinning.length; j++) skinning[j] = new Matrix4f();
	}

	public DragonbornModel model() { return model; }

	public Matrix4f[] rest() { return model.restWorld; }

	/**
	 * Submits the body at the pose stack's origin (the entity's feet), turned to {@code bodyYaw} (Minecraft degrees).
	 *
	 * @param jointWorld each joint's matrix in model space, same order as {@link DragonbornModel#jointNames}
	 */
	public void submit(PoseStack poseStack, SubmitNodeCollector collector, float bodyYaw, Matrix4f[] jointWorld,
			int light, int overlay) {
		for (int j = 0; j < skinning.length; j++) skinning[j].set(jointWorld[j]).mul(model.inverseBind[j]);

		poseStack.pushPose();
		// The model faces +Z (glTF's front); Minecraft's yaw 0 faces +Z too and turns the other way round.
		poseStack.rotateDegrees(Axis.YP, -bodyYaw);
		for (DragonbornModel.Part part : model.parts) {
			float[] skinned = skin(part);
			collector.submitCustomGeometry(poseStack, RenderTypes.entityCutout(part.texture()), (pose, buffer) -> {
				int[] tris = part.triangles();
				float[] uv = part.uvs();
				int[] colors = part.colors();
				int n3 = part.vertexCount() * 3;
				// Entity drawing takes quads; each triangle is sent as a quad with its last corner repeated.
				for (int t = 0; t < tris.length; t += 3) {
					for (int k = 0; k < 4; k++) {
						int v = tris[t + Math.min(k, 2)];
						buffer.addVertex(pose, skinned[v * 3], skinned[v * 3 + 1], skinned[v * 3 + 2])
								.setColor(colors[v])
								.setUv(uv[v * 2], uv[v * 2 + 1])
								.setOverlay(overlay)
								.setLight(light)
								.setNormal(pose, skinned[n3 + v * 3], skinned[n3 + v * 3 + 1], skinned[n3 + v * 3 + 2]);
					}
				}
			});
		}
		poseStack.popPose();
	}

	/** Returns positions then normals (3 floats each per vertex), moved by the current skinning matrices. */
	private float[] skin(DragonbornModel.Part part) {
		int n = part.vertexCount();
		float[] out = new float[n * 6];
		float[] p = part.positions(), nr = part.normals(), w = part.weights();
		int[] jt = part.joints();
		for (int v = 0; v < n; v++) {
			float px = p[v * 3], py = p[v * 3 + 1], pz = p[v * 3 + 2];
			float nx = nr[v * 3], ny = nr[v * 3 + 1], nz = nr[v * 3 + 2];
			float ox = 0, oy = 0, oz = 0, qx = 0, qy = 0, qz = 0;
			for (int k = 0; k < 4; k++) {
				float weight = w[v * 4 + k];
				if (weight <= 0) continue;
				Matrix4f m = skinning[jt[v * 4 + k]];
				ox += weight * (m.m00() * px + m.m10() * py + m.m20() * pz + m.m30());
				oy += weight * (m.m01() * px + m.m11() * py + m.m21() * pz + m.m31());
				oz += weight * (m.m02() * px + m.m12() * py + m.m22() * pz + m.m32());
				qx += weight * (m.m00() * nx + m.m10() * ny + m.m20() * nz);
				qy += weight * (m.m01() * nx + m.m11() * ny + m.m21() * nz);
				qz += weight * (m.m02() * nx + m.m12() * ny + m.m22() * nz);
			}
			float len = (float) Math.sqrt(qx * qx + qy * qy + qz * qz);
			if (len > 1e-6f) { qx /= len; qy /= len; qz /= len; } else { qy = 1; }
			out[v * 3] = ox; out[v * 3 + 1] = oy; out[v * 3 + 2] = oz;
			out[n * 3 + v * 3] = qx; out[n * 3 + v * 3 + 1] = qy; out[n * 3 + v * 3 + 2] = qz;
		}
		return out;
	}
}
