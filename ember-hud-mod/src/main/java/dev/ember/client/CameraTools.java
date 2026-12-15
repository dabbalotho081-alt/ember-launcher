package dev.ember.client;

import net.minecraft.client.CameraType;
import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.player.LocalPlayer;

/**
 * Full bright, free look and free cam.
 *
 * Full bright: while it is on, the game's lighting reads a brightness far above the slider's top. The real
 * brightness setting is never changed: options.txt and the Video Settings slider keep your own value.
 *
 * Free look: while the key is held the camera swings around your player and your player keeps facing and
 * walking the way it was.
 *
 * Free cam: the camera leaves your player and flies on its own. It only works in your own worlds
 * (singleplayer, or a world you host), because many servers ban players for it. Your player stands still.
 */
public final class CameraTools {
    /** What the lighting reads while full bright is on. The slider's top is 1.0. */
    public static final Double FULL_BRIGHT_GAMMA = 15.0;
    /** Free cam speeds in blocks per second; Sprint makes it three times faster. */
    public static final double[] FREE_CAM_SPEEDS = {5, 10, 20, 40};
    public static final String[] FREE_CAM_SPEED_NAMES = {"Slow", "Normal", "Fast", "Very fast"};

    private static volatile boolean fullBright;
    private static volatile boolean saving;

    private static boolean freeLook;
    private static float lookYaw;
    private static float lookPitch;
    private static CameraType lookSavedType;

    private static boolean freeCam;
    private static double camX;
    private static double camY;
    private static double camZ;
    private static float camYaw;
    private static float camPitch;
    private static CameraType camSavedType;
    private static long lastNanos;

    private static String notice = "";
    private static long noticeUntil;

    private CameraTools() {
    }

    static void init(EmberConfig c) {
        fullBright = c.fullBright;
    }

    // ---- Full bright ----

    public static boolean fullBright() {
        return fullBright;
    }

    public static void setFullBright(boolean on) {
        fullBright = on;
        EmberConfig.get().fullBright = on;
        EmberConfig.save();
    }

    static void toggleFullBright() {
        setFullBright(!fullBright);
        say(fullBright ? "Full bright on" : "Full bright off");
    }

    /** Options#save is running: the real brightness is written, never the full bright one. */
    public static void setSaving(boolean value) {
        saving = value;
    }

