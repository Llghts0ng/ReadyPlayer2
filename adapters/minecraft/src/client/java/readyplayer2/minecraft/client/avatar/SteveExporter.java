package readyplayer2.minecraft.client.avatar;

import com.mojang.blaze3d.platform.NativeImage;
import de.javagl.jgltf.model.creation.AccessorModels;
import de.javagl.jgltf.model.creation.GltfModelBuilder;
import de.javagl.jgltf.model.creation.MeshPrimitiveBuilder;
import de.javagl.jgltf.model.impl.DefaultGltfModel;
import de.javagl.jgltf.model.impl.DefaultImageModel;
import de.javagl.jgltf.model.impl.DefaultMeshModel;
import de.javagl.jgltf.model.impl.DefaultMeshPrimitiveModel;
import de.javagl.jgltf.model.impl.DefaultNodeModel;
import de.javagl.jgltf.model.impl.DefaultSceneModel;
import de.javagl.jgltf.model.impl.DefaultSkinModel;
import de.javagl.jgltf.model.impl.DefaultTextureModel;
import de.javagl.jgltf.model.io.GltfModelWriter;
import de.javagl.jgltf.model.v2.MaterialModelV2;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.geom.builders.UVPair;
import net.minecraft.client.resources.model.geometry.BakedQuad;
import net.minecraft.resources.Identifier;
import org.joml.Matrix4f;
import org.joml.Vector3f;
import org.jspecify.annotations.Nullable;
import readyplayer2.minecraft.ReadyPlayer2;
import readyplayer2.minecraft.client.mixin.ModelPartAccessor;
import readyplayer2.minecraft.sampling.SampleCache;

import javax.imageio.ImageIO;
import java.awt.image.BufferedImage;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.IntBuffer;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Deque;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Step 5d-5b: Minecraft's live exporter for the player's own avatar (protocol/avatar-link.md sections 1, 2 and 4). Your
 * home game draws your character itself, so it also writes your appearance file: exactly what Minecraft draws for the
 * player (own skin, every armour piece with its trim and dye, cape, held items, anything a layer or another mod adds),
 * with no per-item lists and no sampling.
 *
 * <p>Every frame the pose sender ({@link StevePoseSender}) hands over what Minecraft drew. A short text key of the look
 * (models, textures, visible parts, dye colours, item quads) is compared with the last exported one; when the look has
 * changed and stayed the same for two frames, the geometry and textures are copied on the render thread and a worker
 * thread writes a skinned glTF file with jglTF (MIT): {@code cache/minecraft/avatar/live/steve-live-<session>-<n>.glb}.
 * The pose sender then announces its path and revision, and Skyrim's drawer loads it.
 *
 * <p>Each model part is one joint (weight 1), bound in its rest pose (the part's initial pose; the pose stream then moves
 * it exactly as Minecraft does). Held items are rigid on the hand bone, at the place Minecraft drew them when exported.
 * Large textures (the item atlas, the armour trim atlas) are cut down to the area the look uses. Vertex colours carry
 * dye and tint colours (COLOR_0).
 */
final class SteveExporter {
	private static final long MIN_GAP_MS = 500;           // at most two exports a second (an animated item changes its quads)
	private static final int MAX_TEXTURE_SIDE = 256;      // larger textures are cut to the part the look uses
	private static final int KEEP_FILES = 3;              // Skyrim may still be loading the one before the newest
	private static final String SESSION = Long.toString(System.currentTimeMillis(), 36);
	private static final ExecutorService WORKER = Executors.newSingleThreadExecutor(r -> {
		Thread t = new Thread(r, "Ready Player-2 avatar export");
		t.setDaemon(true);
		return t;
	});

	private static volatile @Nullable String path;
	private static volatile int revision;
	private static final AtomicBoolean busy = new AtomicBoolean();
	private static String lastKey = "";
	private static @Nullable String exportedKey;
	private static @Nullable String gpuKey;
	private static long lastExport;
	private static int exports;
	private static boolean warned;
	private static final Set<Identifier> unreadable = new HashSet<>();
	private static final Deque<Path> written = new ArrayDeque<>();

	private SteveExporter() {}

	/** The newest written appearance file, or null before the first. */
	static @Nullable String path() {
		return path;
	}

	static int revision() {
		return revision;
	}

	// ---- the look this frame --------------------------------------------------------------------------

