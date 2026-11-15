package readyplayer2.minecraft.client.mixin;

import net.minecraft.client.MouseHandler;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

/** Step 5e-1: lets SkyrimControls forget a mouse grab that never really happened, without moving the pointer. */
@Mixin(MouseHandler.class)
public interface MouseHandlerAccessor {
	@Accessor("mouseGrabbed")
	void readyplayer2$setMouseGrabbed(boolean grabbed);
}
