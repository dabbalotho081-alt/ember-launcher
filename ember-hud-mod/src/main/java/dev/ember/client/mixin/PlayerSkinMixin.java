package dev.ember.client.mixin;

import dev.ember.client.OfflineSkin;
import net.minecraft.client.player.AbstractClientPlayer;
import net.minecraft.world.entity.player.PlayerSkin;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Shows the offline account's skin, chosen in the Ember launcher, on your own player.
 * require = 0: if the method is renamed, this does nothing instead of crashing.
 */
@Mixin(AbstractClientPlayer.class)
public abstract class PlayerSkinMixin {
    @Inject(method = "getSkin", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$offlineSkin(CallbackInfoReturnable<PlayerSkin> cir) {
        AbstractClientPlayer self = (AbstractClientPlayer) (Object) this;
        PlayerSkin skin = OfflineSkin.apply(self.getUUID(), cir.getReturnValue());
        if (skin != cir.getReturnValue()) {
            cir.setReturnValue(skin);
        }
    }
}
