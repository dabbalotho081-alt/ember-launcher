package dev.ember.client;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import net.fabricmc.loader.api.FabricLoader;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

/**
 * "Optimize for my PC" in the Ember launcher writes the video settings into options.txt and leaves
 * config/ember-optimize.json for the settings that live in mods: FSR, frame generation and anti-lag.
 * Ember applies that file once, on the next start, and then deletes it.
 */
final class Optimize {
    private static JsonObject pending;
    private static boolean applied;

    private Optimize() {
    }

    /** At start-up: read the file, and keep the graphics card check from changing the launcher's choices. */
    static void prepare(EmberConfig cfg) {
        Path f = file();
        if (!Files.isRegularFile(f)) {
            return;
        }
        try {
            pending = JsonParser.parseString(Files.readString(f, StandardCharsets.UTF_8)).getAsJsonObject();
            cfg.gpuTierApplied = true;
            EmberConfig.save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't read ember-optimize.json", t);
        }
    }

    /** On the first client tick, after FSR and frame generation have been set up. */
    static void tick(EmberConfig cfg) {
        if (applied || pending == null) {
            return;
        }
        applied = true;
        try {
            if (pending.has("antiLag")) {
                cfg.antiLag = pending.get("antiLag").getAsBoolean();
                EmberConfig.save();
            }
            if (pending.has("fsr") && Upscaling.available() && GpuInfo.fsrCapable()) {
                boolean on = pending.get("fsr").getAsBoolean();
                if (on && pending.has("fsrQuality")) {
                    int want = pending.get("fsrQuality").getAsInt();
                    int best = 0;
                    for (int i = 1; i < Upscaling.QUALITY.length; i++) {
                        if (Math.abs(Upscaling.QUALITY[i] - want) < Math.abs(Upscaling.QUALITY[best] - want)) {
                            best = i;
                        }
                    }
                    Upscaling.setQualityIndex(best);
                }
                Upscaling.setEnabled(on);
            }
            if (pending.has("frameGen") && FrameGen.available() && !LosslessLink.active()) {
                String mode = pending.get("frameGen").getAsString();
                int index = switch (mode) {
                    case "X1_5" -> 1;
                    case "X2" -> 2;
                    default -> 0;
                };
                FrameGen.setModeIndex(index);
                if (pending.has("onlyWhenNeeded")) {
                    FrameGen.setOnlyWhenNeeded(pending.get("onlyWhenNeeded").getAsBoolean());
                }
            }
            EmberClient.LOGGER.info("Applied the launcher's \"Optimize for my PC\" choices: {}", pending);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't apply ember-optimize.json", t);
        }
        try {
            Files.deleteIfExists(file());
        } catch (Throwable ignored) {
        }
    }

    private static Path file() {
        return FabricLoader.getInstance().getConfigDir().resolve("ember-optimize.json");
    }
}
