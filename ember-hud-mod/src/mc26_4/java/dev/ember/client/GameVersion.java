package dev.ember.client;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.NativeImage;
import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry;
import net.minecraft.client.Minecraft;
import net.minecraft.resources.Identifier;

/** The few things that differ between Minecraft 26.2 and 26.4. This is the 26.4 copy (SDL input, new texture API). */
final class GameVersion {
    static final InputConstants.Type KEYBOARD = InputConstants.Type.KEYBOARD;
    static final int KEY_G = InputConstants.KEY_G;
    static final int KEY_LEFT_ALT = InputConstants.KEY_LALT;
    static final int KEY_F6 = InputConstants.KEY_F6;

    private GameVersion() {
    }

    static void registerHud(Identifier id) {
        HudElementRegistry.addLast(id, EmberHud::render);
    }

    /** 26.4 replaced the simple texture class Ember used, so offline skins aren't shown here yet. */
    static boolean registerTexture(Minecraft client, Identifier id, NativeImage image) {
        image.close();
        EmberClient.LOGGER.info("Offline skins aren't supported in the 26.4 profile yet");
        return false;
    }
}
