// Adapted from SkyCraft (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License;
// see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.renderer.rendertype.RenderSetup;
import net.minecraft.client.renderer.rendertype.RenderType;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

@Mixin(RenderType.class)
public interface RenderTypeAccessor {
	@Accessor("state")
	RenderSetup readyplayer2$state();

	@Accessor("name")
	String readyplayer2$name();
}
