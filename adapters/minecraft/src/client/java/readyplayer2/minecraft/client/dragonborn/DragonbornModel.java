package readyplayer2.minecraft.client.dragonborn;

import com.mojang.blaze3d.platform.NativeImage;
import de.javagl.jgltf.model.AccessorByteData;
import de.javagl.jgltf.model.AccessorData;
import de.javagl.jgltf.model.AccessorFloatData;
import de.javagl.jgltf.model.AccessorIntData;
import de.javagl.jgltf.model.AccessorModel;
import de.javagl.jgltf.model.AccessorShortData;
import de.javagl.jgltf.model.GltfModel;
import de.javagl.jgltf.model.MeshModel;
import de.javagl.jgltf.model.MeshPrimitiveModel;
import de.javagl.jgltf.model.NodeModel;
import de.javagl.jgltf.model.SkinModel;
import de.javagl.jgltf.model.TextureModel;
import de.javagl.jgltf.model.io.GltfModelReader;
import de.javagl.jgltf.model.v2.MaterialModelV2;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.texture.DynamicTexture;
import net.minecraft.resources.Identifier;
import org.joml.Matrix4f;
import readyplayer2.minecraft.ReadyPlayer2;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * The Dragonborn's body as sampled by the importer (step 5d-1): {@code cache/skyrim/avatar/dragonborn.glb}, read with
 * jglTF (MIT). Holds the skinned meshes (one part per texture), the joints with their bind matrices, and the skeleton's
 * rest pose. Units: glTF's (Y up, metres = blocks, front +Z). Nothing here is drawn; see {@link DragonbornRenderer}.
 */
public final class DragonbornModel {
	/**
	 * One drawable part: triangles sharing one texture. Arrays are per vertex (3 floats, 2 floats, 4 joints, 4 weights;
	 * colours as ARGB, from COLOR_0, white without it: dye and tint colours, step 5d-5b).
	 */
	public record Part(Identifier texture, float[] positions, float[] normals, float[] uvs, int[] joints, float[] weights,
			int[] triangles, int[] colors) {
		public int vertexCount() { return positions.length / 3; }
	}

	public final List<Part> parts;
	public final String[] jointNames;
	/** Inverse bind matrix per joint (model space to joint space). */
	public final Matrix4f[] inverseBind;
	/** The skeleton's rest pose: each joint's matrix in model space. */
	public final Matrix4f[] restWorld;
	/** Each joint's nearest ancestor that is also a joint, or -1. */
	public final int[] parentJoint;
	/** Each joint's rest pose relative to that parent joint (its rest pose in model space when it has none). */
	public final Matrix4f[] restFromParent;
	/** Joint indices, parents before children. */
	public final int[] parentsFirst;
	public final int vertexCount;
	public final int triangleCount;

	private DragonbornModel(List<Part> parts, String[] jointNames, Matrix4f[] inverseBind, Matrix4f[] restWorld, int[] parentJoint) {
		this.parts = parts;
		this.jointNames = jointNames;
		this.inverseBind = inverseBind;
		this.restWorld = restWorld;
		this.parentJoint = parentJoint;
		this.restFromParent = new Matrix4f[restWorld.length];
		for (int j = 0; j < restWorld.length; j++) {
			int p = parentJoint[j];
			this.restFromParent[j] = p < 0 ? new Matrix4f(restWorld[j]) : new Matrix4f(restWorld[p]).invert().mul(restWorld[j]);
		}
		int[] depth = new int[restWorld.length];
		for (int j = 0; j < depth.length; j++) {
			for (int p = parentJoint[j]; p >= 0 && depth[j] <= depth.length; p = parentJoint[p]) depth[j]++;
		}
		this.parentsFirst = java.util.stream.IntStream.range(0, depth.length).boxed()
				.sorted(java.util.Comparator.comparingInt(j -> depth[j])).mapToInt(Integer::intValue).toArray();
		this.vertexCount = parts.stream().mapToInt(Part::vertexCount).sum();
		this.triangleCount = parts.stream().mapToInt(p -> p.triangles().length / 3).sum();
	}

	/** Loads the model and uploads its textures. Call on the render thread. */
	public static DragonbornModel load(Path glb, String textureName) throws IOException {
		return read(glb, textureName).upload();
	}

