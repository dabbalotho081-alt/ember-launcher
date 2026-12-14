package dev.ember.client.mixin;

import dev.ember.client.Hosting;
import net.minecraft.server.MinecraftServer;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Offline accounts can't sign chat messages. While the host lets offline accounts into their own
 * open world, chat signing isn't required there, so they can chat instead of being kicked.
 * require = 0: if the method is renamed, this does nothing instead of crashing.
 */
@Mixin(MinecraftServer.class)
public abstract class SecureProfileMixin {
    @Inject(method = "enforceSecureProfile", at = @At("HEAD"), cancellable = true, require = 0)
    private void emberclient$offlineChat(CallbackInfoReturnable<Boolean> cir) {
        if (Hosting.offlineJoinActive()) {
            cir.setReturnValue(false);
        }
    }
}
