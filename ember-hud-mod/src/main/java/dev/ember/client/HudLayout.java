package dev.ember.client;

import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;

/**
 * Where each part of the Ember HUD sits. Each part is drawn at its normal place and then moved by the offset
 * saved in the config, so the HUD editor only has to remember how far you dragged it.
 */
final class HudLayout {
    enum Part {
        INFO("Info lines and keys"),
        COMPASS("Compass"),
        WAYPOINTS("Waypoints"),
        TOP_RIGHT("Build name, minimap and effects"),
        ARMOR("Armor and items"),
        WARNINGS("Warnings"),
        PICKUPS("Item pickups");

        final String label;

        Part(String label) {
            this.label = label;
        }
    }

    private static final int[][] BOUNDS = new int[Part.values().length][4];
    private static Part current;

    private HudLayout() {
    }

    static void beginFrame() {
        for (int[] b : BOUNDS) {
            b[0] = Integer.MAX_VALUE;
            b[1] = Integer.MAX_VALUE;
            b[2] = Integer.MIN_VALUE;
            b[3] = Integer.MIN_VALUE;
        }
    }

    static void push(GuiGraphicsExtractor g, Part part) {
        current = part;
        int[] o = offset(part);
        g.pose().pushMatrix();
        g.pose().translate(o[0], o[1]);
    }

    static void pop(GuiGraphicsExtractor g) {
        g.pose().popMatrix();
        current = null;
    }

    /** Called by the HUD's drawing code with each rectangle it draws, at its normal (unmoved) place. */
    static void mark(int x1, int y1, int x2, int y2) {
        if (current == null) {
            return;
        }
        int[] b = BOUNDS[current.ordinal()];
        b[0] = Math.min(b[0], Math.min(x1, x2));
        b[1] = Math.min(b[1], Math.min(y1, y2));
        b[2] = Math.max(b[2], Math.max(x1, x2));
        b[3] = Math.max(b[3], Math.max(y1, y2));
    }

    static void markText(Font font, String text, int x, int y) {
        mark(x - 1, y - 2, x + font.width(text) + 1, y + font.lineHeight);
    }

    static boolean drawn(Part part) {
        return BOUNDS[part.ordinal()][0] != Integer.MAX_VALUE;
    }

    /** The part's box at its normal place, or null if nothing of it was drawn this frame. */
    static int[] base(Part part) {
        int[] b = BOUNDS[part.ordinal()];
        return b[0] == Integer.MAX_VALUE ? null : b.clone();
    }

    /** The part's box where it is now, moved by its offset. */
    static int[] box(Part part) {
        int[] b = base(part);
        if (b == null) {
            return null;
        }
        int[] o = offset(part);
        return new int[]{b[0] + o[0], b[1] + o[1], b[2] + o[0], b[3] + o[1]};
    }

    static int[] offset(Part part) {
        int[] o = map().get(part.name());
        return o != null && o.length == 2 ? o : new int[]{0, 0};
    }

    static void setOffset(Part part, int dx, int dy) {
        if (dx == 0 && dy == 0) {
            map().remove(part.name());
        } else {
            map().put(part.name(), new int[]{dx, dy});
        }
    }

    private static java.util.Map<String, int[]> map() {
        EmberConfig c = EmberConfig.get();
        if (c.hudOffsets == null) {
            c.hudOffsets = new java.util.HashMap<>();
        }
        return c.hudOffsets;
    }

    static void resetAll() {
        map().clear();
    }

    static boolean moved() {
        return !map().isEmpty();
    }
}
