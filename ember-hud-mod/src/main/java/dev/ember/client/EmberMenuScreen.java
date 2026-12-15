package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.components.EditBox;
import net.minecraft.client.gui.components.StringWidget;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.function.Consumer;
import java.util.function.IntConsumer;
import java.util.function.IntSupplier;
import java.util.function.Supplier;

/**
 * The Ember options menu: one tab per area, an ON/OFF switch for every Ember feature and a
 * second button for its setting where it has one. Open it with Right Shift or from the pause menu.
 */
public final class EmberMenuScreen extends Screen {
    private enum Tab {
        HUD("HUD"), INFO("Info"), MAP("Map"), PVP("PvP"), VIDEO("Video"), LOOK("Look"), MODS("Mods");

        final String label;

        Tab(String label) {
            this.label = label;
        }
    }

    /** One clickable cell: its text is read again after each click. */
    private record Cell(Supplier<String> text, Runnable click, boolean enabled) {
        Cell(Supplier<String> text, Runnable click) {
            this(text, click, true);
        }
    }

    /** One line of the menu: the feature's switch and, optionally, its setting. */
    private record Line(Cell main, Cell setting) {
    }

    private static Tab tab = Tab.HUD;
    private static String modQuery = "";
    private final Screen parent;
    private int page;

    public EmberMenuScreen(Screen parent) {
        super(Component.literal("Ember " + EmberHud.VERSION + " options"));
        this.parent = parent;
    }

    @Override
    protected void init() {
        this.addRenderableWidget(new StringWidget(0, 10, this.width, 9, this.title, this.font));

        // Tabs.
        Tab[] tabs = Tab.values();
        int tabW = Math.min(80, (this.width - 20) / tabs.length - 4);
        int tabsLeft = this.width / 2 - (tabs.length * (tabW + 4) - 4) / 2;
        for (int i = 0; i < tabs.length; i++) {
            Tab t = tabs[i];
            Button b = Button.builder(Component.literal(t == tab ? "> " + t.label + " <" : t.label), btn -> {
                tab = t;
                page = 0;
                this.rebuildWidgets();
            }).bounds(tabsLeft + i * (tabW + 4), 26, tabW, 20).build();
            b.active = t != tab;
            this.addRenderableWidget(b);
        }

        // The Mods tab gets a search box above its list.
        int top = 56;
        if (tab == Tab.MODS) {
            EditBox search = new EditBox(this.font, this.width / 2 - 157, top, 314, 20,
                    Component.literal("Search mods"));
            search.setHint(Component.literal("Search mods"));
            search.setValue(modQuery);
            search.setResponder(text -> {
                if (!text.equals(modQuery)) {
                    modQuery = text;
                    page = 0;
                    this.rebuildWidgets();
                }
            });
            this.addRenderableWidget(search);
            this.setInitialFocus(search);
            top += 26;
        }

        // Lines for the open tab, with pages when the window is short.
        List<Line> lines = linesFor(tab);
        int rowH = 24;
        int perPage = Math.max(3, (this.height - top - 56) / rowH);
        int pages = Math.max(1, (lines.size() + perPage - 1) / perPage);
        page = Math.min(page, pages - 1);

        int mainW = 190;
        int setW = 120;
        int left = this.width / 2 - (mainW + 4 + setW) / 2;
        int y = top;
        for (int i = page * perPage; i < Math.min(lines.size(), (page + 1) * perPage); i++) {
            Line line = lines.get(i);
            int w = line.setting() == null ? mainW + 4 + setW : mainW;
            addCell(line.main(), left, y, w);
            if (line.setting() != null) {
                addCell(line.setting(), left + mainW + 4, y, setW);
            }
            y += rowH;
        }

        int bottom = this.height - 28;
        if (pages > 1) {
            this.addRenderableWidget(Button.builder(Component.literal("<"), b -> {
                page = (page + pages - 1) % pages;
                this.rebuildWidgets();
            }).bounds(left, bottom - 26, 30, 20).build());
            this.addRenderableWidget(new StringWidget(left + 34, bottom - 20, mainW + setW - 64, 9,
                    Component.literal("Page " + (page + 1) + " of " + pages), this.font));
            this.addRenderableWidget(Button.builder(Component.literal(">"), b -> {
                page = (page + 1) % pages;
                this.rebuildWidgets();
            }).bounds(left + mainW + 4 + setW - 30, bottom - 26, 30, 20).build());
        }
        this.addRenderableWidget(Button.builder(Component.literal("Done"), b -> this.onClose())
                .bounds(this.width / 2 - 100, bottom, 200, 20).build());
    }

