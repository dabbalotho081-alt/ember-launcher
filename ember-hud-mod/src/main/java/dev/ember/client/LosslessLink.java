package dev.ember.client;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;

import java.nio.file.Files;
import java.nio.file.Path;

/**
 * Lossless Scaling, a separate paid app, can add frames to the game window. When the Ember launcher
 * starts it with the game (config/ember-lossless.json says so), Ember turns its own frame generation
 * off for this session so the two don't stack, and leaves fullscreen, which Lossless Scaling can't capture.
 */
final class LosslessLink {
    private static boolean checked;
    private static boolean active;

    private LosslessLink() {
    }

    static boolean active() {
        return active;
    }

    static void tick(Minecraft mc) {
        if (checked) {
            return;
        }
        checked = true;
        try {
            Path file = FabricLoader.getInstance().getConfigDir().resolve("ember-lossless.json");
            if (Files.isRegularFile(file)) {
                JsonObject o = JsonParser.parseString(Files.readString(file)).getAsJsonObject();
                active = o.has("active") && o.get("active").getAsBoolean();
            }
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't read ember-lossless.json", t);
        }
        if (!active) {
            return;
        }
        EmberClient.LOGGER.info("Lossless Scaling was started with the game; pausing Ember's own frame generation");
        FrameGen.pauseForSession();
        try {
            if (mc.options.fullscreen().get()) {
                mc.options.fullscreen().set(false);
            }
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't leave fullscreen for Lossless Scaling", t);
        }
    }
}