	/**
	 * A model read from its file with its textures decoded, waiting for {@link #upload} (6d-2 polish: owner's test of 0.98, the
	 * live look took 305 ms on the render thread whenever it changed, as when he draws an arrow; Skyrim took the frozen window
	 * for a closed one and let go of the held mouse button, so the bow fired at once).
	 */
	public record Read(DragonbornModel model, List<Map.Entry<Identifier, NativeImage>> textures) {
		/** Uploads the textures. Call on the render thread. */
		public DragonbornModel upload() {
			for (var t : textures) Minecraft.getInstance().getTextureManager().register(t.getKey(), new DynamicTexture(() -> "Avatar " + t.getKey(), t.getValue()));
			return model;
		}
	}
	/** Reads the file and decodes its textures; any thread. */
	public static Read read(Path glb, String textureName) throws IOException {
		if (!Files.isRegularFile(glb)) throw new IOException("not found: " + glb + " (run importer\\run-importer.cmd --only body)");
		GltfModel gltf = new GltfModelReader().read(glb);
		if (gltf.getSkinModels().isEmpty() || gltf.getMeshModels().isEmpty()) throw new IOException("no skinned mesh in " + glb);
		SkinModel skin = gltf.getSkinModels().get(0);

		List<NodeModel> joints = skin.getJoints();
		String[] names = new String[joints.size()];
		Matrix4f[] inverseBind = new Matrix4f[joints.size()];
		Matrix4f[] rest = new Matrix4f[joints.size()];
		float[] m = new float[16];
		for (int j = 0; j < joints.size(); j++) {
			names[j] = joints.get(j).getName();
			inverseBind[j] = new Matrix4f().set(skin.getInverseBindMatrix(j, m));  // glTF and JOML are both column-major
			rest[j] = new Matrix4f().set(joints.get(j).computeGlobalTransform(m));
		}
		Map<NodeModel, Integer> jointIndex = new HashMap<>();
		for (int j = 0; j < joints.size(); j++) jointIndex.put(joints.get(j), j);
		int[] parentJoint = new int[joints.size()];
		for (int j = 0; j < joints.size(); j++) {
			parentJoint[j] = -1;
			for (NodeModel n = joints.get(j).getParent(); n != null; n = n.getParent()) {
				Integer p = jointIndex.get(n);
				if (p != null) {
					parentJoint[j] = p;
					break;
				}
			}
		}

		Map<TextureModel, Identifier> textures = new HashMap<>();
		List<Map.Entry<Identifier, NativeImage>> images = new ArrayList<>();
		List<Part> parts = new ArrayList<>();
		for (MeshModel mesh : gltf.getMeshModels()) {
			for (MeshPrimitiveModel primitive : mesh.getMeshPrimitiveModels()) {
				if (primitive.getMode() != 4) continue;  // triangles only
				Map<String, AccessorModel> a = primitive.getAttributes();
				float[] positions = floats(a.get("POSITION"));
				float[] normals = floats(a.get("NORMAL"));
				float[] uvs = floats(a.get("TEXCOORD_0"));
				int[] jointIds = ints(a.get("JOINTS_0"));
				float[] weights = floats(a.get("WEIGHTS_0"));
				int[] triangles = ints(primitive.getIndices());
				if (positions == null || jointIds == null || weights == null || triangles == null) continue;
				int n = positions.length / 3;
				if (normals == null) normals = new float[n * 3];
				if (uvs == null) uvs = new float[n * 2];
				parts.add(new Part(texture(primitive, textures, images, textureName), positions, normals, uvs, jointIds, weights, triangles,
						colors(a.get("COLOR_0"), n)));
			}
		}
		return new Read(new DragonbornModel(parts, names, inverseBind, rest, parentJoint), images);
	}

	private static Identifier texture(MeshPrimitiveModel primitive, Map<TextureModel, Identifier> textures, List<Map.Entry<Identifier, NativeImage>> images,
			String textureName) throws IOException {
		if (!(primitive.getMaterialModel() instanceof MaterialModelV2 material) || material.getBaseColorTexture() == null) {
			return Identifier.withDefaultNamespace("textures/misc/white.png");
		}
		TextureModel texture = material.getBaseColorTexture();
		Identifier existing = textures.get(texture);
		if (existing != null) return existing;
		ByteBuffer data = texture.getImageModel().getImageData();
		byte[] bytes = new byte[data.remaining()];
		data.duplicate().get(bytes);
		NativeImage image = NativeImage.read(bytes);
		Identifier id = ReadyPlayer2.id("avatar/" + textureName + "/texture_" + textures.size());
		images.add(Map.entry(id, image));
		textures.put(texture, id);
		return id;
	}

	private static float[] floats(AccessorModel accessor) {
		if (accessor == null) return null;
		AccessorData data = accessor.getAccessorData();
		int count = accessor.getCount();
		int components = accessor.getElementType().getNumComponents();
		float[] out = new float[count * components];
		for (int e = 0; e < count; e++) {
			for (int c = 0; c < components; c++) {
				out[e * components + c] = switch (data) {
					case AccessorFloatData f -> f.get(e, c);
					case AccessorByteData b -> b.getInt(e, c) / 255f;    // normalized unsigned bytes
					case AccessorShortData s -> s.getInt(e, c) / 65535f;  // normalized unsigned shorts
					default -> 0f;
				};
			}
		}
		return out;
	}

	/** Per-vertex colours as ARGB from a COLOR_0 accessor (RGB or RGBA); white when the file has none. */
	private static int[] colors(AccessorModel accessor, int vertexCount) {
		int[] out = new int[vertexCount];
		java.util.Arrays.fill(out, -1);
		float[] c = floats(accessor);
		if (c == null) return out;
		int components = c.length / Math.max(1, vertexCount);
		if (components < 3) return out;
		for (int v = 0; v < vertexCount; v++) {
			int o = v * components;
			float a = components > 3 ? c[o + 3] : 1f;
			out[v] = (Math.round(a * 255) << 24) | (Math.round(c[o] * 255) << 16) | (Math.round(c[o + 1] * 255) << 8) | Math.round(c[o + 2] * 255);
		}
		return out;
	}

	private static int[] ints(AccessorModel accessor) {
		if (accessor == null) return null;
		AccessorData data = accessor.getAccessorData();
		int count = accessor.getCount();
		int components = accessor.getElementType().getNumComponents();
		int[] out = new int[count * components];
		for (int e = 0; e < count; e++) {
			for (int c = 0; c < components; c++) {
				out[e * components + c] = switch (data) {
					case AccessorByteData b -> b.getInt(e, c);
					case AccessorShortData s -> s.getInt(e, c);
					case AccessorIntData i -> i.get(e, c);
					default -> 0;
				};
			}
		}
		return out;
	}
}
