package dev.ember.client;

import net.fabricmc.fabric.api.event.player.AttackEntityCallback;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.LivingEntity;

import java.util.Locale;

/**
 * Combo counter and reach display. Both only read what your own client already knows about your
 * own hits: the combo counts your hits in a row until you get hit or stop for 3 seconds, and reach is
 * the distance from your eyes to where your last hit landed. Nothing here changes how you fight.
 */
final class Combat {
    private static final long COMBO_TIMEOUT_MS = 3000;

    private static int combo;
    private static long lastHit;
    private static double lastReach = -1;
    private static int lastHurtTime;

    private Combat() {
    }

    static void init() {
        AttackEntityCallback.EVENT.register((player, level, hand, entity, hitResult) -> {
            Minecraft mc = Minecraft.getInstance();
            if (player == mc.player && entity instanceof LivingEntity) {
                long now = System.currentTimeMillis();
                if (now - lastHit > COMBO_TIMEOUT_MS) {
                    combo = 0;
                }
                combo++;
                lastHit = now;
                if (hitResult != null) {
                    lastReach = player.getEyePosition().distanceTo(hitResult.getLocation());
                }
            }
            return InteractionResult.PASS;
        });
    }

    /** Called every client tick: getting hit or 3 seconds without a hit ends the combo. */
    static void tick(Minecraft mc) {
        LocalPlayer p = mc.player;
        if (p == null) {
            combo = 0;
            lastReach = -1;
            return;
        }
        if (p.hurtTime > lastHurtTime) {
            combo = 0;
        }
        lastHurtTime = p.hurtTime;
        if (combo > 0 && System.currentTimeMillis() - lastHit > COMBO_TIMEOUT_MS) {
            combo = 0;
        }
    }

    static String combo() {
        return String.valueOf(combo);
    }

    static String reach() {
        return lastReach < 0 ? "-" : String.format(Locale.ROOT, "%.2f m", lastReach);
    }
}
