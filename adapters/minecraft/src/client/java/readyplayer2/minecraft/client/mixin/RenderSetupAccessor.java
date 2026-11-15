// Adapted from SkyCraft (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License;
// see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import java.util.Map;
import net.minecraft.client.renderer.rendertype.RenderSetup;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

@Mixin(RenderSetup.class)
public interface RenderSetupAccessor {
	/** Sampler name -> RenderSetup.TextureBinding (see {@link TextureBindingAccessor}). */
	@Accessor("textures")
	Map<String, ?> readyplayer2$textures();
}
