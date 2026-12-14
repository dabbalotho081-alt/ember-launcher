package dev.ember.client;

import net.fabricmc.loader.api.FabricLoader;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * FSR upscaling through the open-source Super Resolution mod (GPL-3.0), which the 26.2 Max profile
 * includes. The game draws at a lower resolution and FSR scales it up to your screen. Ember only
 * switches that mod's own settings; reflection keeps Ember working when the mod isn't installed.
 */
final class Upscaling {
    private static final String CONFIG = "io.homo.superresolution.common.config.SuperResolutionConfig";
    private static final String REGISTRY = "io.homo.superresolution.api.registry.AlgorithmRegistry";

    /** Render resolution as a percentage of your screen. 100% only smooths edges. */
    static final int[] QUALITY = {50, 59, 67, 77, 87, 100};

    private static Class<?> config;
    private static boolean firstRunDone;

    private Upscaling() {
    }

    static boolean available() {
        if (config != null) {
            return true;
        }
        if (!FabricLoader.getInstance().isModLoaded("super_resolution")) {
            return false;
        }
        try {
            config = Class.forName(CONFIG);
            return true;
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Super Resolution is installed but Ember can't reach its settings", t);
            return false;
        }
    }

    /**
     * The first time Ember sees the mod, it picks FSR at 67% and leaves upscaling off,
     * so nothing changes until you turn it on.
     */
    static void firstRun(EmberConfig cfg) {
        if (firstRunDone || cfg.upscalingSetUp || !available()) {
            firstRunDone = true;
            return;
        }
        firstRunDone = true;
        try {
            Object fsr = fsrMethods().stream().findFirst().orElse(null);
            if (fsr != null) {
                call("setUpscaleAlgorithm", fsr);
            }
            setRatio(100f / 67f);
            call("setEnableUpscale", false);
            save();
            cfg.upscalingSetUp = true;
            EmberConfig.save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't set up FSR", t);
        }
    }

    static boolean enabled() {
        try {
            return available() && Boolean.TRUE.equals(call("isEnableUpscale"));
        } catch (Throwable t) {
            return false;
        }
    }

    static void setEnabled(boolean on) {
        try {
            if (on) {
                // Make sure an FSR method is picked before turning it on.
                Object current = call("getUpscaleAlgorithm");
                if (current == null || !name(current).toLowerCase(Locale.ROOT).contains("fsr")) {
                    fsrMethods().stream().findFirst().ifPresent(a -> {
                        try {
                            call("setUpscaleAlgorithm", a);
                        } catch (Throwable ignored) {
                        }
                    });
                }
            }
            call("setEnableUpscale", on);
            save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't switch FSR", t);
        }
    }

    /** On or off for this session only (not saved), while shaders are in use. */
    static void setEnabledForSession(boolean on) {
        try {
            call("setEnableUpscale", on);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't switch FSR for this session", t);
        }
    }

    /** Current quality as a percentage of screen resolution. */
    static int quality() {
        try {
            Object r = call("getUpscaleRatio");
            float ratio = r instanceof Float f ? f : 1.5f;
            return Math.round(100f / Math.max(1f, ratio));
        } catch (Throwable t) {
            return 67;
        }
    }

    static int qualityIndex() {
        int q = quality();
        int best = 0;
        for (int i = 1; i < QUALITY.length; i++) {
            if (Math.abs(QUALITY[i] - q) < Math.abs(QUALITY[best] - q)) {
                best = i;
            }
        }
        return best;
    }

    static void setQualityIndex(int i) {
        try {
            setRatio(100f / QUALITY[Math.floorMod(i, QUALITY.length)]);
            save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't change FSR quality", t);
        }
    }

    /** The FSR versions this PC can run, by name, e.g. "FSR 1", "FSR 2". */
    static List<String> methodNames() {
        List<String> out = new ArrayList<>();
        for (Object a : fsrMethods()) {
            out.add(name(a));
        }
        return out;
    }

    static int methodIndex() {
        try {
            Object current = call("getUpscaleAlgorithm");
            List<Object> all = fsrMethods();
            for (int i = 0; i < all.size(); i++) {
                if (all.get(i).equals(current)) {
                    return i;
                }
            }
        } catch (Throwable ignored) {
        }
        return 0;
    }

    static void setMethodIndex(int i) {
        List<Object> all = fsrMethods();
        if (all.isEmpty()) {
            return;
        }
        try {
            call("setUpscaleAlgorithm", all.get(Math.floorMod(i, all.size())));
            save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't change the FSR version", t);
        }
    }

    // ---- Reflection helpers ---------------------------------------------------------------------

    private static List<Object> fsrMethods() {
        List<Object> out = new ArrayList<>();
        try {
            Class<?> reg = Class.forName(REGISTRY);
            Map<?, ?> map = (Map<?, ?>) reg.getMethod("getAlgorithmMap").invoke(null);
            Method supported = null;
            for (Method m : reg.getMethods()) {
                if (m.getName().equals("isAlgorithmSupported") && m.getParameterCount() == 1) {
                    supported = m;
                }
            }
            for (Object desc : map.values()) {
                String id = (String) desc.getClass().getMethod("getId").invoke(desc);
                String code = (String) desc.getClass().getMethod("getCodeName").invoke(desc);
                String text = (id + " " + code + " " + name(desc)).toLowerCase(Locale.ROOT);
                if (!text.contains("fsr")) {
                    continue;
                }
                if (supported != null && !Boolean.TRUE.equals(supported.invoke(null, desc))) {
                    continue;
                }
                out.add(desc);
            }
            out.sort((a, b) -> name(a).compareToIgnoreCase(name(b)));
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't list the FSR versions", t);
        }
        return out;
    }

    private static String name(Object desc) {
        try {
            return (String) desc.getClass().getMethod("getDisplayName").invoke(desc);
        } catch (Throwable t) {
            return "FSR";
        }
    }

    private static void setRatio(float ratio) throws Exception {
        call("setUpscaleRatio", ratio);
        try {
            Field f = config.getField("resolutionChangeCallback");
            Object cb = f.get(null);
            if (cb instanceof Runnable r) {
                r.run();
            }
        } catch (NoSuchFieldException ignored) {
        }
    }

    private static void save() {
        try {
            Object spec = config.getField("SPEC").get(null);
            spec.getClass().getMethod("save").invoke(spec);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't save the FSR settings", t);
        }
    }

    private static Object call(String method, Object... args) throws Exception {
        if (!available()) {
            return null;
        }
        for (Method m : config.getMethods()) {
            if (m.getName().equals(method) && m.getParameterCount() == args.length) {
                return m.invoke(null, args);
            }
        }
        throw new NoSuchMethodException(method);
    }
}
