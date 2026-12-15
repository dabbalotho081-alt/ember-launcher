package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.MobCategory;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.levelgen.Heightmap;
import net.minecraft.world.level.material.MapColor;

/**
 * A top-down minimap, north at the top. The terrain is read from the chunks the game already has
 * loaded, a few times a second on the game thread, and drawn as small coloured squares.
 */
final class Minimap {
    /** Blocks per map cell and screen pixels per cell. */
    private static final int STEP = 2;
    private static final int CELL_PX = 2;
    private static final int[] CELLS_FOR_SIZE = {32, 48, 64};
    private static final int UNKNOWN = 0xFF1A1A1E;

    private static int[] colors = new int[0];
    private static int cells;
    private static int originX;
    private static int originZ;
    private static int tickCount;

    private Minimap() {
    }

    /** Pixel size of the map on screen for the current setting. */
    static int pixelSize() {
        return cellsForSetting() * CELL_PX;
    }

    private static int cellsForSetting() {
        int s = EmberConfig.get().minimapSize;
        return CELLS_FOR_SIZE[Math.max(0, Math.min(CELLS_FOR_SIZE.length - 1, s))];
    }

    /** Called every client tick; rebuilds the colours five times a second. */
    static void tick(Minecraft mc) {
        if (!EmberConfig.get().showMinimap || mc.level == null || mc.player == null) {
            return;
        }
        int wanted = cellsForSetting();
        if (wanted == cells && (++tickCount % 4) != 0) {
            return;
        }
        rebuild(mc.level, mc.player, wanted);
    }

    private static void rebuild(ClientLevel level, LocalPlayer player, int n) {
        int[] out = new int[n * n];
        int[] heights = new int[n * n];
        int half = n / 2;
        int px = player.getBlockX();
        int pz = player.getBlockZ();
        int py = player.getBlockY();
        boolean roofed = level.dimension() == Level.NETHER;
        BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();

        for (int row = 0; row < n; row++) {
            int wz = pz + (row - half) * STEP;
            for (int col = 0; col < n; col++) {
                int wx = px + (col - half) * STEP;
                int i = row * n + col;
                if (!level.hasChunk(wx >> 4, wz >> 4)) {
                    out[i] = UNKNOWN;
                    heights[i] = Integer.MIN_VALUE;
                    continue;
                }
                int y;
                if (roofed) {
                    // Under the nether roof: look down from just above the player for the first solid block.
                    y = py + 1;
                    pos.set(wx, y, wz);
                    while (y > 0 && y > py - 40 && level.getBlockState(pos).isAir()) {
                        y--;
                        pos.set(wx, y, wz);
                    }
                } else {
                    y = level.getHeight(Heightmap.Types.WORLD_SURFACE, wx, wz) - 1;
                    pos.set(wx, y, wz);
                }
                BlockState state = level.getBlockState(pos);
                MapColor mapColor = state.getMapColor(level, pos);
                int rgb = mapColor == null || mapColor.col == 0 ? 0x2A2A30 : mapColor.col;
                heights[i] = y;
                out[i] = rgb;
            }
        }

        // Shade like a paper map: darker where the ground drops from north to south, lighter where it rises.
        for (int row = 0; row < n; row++) {
            for (int col = 0; col < n; col++) {
                int i = row * n + col;
                if (heights[i] == Integer.MIN_VALUE) {
                    continue;
                }
                float shade = 1.0f;
                if (row > 0 && heights[i - n] != Integer.MIN_VALUE) {
                    int d = heights[i] - heights[i - n];
                    shade = d > 0 ? 1.12f : d < 0 ? 0.82f : 1.0f;
                }
                out[i] = 0xFF000000 | scale(out[i], shade);
            }
        }
        colors = out;
        cells = n;
        originX = px;
        originZ = pz;
    }

    private static int scale(int rgb, float f) {
        int r = Math.min(255, (int) (((rgb >> 16) & 0xFF) * f));
        int g = Math.min(255, (int) (((rgb >> 8) & 0xFF) * f));
        int b = Math.min(255, (int) ((rgb & 0xFF) * f));
        return (r << 16) | (g << 8) | b;
    }

    /** Most creatures drawn in one frame, so a crowded farm can't slow the game down. */
    private static final int MAX_CREATURES = 160;
    /** Creatures further above or below you than this are left off, so the map isn't a cave radar. */
    private static final int MAX_HEIGHT_DIFF = 24;

