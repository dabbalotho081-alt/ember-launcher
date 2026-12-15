package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import net.minecraft.client.Options;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** While options.txt is written, full bright steps aside so your real brightness is saved. */
@Mixin(Options.class)
public abstract class OptionsMixin {
    @Inject(method = "save", at = @At("HEAD"), require = 0)
    private void emberclient$saveStart(CallbackInfo ci) {
        CameraTools.setSaving(true);
    }

    @Inject(method = "save", at = @At("RETURN"), require = 0)
    private void emberclient$saveEnd(CallbackInfo ci) {
        CameraTools.setSaving(false);
    }
}
