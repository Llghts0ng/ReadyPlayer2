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
	/** One drawable part: triangles sharing one texture. Arrays are per vertex (3 floats, 2 floats, 4 joints, 4 weights). */
	public record Part(Identifier texture, float[] positions, float[] normals, float[] uvs, int[] joints, float[] weights,
			int[] triangles) {
		public int vertexCount() { return positions.length / 3; }
	}

	public final List<Part> parts;
	public final String[] jointNames;
	/** Inverse bind matrix per joint (model space to joint space). */
	public final Matrix4f[] inverseBind;
	/** The skeleton's rest pose: each joint's matrix in model space. */
	public final Matrix4f[] restWorld;
	public final int vertexCount;
	public final int triangleCount;

	private DragonbornModel(List<Part> parts, String[] jointNames, Matrix4f[] inverseBind, Matrix4f[] restWorld) {
		this.parts = parts;
		this.jointNames = jointNames;
		this.inverseBind = inverseBind;
		this.restWorld = restWorld;
		this.vertexCount = parts.stream().mapToInt(Part::vertexCount).sum();
		this.triangleCount = parts.stream().mapToInt(p -> p.triangles().length / 3).sum();
	}

	/** Loads the model and uploads its textures. Call on the render thread. */
	public static DragonbornModel load(Path glb, String textureName) throws IOException {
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

		Map<TextureModel, Identifier> textures = new HashMap<>();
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
				parts.add(new Part(texture(primitive, textures, textureName), positions, normals, uvs, jointIds, weights, triangles));
			}
		}
		return new DragonbornModel(parts, names, inverseBind, rest);
	}

	private static Identifier texture(MeshPrimitiveModel primitive, Map<TextureModel, Identifier> textures, String textureName) throws IOException {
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
		Minecraft.getInstance().getTextureManager().register(id, new DynamicTexture(() -> "Avatar " + id, image));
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
