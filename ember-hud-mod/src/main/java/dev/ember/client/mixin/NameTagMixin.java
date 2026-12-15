package dev.ember.client.mixin;

import dev.ember.client.EmberConfig;
import net.minecraft.ChatFormatting;
import net.minecraft.client.renderer.entity.EntityRenderer;
import net.minecraft.network.chat.Component;
import net.minecraft.network.chat.MutableComponent;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

/**
 * Adds a player's health and armor after their name tag: "Steve ❤ 18 ⛨ 12".
 * It uses what the server tells your game about that player, so a server that hides other players'
 * health shows whatever it sends instead.
 */
@Mixin(EntityRenderer.class)
public abstract class NameTagMixin {
    @Inject(method = "getNameTag", at = @At("RETURN"), cancellable = true, require = 0)
    private void emberclient$stats(Entity entity, CallbackInfoReturnable<Component> cir) {
        EmberConfig cfg = EmberConfig.get();
        Component name = cir.getReturnValue();
        if (name == null || !(entity instanceof Player player) || !(cfg.nameTagHealth || cfg.nameTagArmor)) {
            return;
        }
        MutableComponent tag = name.copy();
        if (cfg.nameTagHealth) {
            int health = (int) Math.ceil(player.getHealth());
            tag.append(Component.literal(" ❤ " + health).withStyle(ChatFormatting.RED));
            int absorption = (int) Math.ceil(player.getAbsorptionAmount());
            if (absorption > 0) {
                tag.append(Component.literal(" +" + absorption).withStyle(ChatFormatting.GOLD));
            }
        }
        if (cfg.nameTagArmor) {
            int armor = player.getArmorValue();
            if (armor > 0) {
                tag.append(Component.literal(" ⛨ " + armor).withStyle(ChatFormatting.AQUA));
            }
        }
        cir.setReturnValue(tag);
    }
}
