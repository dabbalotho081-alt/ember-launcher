package dev.ember.client;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalDateTime;
import java.time.format.DateTimeFormatter;
import java.util.Arrays;
import java.util.Locale;

/**
 * Ember's FPS benchmark. It turns the camera slowly for 30 seconds (after 3 seconds to settle),
 * times every frame and reports the average FPS and the "lows": 1% low is the FPS of the slowest
 * 1% of frames, which is what you feel as stutter. Results are kept in config/ember-benchmarks.json,
 * which the launcher's "Optimize for my PC" window also shows.
 */
public final class Benchmark {
    private static final long WARMUP_NS = 3_000_000_000L;
    private static final long RUN_NS = 30_000_000_000L;
    private static final float DEGREES_PER_SECOND = 12f;
    private static final int KEEP = 20;
    private static final Gson GSON = new GsonBuilder().setPrettyPrinting().create();

    private static boolean running;
    private static long start;
    private static long last;
    private static float startYaw;
    private static float startPitch;
    private static long[] frames = new long[8192];
    private static int count;

    /** Text shown on screen while running and for a while after. */
    private static String status = "";
    private static long statusUntil;
    private static String lastResult = "";

    private Benchmark() {
    }

    static boolean running() {
        return running;
    }

    static String lastResult() {
        if (lastResult.isEmpty()) {
            lastResult = readLast();
        }
        return lastResult;
    }

    static void start(Minecraft mc) {
        LocalPlayer p = mc.player;
        if (p == null) {
            return;
        }
        mc.gui.setScreen(null);
        running = true;
        start = System.nanoTime();
        last = 0;
        count = 0;
        startYaw = p.getYRot();
        startPitch = p.getXRot();
        status = "Benchmark running: keep your hands off the mouse";
        statusUntil = Long.MAX_VALUE;
        EmberClient.LOGGER.info("FPS benchmark started");
    }

    static void cancel(String why) {
        if (!running) {
            return;
        }
        running = false;
        status = "Benchmark stopped: " + why;
        statusUntil = System.currentTimeMillis() + 6000;
    }

    /** Called at the start of every frame. */
    public static void onFrame() {
        if (!running) {
            return;
        }
        Minecraft mc = Minecraft.getInstance();
        LocalPlayer p = mc.player;
        if (p == null) {
            cancel("you left the world");
            return;
        }
        if (mc.gui.screen() != null) {
            cancel("a menu was opened");
            return;
        }
        long now = System.nanoTime();
        long since = now - start;
        float yaw = startYaw + (float) (since / 1e9 * DEGREES_PER_SECOND);
        p.setYRot(yaw);
        p.yRotO = yaw;
        p.setXRot(startPitch);
        p.xRotO = startPitch;
        if (last != 0 && since > WARMUP_NS) {
            if (count == frames.length) {
                frames = Arrays.copyOf(frames, frames.length * 2);
            }
            frames[count++] = now - last;
        }
        last = now;
        if (since <= WARMUP_NS) {
            status = "Benchmark: getting ready...";
        } else {
            long left = (WARMUP_NS + RUN_NS - since) / 1_000_000_000L + 1;
            status = "Benchmark: " + left + " s left, keep your hands off the mouse";
        }
        if (since >= WARMUP_NS + RUN_NS) {
            finish(mc);
        }
    }

    private static void finish(Minecraft mc) {
        running = false;
        if (count < 30) {
            status = "Benchmark: too few frames to measure";
            statusUntil = System.currentTimeMillis() + 6000;
            return;
        }
        long[] sorted = Arrays.copyOf(frames, count);
        Arrays.sort(sorted);
        long total = 0;
        for (int i = 0; i < count; i++) {
            total += frames[i];
        }
        double avg = count / (total / 1e9);
        double low1 = lowFps(sorted, 0.01);
        double low01 = lowFps(sorted, 0.001);
        double min = 1e9 / sorted[count - 1];
        double max = 1e9 / sorted[0];
        lastResult = String.format(Locale.ROOT, "%.0f FPS average, %.0f at the 1%% low, %.0f at the 0.1%% low", avg, low1, low01);
        status = "Benchmark done: " + lastResult;
        statusUntil = System.currentTimeMillis() + 15000;
        EmberClient.LOGGER.info("FPS benchmark: {} (min {}, max {}, {} frames)", lastResult,
                Math.round(min), Math.round(max), count);
        save(mc, avg, low1, low01, min, max);
    }

    /** Average FPS over the slowest share of frames (0.01 for the 1% low). */
    private static double lowFps(long[] sorted, double share) {
        int n = Math.max(1, (int) Math.round(sorted.length * share));
        long sum = 0;
        for (int i = sorted.length - n; i < sorted.length; i++) {
            sum += sorted[i];
        }
        return 1e9 / (sum / (double) n);
    }

    private static Path file() {
        return FabricLoader.getInstance().getConfigDir().resolve("ember-benchmarks.json");
    }

    private static void save(Minecraft mc, double avg, double low1, double low01, double min, double max) {
        try {
            JsonObject r = new JsonObject();
            r.addProperty("when", LocalDateTime.now().format(DateTimeFormatter.ISO_LOCAL_DATE_TIME).substring(0, 16));
            r.addProperty("average", Math.round(avg));
            r.addProperty("low1", Math.round(low1));
            r.addProperty("low01", Math.round(low01));
            r.addProperty("min", Math.round(min));
            r.addProperty("max", Math.round(max));
            r.addProperty("graphics", GpuInfo.name());
            r.addProperty("renderDistance", mc.options.renderDistance().get());
            r.addProperty("fsr", Upscaling.enabled() ? Upscaling.quality() + "%" : "off");
            r.addProperty("frameGen", FrameGen.available() ? FrameGen.MODE_NAMES[FrameGen.modeIndex()] : "none");
            r.addProperty("antiLag", EmberConfig.get().antiLag);
            r.addProperty("shaders", ShaderLink.inUse());
            JsonArray runs = new JsonArray();
            runs.add(r);
            Path f = file();
            if (Files.isRegularFile(f)) {
                JsonObject old = JsonParser.parseString(Files.readString(f, StandardCharsets.UTF_8)).getAsJsonObject();
                if (old.has("runs")) {
                    for (var e : old.getAsJsonArray("runs")) {
                        if (runs.size() < KEEP) {
                            runs.add(e);
                        }
                    }
                }
            }
            JsonObject root = new JsonObject();
            root.add("runs", runs);
            Files.writeString(f, GSON.toJson(root), StandardCharsets.UTF_8);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't save the benchmark result", t);
        }
    }

    private static String readLast() {
        try {
            Path f = file();
            if (!Files.isRegularFile(f)) {
                return "";
            }
            JsonObject root = JsonParser.parseString(Files.readString(f, StandardCharsets.UTF_8)).getAsJsonObject();
            JsonObject r = root.getAsJsonArray("runs").get(0).getAsJsonObject();
            return r.get("average").getAsLong() + " FPS average, " + r.get("low1").getAsLong() + " at the 1% low";
        } catch (Throwable t) {
            return "";
        }
    }

    /** Draws the benchmark line at the top centre of the screen. */
    static void render(GuiGraphicsExtractor g, Font font, int screenW) {
        if (status.isEmpty() || System.currentTimeMillis() > statusUntil) {
            return;
        }
        int w = font.width(status);
        int x = screenW / 2 - w / 2;
        int y = 22;
        g.fill(x - 4, y - 3, x + w + 4, y + font.lineHeight + 1, 0xC0101014);
        g.text(font, status, x, y, running ? 0xFFFFFFFF : 0xFFFFB066, true);
    }
}
