package dev.ember.client;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import net.fabricmc.loader.api.FabricLoader;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

/** Settings, saved as JSON in .minecraft/config/emberclient.json. */
public final class EmberConfig {
    private static final Gson GSON = new GsonBuilder().setPrettyPrinting().create();
    private static EmberConfig instance = new EmberConfig();

    public boolean showFps = true;
    public boolean showCps = true;
    public boolean showKeystrokes = true;
    public boolean showArmor = true;
    public boolean showCoords = true;
    public boolean showBackground = true;
    public boolean zoomEnabled = true;
    /** Show visible waypoints on the HUD with distance and direction. */
    public boolean showWaypoints = true;
    /** Add a waypoint automatically where you die. */
    public boolean deathWaypoints = true;
    /** Show the Ember build name ("Ember 0.3") in the top right corner. */
    public boolean showVersion = true;
    /** How many times closer zoom brings things: 2, 4 or 6. */
    public int zoomFactor = 4;
    /** ARGB colour of the HUD text. */
    public int textColor = 0xFFFFFFFF;
    /** ARGB colour used for highlights (pressed keys, labels). */
    public int accentColor = 0xFFFF8A3D;

    public static EmberConfig get() {
        return instance;
    }

    private static Path file() {
        return FabricLoader.getInstance().getConfigDir().resolve("emberclient.json");
    }

    public static void load() {
        Path path = file();
        if (Files.exists(path)) {
            try (Reader reader = Files.newBufferedReader(path, StandardCharsets.UTF_8)) {
                EmberConfig loaded = GSON.fromJson(reader, EmberConfig.class);
                if (loaded != null) {
                    instance = loaded;
                }
            } catch (IOException | RuntimeException e) {
                EmberClient.LOGGER.warn("Could not read Ember settings, using defaults", e);
            }
        }
        save();
    }

    public static void save() {
        try {
            Files.createDirectories(file().getParent());
            try (Writer writer = Files.newBufferedWriter(file(), StandardCharsets.UTF_8)) {
                GSON.toJson(instance, writer);
            }
        } catch (IOException e) {
            EmberClient.LOGGER.warn("Could not save Ember settings", e);
        }
    }
}
