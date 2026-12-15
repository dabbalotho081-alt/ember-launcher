package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import net.minecraft.world.entity.Entity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** During free look or free cam, the mouse turns the camera and your player keeps facing the same way. */
@Mixin(Entity.class)
public abstract class EntityTurnMixin {
    @Inject(method = "turn", at = @At("HEAD"), cancellable = true, require = 0)
    private void emberclient$turn(double dx, double dy, CallbackInfo ci) {
        if (CameraTools.onTurn(this, dx, dy)) {
            ci.cancel();
        }
    }
}
