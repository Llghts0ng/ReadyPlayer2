package readyplayer2.minecraft.client.dragonborn;

import com.mojang.renderpearl.api.pipeline.ColorTargetState;
import com.mojang.renderpearl.api.pipeline.PrimitiveTopology;
import com.mojang.renderpearl.api.pipeline.RenderPipeline;
import java.util.function.Function;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.renderer.BindGroupLayouts;
import net.minecraft.client.renderer.RenderPipelines;
import net.minecraft.client.renderer.rendertype.RenderSetup;
import net.minecraft.client.renderer.rendertype.RenderType;
import net.minecraft.resources.Identifier;
import net.minecraft.util.Util;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

/**
 * How the Dragonborn is drawn: Minecraft's own mob drawing ({@code entity_cutout}: same shaders, lighting, fog, hurt flash,
 * both sides of each face lit), but taking triangles instead of quads.
 *
 * <p>Why (owner's test with shaders, November 20, 2026: he looked blocky): Iris keeps the surface directions (normals) a mod
 * gives for triangles, but replaces them with one flat direction per quad (Iris 1.11.7, {@code MixinBufferBuilder
 * .fillExtendedData}: {@code computeTangentSmooth} for 3 corners, {@code computeFaceNormal} for 4). Mob drawing takes only
 * quads, so his triangles, sent as quads with a corner repeated, were each lit flat. With triangles his smooth normals stay.
 *
 * <p>Iris is told this drawing is mob drawing ({@code IrisApi.assignPipeline(..., IrisProgram.ENTITIES)}), found while the
 * game runs, so our mod never depends on Iris being installed.
 */
public final class DragonbornRenderTypes {
	private static final Logger LOG = LoggerFactory.getLogger("ReadyPlayer2/DragonbornRenderTypes");

	/** {@code RenderPipelines.ENTITY_CUTOUT}, with triangles. */
	public static final RenderPipeline TRIANGLES_CUTOUT = RenderPipelines.register(
		RenderPipeline.builder(RenderPipelines.ENTITY_SNIPPET)
			.withLocation(Identifier.fromNamespaceAndPath("readyplayer2", "pipeline/dragonborn_cutout_triangles"))
			.withShaderDefine("ALPHA_CUTOUT", 0.1F)
			.withShaderDefine("PER_FACE_LIGHTING")
			.withBindGroupLayout(BindGroupLayouts.SAMPLER1)
			.withCull(false)
			.withColorTargetState(ColorTargetState.DEFAULT)
			.withPrimitiveTopology(PrimitiveTopology.TRIANGLES)
			.build());

	private static final Function<Identifier, RenderType> CUTOUT = Util.memoize(texture -> RenderType.create("readyplayer2_dragonborn_cutout",
		RenderSetup.builder(TRIANGLES_CUTOUT)
			.withTexture("Sampler0", texture)
			.useLightmap()
			.useOverlay()
			.affectsCrumbling()
			.setOutline(RenderSetup.OutlineProperty.AFFECTS_OUTLINE)
			.createRenderSetup()));

	private static boolean irisTold;

	private DragonbornRenderTypes() {}

	/** Mob drawing with triangles, for this texture (as {@code RenderTypes.entityCutout}). */
	public static RenderType cutout(Identifier texture) {
		if (!irisTold) tellIris();
		return CUTOUT.apply(texture);
	}

	/** If Iris is installed, it shades our drawing as mob drawing (its public API, looked up while the game runs). */
	private static void tellIris() {
		irisTold = true;
		if (!FabricLoader.getInstance().isModLoaded("iris")) return;
		try {
			Class<?> api = Class.forName("net.irisshaders.iris.api.v0.IrisApi");
			Class<?> program = Class.forName("net.irisshaders.iris.api.v0.IrisProgram");
			Object instance = api.getMethod("getInstance").invoke(null);
			@SuppressWarnings({"unchecked", "rawtypes"})
			Object entities = Enum.valueOf((Class<? extends Enum>) program.asSubclass(Enum.class), "ENTITIES");
			api.getMethod("assignPipeline", RenderPipeline.class, program).invoke(instance, TRIANGLES_CUTOUT, entities);
			// The shadow pass too (owner's test, November 20: without it his shadow was long stretched lines following him).
			Class<?> shadowProgram = Class.forName("net.irisshaders.iris.api.v0.IrisShadowProgram");
			@SuppressWarnings({"unchecked", "rawtypes"})
			Object shadowEntities = Enum.valueOf((Class<? extends Enum>) shadowProgram.asSubclass(Enum.class), "SHADOW_ENTITIES");
			api.getMethod("assignPipelineShadow", RenderPipeline.class, shadowProgram).invoke(instance, TRIANGLES_CUTOUT, shadowEntities);
			LOG.info("Iris shades the Dragonborn as a mob (his drawing registered as IrisProgram.ENTITIES and IrisShadowProgram.SHADOW_ENTITIES)");
		} catch (ReflectiveOperationException | RuntimeException e) {
			LOG.warn("Could not register the Dragonborn's drawing with Iris; with shaders he may be drawn without them", e);
		}
	}
}
