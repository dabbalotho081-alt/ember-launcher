package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;

import java.util.Locale;

/**
 * A compass strip at the top of the screen. It shows the half of the horizon you're facing, with the
 * directions marked, and your waypoints in this dimension as small markers. It only uses where you're looking.
 */
final class Compass {
    private static final int WIDTH = 182;       // pixels for 180 degrees, so about one pixel per degree
    private static final int HEIGHT = 12;
    private static final double SPAN = 90.0;   // degrees shown to each side of the centre
    private static final String[] NAMES = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

    private Compass() {
    }

    /** Draws the strip centred on the screen at y and returns the y just below it. */
    static int render(GuiGraphicsExtractor g, Font font, EmberConfig cfg, Minecraft mc, LocalPlayer player, int screenW, int y) {
        int left = screenW / 2 - WIDTH / 2;
        int right = left + WIDTH;
        int bottom = y + HEIGHT;
        int mid = screenW / 2;
        double heading = heading(CameraTools.yaw(player.getYRot()));
        double scale = (WIDTH / 2.0) / SPAN;

        HudLayout.mark(left, y, right, bottom + font.lineHeight + 1);
        g.fill(left, y, right, bottom, 0x90101014);

        // Small ticks every 15 degrees, tall ones and letters every 45.
        int first = (int) Math.ceil((heading - SPAN) / 15.0) * 15;
        for (int deg = first; deg <= heading + SPAN; deg += 15) {
            int x = (int) Math.round(mid + (deg - heading) * scale);
            if (x <= left || x >= right) {
                continue;
            }
            int norm = Math.floorMod(deg, 360);
            if (norm % 45 == 0) {
                String name = NAMES[norm / 45];
                int w = font.width(name);
                if (x - w / 2 > left + 1 && x + w / 2 < right - 1) {
                    int color = norm == 0 ? 0xFFF25C54 : norm % 90 == 0 ? cfg.textColor : 0xFFB8B8C0;
                    g.text(font, name, x - w / 2 + 1, y + 2, color, true);
                } else {
                    g.fill(x, y + 1, x + 1, bottom - 1, 0xFFB8B8C0);
                }
            } else {
                g.fill(x, bottom - 4, x + 1, bottom - 1, 0xA0FFFFFF);
            }
        }

        if (cfg.compassWaypoints) {
            waypoints(g, cfg, mc, player, heading, scale, left, right, y, bottom, mid);
        }

        // The centre mark and your heading under it.
        g.fill(mid, y - 1, mid + 1, bottom + 1, cfg.accentColor);
        String text = String.format(Locale.ROOT, "%d° %s", Math.round(heading) % 360,
                NAMES[(int) Math.floorMod(Math.round(heading / 45.0), 8)]);
        int tw = font.width(text);
        g.fill(mid - tw / 2 - 2, bottom + 1, mid + tw / 2 + 3, bottom + font.lineHeight + 1, 0x90101014);
        g.text(font, text, mid - tw / 2 + 1, bottom + 2, cfg.textColor, true);
        return bottom + font.lineHeight + 1;
    }

    /** Waypoints in this dimension as small diamonds; ones behind you sit at the edge, dimmed. */
    private static void waypoints(GuiGraphicsExtractor g, EmberConfig cfg, Minecraft mc, LocalPlayer player,
                                  double heading, double scale, int left, int right, int top, int bottom, int mid) {
        String dim = Waypoints.dimension(mc);
        for (Waypoints.Waypoint wp : Waypoints.current()) {
            if (!wp.visible || !dim.equals(wp.dimension)) {
                continue;
            }
            double dx = wp.x + 0.5 - player.getX();
            double dz = wp.z + 0.5 - player.getZ();
            if (dx * dx + dz * dz < 1) {
                continue;
            }
            double bearing = heading(Math.toDegrees(Math.atan2(-dx, dz)));
            double rel = ((bearing - heading) % 360 + 540) % 360 - 180;
            boolean behind = Math.abs(rel) > SPAN;
            int x = (int) Math.round(mid + Math.max(-SPAN, Math.min(SPAN, rel)) * scale);
            x = Math.max(left + 3, Math.min(right - 4, x));
            int color = wp.death ? 0xFFF25C54 : cfg.accentColor;
            if (behind) {
                color = (color & 0x00FFFFFF) | 0x70000000;
            }
            int cy = bottom - 3;
            g.fill(x - 1, cy - 2, x + 2, cy + 3, color);
            g.fill(x - 2, cy - 1, x + 3, cy + 2, color);
        }
    }

    /** Minecraft's yaw (0 = south, 90 = west) as a compass heading (0 = north, 90 = east), 0 to 360. */
    private static double heading(double yaw) {
        return ((yaw + 180.0) % 360.0 + 360.0) % 360.0;
    }
}
