package dev.ember.client;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.NativeImage;
import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry;
import net.fabricmc.fabric.api.client.rendering.v1.hud.VanillaHudElements;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.texture.DynamicTexture;
import net.minecraft.resources.Identifier;
import org.lwjgl.glfw.GLFW;

/** The few things that differ between Minecraft 26.2 and 26.4. This is the 26.2 copy. */
final class GameVersion {
    static final InputConstants.Type KEYBOARD = InputConstants.Type.KEYSYM;
    static final int KEY_G = GLFW.GLFW_KEY_G;
    static final int KEY_LEFT_ALT = GLFW.GLFW_KEY_LEFT_ALT;
    static final int KEY_F6 = GLFW.GLFW_KEY_F6;
    static final int KEY_F7 = GLFW.GLFW_KEY_F7;

    private GameVersion() {
    }

    static void registerHud(Identifier id) {
        HudElementRegistry.addLast(id, (g, deltaTracker) -> EmberHud.render(g));
    }

    /** Ember's crosshair draws in place of the game's one, unless its style is "Game default". */
    static void replaceCrosshair() {
        HudElementRegistry.replaceElement(VanillaHudElements.CROSSHAIR, game -> (g, deltaTracker) -> {
            if (!Crosshair.render(g)) {
                game.extractRenderState(g, deltaTracker);
            }
        });
    }

    /** Hands the image to the game as a texture. Returns false where this version can't. */
    static boolean registerTexture(Minecraft client, Identifier id, NativeImage image) {
        client.getTextureManager().register(id, new DynamicTexture(() -> "Ember offline skin", image));
        return true;
    }

    /** The world's time of day in ticks, counting up from the first day. */
    static long dayTime(net.minecraft.world.level.Level level) {
        return level.getOverworldClockTime();
    }
}
