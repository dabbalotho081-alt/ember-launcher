package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.ItemStack;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * "+3 Oak Log" on the right of the screen when items come into your inventory. It compares how many of
 * each item you carry from one tick to the next, so it works the same on any server. Creative mode is
 * left out, since picking blocks there isn't picking anything up. Items that arrive while a screen is
 * open (taking from a chest, crafting) aren't shown.
 */
final class Pickups {
    private static final long SHOW_MS = 3500;
    private static final long FADE_MS = 700;
    private static final int MAX_LINES = 6;

    private static final class Entry {
        final Item item;
        String name;
        int count;
        long at;

        Entry(Item item, String name, int count, long at) {
            this.item = item;
            this.name = name;
            this.count = count;
            this.at = at;
        }
    }

    private static final List<Entry> ENTRIES = new ArrayList<>();
    private static Map<Item, Integer> last;
    private static LocalPlayer lastPlayer;
    private static int quietTicks;

    private Pickups() {
    }

    static void tick(Minecraft mc) {
        LocalPlayer player = mc.player;
        if (player == null || player.isCreative() || player.isSpectator()) {
            last = null;
            lastPlayer = null;
            if (player == null) {
                ENTRIES.clear();
            }
            return;
        }
        Map<Item, Integer> now = new HashMap<>();
        Map<Item, String> names = new HashMap<>();
        Inventory inv = player.getInventory();
        for (int i = 0; i < inv.getContainerSize(); i++) {
            ItemStack s = inv.getItem(i);
            if (s.isEmpty()) {
                continue;
            }
            now.merge(s.getItem(), s.getCount(), Integer::sum);
            names.putIfAbsent(s.getItem(), s.getHoverName().getString());
        }
        // Moving things around in a chest, crafting grid or your inventory isn't picking up, so stay
        // quiet while a screen is open and for a moment after it closes.
        if (mc.gui.screen() != null) {
            quietTicks = 5;
        } else if (quietTicks > 0) {
            quietTicks--;
        }
        if (last != null && player == lastPlayer && quietTicks == 0 && EmberConfig.get().showPickups) {
            long t = System.currentTimeMillis();
            for (Map.Entry<Item, Integer> e : now.entrySet()) {
                int gained = e.getValue() - last.getOrDefault(e.getKey(), 0);
                if (gained > 0) {
                    add(e.getKey(), names.get(e.getKey()), gained, t);
                }
            }
        }
        last = now;
        lastPlayer = player;
        long cutoff = System.currentTimeMillis() - SHOW_MS;
        ENTRIES.removeIf(e -> e.at < cutoff);
    }

    private static void add(Item item, String name, int count, long t) {
        for (Entry e : ENTRIES) {
            if (e.item == item) {
                e.count += count;
                e.name = name;
                e.at = t;
                ENTRIES.remove(e);
                ENTRIES.add(0, e);
                return;
            }
        }
        ENTRIES.add(0, new Entry(item, name, count, t));
        while (ENTRIES.size() > MAX_LINES) {
            ENTRIES.remove(ENTRIES.size() - 1);
        }
    }

    static void render(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int screenW, int screenH) {
        if (ENTRIES.isEmpty()) {
            return;
        }
        long t = System.currentTimeMillis();
        int y = screenH / 2;
        int right = screenW - 4;
        for (Entry e : ENTRIES) {
            long left = e.at + SHOW_MS - t;
            if (left <= 0) {
                continue;
            }
            int alpha = left >= FADE_MS ? 255 : (int) (255 * left / FADE_MS);
            if (alpha < 8) {
                continue;
            }
            String amount = "+" + e.count + " ";
            int w = font.width(amount) + font.width(e.name);
            int x = right - w - 3;
            HudLayout.mark(x - 3, y - 2, right, y + font.lineHeight);
            if (cfg.showBackground) {
                g.fill(x - 3, y - 2, right, y + font.lineHeight, (alpha * 0x80 / 255) << 24 | 0x101014);
            }
            g.text(font, amount, x, y, (alpha << 24) | (cfg.accentColor & 0xFFFFFF), true);
            g.text(font, e.name, x + font.width(amount), y, (alpha << 24) | (cfg.textColor & 0xFFFFFF), true);
            y += font.lineHeight + 3;
        }
    }
}
