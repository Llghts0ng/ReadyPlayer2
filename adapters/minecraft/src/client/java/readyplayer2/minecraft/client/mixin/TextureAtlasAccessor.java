// Adapted from SkyCraft (https://github.com/chasmlol/SkyCraft), Copyright (c) 2026 chasmlol, MIT License;
// see third_party/skycraft.md. Changes for Ready Player-2 are GPL-3.0-or-later.
package readyplayer2.minecraft.client.mixin;

import java.util.Map;
import net.minecraft.client.renderer.texture.TextureAtlas;
import net.minecraft.client.renderer.texture.TextureAtlasSprite;
import net.minecraft.resources.Identifier;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

@Mixin(TextureAtlas.class)
public interface TextureAtlasAccessor {
	@Accessor("texturesByName")
	Map<Identifier, TextureAtlasSprite> readyplayer2$sprites();

	@Accessor("width")
	int readyplayer2$width();

	@Accessor("height")
	int readyplayer2$height();
}
