package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.model.geom.ModelPart;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

import java.util.List;
import java.util.Map;

/**
 * Step 5d-5: a model part's named children, so the pose sender can name every bone by its path; step 5d-5b: its cubes,
 * so the live exporter can write the part's faces.
 */
@Mixin(ModelPart.class)
public interface ModelPartAccessor {
	@Accessor("children")
	Map<String, ModelPart> readyplayer2$children();

	@Accessor("cubes")
	List<ModelPart.Cube> readyplayer2$cubes();
}
