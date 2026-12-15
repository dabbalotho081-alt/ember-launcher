package dev.ember.client;

import com.mojang.blaze3d.platform.InputConstants;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.screen.v1.ScreenEvents;
import net.fabricmc.fabric.api.client.screen.v1.Screens;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.PauseScreen;
import net.minecraft.network.chat.Component;
import net.minecraft.resources.Identifier;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

/**
 * Ember Client entry point. Registers the HUD layer and two keys:
 * Right Shift opens the Ember options menu, C (held) zooms, B adds a waypoint, N opens the waypoint list,
 * G turns full bright on and off, Left Alt (held) is free look and F6 turns free cam on and off.
 * The HUD itself makes no network calls; Hosting only changes your own open-to-LAN world.
 */
public final class EmberClient implements ClientModInitializer {
    public static final String MOD_ID = "emberclient";
    public static final Logger LOGGER = LoggerFactory.getLogger("Ember Client");

    private static KeyMapping settingsKey;
    private static KeyMapping zoomKey;
    private static KeyMapping waypointKey;
    private static KeyMapping waypointListKey;
    private static KeyMapping fullBrightKey;
    private static KeyMapping freeLookKey;
    private static KeyMapping freeCamKey;
    private static KeyMapping copyCoordsKey;
    private static boolean migrated;

    public static Identifier id(String path) {
        return Identifier.fromNamespaceAndPath(MOD_ID, path);
    }

    @Override
    public void onInitializeClient() {
        EmberConfig.load();
        Optimize.prepare(EmberConfig.get());
        CameraTools.init(EmberConfig.get());
        Hosting.init();
        Combat.init();

        KeyMapping.Category category = KeyMapping.Category.register(id("main"));
        settingsKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.settings", GameVersion.KEYBOARD, InputConstants.KEY_RSHIFT, category));
        zoomKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.zoom", GameVersion.KEYBOARD, InputConstants.KEY_C, category));
        waypointKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.waypoint", GameVersion.KEYBOARD, InputConstants.KEY_B, category));
        waypointListKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.waypoints", GameVersion.KEYBOARD, InputConstants.KEY_N, category));
        fullBrightKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.fullbright", GameVersion.KEYBOARD, GameVersion.KEY_G, category));
        freeLookKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.freelook", GameVersion.KEYBOARD, GameVersion.KEY_LEFT_ALT, category));
        freeCamKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.freecam", GameVersion.KEYBOARD, GameVersion.KEY_F6, category));
        copyCoordsKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.copycoords", GameVersion.KEYBOARD, GameVersion.KEY_F7, category));

        ClientTickEvents.END_CLIENT_TICK.register(client -> {
            while (settingsKey.consumeClick()) {
                if (client.gui.screen() == null) {
                    client.gui.setScreen(new EmberMenuScreen(null));
                }
            }
            while (waypointKey.consumeClick()) {
                if (client.gui.screen() == null) {
                    Waypoints.addManual(client);
                }
            }
            while (waypointListKey.consumeClick()) {
                if (client.gui.screen() == null) {
                    client.gui.setScreen(new WaypointScreen(null));
                }
            }
            if (!migrated && client.options != null) {
                migrated = true;
                CameraTools.migrate(client, EmberConfig.get());
            }
            while (fullBrightKey.consumeClick()) {
                if (client.gui.screen() == null) {
                    CameraTools.toggleFullBright();
                }
            }
            while (freeCamKey.consumeClick()) {
                if (client.gui.screen() == null) {
                    CameraTools.toggleFreeCam(client);
                }
            }
            while (copyCoordsKey.consumeClick()) {
                if (client.gui.screen() == null && client.player != null) {
                    String xyz = client.player.getBlockX() + " " + client.player.getBlockY() + " " + client.player.getBlockZ();
                    client.keyboardHandler.setClipboard(xyz);
                    CameraTools.say("Copied " + xyz);
                }
            }
            CameraTools.tickFreeLook(client, freeLookKey.isDown() && client.gui.screen() == null);
            CameraTools.tickFreeCam(client);
            GpuInfo.tick(client, EmberConfig.get());
            OfflineSkin.tick(client);
            Combat.tick(client);
            Upscaling.firstRun(EmberConfig.get());
            FrameGen.firstRun(EmberConfig.get());
            Optimize.tick(EmberConfig.get());
            LosslessLink.tick(client);
            ShaderLink.tick(client);
            Waypoints.tick(client);
            Minimap.tick(client);
            EmberHud.tick(client);
            Pickups.tick(client);
        });

        // An "Ember" button in the top left corner of the pause menu opens the options menu.
        ScreenEvents.AFTER_INIT.register((client, screen, width, height) -> {
            if (screen instanceof PauseScreen && EmberConfig.get().pauseMenuButton) {
                Screens.getWidgets(screen).add(Button.builder(Component.literal("Ember options"),
                        b -> client.gui.setScreen(new EmberMenuScreen(screen))).bounds(4, 4, 90, 20).build());
            }
        });

        GameVersion.registerHud(id("hud"));
        GameVersion.replaceCrosshair();
        LOGGER.info("Ember Client loaded");
    }

    /** True while the zoom key is held and zoom is enabled in settings. */
    public static boolean isZooming() {
        return zoomKey != null && EmberConfig.get().zoomEnabled && zoomKey.isDown();
    }
}
