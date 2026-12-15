package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import dev.ember.client.EmberClient;
import dev.ember.client.EmberConfig;
import net.minecraft.client.Camera;
import net.minecraft.client.DeltaTracker;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.ModifyVariable;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Zoom, free look and free cam.
 * Zoom narrows the FOV that Camera#calculateFov works out while the zoom key is held.
 * Free look and free cam give Camera#setRotation their own angles; free cam also moves the camera
 * to its own position at the end of Camera#update.
 * require = 0: if a future update renames a method, that feature stops working instead of crashing the game.
 */
@Mixin(Camera.class)
public abstract class CameraMixin {
    @Shadow
    protected abstract void setPosition(double x, double y, double z);

    @Inject(method = "calculateFov", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$zoom(CallbackInfoReturnable<Float> cir) {
        // Field of view above Quake Pro: scale the game's result, so sprinting and speed effects still widen it.
        int extra = EmberConfig.get().extraFov;
        if (extra > 0) {
            int base = net.minecraft.client.Minecraft.getInstance().options.fov().get();
            if (base > 0) {
                cir.setReturnValue(cir.getReturnValue() * extra / (float) base);
            }
        }
        if (EmberClient.isZooming()) {
            cir.setReturnValue(cir.getReturnValue() / (float) EmberConfig.get().zoomFactor);
        }
    }

    @ModifyVariable(method = "setRotation(FF)V", at = @At("HEAD"), argsOnly = true, ordinal = 0, require = 0)
    private float emberclient$yaw(float yaw) {
        return CameraTools.yaw(yaw);
    }

    @ModifyVariable(method = "setRotation(FF)V", at = @At("HEAD"), argsOnly = true, ordinal = 1, require = 0)
    private float emberclient$pitch(float pitch) {
        return CameraTools.pitch(pitch);
    }

    @Inject(method = "update", at = @At("TAIL"), require = 0)
    private void emberclient$freeCam(DeltaTracker deltaTracker, CallbackInfo ci) {
        if (CameraTools.freeCamActive()) {
            CameraTools.stepFreeCam();
            setPosition(CameraTools.camX(), CameraTools.camY(), CameraTools.camZ());
        }
    }
}
