package dev.ember.client;

import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import org.lwjgl.opengl.GL;
import org.lwjgl.opengl.GL11C;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Locale;
import java.util.regex.Pattern;

/**
 * Which graphics card the game runs on, so Ember can suit its settings to it. Integrated graphics
 * (Intel Iris Xe and UHD, AMD Radeon Graphics in a Ryzen laptop) share the PC's RAM and are slower,
 * so on the first start Ember lowers render and simulation distance there. It also writes
 * config/ember-gpu.json, which the Ember launcher reads to leave shared graphics memory free.
 */
final class GpuInfo {
    enum Tier { INTEGRATED, MID, HIGH }

    private static final Pattern INTEL_DISCRETE = Pattern.compile(".*arc.*\\b[ab]\\d{3}.*");
    private static final Pattern AMD_DISCRETE = Pattern.compile(".*\\b(rx|pro|vii|fury)\\b.*");
    private static final Pattern MID_CARDS = Pattern.compile(
            ".*(gtx 16\\d\\d|gtx 10\\d\\d|\\bmx\\d|rx 5\\d\\d\\b|rx 5\\d00|rx 6400|rx 6500|arc.*a3\\d\\d).*");
    private static final Pattern AFMF_CARDS = Pattern.compile(".*rx [6-9]\\d{3}.*");

    private static boolean read;
    private static String vendor = "";
    private static String renderer = "";
    private static boolean gl43 = true;
    private static Tier tier = Tier.HIGH;

    private GpuInfo() {
    }

    /** Reads the card once, on the render thread, and suits the settings to it on first start. */
    static void tick(Minecraft mc, EmberConfig cfg) {
        if (read) {
            return;
        }
        read = true;
        try {
            vendor = text(GL11C.glGetString(GL11C.GL_VENDOR));
            renderer = text(GL11C.glGetString(GL11C.GL_RENDERER));
            gl43 = GL.getCapabilities().OpenGL43;
        } catch (Throwable t) {
            // Vulkan renderer, or no OpenGL context: keep the defaults.
            EmberClient.LOGGER.info("Ember couldn't read the graphics card name");
            return;
        }
        tier = classify(vendor, renderer);
        EmberClient.LOGGER.info("Graphics: {} ({}), tier {}", renderer, vendor, tier);
        write();
        if (!cfg.gpuTierApplied) {
            cfg.gpuTierApplied = true;
            suitSettings(mc);
            EmberConfig.save();
        }
    }

    static Tier classify(String vendor, String renderer) {
        String v = vendor.toLowerCase(Locale.ROOT);
        String r = renderer.toLowerCase(Locale.ROOT);
        boolean intel = v.contains("intel") || r.contains("intel");
        boolean amd = v.contains("amd") || v.startsWith("ati ") || r.contains("radeon");
        if (intel && !INTEL_DISCRETE.matcher(r).matches()) {
            return Tier.INTEGRATED;
        }
        if (amd && !AMD_DISCRETE.matcher(r).matches()) {
            return Tier.INTEGRATED;
        }
        if (MID_CARDS.matcher(r).matches()) {
            return Tier.MID;
        }
        return Tier.HIGH;
    }

    /** Lowers distances once, only if they're above what the card handles well. */
    private static void suitSettings(Minecraft mc) {
        int render = tier == Tier.INTEGRATED ? 12 : tier == Tier.MID ? 16 : 0;
        int sim = tier == Tier.INTEGRATED ? 8 : tier == Tier.MID ? 10 : 0;
        if (render == 0) {
            return;
        }
        try {
            if (mc.options.renderDistance().get() > render) {
                mc.options.renderDistance().set(render);
            }
            if (mc.options.simulationDistance().get() > sim) {
                mc.options.simulationDistance().set(sim);
            }
            mc.options.save();
            EmberClient.LOGGER.info("Suited render distance {} and simulation distance {} to this graphics card",
                    render, sim);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't suit the video settings to this graphics card", t);
        }
    }

    private static void write() {
        try {
            Path file = FabricLoader.getInstance().getConfigDir().resolve("ember-gpu.json");
            String json = "{\n  \"vendor\": \"" + esc(vendor) + "\",\n  \"renderer\": \"" + esc(renderer)
                    + "\",\n  \"tier\": \"" + tier.name().toLowerCase(Locale.ROOT) + "\",\n  \"integrated\": "
                    + (tier == Tier.INTEGRATED) + "\n}\n";
            Files.writeString(file, json, StandardCharsets.UTF_8);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't write ember-gpu.json", t);
        }
    }

    /** The card's name for the Video tab, e.g. "Intel(R) Iris(R) Xe Graphics". */
    static String name() {
        if (renderer.isEmpty()) {
            return "unknown";
        }
        String n = renderer.replaceAll("/PCIe.*|/SSE2|\\(TM\\)|\\(R\\)", "").replaceAll("\\s+", " ").trim();
        return n.length() > 34 ? n.substring(0, 33) + "..." : n;
    }

    static Tier tier() {
        return tier;
    }

    /**
     * A rough guess of FPS with Ember's mods at the distance Ember suits to this card, from typical
     * results for cards of this class. Real FPS depends on the CPU, RAM, settings and the world.
     */
    static String estimate() {
        if (renderer.isEmpty()) {
            return "";
        }
        return switch (tier) {
            case INTEGRATED -> "Rough guess: 60-120 FPS at 12 chunks";
            case MID -> "Rough guess: 120-250 FPS at 16 chunks";
            case HIGH -> "Rough guess: 200-500 FPS at 24 chunks";
        };
    }

    /** FSR (Super Resolution) needs OpenGL 4.3. */
    static boolean fsrCapable() {
        return gl43;
    }

    /** AMD Fluid Motion Frames 2 runs on Radeon RX 6000 cards and newer. */
    static boolean afmfCapable() {
        return AFMF_CARDS.matcher(renderer.toLowerCase(Locale.ROOT)).matches();
    }

    private static String text(String s) {
        return s == null ? "" : s;
    }

    private static String esc(String s) {
        return s.replace("\\", "\\\\").replace("\"", "\\\"");
    }
}
