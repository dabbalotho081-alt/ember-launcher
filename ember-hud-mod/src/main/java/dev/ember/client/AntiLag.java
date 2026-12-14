package dev.ember.client;

import org.lwjgl.opengl.GL;
import org.lwjgl.opengl.GL32C;

/**
 * Ember's anti-lag. Normally the game can queue up frames ahead of the graphics card, so what you
 * see was decided a frame or two before. With anti-lag on, each frame starts only once the card
 * has finished the last one, so your mouse and keys are read as late as possible. It works on any
 * graphics card (NVIDIA Reflex itself only exists for NVIDIA cards). It can cost a few FPS.
 */
public final class AntiLag {
    /** Never wait longer than this for the graphics card, so the game can't freeze. */
    private static final long MAX_WAIT_NS = 50_000_000L;

    private static long fence;
    private static boolean broken;

    private AntiLag() {
    }

    /** Called when a frame starts: wait until the graphics card has finished the last frame. */
    public static void frameStart() {
        if (fence == 0) {
            return;
        }
        long f = fence;
        fence = 0;
        try {
            GL32C.glClientWaitSync(f, GL32C.GL_SYNC_FLUSH_COMMANDS_BIT, MAX_WAIT_NS);
            GL32C.glDeleteSync(f);
        } catch (Throwable t) {
            stop(t);
        }
    }

    /** Called when a frame has been sent to the screen: mark the point to wait for. */
    public static void frameEnd() {
        if (broken || !EmberConfig.get().antiLag || !openGl()) {
            return;
        }
        try {
            fence = GL32C.glFenceSync(GL32C.GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        } catch (Throwable t) {
            stop(t);
        }
    }

    /** Anti-lag needs the game's OpenGL renderer (the default). It does nothing on Vulkan. */
    static boolean works() {
        return !broken && openGl();
    }

    private static boolean openGl() {
        try {
            return GL.getCapabilities().OpenGL32;
        } catch (Throwable t) {
            return false;
        }
    }

    private static void stop(Throwable t) {
        broken = true;
        fence = 0;
        EmberClient.LOGGER.warn("Anti-lag turned itself off", t);
    }
}
