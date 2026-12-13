package dev.ember.client;

import net.minecraft.client.DeltaTracker;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.item.ItemStack;

import java.util.Locale;

/** Draws the Ember HUD: info lines top-left, keystrokes under them, armor on the right. */
final class EmberHud {
    private static final ClickCounter LEFT = new ClickCounter();
    private static final ClickCounter RIGHT = new ClickCounter();

    private static final int MARGIN = 4;
    private static final int PAD = 3;
    private static final int PANEL = 0x80101014;
    private static final int KEY_UP = 0x80101014;
    private static final int KEY_DOWN = 0xC0FFFFFF;

    private static final EquipmentSlot[] ARMOR = {
            EquipmentSlot.HEAD, EquipmentSlot.CHEST, EquipmentSlot.LEGS, EquipmentSlot.FEET
    };
    private static final String[] ARMOR_LABEL = {"Helmet", "Chest", "Legs", "Boots"};

    private EmberHud() {
    }

    /** F1 hides the HUD; Ember follows it. */
    private static boolean hudHidden(Minecraft mc) {
        return mc.gui.hud.isHidden();
    }

    static void render(GuiGraphicsExtractor g, DeltaTracker deltaTracker) {
        Minecraft mc = Minecraft.getInstance();
        LocalPlayer player = mc.player;
        if (player == null || EmberHud.hudHidden(mc)) {
            return;
        }
        EmberConfig cfg = EmberConfig.get();
        Font font = mc.font;

        // Count clicks every frame so CPS stays accurate.
        LEFT.update(mc.options.keyAttack.isDown());
        RIGHT.update(mc.options.keyUse.isDown());

        int y = MARGIN;
        if (cfg.showFps) {
            y = line(g, font, cfg, y, "FPS", String.valueOf(mc.getFps()));
        }
        if (cfg.showCps) {
            y = line(g, font, cfg, y, "CPS", LEFT.cps() + " | " + RIGHT.cps());
        }
        if (cfg.showCoords) {
            String xyz = player.getBlockX() + ", " + player.getBlockY() + ", " + player.getBlockZ();
            y = line(g, font, cfg, y, "XYZ", xyz);
            String facing = player.getDirection().toString().toLowerCase(Locale.ROOT);
            y = line(g, font, cfg, y, "Facing", facing);
        }
        if (cfg.showKeystrokes) {
            keystrokes(g, font, cfg, mc, MARGIN, y + 2);
        }
        if (cfg.showWaypoints) {
            waypoints(g, font, cfg, mc, player);
        }
        if (cfg.showArmor) {
            armor(g, font, cfg, player, mc.getWindow().getGuiScaledWidth(), mc.getWindow().getGuiScaledHeight());
        }
        if (cfg.showVersion) {
            buildName(g, font, cfg, mc.getWindow().getGuiScaledWidth());
        }
    }

    private static final String BUILD_NAME = "Ember " + net.fabricmc.loader.api.FabricLoader.getInstance()
            .getModContainer("emberclient")
            .map(c -> c.getMetadata().getVersion().getFriendlyString())
            .orElse("");

    /** "Ember 0.3" in the top right corner. */
    private static void buildName(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int screenW) {
        int w = font.width(BUILD_NAME);
        int x = screenW - MARGIN - w;
        int y = MARGIN;
        if (cfg.showBackground) {
            g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
        }
        g.text(font, "Ember", x, y, cfg.accentColor, true);
        g.text(font, BUILD_NAME.substring(5), x + font.width("Ember"), y, cfg.textColor, true);
    }

    /** One "Label: value" line with an optional dark panel behind it. Returns the next y. */
    private static int line(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int y, String label, String value) {
        String head = label + ": ";
        int w = font.width(head) + font.width(value);
        int h = font.lineHeight;
        if (cfg.showBackground) {
            g.fill(MARGIN - PAD + 1, y - 2, MARGIN + w + PAD, y + h, PANEL);
        }
        g.text(font, head, MARGIN, y, cfg.accentColor, true);
        g.text(font, value, MARGIN + font.width(head), y, cfg.textColor, true);
        return y + h + 3;
    }

    private static final String[] ARROWS = {"\u2191", "\u2197", "\u2192", "\u2198", "\u2193", "\u2199", "\u2190", "\u2196"};
    private static final int MAX_WAYPOINT_LINES = 5;

