package dev.ember.client;

import com.google.gson.Gson;
import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.message.v1.ClientReceiveMessageEvents;
import net.fabricmc.fabric.api.networking.v1.ServerPlayConnectionEvents;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.server.IntegratedServer;
import net.minecraft.network.chat.Component;

import java.io.Reader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.HashSet;
import java.util.Locale;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Hosting your own world with friends.
 *
 * 1. When e4mc posts the public address of a world opened to LAN, it's written to
 *    ember-hosting-address.json in the game folder, so the Ember launcher can tell your friends.
 * 2. "Let offline accounts join" (set in the Ember launcher, written to config/ember-hosting.json):
 *    while your world is open to LAN, it stops checking players' Microsoft sign-in, and only lets in
 *    the names you allowed. The launcher only turns this on for an account that passed its Minecraft
 *    ownership check. It never changes servers you join.
 */
public final class Hosting {
    private static final Gson GSON = new Gson();
    private static final Pattern E4MC = Pattern.compile("\\b([a-z0-9-]+(?:\\.[a-z0-9-]+)*\\.e4mc\\.link)\\b");

    private static boolean letOfflineJoin = false;
    private static final Set<String> allowed = new HashSet<>();
    private static boolean applied = false;
    private static String hostName = "";

    private Hosting() {}

    static void init() {
        load();
        ClientReceiveMessageEvents.GAME.register((message, overlay) -> {
            if (overlay) {
                return;
            }
            Matcher m = E4MC.matcher(message.getString().toLowerCase(Locale.ROOT));
            if (m.find()) {
                writeAddress(m.group(1));
            }
        });

        // Watch for the world being opened to LAN, then relax the sign-in check if the host asked for it.
        ClientTickEvents.END_CLIENT_TICK.register(client -> {
            IntegratedServer server = client.getSingleplayerServer();
            if (server == null) {
                applied = false;
                return;
            }
            if (!applied && server.isPublished()) {
                applied = true;
                load();
                hostName = client.getUser().getName();
                if (letOfflineJoin) {
                    server.execute(() -> server.setUsesAuthentication(false));
                    EmberClient.LOGGER.info("Ember: offline accounts may join this world; allowed names: {}", allowed);
                }
            }
        });

        // Only the allowed names get in while the sign-in check is off.
        ServerPlayConnectionEvents.JOIN.register((handler, sender, server) -> {
            if (!offlineJoinActive()) {
                return;
            }
            String name = handler.getPlayer().getName().getString();
            if (name.equalsIgnoreCase(hostName) || allowed.contains(name.toLowerCase(Locale.ROOT))) {
                return;
            }
            handler.disconnect(Component.literal("This world only lets in the players its host allowed."));
        });
    }

    /** True while this PC hosts an open world with the sign-in check turned off. */
    public static boolean offlineJoinActive() {
        return applied && letOfflineJoin;
    }

    private static void load() {
        letOfflineJoin = false;
        allowed.clear();
        Path file = FabricLoader.getInstance().getConfigDir().resolve("ember-hosting.json");
        if (!Files.isRegularFile(file)) {
            return;
        }
        try (Reader r = Files.newBufferedReader(file, StandardCharsets.UTF_8)) {
            JsonObject o = GSON.fromJson(r, JsonObject.class);
            if (o == null) {
                return;
            }
            letOfflineJoin = o.has("letOfflineJoin") && o.get("letOfflineJoin").getAsBoolean();
            if (o.has("allowed") && o.get("allowed").isJsonArray()) {
                JsonArray a = o.getAsJsonArray("allowed");
                for (JsonElement e : a) {
                    String n = e.getAsString().trim();
                    if (n.matches("[A-Za-z0-9_]{3,16}")) {
                        allowed.add(n.toLowerCase(Locale.ROOT));
                    }
                }
            }
            // No allowed names means nobody else gets in, so don't open the door at all.
            if (allowed.isEmpty()) {
                letOfflineJoin = false;
            }
        } catch (Exception e) {
            EmberClient.LOGGER.warn("Ember: couldn't read ember-hosting.json", e);
            letOfflineJoin = false;
        }
    }

    private static void writeAddress(String address) {
        Path file = FabricLoader.getInstance().getGameDir().resolve("ember-hosting-address.json");
        JsonObject o = new JsonObject();
        o.addProperty("address", address);
        o.addProperty("at", System.currentTimeMillis());
        try {
            Files.writeString(file, GSON.toJson(o), StandardCharsets.UTF_8);
        } catch (Exception e) {
            EmberClient.LOGGER.warn("Ember: couldn't save the world address", e);
        }
    }
}
