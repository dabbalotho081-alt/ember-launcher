package dev.ember.client;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import net.fabricmc.loader.api.FabricLoader;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;

/** Settings, saved as JSON in .minecraft/config/emberclient.json. */
public final class EmberConfig {
    private static final Gson GSON = new GsonBuilder().setPrettyPrinting().create();
    private static EmberConfig instance = new EmberConfig();

    public boolean showFps = true;
    public boolean showCps = true;
    public boolean showKeystrokes = true;
    public boolean showArmor = true;
    public boolean showCoords = true;
    public boolean showBackground = true;
    public boolean zoomEnabled = true;
    /** Show visible waypoints on the HUD with distance and direction. */
    public boolean showWaypoints = true;
    /** Add a waypoint automatically where you die. */
    public boolean deathWaypoints = true;
    /** Show the Ember build name ("Ember 0.3") in the top right corner. */
    public boolean showVersion = true;
    public boolean showFacing = true;
    public boolean showPotions = true;
    public boolean showPing = true;
    public boolean showSpeed = false;
    public boolean showBiome = false;
    public boolean showClock = false;
    public boolean clock24h = true;
    public boolean showMemory = false;
    public boolean showServer = false;
    public boolean showMinimap = true;
    /** 0 small, 1 medium, 2 large. */
    public int minimapSize = 1;
    public boolean minimapWaypoints = true;
    public boolean minimapEntities = true;
    public boolean minimapEntityOutline = true;
    public boolean pauseMenuButton = true;
    public boolean showCombo = true;
    public boolean showReach = true;
    public boolean showPlayTime = false;
    public boolean showFood = false;
    public boolean showLight = false;
    /** Arrow count while holding a bow or crossbow. */
    public boolean showArrows = true;
    public boolean showTotems = true;
    /** A warning above the hotbar when a piece of armor is almost broken. */
    public boolean armorWarning = true;
    /** A red glow around the screen when you're at 30% health or less. */
    public boolean lowHealthWarning = true;
    /** "Inventory full" above the hotbar when there's no free slot. */
    public boolean inventoryFullWarning = true;
    /** A line saying whether you're sprinting or sneaking, and whether it's toggled. */
    public boolean showMovement = true;
    /** The block or creature you're looking at, with its health. */
    public boolean showTarget = false;
    public boolean showCompass = false;
    public boolean showPickups = true;
    public boolean nameTagHealth = true;
    public boolean nameTagArmor = true;
    public boolean showDayTime = true;
    public boolean showOtherDimension = true;
    public boolean compassWaypoints = true;
    /** Crosshair: 0 is the game's own; the others are Ember's (see Crosshair.STYLES). */
    public int crosshairStyle = 0;
    public int crosshairColor = 0;
    public int crosshairSize = 4;
    public int crosshairGap = 2;
    public int crosshairThickness = 1;
    public boolean crosshairOutline = true;
    /** Shows the attack cooldown under Ember's crosshair, as the game's crosshair does. */
    public boolean crosshairCooldown = true;
    /** Field of view above Quake Pro (110): 0 keeps the game's own setting. */
    public int extraFov = 0;
    /** How far each HUD part was dragged from its normal place, by part name. */
    public java.util.Map<String, int[]> hudOffsets = new java.util.HashMap<>();
    /** Ember has set FSR up once (picked FSR, 67%, left off). */
    public boolean upscalingSetUp = false;
    /** Ember has set frame generation up once (left off, only when needed). */
    public boolean frameGenSetUp = false;
    /** Anti-lag: the game waits for the graphics card before starting each frame. */
    public boolean antiLag = false;
    /** Ember has suited render and simulation distance to this graphics card once. */
    public boolean gpuTierApplied = false;
    /** Ember 0.13 and older: "Max brightness" set the slider to 1.0 and kept the old value in savedGamma. */
    public boolean brightMode = false;
    public double savedGamma = 0.5;
    /** Full bright: the world is lit as if by daylight everywhere. Your brightness setting is not changed. */
    public boolean fullBright = false;
    /** Free look: hold Left Alt to look around without turning your player. */
    public boolean freeLookEnabled = true;
    /** Free cam: F6 lets the camera fly on its own, in your own worlds only. */
    public boolean freeCamEnabled = true;
    /** Index into CameraTools.FREE_CAM_SPEEDS. */
    public int freeCamSpeed = 1;

    public static final int[] TEXT_COLORS = {0xFFFFFFFF, 0xFFD0D0D8, 0xFFFFE08A, 0xFF9FE8FF};
    public static final String[] TEXT_COLOR_NAMES = {"White", "Soft gray", "Warm yellow", "Ice blue"};
    public static final int[] ACCENT_COLORS = {0xFFFF8A3D, 0xFFFF5C7A, 0xFF5CD6FF, 0xFF7CF29A, 0xFFC08CFF, 0xFFFFD24D};
    public static final String[] ACCENT_COLOR_NAMES = {"Ember orange", "Rose", "Sky", "Mint", "Violet", "Gold"};

    public static int indexOf(int[] values, int value) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == value) {
                return i;
            }
        }
        return 0;
    }

    /** How many times closer zoom brings things: 2, 4, 6 or 8. */
    public int zoomFactor = 4;
    /** ARGB colour of the HUD text. */
    public int textColor = 0xFFFFFFFF;
    /** ARGB colour used for highlights (pressed keys, labels). */
    public int accentColor = 0xFFFF8A3D;

    public static EmberConfig get() {
        return instance;
    }

    private static Path file() {
        return FabricLoader.getInstance().getConfigDir().resolve("emberclient.json");
    }

    public static void load() {
        Path path = file();
        if (Files.exists(path)) {
            try (Reader reader = Files.newBufferedReader(path, StandardCharsets.UTF_8)) {
                EmberConfig loaded = GSON.fromJson(reader, EmberConfig.class);
                if (loaded != null) {
                    instance = loaded;
                }
            } catch (IOException | RuntimeException e) {
                EmberClient.LOGGER.warn("Could not read Ember settings, using defaults", e);
            }
        }
        save();
    }

    public static void save() {
        try {
            Files.createDirectories(file().getParent());
            try (Writer writer = Files.newBufferedWriter(file(), StandardCharsets.UTF_8)) {
                GSON.toJson(instance, writer);
            }
        } catch (IOException e) {
            EmberClient.LOGGER.warn("Could not save Ember settings", e);
        }
    }
}
