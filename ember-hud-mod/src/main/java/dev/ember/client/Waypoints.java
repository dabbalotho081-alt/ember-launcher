package dev.ember.client;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.reflect.TypeToken;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ServerData;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.server.MinecraftServer;

import java.io.IOException;
import java.io.Reader;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.time.LocalTime;
import java.time.format.DateTimeFormatter;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Waypoints, saved per world or server in .minecraft/config/emberclient/waypoints/.
 * A death point is added automatically each time you die; the newest few are kept.
 */
public final class Waypoints {
    public static final class Waypoint {
        public String name;
        public int x;
        public int y;
        public int z;
        /** Dimension as the game prints it, e.g. "ResourceKey[minecraft:dimension / minecraft:overworld]". */
        public String dimension;
        public boolean death;
        public boolean visible = true;

        Waypoint() {
        }

        Waypoint(String name, int x, int y, int z, String dimension, boolean death) {
            this.name = name;
            this.x = x;
            this.y = y;
            this.z = z;
            this.dimension = dimension;
            this.death = death;
        }

        /** Short dimension name for display: "overworld", "the_nether", "the_end". */
        public String dimensionName() {
            String d = dimension == null ? "" : dimension;
            int slash = d.lastIndexOf('/');
            String s = slash >= 0 ? d.substring(slash + 1) : d;
            s = s.replace("]", "").trim();
            int colon = s.indexOf(':');
            return colon >= 0 ? s.substring(colon + 1) : s;
        }
    }

    private static final Gson GSON = new GsonBuilder().setPrettyPrinting().create();
    private static final int MAX_DEATH_POINTS = 5;
    private static final DateTimeFormatter TIME = DateTimeFormatter.ofPattern("HH:mm");

    private static String loadedKey;
    private static List<Waypoint> list = new ArrayList<>();
    private static boolean wasDead;

    private Waypoints() {
    }

    /** Name of the world or server you're in, used as the file name. Null when not in a world. */
    static String worldKey(Minecraft mc) {
        if (mc.level == null) {
            return null;
        }
        String raw;
        ServerData server = mc.getCurrentServer();
        MinecraftServer local = mc.getSingleplayerServer();
        if (local != null) {
            raw = "local_" + local.getWorldData().getLevelName();
        } else if (server != null) {
            raw = "server_" + server.ip;
        } else {
            raw = "unknown";
        }
        return raw.toLowerCase(Locale.ROOT).replaceAll("[^a-z0-9._-]", "_");
    }

    static String dimension(Minecraft mc) {
        return mc.level == null ? "" : mc.level.dimension().toString();
    }

    /** Waypoints for the world you're in now (loads them the first time). */
    public static List<Waypoint> current() {
        Minecraft mc = Minecraft.getInstance();
        String key = worldKey(mc);
        if (key == null) {
            loadedKey = null;
            list = new ArrayList<>();
            return list;
        }
        if (!key.equals(loadedKey)) {
            loadedKey = key;
            list = load(key);
        }
        return list;
    }

    private static Path file(String key) {
        return FabricLoader.getInstance().getConfigDir().resolve("emberclient").resolve("waypoints").resolve(key + ".json");
    }

    private static List<Waypoint> load(String key) {
        Path path = file(key);
        if (Files.exists(path)) {
            try (Reader reader = Files.newBufferedReader(path, StandardCharsets.UTF_8)) {
                List<Waypoint> loaded = GSON.fromJson(reader, new TypeToken<List<Waypoint>>() { }.getType());
                if (loaded != null) {
                    return new ArrayList<>(loaded);
                }
            } catch (IOException | RuntimeException e) {
                EmberClient.LOGGER.warn("Could not read waypoints for {}", key, e);
            }
        }
        return new ArrayList<>();
    }

    public static void save() {
        if (loadedKey == null) {
            return;
        }
        try {
            Path path = file(loadedKey);
            Files.createDirectories(path.getParent());
            try (Writer writer = Files.newBufferedWriter(path, StandardCharsets.UTF_8)) {
                GSON.toJson(list, writer);
            }
        } catch (IOException e) {
            EmberClient.LOGGER.warn("Could not save waypoints", e);
        }
    }

    /** Adds a waypoint where you're standing. */
    public static Waypoint addHere(Minecraft mc, String name, boolean death) {
        LocalPlayer p = mc.player;
        if (p == null) {
            return null;
        }
        List<Waypoint> wps = current();
        Waypoint wp = new Waypoint(name, p.getBlockX(), p.getBlockY(), p.getBlockZ(), dimension(mc), death);
        wps.add(wp);
        if (death) {
            // Keep only the newest death points.
            long deaths = wps.stream().filter(w -> w.death).count();
            for (int i = 0; i < wps.size() && deaths > MAX_DEATH_POINTS; i++) {
                if (wps.get(i).death) {
                    wps.remove(i);
                    i--;
                    deaths--;
                }
            }
        }
        save();
        return wp;
    }

    public static void addManual(Minecraft mc) {
        int n = (int) current().stream().filter(w -> !w.death).count() + 1;
        addHere(mc, "Waypoint " + n, false);
    }

    public static void remove(Waypoint wp) {
        current().remove(wp);
        save();
    }

    public static void clearDeaths() {
        current().removeIf(w -> w.death);
        save();
    }

    /** Called every client tick: adds a death point the moment you die. */
    static void tick(Minecraft mc) {
        LocalPlayer p = mc.player;
        if (p == null) {
            wasDead = false;
            return;
        }
        boolean dead = p.isDeadOrDying();
        if (dead && !wasDead && EmberConfig.get().deathWaypoints) {
            addHere(mc, "Death " + LocalTime.now().format(TIME), true);
        }
        wasDead = dead;
    }
}
