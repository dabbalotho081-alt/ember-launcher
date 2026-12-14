package dev.ember.client;

import com.mojang.blaze3d.platform.InputConstants;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.rendering.v1.hud.HudElementRegistry;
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
 * Right Shift opens the Ember options menu, C (held) zooms, B adds a waypoint, N opens the waypoint list.
 * The HUD itself makes no network calls; Hosting only changes your own open-to-LAN world.
 */
public final class EmberClient implements ClientModInitializer {
    public static final String MOD_ID = "emberclient";
    public static final Logger LOGGER = LoggerFactory.getLogger("Ember Client");

    private static KeyMapping settingsKey;
    private static KeyMapping zoomKey;
    private static KeyMapping waypointKey;
    private static KeyMapping waypointListKey;

    public static Identifier id(String path) {
        return Identifier.fromNamespaceAndPath(MOD_ID, path);
    }

    @Override
    public void onInitializeClient() {
        EmberConfig.load();
        Optimize.prepare(EmberConfig.get());
        Hosting.init();
        Combat.init();

        KeyMapping.Category category = KeyMapping.Category.register(id("main"));
        settingsKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.settings", InputConstants.Type.KEYSYM, InputConstants.KEY_RSHIFT, category));
        zoomKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.zoom", InputConstants.Type.KEYSYM, InputConstants.KEY_C, category));
        waypointKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.waypoint", InputConstants.Type.KEYSYM, InputConstants.KEY_B, category));
        waypointListKey = KeyMappingHelper.registerKeyMapping(new KeyMapping(
                "key.emberclient.waypoints", InputConstants.Type.KEYSYM, InputConstants.KEY_N, category));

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
        });

        // An "Ember" button in the top left corner of the pause menu opens the options menu.
        ScreenEvents.AFTER_INIT.register((client, screen, width, height) -> {
            if (screen instanceof PauseScreen && EmberConfig.get().pauseMenuButton) {
                Screens.getWidgets(screen).add(Button.builder(Component.literal("Ember options"),
                        b -> client.gui.setScreen(new EmberMenuScreen(screen))).bounds(4, 4, 90, 20).build());
            }
        });

        HudElementRegistry.addLast(id("hud"), EmberHud::render);
        LOGGER.info("Ember Client loaded");
    }

    /** True while the zoom key is held and zoom is enabled in settings. */
    public static boolean isZooming() {
        return zoomKey != null && EmberConfig.get().zoomEnabled && zoomKey.isDown();
    }
}
