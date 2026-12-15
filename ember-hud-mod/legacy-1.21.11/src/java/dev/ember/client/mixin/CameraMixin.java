package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import net.minecraft.client.Camera;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.level.Level;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.ModifyVariable;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * Free look and free cam in 1.21.11. Camera#setRotation gets Ember's angles, and free cam moves the
 * camera at the end of Camera#setup. Zoom and wider field of view are in LegacyFovMixin, because
 * 1.21.11 works the field of view out in GameRenderer.
 */
@Mixin(Camera.class)
public abstract class CameraMixin {
    @Shadow
    protected abstract void setPosition(double x, double y, double z);

    @ModifyVariable(method = "setRotation(FF)V", at = @At("HEAD"), argsOnly = true, ordinal = 0, require = 0)
    private float emberclient$yaw(float yaw) {
        return CameraTools.yaw(yaw);
    }

    @ModifyVariable(method = "setRotation(FF)V", at = @At("HEAD"), argsOnly = true, ordinal = 1, require = 0)
    private float emberclient$pitch(float pitch) {
        return CameraTools.pitch(pitch);
    }

    @Inject(method = "setup", at = @At("TAIL"), require = 0)
    private void emberclient$freeCam(Level level, Entity entity, boolean detached, boolean thirdPersonReverse,
                                     float partialTick, CallbackInfo ci) {
        if (CameraTools.freeCamActive()) {
            CameraTools.stepFreeCam();
            setPosition(CameraTools.camX(), CameraTools.camY(), CameraTools.camZ());
        }
    }
}