    /** Called by OptionInstance#get: true when this is the brightness option and full bright should answer. */
    public static boolean overrideGamma(Object option) {
        if (!fullBright || saving) {
            return false;
        }
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || mc.options == null || option != mc.options.gamma()) {
            return false;
        }
        Screen s = mc.gui == null ? null : mc.gui.screen();
        return s == null || !isOptionsScreen(s);
    }

    private static boolean isOptionsScreen(Screen s) {
        for (Class<?> k = s.getClass(); k != null; k = k.getSuperclass()) {
            if (k.getName().endsWith("OptionsSubScreen")) {
                return true;
            }
        }
        return false;
    }

    /** Ember 0.13 and older set the brightness slider to 1.0 for "Max brightness"; put the old value back once. */
    static void migrate(Minecraft mc, EmberConfig c) {
        if (c.brightMode && mc.options != null) {
            mc.options.gamma().set(c.savedGamma);
            c.brightMode = false;
            c.fullBright = true;
            fullBright = true;
            mc.options.save();
            EmberConfig.save();
        }
    }

    // ---- Free look ----

    static void tickFreeLook(Minecraft mc, boolean held) {
        LocalPlayer p = mc.player;
        boolean want = held && EmberConfig.get().freeLookEnabled && p != null && !freeCam;
        if (want && !freeLook) {
            lookYaw = p.getYRot();
            lookPitch = p.getXRot();
            lookSavedType = mc.options.getCameraType();
            freeLook = true;
        } else if (!want && freeLook) {
            freeLook = false;
            if (lookSavedType != null) {
                mc.options.setCameraType(lookSavedType);
            }
            lookSavedType = null;
        }
        if (freeLook && mc.options.getCameraType() != CameraType.THIRD_PERSON_BACK) {
            mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);
        }
    }

    // ---- Free cam ----

    public static boolean freeCamActive() {
        return freeCam;
    }

    static void toggleFreeCam(Minecraft mc) {
        if (freeCam) {
            stopFreeCam(mc);
            say("Free cam off");
            return;
        }
        LocalPlayer p = mc.player;
        if (p == null) {
            return;
        }
        if (!EmberConfig.get().freeCamEnabled) {
            say("Free cam is turned off in Ember options");
            return;
        }
        if (!mc.hasSingleplayerServer()) {
            say("Free cam only works in your own worlds");
            return;
        }
        if (freeLook) {
            tickFreeLook(mc, false);
        }
        camX = p.getX();
        camY = p.getY() + p.getEyeHeight();
        camZ = p.getZ();
        camYaw = p.getYRot();
        camPitch = p.getXRot();
        camSavedType = mc.options.getCameraType();
        mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);
        lastNanos = 0;
        freeCam = true;
        say("Free cam on. Press F6 again to go back");
    }

    static void tickFreeCam(Minecraft mc) {
        if (!freeCam) {
            return;
        }
        if (mc.player == null || !mc.hasSingleplayerServer() || !EmberConfig.get().freeCamEnabled) {
            stopFreeCam(mc);
            return;
        }
        if (mc.options.getCameraType() != CameraType.THIRD_PERSON_BACK) {
            mc.options.setCameraType(CameraType.THIRD_PERSON_BACK);
        }
    }

    private static void stopFreeCam(Minecraft mc) {
        freeCam = false;
        if (camSavedType != null && mc.options != null) {
            mc.options.setCameraType(camSavedType);
        }
        camSavedType = null;
    }

    /** Moves the free camera for this frame from the movement keys. Called from Camera#update. */
    public static void stepFreeCam() {
        long now = System.nanoTime();
        double dt = lastNanos == 0 ? 0 : Math.min(0.1, (now - lastNanos) / 1e9);
        lastNanos = now;
        Minecraft mc = Minecraft.getInstance();
        if (mc.gui.screen() != null) {
            return;
        }
        Options o = mc.options;
        double f = (o.keyUp.isDown() ? 1 : 0) - (o.keyDown.isDown() ? 1 : 0);
        double s = (o.keyLeft.isDown() ? 1 : 0) - (o.keyRight.isDown() ? 1 : 0);
        double u = (o.keyJump.isDown() ? 1 : 0) - (o.keyShift.isDown() ? 1 : 0);
        double len = Math.hypot(f, s);
        if (len > 1) {
            f /= len;
            s /= len;
        }
        int speedIndex = Math.max(0, Math.min(FREE_CAM_SPEEDS.length - 1, EmberConfig.get().freeCamSpeed));
        double step = FREE_CAM_SPEEDS[speedIndex] * (o.keySprint.isDown() ? 3 : 1) * dt;
        double yaw = Math.toRadians(camYaw);
        double sin = Math.sin(yaw);
        double cos = Math.cos(yaw);
        camX += (-sin * f + cos * s) * step;
        camZ += (cos * f + sin * s) * step;
        camY += u * step;
    }

    public static double camX() {
        return camX;
    }

    public static double camY() {
        return camY;
    }

    public static double camZ() {
        return camZ;
    }

    // ---- Shared by both ----

    /** Called by Entity#turn: true when the mouse turned the free camera instead of your player. */
    public static boolean onTurn(Object entity, double dx, double dy) {
        if (!freeCam && !freeLook) {
            return false;
        }
        Minecraft mc = Minecraft.getInstance();
        if (mc == null || entity != mc.player) {
            return false;
        }
        float yaw = (float) (dx * 0.15);
        float pitch = (float) (dy * 0.15);
        if (freeCam) {
            camYaw += yaw;
            camPitch = clampPitch(camPitch + pitch);
        } else {
            lookYaw += yaw;
            lookPitch = clampPitch(lookPitch + pitch);
        }
        return true;
    }

    private static float clampPitch(float pitch) {
        return Math.max(-90f, Math.min(90f, pitch));
    }

    /** The camera's turn left and right, given what the game would use. */
    public static float yaw(float game) {
        return freeCam ? camYaw : freeLook ? lookYaw : game;
    }

    /** The camera's tilt up and down, given what the game would use. */
    public static float pitch(float game) {
        return freeCam ? camPitch : freeLook ? lookPitch : game;
    }

    // ---- On screen ----

    static void say(String text) {
        notice = text;
        noticeUntil = System.currentTimeMillis() + 2500;
    }

    static void render(GuiGraphicsExtractor g, Font font, int screenW) {
        String text = System.currentTimeMillis() <= noticeUntil ? notice : freeCam ? "Free cam" : "";
        if (text.isEmpty()) {
            return;
        }
        int w = font.width(text);
        int x = screenW / 2 - w / 2;
        int y = 36;
        g.fill(x - 4, y - 3, x + w + 4, y + font.lineHeight + 1, 0xC0101014);
        g.text(font, text, x, y, 0xFFFFB066, true);
    }
}
