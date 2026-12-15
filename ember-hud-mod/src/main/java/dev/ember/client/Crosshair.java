package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;

/** Ember's own crosshair: drawn in place of the game's one unless the style is "Game default". */
final class Crosshair {
    static final String[] STYLES = {"Game default", "Cross", "Dot", "Cross and dot", "Circle", "Circle and dot", "T shape", "Square"};
    static final String[] COLOR_NAMES = {"White", "Ember orange", "Red", "Green", "Cyan", "Yellow", "Pink", "Purple"};
    static final int[] COLORS = {0xFFFFFFFF, 0xFFFF8A3D, 0xFFFF4040, 0xFF5CFF7A, 0xFF4DE1FF, 0xFFFFE04D, 0xFFFF7AC8, 0xFFB98CFF};
    private static final int OUTLINE = 0xC0000000;

    private Crosshair() {
    }

    static boolean custom() {
        return EmberConfig.get().crosshairStyle > 0;
    }

    /** Draws the crosshair where the game would. Returns false when the game's own one should be drawn. */
    static boolean render(GuiGraphicsExtractor g) {
        EmberConfig c = EmberConfig.get();
        if (c.crosshairStyle <= 0) {
            return false;
        }
        Minecraft mc = Minecraft.getInstance();
        LocalPlayer player = mc.player;
        if (player == null || !mc.options.getCameraType().isFirstPerson() || player.isSpectator()) {
            return true;
        }
        int cx = mc.getWindow().getGuiScaledWidth() / 2;
        int cy = mc.getWindow().getGuiScaledHeight() / 2;
        int color = COLORS[Math.floorMod(c.crosshairColor, COLORS.length)];
        int size = Math.max(1, c.crosshairSize);
        int gap = Math.max(0, c.crosshairGap);
        int t = Math.max(1, c.crosshairThickness);
        boolean outline = c.crosshairOutline;
        int lo = -(t / 2);
        int hi = lo + t;

        switch (c.crosshairStyle) {
            case 1 -> cross(g, cx, cy, size, gap, lo, hi, color, outline, true);
            case 2 -> dot(g, cx, cy, lo, hi, color, outline);
            case 3 -> {
                cross(g, cx, cy, size, gap, lo, hi, color, outline, true);
                dot(g, cx, cy, lo, hi, color, outline);
            }
            case 4 -> circle(g, cx, cy, size + gap, t, color, outline);
            case 5 -> {
                circle(g, cx, cy, size + gap, t, color, outline);
                dot(g, cx, cy, lo, hi, color, outline);
            }
            case 6 -> cross(g, cx, cy, size, gap, lo, hi, color, outline, false);
            case 7 -> square(g, cx, cy, size + gap, t, color, outline);
            default -> {
                return false;
            }
        }

        // The attack cooldown bar, which the game's crosshair would show.
        if (c.crosshairCooldown) {
            float charge = player.getAttackStrengthScale(0.0f);
            if (charge < 1.0f) {
                int w = 16;
                int y = cy + size + gap + 4;
                g.fill(cx - w / 2, y, cx + w / 2, y + 2, 0x80000000);
                g.fill(cx - w / 2, y, cx - w / 2 + Math.round(w * charge), y + 2, color);
            }
        }
        return true;
    }

    private static void rect(GuiGraphicsExtractor g, int x1, int y1, int x2, int y2, int color, boolean outline) {
        if (outline) {
            g.fill(x1 - 1, y1 - 1, x2 + 1, y2 + 1, OUTLINE);
        }
        g.fill(x1, y1, x2, y2, color);
    }

    private static void cross(GuiGraphicsExtractor g, int cx, int cy, int size, int gap, int lo, int hi, int color,
                              boolean outline, boolean top) {
        int a = gap + (gap == 0 ? 0 : 1);
        if (gap == 0) {
            // One horizontal and one vertical bar through the middle.
            rect(g, cx - size, cy + lo, cx + size + 1, cy + hi, color, outline);
            rect(g, cx + lo, top ? cy - size : cy, cx + hi, cy + size + 1, color, outline);
            return;
        }
        rect(g, cx - a - size + 1, cy + lo, cx - a + 1, cy + hi, color, outline);   // left
        rect(g, cx + a, cy + lo, cx + a + size, cy + hi, color, outline);           // right
        if (top) {
            rect(g, cx + lo, cy - a - size + 1, cx + hi, cy - a + 1, color, outline); // top
        }
        rect(g, cx + lo, cy + a, cx + hi, cy + a + size, color, outline);           // bottom
    }

    private static void dot(GuiGraphicsExtractor g, int cx, int cy, int lo, int hi, int color, boolean outline) {
        rect(g, cx + lo, cy + lo, cx + hi, cy + hi, color, outline);
    }

    private static void circle(GuiGraphicsExtractor g, int cx, int cy, int r, int t, int color, boolean outline) {
        r = Math.max(2, r);
        if (outline) {
            ring(g, cx, cy, r + 1, t + 2, OUTLINE);
        }
        ring(g, cx, cy, r, t, color);
    }

    /** A ring drawn as a pixel per step, so it stays round at any size. */
    private static void ring(GuiGraphicsExtractor g, int cx, int cy, int r, int t, int color) {
        int steps = Math.max(16, r * 8);
        for (int i = 0; i < steps; i++) {
            double ang = 2 * Math.PI * i / steps;
            for (int k = 0; k < t; k++) {
                double rr = r - k + 0.5;
                int x = cx + (int) Math.floor(Math.cos(ang) * rr);
                int y = cy + (int) Math.floor(Math.sin(ang) * rr);
                g.fill(x, y, x + 1, y + 1, color);
            }
        }
    }

    private static void square(GuiGraphicsExtractor g, int cx, int cy, int r, int t, int color, boolean outline) {
        r = Math.max(2, r);
        rect(g, cx - r, cy - r, cx + r + 1, cy - r + t, color, outline);
        rect(g, cx - r, cy + r + 1 - t, cx + r + 1, cy + r + 1, color, outline);
        rect(g, cx - r, cy - r + t, cx - r + t, cy + r + 1 - t, color, outline);
        rect(g, cx + r + 1 - t, cy - r + t, cx + r + 1, cy + r + 1 - t, color, outline);
    }
}
