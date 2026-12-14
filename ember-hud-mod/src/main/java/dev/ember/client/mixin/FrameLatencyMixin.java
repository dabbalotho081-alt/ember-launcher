package dev.ember.client.mixin;

import dev.ember.client.AntiLag;
import dev.ember.client.Benchmark;
import net.minecraft.client.Minecraft;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * Ember's anti-lag: each frame waits for the graphics card to finish the one before it.
 * require = 0: if the method is renamed, this does nothing instead of crashing.
 */
@Mixin(Minecraft.class)
public abstract class FrameLatencyMixin {
    @Inject(method = "runTick", at = @At("HEAD"), require = 0)
    private void emberclient$frameStart(boolean advanceGameTime, CallbackInfo ci) {
        AntiLag.frameStart();
        Benchmark.onFrame();
    }

    @Inject(method = "runTick", at = @At("RETURN"), require = 0)
    private void emberclient$frameEnd(boolean advanceGameTime, CallbackInfo ci) {
        AntiLag.frameEnd();
    }
}