	static void frame(List<StevePoseSender.Bone> bones, List<StevePoseSender.ModelDraw> models, List<StevePoseSender.ItemDraw> items,
			float renderScale) {
		String key = key(bones, models, items);
		boolean steady = key.equals(lastKey);
		lastKey = key;
		long now = System.currentTimeMillis();
		if (!steady || key.equals(exportedKey) || busy.get() || now - lastExport < MIN_GAP_MS) return;
		if (!key.equals(gpuKey)) {  // textures copied back from the graphics card are read again for each new look
			gpuKey = key;
			gpuImages.clear();
			gpuWanted.clear();
		}
		Snapshot snapshot;
		waiting = false;
		try {
			snapshot = snapshot(bones, models, items, renderScale);
		} catch (RuntimeException e) {
			if (!warned) ReadyPlayer2.LOGGER.warn("Steve export: could not copy the look", e);
			warned = true;
			exportedKey = key;
			return;
		}
		if (waiting) return;  // a texture is being copied back from the graphics card: try again next frame
		exportedKey = key;
		lastExport = now;
		int rev = ++exports;
		busy.set(true);
		WORKER.execute(() -> {
			try {
				write(snapshot, rev);
			} catch (Exception e) {
				ReadyPlayer2.LOGGER.warn("Steve export: could not write revision {}", rev, e);
			} finally {
				busy.set(false);
			}
		});
	}

	/** A short text that changes whenever the look changes (not when only the pose changes). */
	private static String key(List<StevePoseSender.Bone> bones, List<StevePoseSender.ModelDraw> models, List<StevePoseSender.ItemDraw> items) {
		StringBuilder b = new StringBuilder(256);
		for (StevePoseSender.ModelDraw d : models) {
			b.append(d.prefix()).append('|').append(d.texture()).append('|')
					.append(d.uvMapping() == null ? 0 : System.identityHashCode(d.uvMapping())).append('|')
					.append(Integer.toHexString(d.tint())).append('|');
			for (boolean drawn : drawnParts(bones, d)) b.append(drawn ? '1' : '0');
			b.append(';');
		}
		for (StevePoseSender.ItemDraw item : items) {
			int h = 1;
			for (BakedQuad q : item.quads()) h = 31 * h + System.identityHashCode(q);
			b.append(bones.get(item.bone()).name()).append('|').append(Arrays.toString(item.tints())).append('|').append(h).append(';');
		}
		return b.toString();
	}

	/** Which of a model's parts Minecraft draws: visible, inside visible parents, not skipped, with cubes (ModelPart.render). */
	private static boolean[] drawnParts(List<StevePoseSender.Bone> bones, StevePoseSender.ModelDraw d) {
		List<ModelPart> parts = d.parts();
		boolean[] shown = new boolean[parts.size()];
		boolean[] drawn = new boolean[parts.size()];
		for (int i = 0; i < parts.size(); i++) {
			ModelPart part = parts.get(i);
			int parent = bones.get(d.firstBone() + i).parent();
			shown[i] = part.visible && (parent < 0 || shown[parent - d.firstBone()]);
			drawn[i] = shown[i] && !part.skipDraw && !((ModelPartAccessor) (Object) part).readyplayer2$cubes().isEmpty();
		}
		return drawn;
	}

	// ---- copying the look (render thread) -----------------------------------------------------------

	record Image(int width, int height, int[] argb) {}

	/** Triangles sharing one texture; per vertex: position, normal (3 floats), uv (2), colour (4), joint (1). */
	static final class Prim {
		final String name;
		Image image;
		final FloatList pos = new FloatList(), nrm = new FloatList(), uv = new FloatList(), col = new FloatList();
		final List<Integer> joints = new ArrayList<>();

		Prim(String name, Image image) {
			this.name = name;
			this.image = image;
		}

		void vertex(Vector3f p, Vector3f n, float u, float v, int argb, int joint) {
			pos.add(p.x, p.y, p.z);
			nrm.add(n.x, n.y, n.z);
			uv.add(u, v);
			int a = argb >>> 24;
			col.add(((argb >> 16) & 0xFF) / 255f, ((argb >> 8) & 0xFF) / 255f, (argb & 0xFF) / 255f, a == 0 ? 1f : a / 255f);
			joints.add(joint);
		}

