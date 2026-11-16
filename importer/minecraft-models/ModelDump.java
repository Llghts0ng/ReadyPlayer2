// Ready Player-2 importer, step 5d-4: asks the player's own Minecraft for its entity models, without starting the game
// (protocol/avatar-link.md section 10, item 2). Minecraft's models are defined in its program code, not in files, so this
// loads the player's Minecraft game file and calls Minecraft's own model code (LayerDefinitions.createRoots, the list the
// game itself uses), bakes each model and writes its parts as JSON for the importer, which builds glTF from it. Nothing
// is copied from the game into this project; the output goes to the private cache (master design 4.10).
//
// Run with the player's Minecraft game file and its libraries on the class path (the importer builds it from the
// version's .json, like the launcher):  java -cp <minecraft.jar;libraries...> ModelDump.java <out.json>
//
// Output: { "minecraft": "<version>", "layers": { "<layer id>": <part> } }, where a part is
// { "x", "y", "z" (pixels, 16 per block), "xRot", "yRot", "zRot" (radians; applied Z, then Y, then X), "xScale", "yScale",
//   "zScale", "cubes": [ { "faces": [ { "normal": [x, y, z], "vertices": [ [x, y, z, u, v] x 4 ] } ] } ],
//   "children": { "<name>": <part> } }. Vertex positions are in the part's own space (pixels); u and v are 0 to 1.
// Minecraft's model space is Y down, front -Z; see importer/ReadyPlayer2.Importer/MinecraftModelSampler.cs.

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import net.minecraft.SharedConstants;
import net.minecraft.client.model.geom.LayerDefinitions;
import net.minecraft.client.model.geom.ModelLayerLocation;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.geom.builders.LayerDefinition;
import net.minecraft.server.Bootstrap;

import java.io.Writer;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

public class ModelDump {
	private static Field cubesField;
	private static Field childrenField;

	public static void main(String[] args) throws Exception {
		if (args.length < 1) throw new IllegalArgumentException("usage: ModelDump <out.json>");
		SharedConstants.tryDetectVersion();
		Bootstrap.bootStrap();  // registries, as Minecraft's own data tools start them; some models read them (decorated pot)
		cubesField = ModelPart.class.getDeclaredField("cubes");
		childrenField = ModelPart.class.getDeclaredField("children");
		cubesField.setAccessible(true);
		childrenField.setAccessible(true);

		long start = System.nanoTime();
		Map<ModelLayerLocation, LayerDefinition> roots = LayerDefinitions.createRoots();
		Map<String, LayerDefinition> sorted = new TreeMap<>();
		roots.forEach((location, definition) -> sorted.put(location.toString(), definition));

		JsonObject layers = new JsonObject();
		int failed = 0;
		for (Map.Entry<String, LayerDefinition> e : sorted.entrySet()) {
			try {
				layers.add(e.getKey(), part(e.getValue().bakeRoot()));
			} catch (Exception ex) {
				failed++;
				System.err.println("ModelDump: " + e.getKey() + " could not be baked: " + ex);
			}
		}
		JsonObject out = new JsonObject();
		out.addProperty("minecraft", SharedConstants.getCurrentVersion().name());
		out.add("layers", layers);
		out.add("renderers", renderers());
		Gson gson = new GsonBuilder().disableHtmlEscaping().create();
		try (Writer w = Files.newBufferedWriter(Path.of(args[0]), StandardCharsets.UTF_8)) {
			gson.toJson(out, w);
		}
		System.out.printf("ModelDump: Minecraft %s, %d models written, %d failed, %d ms%n",
				SharedConstants.getCurrentVersion().name(), layers.size(), failed, (System.nanoTime() - start) / 1_000_000);
	}


	/**
	 * How each renderer resizes its model, asked from Minecraft's own renderer code (some sizes are set there, not in the
	 * model): the renderer object is made without running its setup (it needs the running game), and its scale method is
	 * called on an empty transform. Only renderers whose scale method uses none of their own fields can be asked this way.
	 * "renderers": { "minecraft:player": { "scale": [x, y, z] } }
	 */
	private static JsonObject renderers() {
		JsonObject out = new JsonObject();
		try {
			Field unsafeField = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
			unsafeField.setAccessible(true);
			sun.misc.Unsafe unsafe = (sun.misc.Unsafe) unsafeField.get(null);
			Object renderer = unsafe.allocateInstance(net.minecraft.client.renderer.entity.player.AvatarRenderer.class);
			var state = new net.minecraft.client.renderer.entity.state.AvatarRenderState();
			var poseStack = new com.mojang.blaze3d.vertex.PoseStack();
			var scale = net.minecraft.client.renderer.entity.player.AvatarRenderer.class.getDeclaredMethod("scale",
					net.minecraft.client.renderer.entity.state.AvatarRenderState.class, com.mojang.blaze3d.vertex.PoseStack.class);
			scale.setAccessible(true);
			scale.invoke(renderer, state, poseStack);
			var s = poseStack.last().pose().getScale(new org.joml.Vector3f());
			JsonArray xyz = new JsonArray();
			xyz.add(s.x);
			xyz.add(s.y);
			xyz.add(s.z);
			JsonObject player = new JsonObject();
			player.add("scale", xyz);
			out.add("minecraft:player", player);
		} catch (Throwable t) {
			System.err.println("ModelDump: the player renderer's scale could not be read: " + t);
		}
		return out;
	}

	private static float finite(float value) {
		return Float.isFinite(value) ? value : 0f;
	}

	@SuppressWarnings("unchecked")
	private static JsonObject part(ModelPart p) throws IllegalAccessException {
		JsonObject o = new JsonObject();
		o.addProperty("x", p.x);
		o.addProperty("y", p.y);
		o.addProperty("z", p.z);
		o.addProperty("xRot", p.xRot);
		o.addProperty("yRot", p.yRot);
		o.addProperty("zRot", p.zRot);
		o.addProperty("xScale", p.xScale);
		o.addProperty("yScale", p.yScale);
		o.addProperty("zScale", p.zScale);
		if (!p.visible) o.addProperty("visible", false);
		JsonArray cubes = new JsonArray();
		for (ModelPart.Cube cube : (List<ModelPart.Cube>) cubesField.get(p)) {
			JsonArray faces = new JsonArray();
			for (ModelPart.Polygon polygon : cube.polygons) {
				JsonObject face = new JsonObject();
				JsonArray normal = new JsonArray();
				normal.add(polygon.normal().x());
				normal.add(polygon.normal().y());
				normal.add(polygon.normal().z());
				face.add("normal", normal);
				JsonArray vertices = new JsonArray();
				for (ModelPart.Vertex v : polygon.vertices()) {
					JsonArray vertex = new JsonArray();
					vertex.add(v.x());
					vertex.add(v.y());
					vertex.add(v.z());
					vertex.add(finite(v.u()));  // untextured models (the boat's water patch) have 0 / 0 here
					vertex.add(finite(v.v()));
					vertices.add(vertex);
				}
				face.add("vertices", vertices);
				faces.add(face);
			}
			JsonObject c = new JsonObject();
			c.add("faces", faces);
			cubes.add(c);
		}
		o.add("cubes", cubes);
		JsonObject children = new JsonObject();
		for (Map.Entry<String, ModelPart> child : ((Map<String, ModelPart>) childrenField.get(p)).entrySet()) {
			children.add(child.getKey(), part(child.getValue()));
		}
		o.add("children", children);
		return o;
	}
}
