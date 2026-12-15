package dev.ember.client;

import com.mojang.blaze3d.platform.InputConstants;
import com.mojang.blaze3d.platform.NativeImage;
import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElement;
import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry;
import net.fabricmc.fabric.api.client.rendering.v1.hud.VanillaHudElements;
import net.minecraft.client.DeltaTracker;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.texture.ExternalTextureProvider;
import net.minecraft.client.renderer.texture.TextureResources;
import net.minecraft.resources.Identifier;

/** The few things that differ between Minecraft 26.2 and 26.4. This is the 26.4 copy (SDL input, new texture API). */
final class GameVersion {
    static final InputConstants.Type KEYBOARD = InputConstants.Type.KEYBOARD;
    static final int KEY_G = InputConstants.KEY_G;
    static final int KEY_LEFT_ALT = InputConstants.KEY_LALT;
    static final int KEY_F6 = InputConstants.KEY_F6;
    static final int KEY_F7 = InputConstants.KEY_F7;

    private GameVersion() {
    }

    static void registerHud(Identifier id) {
        HudElementRegistry.addLast(id, EmberHud::render);
    }

    /** Ember's crosshair draws in place of the game's one, unless its style is "Game default". */
    static void replaceCrosshair() {
        HudElementRegistry.replaceElement(VanillaHudElements.CROSSHAIR, game -> new HudElement() {
            @Override
            public void update(DeltaTracker deltaTracker) {
                game.update(deltaTracker);
            }

            @Override
            public void extractRenderState(GuiGraphicsExtractor g) {
                if (!Crosshair.render(g)) {
                    game.extractRenderState(g);
                }
            }
        });
    }

    /** 26.4 hands textures to the game through a provider, so the skin image is uploaded once and wrapped in one. */
    static boolean registerTexture(Minecraft client, Identifier id, NativeImage image) {
        try {
            TextureResources resources = TextureResources.from2dImage(() -> "Ember offline skin", image);
            client.getTextureManager().registerProvider(id, new ExternalTextureProvider(resources));
            return true;
        } catch (RuntimeException e) {
            EmberClient.LOGGER.warn("Couldn't load the offline skin in 26.4", e);
            return false;
        }
    }

    /** The world's time of day in ticks, counting up from the first day. */
    static long dayTime(net.minecraft.world.level.Level level) {
        return level.getOverworldClockTime();
    }
}
