package dev.ember.client.mixin;

import dev.ember.client.EmberClient;
import dev.ember.client.EmberConfig;
import net.minecraft.client.Camera;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Narrows the field of view while the zoom key is held.
 * In 26.2 the camera works out the FOV in Camera#calculateFov(float).
 * require = 0: if a future update renames it, zoom stops working instead of crashing the game.
 */
@Mixin(Camera.class)
public abstract class CameraMixin {
    @Inject(method = "calculateFov", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$zoom(CallbackInfoReturnable<Float> cir) {
        if (EmberClient.isZooming()) {
            cir.setReturnValue(cir.getReturnValue() / (float) EmberConfig.get().zoomFactor);
        }
    }
}