    /** Top-centre list of visible waypoints in this dimension: arrow to turn toward, name, distance. */
    private static void waypoints(GuiGraphicsExtractor g, Font font, EmberConfig cfg, Minecraft mc, LocalPlayer player) {
        String dim = Waypoints.dimension(mc);
        int screenW = mc.getWindow().getGuiScaledWidth();
        int y = MARGIN;
        int shown = 0;
        java.util.List<Waypoints.Waypoint> wps = new java.util.ArrayList<>(Waypoints.current());
        java.util.Collections.reverse(wps); // newest first, so the latest death point is on top
        for (Waypoints.Waypoint wp : wps) {
            if (!wp.visible || !dim.equals(wp.dimension)) {
                continue;
            }
            if (shown++ >= MAX_WAYPOINT_LINES) {
                break;
            }
            double dx = wp.x + 0.5 - player.getX();
            double dz = wp.z + 0.5 - player.getZ();
            int dist = (int) Math.round(Math.sqrt(dx * dx + dz * dz));
            double target = Math.toDegrees(Math.atan2(-dx, dz));
            double rel = ((target - player.getYRot()) % 360 + 540) % 360 - 180;
            String arrow = ARROWS[(int) Math.floorMod(Math.round(rel / 45.0), 8)];
            String text = arrow + " " + wp.name + "  " + dist + "m";
            int w = font.width(text);
            int x = screenW / 2 - w / 2;
            if (cfg.showBackground) {
                g.fill(x - PAD, y - 2, x + w + PAD, y + font.lineHeight, PANEL);
            }
            int color = wp.death ? 0xFFF25C54 : cfg.accentColor;
            g.text(font, arrow, x, y, color, true);
            g.text(font, text.substring(arrow.length()), x + font.width(arrow), y, cfg.textColor, true);
            y += font.lineHeight + 3;
        }
    }

    private static void keystrokes(GuiGraphicsExtractor g, Font font, EmberConfig cfg, Minecraft mc, int x, int y) {
        int s = 20;      // key size
        int gap = 2;
        int row = s + gap;
        key(g, font, cfg, x + row, y, s, s, "W", mc.options.keyUp.isDown());
        key(g, font, cfg, x, y + row, s, s, "A", mc.options.keyLeft.isDown());
        key(g, font, cfg, x + row, y + row, s, s, "S", mc.options.keyDown.isDown());
        key(g, font, cfg, x + row * 2, y + row, s, s, "D", mc.options.keyRight.isDown());
        int half = (s * 3 + gap * 2 - gap) / 2;
        key(g, font, cfg, x, y + row * 2, half, s, "LMB " + LEFT.cps(), mc.options.keyAttack.isDown());
        key(g, font, cfg, x + half + gap, y + row * 2, half, s, "RMB " + RIGHT.cps(), mc.options.keyUse.isDown());
        key(g, font, cfg, x, y + row * 3, s * 3 + gap * 2, 10, "", mc.options.keyJump.isDown());
    }

    private static void key(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int x, int y, int w, int h,
                            String label, boolean down) {
        g.fill(x, y, x + w, y + h, down ? KEY_DOWN : KEY_UP);
        if (!label.isEmpty()) {
            int tx = x + (w - font.width(label)) / 2;
            int ty = y + (h - font.lineHeight) / 2 + 1;
            g.text(font, label, tx, ty, down ? 0xFF101014 : cfg.textColor, !down);
        }
    }

    private static void armor(GuiGraphicsExtractor g, Font font, EmberConfig cfg, LocalPlayer player,
                              int screenW, int screenH) {
        int h = font.lineHeight + 3;
        int y = screenH / 2 - (h * 5) / 2;
        for (int i = 0; i < ARMOR.length; i++) {
            y = armorLine(g, font, cfg, ARMOR_LABEL[i], player.getItemBySlot(ARMOR[i]), screenW, y);
        }
        armorLine(g, font, cfg, "Hand", player.getMainHandItem(), screenW, y);
    }

    private static int armorLine(GuiGraphicsExtractor g, Font font, EmberConfig cfg, String label, ItemStack stack,
                                 int screenW, int y) {
        int h = font.lineHeight + 3;
        if (stack.isEmpty()) {
            return y;
        }
        String value;
        int color;
        if (stack.isDamageableItem() && stack.getMaxDamage() > 0) {
            int left = stack.getMaxDamage() - stack.getDamageValue();
            int pct = Math.round(100f * left / stack.getMaxDamage());
            value = left + " (" + pct + "%)";
            color = pct > 50 ? 0xFF6BE675 : pct > 25 ? 0xFFF2D04B : 0xFFF25C54;
        } else {
            value = stack.getCount() > 1 ? "x" + stack.getCount() : "-";
            color = cfg.textColor;
        }
        String head = label + ": ";
        int w = font.width(head) + font.width(value);
        int x = screenW - MARGIN - w;
        if (cfg.showBackground) {
            g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
        }
        g.text(font, head, x, y, cfg.accentColor, true);
        g.text(font, value, x + font.width(head), y, color, true);
        return y + h;
    }
}
