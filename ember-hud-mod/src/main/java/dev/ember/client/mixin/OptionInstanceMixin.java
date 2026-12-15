package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import net.minecraft.client.OptionInstance;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Full bright: the brightness option answers a value far above the slider while full bright is on.
 * The stored value is not changed, so options.txt and the slider keep your own brightness.
 */
@Mixin(OptionInstance.class)
public abstract class OptionInstanceMixin {
    @Inject(method = "get", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$fullBright(CallbackInfoReturnable<Object> cir) {
        if (CameraTools.overrideGamma(this)) {
            cir.setReturnValue(CameraTools.FULL_BRIGHT_GAMMA);
        }
    }
}