    private void addCell(Cell cell, int x, int y, int w) {
        Button button = Button.builder(Component.literal(cell.text().get()), b -> {
            cell.click().run();
            b.setMessage(Component.literal(cell.text().get()));
        }).bounds(x, y, w, 20).build();
        button.active = cell.enabled();
        this.addRenderableWidget(button);
    }

    // ---- What each tab holds ------------------------------------------------------------------

    private List<Line> linesFor(Tab t) {
        EmberConfig c = EmberConfig.get();
        List<Line> l = new ArrayList<>();
        switch (t) {
            case HUD -> {
                l.add(line(action("Move HUD parts...", () -> this.minecraft.gui.setScreen(new HudEditorScreen(this)))));
                l.add(line(toggle("FPS counter", () -> c.showFps, v -> c.showFps = v)));
                l.add(line(toggle("Clicks per second", () -> c.showCps, v -> c.showCps = v)));
                l.add(line(toggle("Keystrokes", () -> c.showKeystrokes, v -> c.showKeystrokes = v)));
                l.add(line(toggle("Armor and held item", () -> c.showArmor, v -> c.showArmor = v)));
                l.add(line(toggle("Potion effects", () -> c.showPotions, v -> c.showPotions = v)));
                l.add(line(toggle("Coordinates", () -> c.showCoords, v -> c.showCoords = v)));
                l.add(line(toggle("Facing", () -> c.showFacing, v -> c.showFacing = v)));
                l.add(line(toggle("Arrow count (with a bow)", () -> c.showArrows, v -> c.showArrows = v)));
                l.add(line(toggle("Totem count", () -> c.showTotems, v -> c.showTotems = v)));
                l.add(line(toggle("Armor about to break warning", () -> c.armorWarning, v -> c.armorWarning = v)));
                l.add(line(toggle("Low health glow", () -> c.lowHealthWarning, v -> c.lowHealthWarning = v)));
                l.add(line(toggle("Inventory full warning", () -> c.inventoryFullWarning, v -> c.inventoryFullWarning = v)));
                l.add(line(toggle("Sprint and sneak state", () -> c.showMovement, v -> c.showMovement = v)));
                l.add(line(toggle("What you're looking at", () -> c.showTarget, v -> c.showTarget = v)));
                l.add(line(toggle("Items you pick up", () -> c.showPickups, v -> c.showPickups = v)));
                l.add(new Line(toggle("Compass bar", () -> c.showCompass, v -> c.showCompass = v),
                        toggle("Waypoints on compass", () -> c.compassWaypoints, v -> c.compassWaypoints = v)));
            }
            case INFO -> {
                l.add(line(toggle("Ping", () -> c.showPing, v -> c.showPing = v)));
                l.add(line(toggle("Speed", () -> c.showSpeed, v -> c.showSpeed = v)));
                l.add(line(toggle("Biome", () -> c.showBiome, v -> c.showBiome = v)));
                l.add(new Line(toggle("Clock", () -> c.showClock, v -> c.showClock = v),
                        cycle("Format", new String[]{"24 hour", "12 hour"}, () -> c.clock24h ? 0 : 1,
                                i -> c.clock24h = i == 0)));
                l.add(line(toggle("Play time", () -> c.showPlayTime, v -> c.showPlayTime = v)));
                l.add(line(toggle("In-game day and time", () -> c.showDayTime, v -> c.showDayTime = v)));
                l.add(line(toggle("Nether / Overworld coordinates", () -> c.showOtherDimension, v -> c.showOtherDimension = v)));
                l.add(line(toggle("Food and saturation", () -> c.showFood, v -> c.showFood = v)));
                l.add(line(toggle("Light level", () -> c.showLight, v -> c.showLight = v)));
                l.add(line(toggle("Memory use", () -> c.showMemory, v -> c.showMemory = v)));
                l.add(line(toggle("Server address", () -> c.showServer, v -> c.showServer = v)));
            }
            case MAP -> {
                l.add(new Line(toggle("Minimap", () -> c.showMinimap, v -> c.showMinimap = v),
                        cycle("Size", new String[]{"Small", "Medium", "Large"}, () -> c.minimapSize,
                                i -> c.minimapSize = i)));
                l.add(line(toggle("Waypoints on minimap", () -> c.minimapWaypoints, v -> c.minimapWaypoints = v)));
                l.add(new Line(toggle("Creatures on minimap", () -> c.minimapEntities, v -> c.minimapEntities = v),
                        toggle("Outline", () -> c.minimapEntityOutline, v -> c.minimapEntityOutline = v)));
                l.add(line(toggle("Waypoints on screen", () -> c.showWaypoints, v -> c.showWaypoints = v)));
                l.add(line(toggle("Death points", () -> c.deathWaypoints, v -> c.deathWaypoints = v)));
                l.add(new Line(action("Waypoint list...", () -> {
                    EmberConfig.save();
                    this.minecraft.gui.setScreen(new WaypointScreen(this));
                }), action("Add one here", () -> Waypoints.addManual(this.minecraft))));
            }
            case PVP -> {
                Minecraft mc = Minecraft.getInstance();
                Options o = mc.options;
                l.add(line(toggle("Combo counter", () -> c.showCombo, v -> c.showCombo = v)));
                l.add(line(toggle("Reach display", () -> c.showReach, v -> c.showReach = v)));
                l.add(new Line(toggle("Health on name tags", () -> c.nameTagHealth, v -> c.nameTagHealth = v),
                        toggle("Armor", () -> c.nameTagArmor, v -> c.nameTagArmor = v)));
                l.add(new Line(toggle("Zoom (hold C)", () -> c.zoomEnabled, v -> c.zoomEnabled = v),
                        cycle("Strength", new String[]{"2x", "4x", "6x", "8x"},
                                () -> Math.max(0, c.zoomFactor / 2 - 1), i -> c.zoomFactor = (i + 1) * 2)));
                l.add(line(cycle("Field of view", new String[]{"Game setting", "115", "120", "130", "140", "150", "160", "170"},
                        () -> indexIn(new int[]{0, 115, 120, 130, 140, 150, 160, 170}, c.extraFov),
                        i -> c.extraFov = new int[]{0, 115, 120, 130, 140, 150, 160, 170}[i])));
                l.add(line(toggle("Toggle sprint", () -> o.toggleSprint().get(), v -> {
                    o.toggleSprint().set(v);
                    o.save();
                })));
                l.add(line(toggle("Toggle sneak", () -> o.toggleCrouch().get(), v -> {
                    o.toggleCrouch().set(v);
                    o.save();
                })));
                l.add(line(toggle("Camera shake when hurt", () -> o.damageTiltStrength().get() > 0, v -> {
                    o.damageTiltStrength().set(v ? 1.0 : 0.0);
                    o.save();
                })));
                l.add(line(toggle("FOV change when sprinting", () -> o.fovEffectScale().get() > 0, v -> {
                    o.fovEffectScale().set(v ? 1.0 : 0.0);
                    o.save();
                })));
                l.add(line(toggle("Nausea screen wobble", () -> o.screenEffectScale().get() > 0, v -> {
                    o.screenEffectScale().set(v ? 1.0 : 0.0);
                    o.save();
                })));
                l.add(line(toggle("Hide lightning flash", () -> o.hideLightningFlash().get(), v -> {
                    o.hideLightningFlash().set(v);
                    o.save();
                })));
                l.add(line(toggle("Full bright (G)", CameraTools::fullBright, CameraTools::setFullBright)));
                l.add(line(toggle("Free look (hold Left Alt)", () -> c.freeLookEnabled, v -> c.freeLookEnabled = v)));
                l.add(new Line(toggle("Free cam (F6, your own worlds)", () -> c.freeCamEnabled, v -> c.freeCamEnabled = v),
                        cycle("Speed", CameraTools.FREE_CAM_SPEED_NAMES, () -> c.freeCamSpeed, i -> c.freeCamSpeed = i)));
            }
            case VIDEO -> {
                l.add(line(new Cell(() -> "Graphics: " + GpuInfo.name(), () -> {}, false)));
                l.add(new Line(action("Run FPS benchmark (30 s)", () -> {
                    EmberConfig.save();
                    Benchmark.start(this.minecraft);
                }), new Cell(() -> Benchmark.lastResult().isEmpty() ? "No result yet" : "Last: " + Benchmark.lastResult(),
                        () -> {}, false)));
                if (ShaderLink.available()) {
                    for (ModSettings.Entry e : ModSettings.all()) {
                        if (e.id().equals("iris") && e.hasSettings()) {
                            l.add(new Line(action("Shaders...", () -> {
                                EmberConfig.save();
                                Screen s = ModSettings.open(e, this);
                                if (s != null) {
                                    this.minecraft.gui.setScreen(s);
                                }
                            }), new Cell(() -> ShaderLink.inUse() ? "Shaders: ON" : "Shaders: OFF", () -> {}, false)));
                        }
                    }
                    if (ShaderLink.pausedOthers()) {
                        l.add(line(new Cell(() -> "FSR and frame generation pause while shaders are on", () -> {}, false)));
                    }
                }
                if (!GpuInfo.estimate().isEmpty()) {
                    l.add(line(new Cell(GpuInfo::estimate, () -> {}, false)));
                }
                if (Upscaling.available() && !GpuInfo.fsrCapable()) {
                    l.add(line(new Cell(() -> "FSR needs OpenGL 4.3, which this card lacks", () -> {}, false)));
                } else if (Upscaling.available()) {
                    l.add(new Line(toggle("FSR upscaling", Upscaling::enabled, Upscaling::setEnabled),
                            cycle("Quality", qualityNames(), Upscaling::qualityIndex, Upscaling::setQualityIndex)));
                    List<String> methods = Upscaling.methodNames();
                    if (methods.size() > 1) {
                        l.add(line(cycle("FSR version", methods.toArray(new String[0]), Upscaling::methodIndex,
                                Upscaling::setMethodIndex)));
                    }
                    for (ModSettings.Entry e : ModSettings.all()) {
                        if (e.id().equals("super_resolution") && e.hasSettings()) {
                            l.add(line(action("More upscaling settings...", () -> {
                                EmberConfig.save();
                                Screen s = ModSettings.open(e, this);
                                if (s != null) {
                                    this.minecraft.gui.setScreen(s);
                                }
                            })));
                        }
                    }
                } else {
                    l.add(line(new Cell(() -> "FSR needs the Super Resolution mod", () -> {}, false)));
                }
                if (LosslessLink.active()) {
                    l.add(line(new Cell(() -> "Frame generation: Lossless Scaling (set in the launcher)", () -> {}, false)));
                } else if (FrameGen.available()) {
                    l.add(new Line(cycle("Frame generation", FrameGen.MODE_NAMES, FrameGen::modeIndex, FrameGen::setModeIndex),
                            toggle("Only when needed", FrameGen::onlyWhenNeeded, FrameGen::setOnlyWhenNeeded)));
                } else {
                    l.add(line(new Cell(() -> "Frame generation needs the Blend Frames mod", () -> {}, false)));
                }
                l.add(line(toggle(AntiLag.works() ? "Anti-lag" : "Anti-lag (OpenGL only)", () -> c.antiLag, v -> c.antiLag = v)));
                if (GpuInfo.afmfCapable()) {
                    l.add(line(new Cell(() -> "Also: AMD Fluid Motion Frames in AMD Software", () -> {}, false)));
                }
            }
            case LOOK -> {
                l.add(line(toggle("Panel behind HUD text", () -> c.showBackground, v -> c.showBackground = v)));
                // Changing the style shows or hides the other crosshair settings, so the page is rebuilt.
                l.add(line(new Cell(() -> "Crosshair: " + Crosshair.STYLES[Math.floorMod(c.crosshairStyle, Crosshair.STYLES.length)],
                        () -> {
                            c.crosshairStyle = Math.floorMod(c.crosshairStyle + 1, Crosshair.STYLES.length);
                            this.rebuildWidgets();
                        })));
                if (c.crosshairStyle > 0) {
                    l.add(new Line(cycle("Crosshair color", Crosshair.COLOR_NAMES, () -> c.crosshairColor, i -> c.crosshairColor = i),
                            toggle("Outline", () -> c.crosshairOutline, v -> c.crosshairOutline = v)));
                    l.add(new Line(cycle("Size", new String[]{"2", "3", "4", "5", "6", "8", "10"},
                            () -> indexIn(new int[]{2, 3, 4, 5, 6, 8, 10}, c.crosshairSize),
                            i -> c.crosshairSize = new int[]{2, 3, 4, 5, 6, 8, 10}[i]),
                            cycle("Gap", new String[]{"0", "1", "2", "3", "4", "6"},
                                    () -> indexIn(new int[]{0, 1, 2, 3, 4, 6}, c.crosshairGap),
                                    i -> c.crosshairGap = new int[]{0, 1, 2, 3, 4, 6}[i])));
                    l.add(new Line(cycle("Thickness", new String[]{"1", "2", "3"},
                            () -> Math.max(0, Math.min(2, c.crosshairThickness - 1)), i -> c.crosshairThickness = i + 1),
                            toggle("Cooldown", () -> c.crosshairCooldown, v -> c.crosshairCooldown = v)));
                }
                l.add(line(cycle("Text color", EmberConfig.TEXT_COLOR_NAMES,
                        () -> EmberConfig.indexOf(EmberConfig.TEXT_COLORS, c.textColor),
                        i -> c.textColor = EmberConfig.TEXT_COLORS[i])));
                l.add(line(cycle("Highlight color", EmberConfig.ACCENT_COLOR_NAMES,
                        () -> EmberConfig.indexOf(EmberConfig.ACCENT_COLORS, c.accentColor),
                        i -> c.accentColor = EmberConfig.ACCENT_COLORS[i])));
                l.add(line(toggle("Build name (top right)", () -> c.showVersion, v -> c.showVersion = v)));
                l.add(line(toggle("Ember button in pause menu", () -> c.pauseMenuButton, v -> c.pauseMenuButton = v)));
            }
            case MODS -> {
                String q = modQuery.trim().toLowerCase(Locale.ROOT);
                if (q.isEmpty() && ModSettings.hasModMenu()) {
                    l.add(line(action("All mods in Mod Menu...", () -> {
                        EmberConfig.save();
                        Screen s = ModSettings.modMenu(this);
                        if (s != null) {
                            this.minecraft.gui.setScreen(s);
                        }
                    })));
                }
                for (ModSettings.Entry e : ModSettings.all()) {
                    if (!q.isEmpty() && !e.name().toLowerCase(Locale.ROOT).contains(q)
                            && !e.id().toLowerCase(Locale.ROOT).contains(q)) {
                        continue;
                    }
                    String label = e.name() + "  " + e.version();
                    if (e.hasSettings()) {
                        Runnable open = () -> {
                            EmberConfig.save();
                            Screen s = ModSettings.open(e, this);
                            if (s != null) {
                                this.minecraft.gui.setScreen(s);
                            }
                        };
                        l.add(new Line(new Cell(() -> label, open, true), action("Settings...", open)));
                    } else {
                        l.add(new Line(new Cell(() -> label, () -> {}, true),
                                new Cell(() -> "No settings", () -> {}, false)));
                    }
                }
                if (l.isEmpty()) {
                    l.add(line(new Cell(() -> "No mods match", () -> {}, false)));
                }
            }
        }
        return l;
    }

    private static String[] qualityNames() {
        String[] names = new String[Upscaling.QUALITY.length];
        for (int i = 0; i < names.length; i++) {
            int q = Upscaling.QUALITY[i];
            names[i] = q + "%";
        }
        return names;
    }

    private static Line line(Cell main) {
        return new Line(main, null);
    }

    private static Cell toggle(String name, Supplier<Boolean> get, Consumer<Boolean> set) {
        return new Cell(() -> name + ": " + (get.get() ? "ON" : "OFF"), () -> set.accept(!get.get()));
    }

    private static int indexIn(int[] values, int value) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == value) {
                return i;
            }
        }
        return 0;
    }

    private static Cell cycle(String name, String[] values, IntSupplier get, IntConsumer set) {
        return new Cell(() -> name + ": " + values[Math.floorMod(get.getAsInt(), values.length)],
                () -> set.accept(Math.floorMod(get.getAsInt() + 1, values.length)));
    }

    private static Cell action(String name, Runnable run) {
        return new Cell(() -> name, run);
    }

    @Override
    public void onClose() {
        EmberConfig.save();
        this.minecraft.gui.setScreen(this.parent);
    }
}