    /**
     * Draws a dot for each creature near you: other players white, hostile mobs red, animals green,
     * fish, bats and the rest grey-blue. With the outline on, each dot has a dark ring so it stands out
     * from grass, sand and snow.
     */
    private static void creatures(GuiGraphicsExtractor g, EmberConfig cfg, Minecraft mc, LocalPlayer player,
                                  int cx, int cy, int halfBlocks) {
        int drawn = 0;
        double limit = halfBlocks - STEP;
        for (Entity e : mc.level.entitiesForRendering()) {
            if (e == player || !(e instanceof LivingEntity) || e.isInvisible()) {
                continue;
            }
            if (Math.abs(e.getY() - player.getY()) > MAX_HEIGHT_DIFF) {
                continue;
            }
            double dx = e.getX() - originX;
            double dz = e.getZ() - originZ;
            if (Math.abs(dx) > limit || Math.abs(dz) > limit) {
                continue;
            }
            int ex = cx + (int) Math.round(dx / STEP * CELL_PX);
            int ey = cy + (int) Math.round(dz / STEP * CELL_PX);
            boolean isPlayer = e instanceof Player;
            int color;
            if (isPlayer) {
                color = 0xFFFFFFFF;
            } else {
                MobCategory cat = e.getType().getCategory();
                color = cat == MobCategory.MONSTER ? 0xFFFF4A3D
                        : cat == MobCategory.CREATURE ? 0xFF5BE36B
                        : 0xFF8FB8D8;
            }
            int r = isPlayer ? 2 : 1;
            if (cfg.minimapEntityOutline) {
                g.fill(ex - r - 1, ey - r - 1, ex + r + 1, ey + r + 1, 0xF0000000);
            }
            g.fill(ex - r, ey - r, ex + r, ey + r, color);
            if (++drawn >= MAX_CREATURES) {
                return;
            }
        }
    }

    /** Draws the map with its top-right corner at (right, top). Returns the y below it. */
    static int render(GuiGraphicsExtractor g, Font font, EmberConfig cfg, Minecraft mc, LocalPlayer player,
                      int right, int top) {
        int n = cells;
        if (n == 0 || colors.length != n * n) {
            return top;
        }
        int size = n * CELL_PX;
        int left = right - size;

        // Frame.
        HudLayout.mark(left - 2, top - 2, right + 2, top + size + 2);
        g.fill(left - 2, top - 2, right + 2, top + size + 2, 0xC0101014);
        g.fill(left - 1, top - 1, right + 1, top + size + 1, cfg.accentColor & 0x80FFFFFF);

        // Terrain, one fill per run of equal colours in a row.
        for (int row = 0; row < n; row++) {
            int y = top + row * CELL_PX;
            int start = 0;
            for (int col = 1; col <= n; col++) {
                if (col == n || colors[row * n + col] != colors[row * n + start]) {
                    g.fill(left + start * CELL_PX, y, left + col * CELL_PX, y + CELL_PX, colors[row * n + start]);
                    start = col;
                }
            }
        }

        int cx = left + size / 2;
        int cy = top + size / 2;
        // The map was built around where you stood; shift your marker by how far you've walked since.
        int mx = cx + (int) Math.round((player.getX() - originX) / STEP * CELL_PX);
        int my = cy + (int) Math.round((player.getZ() - originZ) / STEP * CELL_PX);

        if (cfg.minimapWaypoints) {
            String dim = Waypoints.dimension(mc);
            int halfBlocks = n / 2 * STEP;
            for (Waypoints.Waypoint wp : Waypoints.current()) {
                if (!wp.visible || !dim.equals(wp.dimension)) {
                    continue;
                }
                double dx = wp.x + 0.5 - originX;
                double dz = wp.z + 0.5 - originZ;
                double m = Math.max(Math.abs(dx), Math.abs(dz));
                if (m > halfBlocks - STEP) {
                    // Off the map: pin it to the edge in its direction.
                    double k = (halfBlocks - STEP) / m;
                    dx *= k;
                    dz *= k;
                }
                int wx = cx + (int) Math.round(dx / STEP * CELL_PX);
                int wy = cy + (int) Math.round(dz / STEP * CELL_PX);
                int color = wp.death ? 0xFFF25C54 : cfg.accentColor;
                g.fill(wx - 2, wy - 2, wx + 2, wy + 2, 0xFF000000);
                g.fill(wx - 1, wy - 1, wx + 1, wy + 1, color);
            }
        }

        if (cfg.minimapEntities && mc.level != null) {
            creatures(g, cfg, mc, player, cx, cy, n / 2 * STEP);
        }

        // You: a white dot with a short tick pointing where you face.
        double yaw = Math.toRadians(player.getYRot());
        int fx = mx + (int) Math.round(-Math.sin(yaw) * 4);
        int fy = my + (int) Math.round(Math.cos(yaw) * 4);
        g.fill(mx - 2, my - 2, mx + 2, my + 2, 0xFF000000);
        g.fill(mx - 1, my - 1, mx + 1, my + 1, 0xFFFFFFFF);
        g.fill(fx - 1, fy - 1, fx + 1, fy + 1, cfg.accentColor);

        // North marker.
        g.text(font, "N", cx - font.width("N") / 2, top + 2, 0xFFFFFFFF, true);
        return top + size + 4;
    }
}