		int count() {
			return joints.size();
		}
	}

	record Snapshot(String[] names, int[] parents, Matrix4f[] bind, List<Prim> prims, int triangles) {}

	private static Snapshot snapshot(List<StevePoseSender.Bone> bones, List<StevePoseSender.ModelDraw> models, List<StevePoseSender.ItemDraw> items,
			float renderScale) {
		int count = Math.min(bones.size(), AvatarProto.MAX_POSE_BONES);  // the pose stream sends no more than this
		Matrix4f frameFix = StevePoseSender.frameFix(renderScale);
		String[] names = new String[count];
		int[] parents = new int[count];
		Matrix4f[] bind = new Matrix4f[count];
		for (int i = 0; i < count; i++) {
			StevePoseSender.Bone bone = bones.get(i);
			names[i] = bone.name();
			parents[i] = bone.parent();
			bind[i] = new Matrix4f(bone.rest()).mul(frameFix);  // the bone at rest, in the pose stream's frame
		}
		Map<Identifier, @Nullable Image> images = new HashMap<>();
		List<Prim> prims = new ArrayList<>();
		Vector3f p = new Vector3f(), n = new Vector3f();
		for (StevePoseSender.ModelDraw d : models) {
			Image image = image(d.texture(), images);
			if (image == null) continue;
			Prim prim = new Prim(d.prefix() + d.texture(), image);
			boolean[] drawn = drawnParts(bones, d);
			for (int i = 0; i < drawn.length; i++) {
				int joint = d.firstBone() + i;
				if (!drawn[i] || joint >= count) continue;
				Matrix4f rest = bones.get(joint).rest();
				for (ModelPart.Cube cube : ((ModelPartAccessor) (Object) d.parts().get(i)).readyplayer2$cubes()) {
					for (ModelPart.Polygon polygon : cube.polygons) {
						ModelPart.Vertex[] v = polygon.vertices();
						if (v.length != 4) continue;
						rest.transformDirection(n.set(polygon.normal())).normalize();
						for (int k : new int[] { 0, 1, 2, 0, 2, 3 }) {
							rest.transformPosition(v[k].worldX(), v[k].worldY(), v[k].worldZ(), p);
							float u = v[k].u(), vv = v[k].v();
							if (d.uvMapping() != null) {
								u = d.uvMapping().getU(u);
								vv = d.uvMapping().getV(vv);
							}
							prim.vertex(p, n, u, vv, d.tint(), joint);
						}
					}
				}
			}
			if (prim.count() > 0) prims.add(prim);
		}
		for (StevePoseSender.ItemDraw item : items) {
			if (item.bone() >= count) continue;
			Matrix4f place = new Matrix4f(bones.get(item.bone()).rest()).mul(item.fromBone());
			Map<Identifier, Prim> byAtlas = new LinkedHashMap<>();
			Vector3f[] corner = { new Vector3f(), new Vector3f(), new Vector3f(), new Vector3f() };
			for (BakedQuad quad : item.quads()) {
				var material = quad.materialInfo();
				Identifier atlas = material.sprite().atlasLocation();
				Prim prim = byAtlas.get(atlas);
				if (prim == null) {
					Image image = image(atlas, images);
					if (image == null) continue;
					prim = new Prim("item " + names[item.bone()] + " " + atlas, image);
					byAtlas.put(atlas, prim);
				}
				int layer = material.isTinted() ? material.tintIndex() : -1;
				int colour = layer >= 0 && layer < item.tints().length ? item.tints()[layer] : -1;
				for (int k = 0; k < 4; k++) place.transformPosition(quad.position(k), corner[k]);
				corner[1].sub(corner[0], n).cross(corner[2].sub(corner[0], p));
				if (n.lengthSquared() > 0) n.normalize();
				for (int k : new int[] { 0, 1, 2, 0, 2, 3 }) {
					long packed = quad.packedUV(k);
					prim.vertex(corner[k], n, UVPair.unpackU(packed), UVPair.unpackV(packed), colour, item.bone());
				}
			}
			for (Prim prim : byAtlas.values()) if (prim.count() > 0) prims.add(prim);
		}
		int triangles = 0;
		for (Prim prim : prims) {
			cut(prim);
			triangles += prim.count() / 3;
		}
		return new Snapshot(names, parents, bind, prims, triangles);
	}

