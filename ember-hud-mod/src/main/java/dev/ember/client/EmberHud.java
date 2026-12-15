package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.Items;
import net.minecraft.world.level.LightLayer;
import net.minecraft.world.item.ItemStack;

import net.minecraft.client.multiplayer.PlayerInfo;
import net.minecraft.world.effect.MobEffectInstance;

import java.time.LocalTime;
import java.time.format.DateTimeFormatter;
import java.util.Locale;

/** Draws the Ember HUD: info top left, waypoints top centre, build name, minimap and effects top right, armor bottom right. */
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

    static void render(GuiGraphicsExtractor g) {
        Minecraft mc = Minecraft.getInstance();
        LocalPlayer player = mc.player;
        boolean editing = HudEditorScreen.open();
        if (player == null || (EmberHud.hudHidden(mc) && !editing)) {
            return;
        }
        EmberConfig cfg = EmberConfig.get();
        Font font = mc.font;

        // Count clicks every frame so CPS stays accurate.
        LEFT.update(mc.options.keyAttack.isDown());
        RIGHT.update(mc.options.keyUse.isDown());

        int screenW = mc.getWindow().getGuiScaledWidth();
        int screenH = mc.getWindow().getGuiScaledHeight();
        Benchmark.render(g, font, screenW);
        CameraTools.render(g, font, screenW);

        HudLayout.beginFrame();

        // Top left: information lines, then keystrokes.
        HudLayout.push(g, HudLayout.Part.INFO);
        int y = MARGIN;
        if (cfg.showFps) {
            y = line(g, font, cfg, y, "FPS", String.valueOf(mc.getFps()));
        }
        if (cfg.showCps) {
            y = line(g, font, cfg, y, "CPS", LEFT.cps() + " | " + RIGHT.cps());
        }
        if (cfg.showCombo) {
            y = line(g, font, cfg, y, "Combo", Combat.combo());
        }
        if (cfg.showReach) {
            y = line(g, font, cfg, y, "Reach", Combat.reach());
        }
        if (cfg.showPing) {
            y = line(g, font, cfg, y, "Ping", ping(mc, player));
        }
        if (cfg.showCoords) {
            String xyz = player.getBlockX() + ", " + player.getBlockY() + ", " + player.getBlockZ();
            y = line(g, font, cfg, y, "XYZ", xyz);
        }
        if (cfg.showOtherDimension && mc.level != null) {
            String other = otherDimension(mc, player);
            if (!other.isEmpty()) {
                y = line(g, font, cfg, y, other.substring(0, other.indexOf(':')), other.substring(other.indexOf(':') + 2));
            }
        }
        if (cfg.showFacing) {
            y = line(g, font, cfg, y, "Facing", player.getDirection().toString().toLowerCase(Locale.ROOT));
        }
        if (cfg.showBiome && mc.level != null) {
            y = line(g, font, cfg, y, "Biome", biome(mc, player));
        }
        if (cfg.showSpeed) {
            y = line(g, font, cfg, y, "Speed", String.format(Locale.ROOT, "%.1f b/s", speed));
        }
        if (cfg.showClock) {
            y = line(g, font, cfg, y, "Time", LocalTime.now().format(cfg.clock24h ? CLOCK_24 : CLOCK_12));
        }
        if (cfg.showDayTime && mc.level != null) {
            y = line(g, font, cfg, y, "Day", dayTime(mc));
        }
        if (cfg.showPlayTime) {
            y = line(g, font, cfg, y, "Played", playTime());
        }
        if (cfg.showFood) {
            var food = player.getFoodData();
            y = line(g, font, cfg, y, "Food", food.getFoodLevel() + " ("
                    + String.format(Locale.ROOT, "%.1f", food.getSaturationLevel()) + " saturation)");
        }
        if (cfg.showLight && mc.level != null) {
            int light = mc.level.getBrightness(LightLayer.BLOCK, player.blockPosition());
            y = line(g, font, cfg, y, "Light", light + (light == 0 ? " (mobs can spawn)" : ""));
        }
        if (cfg.showMemory) {
            Runtime rt = Runtime.getRuntime();
            long used = (rt.totalMemory() - rt.freeMemory()) >> 20;
            y = line(g, font, cfg, y, "Memory", used + " / " + (rt.maxMemory() >> 20) + " MB");
        }
        if (cfg.showServer) {
            y = line(g, font, cfg, y, "Server", mc.getCurrentServer() != null ? mc.getCurrentServer().ip : "Singleplayer");
        }
        if (cfg.showMovement) {
            String state = movement(mc, player);
            if (!state.isEmpty()) {
                y = line(g, font, cfg, y, "Moving", state);
            }
        }
        if (cfg.showTarget) {
            String target = target(mc);
            if (!target.isEmpty()) {
                y = line(g, font, cfg, y, "Looking at", target);
            }
        }
        if (cfg.showKeystrokes) {
            keystrokes(g, font, cfg, mc, MARGIN, y + 2);
        }
        placeholder(g, font, editing, HudLayout.Part.INFO, MARGIN, MARGIN);
        HudLayout.pop(g);

        // Top centre: the compass bar, then waypoints under it.
        HudLayout.push(g, HudLayout.Part.COMPASS);
        int wy = MARGIN;
        if (cfg.showCompass) {
            wy = Compass.render(g, font, cfg, mc, player, screenW, MARGIN) + 3;
        }
        placeholder(g, font, editing, HudLayout.Part.COMPASS, screenW / 2 - 30, MARGIN);
        HudLayout.pop(g);

        HudLayout.push(g, HudLayout.Part.WAYPOINTS);
        if (cfg.showWaypoints) {
            waypoints(g, font, cfg, mc, player, wy);
        }
        placeholder(g, font, editing, HudLayout.Part.WAYPOINTS, screenW / 2 - 40, wy);
        HudLayout.pop(g);

        // Top right: build name, minimap, potion effects.
        HudLayout.push(g, HudLayout.Part.TOP_RIGHT);
        int ry = MARGIN;
        if (cfg.showVersion) {
            ry = buildName(g, font, cfg, screenW);
        }
        if (cfg.showMinimap) {
            ry = Minimap.render(g, font, cfg, mc, player, screenW - MARGIN - 2, ry + 2);
        }
        if (cfg.showPotions) {
            potions(g, font, cfg, player, screenW, ry);
        }
        placeholder(g, font, editing, HudLayout.Part.TOP_RIGHT, screenW - MARGIN - 80, MARGIN);
        HudLayout.pop(g);

        // Bottom right: armor and held item, arrows and totems.
        HudLayout.push(g, HudLayout.Part.ARMOR);
        if (cfg.showArmor || cfg.showArrows || cfg.showTotems) {
            armor(g, font, cfg, player, screenW, screenH);
        }
        placeholder(g, font, editing, HudLayout.Part.ARMOR, screenW - MARGIN - 80, screenH - MARGIN - 12);
        HudLayout.pop(g);

        // Above the hotbar: warnings.
        HudLayout.push(g, HudLayout.Part.WARNINGS);
        if (cfg.armorWarning) {
            armorWarning(g, font, player, screenW, screenH);
        }
        if (cfg.inventoryFullWarning) {
            inventoryFull(g, font, player, screenW, screenH);
        }
        placeholder(g, font, editing, HudLayout.Part.WARNINGS, screenW / 2 - 40, screenH - 84);
        HudLayout.pop(g);

        // Right side, middle: items you just picked up.
        HudLayout.push(g, HudLayout.Part.PICKUPS);
        if (cfg.showPickups) {
            Pickups.render(g, font, cfg, screenW, screenH);
        }
        placeholder(g, font, editing, HudLayout.Part.PICKUPS, screenW - MARGIN - 70, screenH / 2);
        HudLayout.pop(g);

        if (cfg.lowHealthWarning && !editing) {
            lowHealth(g, player, screenW, screenH);
        }
        if (editing) {
            HudEditorScreen.drawOverlay(g, font, screenW, screenH);
        }
    }

    /** In the HUD editor, a part that shows nothing right now gets a stand-in so you can still move it. */
    private static void placeholder(GuiGraphicsExtractor g, Font font, boolean editing, HudLayout.Part part, int x, int y) {
        if (!editing || HudLayout.drawn(part)) {
            return;
        }
        String text = "(" + part.label + ")";
        g.text(font, text, x, y, 0xA0FFFFFF, true);
        HudLayout.markText(font, text, x, y);
    }

    /** A soft red glow around the screen edge that pulses when you are at 30% health or less. */
    private static void lowHealth(GuiGraphicsExtractor g, LocalPlayer player, int screenW, int screenH) {
        if (player.isCreative() || player.isSpectator() || player.getMaxHealth() <= 0) {
            return;
        }
        float part = player.getHealth() / player.getMaxHealth();
        if (part > 0.3f || player.getHealth() <= 0) {
            return;
        }
        // Stronger the lower you are, and pulsing about once a second.
        double pulse = 0.6 + 0.4 * Math.sin(System.currentTimeMillis() / 160.0);
        double strength = Math.min(1.0, (0.3 - part) / 0.3 + 0.35) * pulse;
        int bands = 6;
        int bandSize = Math.max(2, Math.min(screenW, screenH) / 60);
        for (int b = 0; b < bands; b++) {
            int alpha = (int) (strength * 110 * (bands - b) / bands);
            if (alpha <= 0) {
                continue;
            }
            int color = (alpha << 24) | 0xC81E1E;
            int o = b * bandSize;
            int i = o + bandSize;
            g.fill(o, o, screenW - o, i, color);                    // top
            g.fill(o, screenH - i, screenW - o, screenH - o, color); // bottom
            g.fill(o, i, i, screenH - i, color);                    // left
            g.fill(screenW - i, i, screenW - o, screenH - i, color); // right
        }
    }

    /** "Inventory full" above the hotbar when there's no empty slot left for what you pick up. */
    private static void inventoryFull(GuiGraphicsExtractor g, Font font, LocalPlayer player, int screenW, int screenH) {
        if (player.isCreative() || player.isSpectator()) {
            return;
        }
        Inventory inv = player.getInventory();
        for (int i = 0; i < 36; i++) {
            if (inv.getItem(i).isEmpty()) {
                return;
            }
        }
        String text = "Inventory full";
        HudLayout.markText(font, text, screenW / 2 - font.width(text) / 2, screenH - 84);
        g.text(font, text, screenW / 2 - font.width(text) / 2, screenH - 84, 0xFFFFC857, true);
    }

    /** "Sprinting (toggled)", "Sneaking", and so on; empty when you're just walking. */
    private static String movement(Minecraft mc, LocalPlayer player) {
        boolean sprintToggled = mc.options.toggleSprint().get() && mc.options.keySprint.isDown();
        boolean sneakToggled = mc.options.toggleCrouch().get() && mc.options.keyShift.isDown();
        if (player.isShiftKeyDown()) {
            return sneakToggled ? "Sneaking (toggled)" : "Sneaking";
        }
        if (player.isSprinting()) {
            return sprintToggled ? "Sprinting (toggled)" : "Sprinting";
        }
        if (sprintToggled) {
            return "Sprint on (toggled)";
        }
        return "";
    }

    /** The block or creature under your crosshair, with a creature's health. */
    private static String target(Minecraft mc) {
        net.minecraft.world.phys.HitResult hit = mc.hitResult;
        if (hit == null || mc.level == null || hit.getType() == net.minecraft.world.phys.HitResult.Type.MISS) {
            return "";
        }
        if (hit instanceof net.minecraft.world.phys.EntityHitResult e) {
            net.minecraft.world.entity.Entity entity = e.getEntity();
            String name = entity.getName().getString();
            if (entity instanceof net.minecraft.world.entity.LivingEntity living) {
                return name + String.format(Locale.ROOT, " (%.0f / %.0f health)", living.getHealth(), living.getMaxHealth());
            }
            return name;
        }
        if (hit instanceof net.minecraft.world.phys.BlockHitResult b) {
            return mc.level.getBlockState(b.getBlockPos()).getBlock().getName().getString();
        }
        return "";
    }

    private static long sessionStart;

    /** "Nether: 12, -40" in the Overworld and "Overworld: 96, -320" in the Nether; empty elsewhere. */
    private static String otherDimension(Minecraft mc, LocalPlayer player) {
        if (mc.level.dimension() == net.minecraft.world.level.Level.OVERWORLD) {
            return "Nether: " + (int) Math.floor(player.getX() / 8.0) + ", " + (int) Math.floor(player.getZ() / 8.0);
        }
        if (mc.level.dimension() == net.minecraft.world.level.Level.NETHER) {
            return "Overworld: " + (int) Math.floor(player.getX() * 8.0) + ", " + (int) Math.floor(player.getZ() * 8.0);
        }
        return "";
    }

    /** "12, 6:30 AM": the world's day number and the time on its clock (a new day starts at 6 AM). */
    private static String dayTime(Minecraft mc) {
        long t = GameVersion.dayTime(mc.level);
        if (t < 0) {
            t = 0;
        }
        long day = t / 24000 + 1;
        int hour = (int) ((t % 24000) / 1000 + 6) % 24;
        int minute = (int) ((t % 1000) * 60 / 1000);
        boolean h24 = EmberConfig.get().clock24h;
        String clock = h24
                ? String.format(Locale.ROOT, "%d:%02d", hour, minute)
                : String.format(Locale.ROOT, "%d:%02d %s", hour % 12 == 0 ? 12 : hour % 12, minute, hour < 12 ? "AM" : "PM");
        return day + ", " + clock;
    }

    private static String playTime() {
        long secs = sessionStart == 0 ? 0 : (System.currentTimeMillis() - sessionStart) / 1000;
        return secs >= 3600
                ? String.format(Locale.ROOT, "%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60)
                : String.format(Locale.ROOT, "%d:%02d", secs / 60, secs % 60);
    }

    /** How many of these items are anywhere in your inventory, hands and armor included. */
    private static int count(LocalPlayer player, Item... items) {
        Inventory inv = player.getInventory();
        int n = 0;
        for (int i = 0; i < inv.getContainerSize(); i++) {
            ItemStack s = inv.getItem(i);
            for (Item item : items) {
                if (s.is(item)) {
                    n += s.getCount();
                    break;
                }
            }
        }
        return n;
    }

    private static boolean holding(LocalPlayer player, Item item) {
        return player.getMainHandItem().is(item) || player.getOffhandItem().is(item);
    }

    /** "Your boots are about to break" above the hotbar when any armor piece is at 10% or less. */
    private static void armorWarning(GuiGraphicsExtractor g, Font font, LocalPlayer player, int screenW, int screenH) {
        for (int i = 0; i < ARMOR.length; i++) {
            ItemStack stack = player.getItemBySlot(ARMOR[i]);
            if (stack.isEmpty() || !stack.isDamageableItem() || stack.getMaxDamage() <= 0) {
                continue;
            }
            int left = stack.getMaxDamage() - stack.getDamageValue();
            if (left * 10 > stack.getMaxDamage()) {
                continue;
            }
            // Blinks twice a second so it catches your eye.
            if ((System.currentTimeMillis() / 500) % 2 == 0) {
                String text = "Your " + ARMOR_WARNING_NAME[i] + " " + (i <= 1 ? "is" : "are")
                        + " about to break (" + left + " left)";
                HudLayout.markText(font, text, screenW / 2 - font.width(text) / 2, screenH - 72);
                g.text(font, text, screenW / 2 - font.width(text) / 2, screenH - 72, 0xFFF25C54, true);
            }
            return;
        }
    }

    private static final String[] ARMOR_WARNING_NAME = {"helmet", "chestplate", "leggings", "boots"};

    static final String VERSION = net.fabricmc.loader.api.FabricLoader.getInstance()
            .getModContainer("emberclient")
            .map(c -> c.getMetadata().getVersion().getFriendlyString())
            .orElse("");
    private static final String BUILD_NAME = "Ember " + VERSION;
    private static final DateTimeFormatter CLOCK_24 = DateTimeFormatter.ofPattern("HH:mm");
    private static final DateTimeFormatter CLOCK_12 = DateTimeFormatter.ofPattern("h:mm a", Locale.ROOT);

    private static double lastX = Double.NaN;
    private static double lastZ;
    private static double speed;

    /** Called every client tick: horizontal speed in blocks per second, smoothed a little. */
    static void tick(Minecraft mc) {
        LocalPlayer p = mc.player;
        if (p == null) {
            lastX = Double.NaN;
            sessionStart = 0;
            return;
        }
        if (sessionStart == 0) {
            sessionStart = System.currentTimeMillis();
        }
        if (!Double.isNaN(lastX)) {
            double now = Math.hypot(p.getX() - lastX, p.getZ() - lastZ) * 20.0;
            speed = speed * 0.6 + now * 0.4;
        }
        lastX = p.getX();
        lastZ = p.getZ();
    }

    private static String ping(Minecraft mc, LocalPlayer player) {
        if (mc.hasSingleplayerServer()) {
            return "0 ms";
        }
        var connection = mc.getConnection();
        if (connection == null) {
            return "-";
        }
        PlayerInfo info = connection.getPlayerInfo(player.getUUID());
        return info == null ? "-" : info.getLatency() + " ms";
    }

    private static String biome(Minecraft mc, LocalPlayer player) {
        String name = mc.level.getBiome(player.blockPosition()).getRegisteredName();
        int colon = name.indexOf(':');
        return (colon >= 0 ? name.substring(colon + 1) : name).replace('_', ' ');
    }

    /** Active effects with level and time left, under the minimap. */
    private static void potions(GuiGraphicsExtractor g, Font font, EmberConfig cfg, LocalPlayer player,
                                int screenW, int y) {
        for (MobEffectInstance effect : player.getActiveEffects()) {
            String name = effect.getEffect().value().getDisplayName().getString();
            if (effect.getAmplifier() > 0) {
                name += " " + (effect.getAmplifier() + 1);
            }
            String time;
            if (effect.isInfiniteDuration()) {
                time = "\u221E";
            } else {
                int secs = effect.getDuration() / 20;
                time = (secs / 60) + ":" + String.format(Locale.ROOT, "%02d", secs % 60);
            }
            String text = name + "  " + time;
            int w = font.width(text);
            int x = screenW - MARGIN - w;
            HudLayout.mark(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight);
            if (cfg.showBackground) {
                g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
            }
            g.text(font, name, x, y, cfg.textColor, true);
            g.text(font, time, x + font.width(name + "  "), y, cfg.accentColor, true);
            y += font.lineHeight + 3;
        }
    }

    /** "Ember 0.3" in the top right corner. Returns the y below it. */
    private static int buildName(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int screenW) {
        int w = font.width(BUILD_NAME);
        int x = screenW - MARGIN - w;
        int y = MARGIN;
        HudLayout.mark(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight);
        if (cfg.showBackground) {
            g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
        }
        g.text(font, "Ember", x, y, cfg.accentColor, true);
        g.text(font, BUILD_NAME.substring(5), x + font.width("Ember"), y, cfg.textColor, true);
        return y + font.lineHeight + 4;
    }

    /** One "Label: value" line with an optional dark panel behind it. Returns the next y. */
    private static int line(GuiGraphicsExtractor g, Font font, EmberConfig cfg, int y, String label, String value) {
        String head = label + ": ";
        int w = font.width(head) + font.width(value);
        int h = font.lineHeight;
        HudLayout.mark(MARGIN - PAD + 1, y - 2, MARGIN + w + PAD, y + h);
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
    private static void waypoints(GuiGraphicsExtractor g, Font font, EmberConfig cfg, Minecraft mc, LocalPlayer player, int top) {
        String dim = Waypoints.dimension(mc);
        int screenW = mc.getWindow().getGuiScaledWidth();
        int y = top;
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
            HudLayout.mark(x - PAD, y - 2, x + w + PAD, y + font.lineHeight);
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
        HudLayout.mark(x, y, x + w, y + h);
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
        boolean bow = holding(player, Items.BOW) || holding(player, Items.CROSSBOW);
        int arrows = cfg.showArrows && bow ? count(player, Items.ARROW, Items.SPECTRAL_ARROW, Items.TIPPED_ARROW) : -1;
        int totems = cfg.showTotems ? count(player, Items.TOTEM_OF_UNDYING) : 0;
        int lines = (cfg.showArmor ? 5 : 0) + (arrows >= 0 ? 1 : 0) + (totems > 0 ? 1 : 0);
        int y = screenH - MARGIN - h * lines;
        if (cfg.showArmor) {
            for (int i = 0; i < ARMOR.length; i++) {
                y = armorLine(g, font, cfg, ARMOR_LABEL[i], player.getItemBySlot(ARMOR[i]), screenW, y);
            }
            y = armorLine(g, font, cfg, "Hand", player.getMainHandItem(), screenW, y);
        }
        if (arrows >= 0) {
            y = textLine(g, font, cfg, "Arrows", String.valueOf(arrows), arrows == 0 ? 0xFFF25C54 : cfg.textColor, screenW, y);
        }
        if (totems > 0) {
            textLine(g, font, cfg, "Totems", String.valueOf(totems), 0xFFFFD24D, screenW, y);
        }
    }

    private static int textLine(GuiGraphicsExtractor g, Font font, EmberConfig cfg, String label, String value, int color,
                                int screenW, int y) {
        String head = label + ": ";
        int w = font.width(head) + font.width(value);
        int x = screenW - MARGIN - w;
        HudLayout.mark(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight);
        if (cfg.showBackground) {
            g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
        }
        g.text(font, head, x, y, cfg.accentColor, true);
        g.text(font, value, x + font.width(head), y, color, true);
        return y + font.lineHeight + 3;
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
        HudLayout.mark(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight);
        if (cfg.showBackground) {
            g.fill(x - PAD, y - 2, screenW - MARGIN + PAD - 1, y + font.lineHeight, PANEL);
        }
        g.text(font, head, x, y, cfg.accentColor, true);
        g.text(font, value, x + font.width(head), y, color, true);
        return y + h;
    }
}
