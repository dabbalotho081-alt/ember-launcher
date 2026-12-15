package dev.ember.client.mixin;

import dev.ember.client.EmberClient;
import dev.ember.client.EmberConfig;
import net.minecraft.client.Camera;
import net.minecraft.client.renderer.GameRenderer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/** Zoom and field of view above Quake Pro in 1.21.11, where GameRenderer#getFov works out the field of view. */
@Mixin(GameRenderer.class)
public abstract class LegacyFovMixin {
    @Inject(method = "getFov", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$zoom(Camera camera, float partialTick, boolean useFovSetting, CallbackInfoReturnable<Float> cir) {
        if (useFovSetting) {
            int extra = EmberConfig.get().extraFov;
            if (extra > 0) {
                int base = net.minecraft.client.Minecraft.getInstance().options.fov().get();
                if (base > 0) {
                    cir.setReturnValue(cir.getReturnValue() * extra / (float) base);
                }
            }
        }
        if (EmberClient.isZooming()) {
            cir.setReturnValue(cir.getReturnValue() / (float) EmberConfig.get().zoomFactor);
        }
    }
}