	/**
	 * A texture's pixels, read once per export. Null: not available (yet). Textures that Minecraft keeps only on the
	 * graphics card (the paletted armour-trim atlas, runtime textures of other mods) are copied back the way Minecraft's
	 * own texture dump does it ({@code TextureUtil.writeAsPNG}); that takes a frame or two, so the export waits for it
	 * ({@link #waiting}), at most GPU_WAIT_MS, then goes ahead without the texture.
	 */
	private static @Nullable Image image(Identifier texture, Map<Identifier, @Nullable Image> images) {
		if (images.containsKey(texture)) return images.get(texture);
		Image result = null;
		NativeImage native_ = unreadable.contains(texture) ? null : AvatarExporter.readTexture(texture);
		if (native_ != null) {
			try (native_) {
				int w = native_.getWidth(), h = native_.getHeight();
				int[] argb = new int[w * h];
				for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) argb[y * w + x] = native_.getPixel(x, y);
				result = new Image(w, h, argb);
			}
		} else {
			result = gpuImage(texture);
			if (result == null && !gpuWanted.containsKey(texture) && unreadable.add(texture)) {
				ReadyPlayer2.LOGGER.info("Steve export: texture {} cannot be read; what uses it is left out of the appearance file", texture);
			}
		}
		images.put(texture, result);
		return result;
	}

	private static final long GPU_WAIT_MS = 2000;
	private static final Map<Identifier, Image> gpuImages = new java.util.concurrent.ConcurrentHashMap<>();
	private static final Map<Identifier, Long> gpuWanted = new java.util.concurrent.ConcurrentHashMap<>();  // asked at (ms)
	private static boolean waiting;  // this snapshot asked for a texture that is still being copied back

	/** The copied-back pixels for this look, asking for them first if needed (null meanwhile). */
	private static @Nullable Image gpuImage(Identifier texture) {
		Image ready = gpuImages.get(texture);
		if (ready != null) return ready;
		Long asked = gpuWanted.get(texture);
		if (asked != null) {
			if (System.currentTimeMillis() - asked < GPU_WAIT_MS) waiting = true;
			return null;
		}
		var registered = ((readyplayer2.minecraft.client.mixin.TextureManagerAccessor) net.minecraft.client.Minecraft.getInstance().getTextureManager())
				.readyplayer2$byPath().get(texture);
		com.mojang.renderpearl.api.textures.GpuTexture gpu = registered != null ? registered.getTexture() : null;
		if (gpu == null || gpu.getFormat() != com.mojang.renderpearl.api.GpuFormat.RGBA8_UNORM) return null;
		gpuWanted.put(texture, System.currentTimeMillis());
		waiting = true;
		int w = gpu.getWidth(0), h = gpu.getHeight(0);
		var device = com.mojang.blaze3d.systems.RenderSystem.getDevice();
		var buffer = device.createBuffer(() -> "Ready Player-2 avatar texture copy", 9, (long) w * h * 4);  // MAP_READ | COPY_DST
		device.createCommandEncoder().copyTextureToBuffer(gpu, buffer, 0, () -> {
			try (var read = buffer.map(true, false)) {
				ByteBuffer data = read.data();
				int[] argb = new int[w * h];
				for (int i = 0; i < argb.length; i++) argb[i] = net.minecraft.util.ARGB.fromABGR(data.getInt(i * 4));
				gpuImages.put(texture, new Image(w, h, argb));
			} finally {
				buffer.close();
			}
		}, 0);
		return null;
	}

	/** Cuts a large texture (an atlas) down to the area this part's coordinates use, and moves the coordinates with it. */
	private static void cut(Prim prim) {
		Image image = prim.image;
		if (image.width() <= MAX_TEXTURE_SIDE && image.height() <= MAX_TEXTURE_SIDE) return;
		float minU = 1, minV = 1, maxU = 0, maxV = 0;
		float[] uv = prim.uv.values;
		for (int i = 0; i + 1 < prim.uv.size; i += 2) {
			minU = Math.min(minU, uv[i]); maxU = Math.max(maxU, uv[i]);
			minV = Math.min(minV, uv[i + 1]); maxV = Math.max(maxV, uv[i + 1]);
		}
		int x0 = Math.clamp((int) Math.floor(minU * image.width()), 0, image.width() - 1);
		int y0 = Math.clamp((int) Math.floor(minV * image.height()), 0, image.height() - 1);
		int x1 = Math.clamp((int) Math.ceil(maxU * image.width()), x0 + 1, image.width());
		int y1 = Math.clamp((int) Math.ceil(maxV * image.height()), y0 + 1, image.height());
		int w = x1 - x0, h = y1 - y0;
		int[] argb = new int[w * h];
		for (int y = 0; y < h; y++) System.arraycopy(image.argb(), (y0 + y) * image.width() + x0, argb, y * w, w);
		for (int i = 0; i + 1 < prim.uv.size; i += 2) {
			uv[i] = (uv[i] * image.width() - x0) / w;
			uv[i + 1] = (uv[i + 1] * image.height() - y0) / h;
		}
		prim.image = new Image(w, h, argb);
	}

	// ---- writing the file (worker thread) -----------------------------------------------------------

	private static void write(Snapshot s, int rev) throws IOException {
		long start = System.nanoTime();
		DefaultNodeModel skeleton = new DefaultNodeModel();
		skeleton.setName("Minecraft live model");
		DefaultNodeModel[] nodes = new DefaultNodeModel[s.names().length];
		DefaultSkinModel skin = new DefaultSkinModel();
		skin.setName("Steve");
		ByteBuffer inverseBind = ByteBuffer.allocate(nodes.length * 64).order(ByteOrder.LITTLE_ENDIAN);
		float[] m = new float[16];
		for (int i = 0; i < nodes.length; i++) {
			int parent = s.parents()[i];
			DefaultNodeModel parentNode = parent < 0 ? skeleton : nodes[parent];
			Matrix4f local = parent < 0 ? new Matrix4f(s.bind()[i]) : new Matrix4f(s.bind()[parent]).invert().mul(s.bind()[i]);
			DefaultNodeModel node = new DefaultNodeModel();
			node.setName(s.names()[i]);
			node.setMatrix(local.get(new float[16]));
			parentNode.addChild(node);
			node.setParent(parentNode);
			nodes[i] = node;
			skin.addJoint(node);
			new Matrix4f(s.bind()[i]).invert().get(m);
			for (float f : m) inverseBind.putFloat(f);
		}
		inverseBind.flip();
		skin.setSkeleton(skeleton);
		skin.setInverseBindMatrices(AccessorModels.create(5126, "MAT4", false, inverseBind));  // GL_FLOAT

		DefaultMeshModel mesh = new DefaultMeshModel();
		mesh.setName("Steve");
		int bytes = 0;
		for (int i = 0; i < s.prims().size(); i++) {
			Prim prim = s.prims().get(i);
			int n = prim.count();
			ByteBuffer joints = ByteBuffer.allocate(n * 8).order(ByteOrder.LITTLE_ENDIAN);
			FloatBuffer weights = FloatBuffer.allocate(n * 4);
			int[] indices = new int[n];
			for (int v = 0; v < n; v++) {
				joints.putShort((short) (int) prim.joints.get(v)).putShort((short) 0).putShort((short) 0).putShort((short) 0);
				weights.put(1f).put(0f).put(0f).put(0f);
				indices[v] = v;
			}
			joints.flip();
			weights.flip();
			MeshPrimitiveBuilder b = MeshPrimitiveBuilder.create().setTriangles();
			if (n < 65536) b.setIntIndicesAsShort(IntBuffer.wrap(indices));
			else b.setIntIndices(IntBuffer.wrap(indices));
			DefaultMeshPrimitiveModel primitive = b
					.addPositions3D(prim.pos.buffer())
					.addNormals3D(prim.nrm.buffer())
					.addTexCoords02D(prim.uv.buffer())
					.addAttribute("COLOR_0", AccessorModels.createFloat4D(prim.col.buffer()))
					.addAttribute("JOINTS_0", AccessorModels.create(5123, "VEC4", false, joints))  // GL_UNSIGNED_SHORT
					.addAttribute("WEIGHTS_0", AccessorModels.createFloat4D(weights))
					.build();
			byte[] png = png(prim.image);
			bytes += png.length;
			primitive.setMaterialModel(material(prim.name, png, i));
			mesh.addMeshPrimitiveModel(primitive);
		}
		DefaultNodeModel meshNode = new DefaultNodeModel();
		meshNode.setName("Steve mesh");
		meshNode.addMeshModel(mesh);
		meshNode.setSkinModel(skin);
		DefaultSceneModel scene = new DefaultSceneModel();
		scene.addNode(skeleton);
		scene.addNode(meshNode);
		GltfModelBuilder builder = GltfModelBuilder.create();
		builder.addSceneModel(scene);
		DefaultGltfModel gltf = builder.build();
		gltf.getAssetModel().setExtras(Map.of("rp2", Map.of("game", "minecraft", "skeleton", "minecraft:live:player", "built_by", "exporter")));

		Path folder = SampleCache.root().resolve("minecraft").resolve("avatar").resolve("live");
		Files.createDirectories(folder);
		if (rev == 1) removeOldSessions(folder);
		Path file = folder.resolve("steve-live-" + SESSION + "-" + rev + ".glb");
		Path temp = folder.resolve("steve-live-" + SESSION + "-" + rev + ".tmp");
		try (OutputStream out = Files.newOutputStream(temp)) {
			new GltfModelWriter().writeBinary(gltf, out);
		}
		Files.move(temp, file, StandardCopyOption.REPLACE_EXISTING, StandardCopyOption.ATOMIC_MOVE);
		revision = rev;
		path = file.toAbsolutePath().toString();
		written.addLast(file);
		while (written.size() > KEEP_FILES) Files.deleteIfExists(written.removeFirst());
		ReadyPlayer2.LOGGER.info("Steve export: revision {} written in {} ms: {} bones, {} parts, {} triangles, {} KB of textures ({})", rev,
				(System.nanoTime() - start) / 1_000_000, nodes.length, s.prims().size(), s.triangles(), bytes / 1024, file.getFileName());
	}

	private static MaterialModelV2 material(String name, byte[] png, int index) {
		DefaultImageModel image = new DefaultImageModel();
		image.setName(name);
		image.setUri("texture_" + index + ".png");
		image.setMimeType("image/png");
		image.setImageData(ByteBuffer.wrap(png));
		DefaultTextureModel texture = new DefaultTextureModel();
		texture.setImageModel(image);
		texture.setMagFilter(9728);  // NEAREST: pixel art
		texture.setMinFilter(9728);
		texture.setWrapS(33071);     // CLAMP_TO_EDGE
		texture.setWrapT(33071);
		MaterialModelV2 material = new MaterialModelV2();
		material.setName(name);
		material.setBaseColorTexture(texture);
		material.setMetallicFactor(0f);
		material.setRoughnessFactor(1f);
		material.setAlphaMode(MaterialModelV2.AlphaMode.MASK);
		material.setAlphaCutoff(0.1f);
		material.setDoubleSided(true);
		material.setExtras(Map.of("rp2", Map.of("alpha", "cutout", "cutoff", 0.1, "double_sided", true)));
		return material;
	}

	private static byte[] png(Image image) throws IOException {
		BufferedImage b = new BufferedImage(image.width(), image.height(), BufferedImage.TYPE_INT_ARGB);
		b.setRGB(0, 0, image.width(), image.height(), image.argb(), 0, image.width());
		ByteArrayOutputStream out = new ByteArrayOutputStream();
		ImageIO.write(b, "png", out);
		return out.toByteArray();
	}

	/** Files from earlier game sessions (Skyrim was told about them then; nobody reads them now). */
	private static void removeOldSessions(Path folder) {
		try (var files = Files.list(folder)) {
			files.filter(f -> f.getFileName().toString().startsWith("steve-live-") && !f.getFileName().toString().contains("-" + SESSION + "-"))
					.forEach(f -> {
						try {
							Files.deleteIfExists(f);
						} catch (IOException ignored) {
							// in use; the next session removes it
						}
					});
		} catch (IOException ignored) {
			// nothing to clean
		}
	}

	/** A growing float array. */
	static final class FloatList {
		float[] values = new float[256];
		int size;

		void add(float... v) {
			if (size + v.length > values.length) values = Arrays.copyOf(values, Math.max(values.length * 2, size + v.length));
			System.arraycopy(v, 0, values, size, v.length);
			size += v.length;
		}

		FloatBuffer buffer() {
			return FloatBuffer.wrap(values, 0, size).slice();
		}
	}

	// --- TEST ONLY (src/gametest) ---

	/** Whether an export is being written. */
	static boolean testBusy() {
		return busy.get();
	}
}
