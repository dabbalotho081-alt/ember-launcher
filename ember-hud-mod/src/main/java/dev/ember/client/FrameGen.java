package dev.ember.client;

import net.fabricmc.loader.api.FabricLoader;

import java.lang.reflect.Field;

/**
 * Frame generation through the open-source Blend Frames mod (MIT), which the 26.2 Max profile
 * includes. It shows a generated in-between frame after each real one, on any graphics card.
 * Ember only switches that mod's own settings; reflection keeps Ember working without it.
 */
final class FrameGen {
    private static final String CONFIG = "dev.blendframes.BlendConfig";
    private static final String MODE = "dev.blendframes.BlendMode";

    /** Blend Frames' own mode names, in the order Ember shows them. */
    private static final String[] MODES = {"OFF", "X1_5", "X2"};
    static final String[] MODE_NAMES = {"Off", "1.5x", "2x"};

    private static Class<?> config;
    private static boolean firstRunDone;

    private FrameGen() {
    }

    static boolean available() {
        if (config != null) {
            return true;
        }
        if (!FabricLoader.getInstance().isModLoaded("blendframes")) {
            return false;
        }
        try {
            config = Class.forName(CONFIG);
            return true;
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Blend Frames is installed but Ember can't reach its settings", t);
            return false;
        }
    }

    /**
     * The first time Ember sees the mod, it leaves frame generation off and sets it to work only
     * when the game can't keep up with your monitor, so nothing changes until you turn it on.
     */
    static void firstRun(EmberConfig cfg) {
        if (firstRunDone || cfg.frameGenSetUp || !available()) {
            firstRunDone = true;
            return;
        }
        firstRunDone = true;
        try {
            setField("mode", mode("OFF"));
            setField("auto", true);
            save();
            cfg.frameGenSetUp = true;
            EmberConfig.save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't set up frame generation", t);
        }
    }

    /** Off for this session only (not saved), while Lossless Scaling adds the frames instead. */
    static void pauseForSession() {
        if (!available()) {
            return;
        }
        try {
            setField("mode", mode("OFF"));
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't pause frame generation", t);
        }
    }

    /** Puts a mode back for this session only (not saved). */
    static void setModeForSession(int i) {
        if (!available()) {
            return;
        }
        try {
            setField("mode", mode(MODES[Math.floorMod(i, MODES.length)]));
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't restore frame generation", t);
        }
    }

    static int modeIndex() {
        try {
            Object m = field("mode").get(null);
            String name = m == null ? "OFF" : ((Enum<?>) m).name();
            for (int i = 0; i < MODES.length; i++) {
                if (MODES[i].equals(name)) {
                    return i;
                }
            }
        } catch (Throwable ignored) {
        }
        return 0;
    }

    static void setModeIndex(int i) {
        try {
            setField("mode", mode(MODES[Math.floorMod(i, MODES.length)]));
            save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't change frame generation", t);
        }
    }

    /** "Only when needed": generate frames only while real FPS is below the monitor's refresh rate. */
    static boolean onlyWhenNeeded() {
        try {
            return Boolean.TRUE.equals(field("auto").get(null));
        } catch (Throwable t) {
            return true;
        }
    }

    static void setOnlyWhenNeeded(boolean on) {
        try {
            setField("auto", on);
            save();
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't change frame generation", t);
        }
    }

    // ---- Reflection helpers ---------------------------------------------------------------------

    @SuppressWarnings({"unchecked", "rawtypes"})
    private static Object mode(String name) throws ClassNotFoundException {
        return Enum.valueOf((Class) Class.forName(MODE), name);
    }

    private static Field field(String name) throws NoSuchFieldException {
        return config.getField(name);
    }

    private static void setField(String name, Object value) throws ReflectiveOperationException {
        field(name).set(null, value);
    }

    private static void save() throws ReflectiveOperationException {
        config.getMethod("save").invoke(null);
    }
}
