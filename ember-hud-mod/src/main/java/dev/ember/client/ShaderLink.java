package dev.ember.client;

import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;

/**
 * Shaders through Iris (LGPL), which the 26.2 Max profile includes. Ember hasn't been tested with
 * shaders and FSR or frame generation at the same time, so while a shader pack is in use it pauses
 * those two for the session and puts them back when shaders go off. Nothing is saved, so your own
 * choices stay as they were. Reflection keeps Ember working without Iris.
 */
final class ShaderLink {
    private static final String API = "net.irisshaders.iris.api.v0.IrisApi";

    private static int timer;
    private static boolean paused;
    private static boolean fsrWasOn;
    private static int frameGenWas = -1;
    private static boolean broken;

    private ShaderLink() {
    }

    static boolean available() {
        return !broken && FabricLoader.getInstance().isModLoaded("iris");
    }

    /** True while Iris is drawing with a shader pack. */
    static boolean inUse() {
        if (!available()) {
            return false;
        }
        try {
            Class<?> api = Class.forName(API);
            Object iris = api.getMethod("getInstance").invoke(null);
            return Boolean.TRUE.equals(api.getMethod("isShaderPackInUse").invoke(iris));
        } catch (Throwable t) {
            broken = true;
            EmberClient.LOGGER.warn("Iris is installed but Ember can't ask it about shaders", t);
            return false;
        }
    }

    static boolean pausedOthers() {
        return paused;
    }

    static void tick(Minecraft mc) {
        if (!available() || ++timer % 20 != 0) {
            return;
        }
        boolean on = inUse();
        if (on && !paused) {
            paused = true;
            fsrWasOn = Upscaling.enabled();
            if (fsrWasOn) {
                Upscaling.setEnabledForSession(false);
            }
            frameGenWas = FrameGen.available() ? FrameGen.modeIndex() : -1;
            if (frameGenWas > 0) {
                FrameGen.pauseForSession();
            }
            EmberClient.LOGGER.info("Shaders are on; pausing FSR and frame generation for now");
        } else if (!on && paused) {
            paused = false;
            if (fsrWasOn) {
                Upscaling.setEnabledForSession(true);
            }
            if (frameGenWas > 0 && !LosslessLink.active()) {
                FrameGen.setModeForSession(frameGenWas);
            }
            EmberClient.LOGGER.info("Shaders are off; FSR and frame generation are back as you set them");
        }
    }
}
