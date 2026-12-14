package dev.ember.client;

import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.mojang.blaze3d.platform.NativeImage;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.texture.DynamicTexture;
import net.minecraft.core.ClientAsset;
import net.minecraft.resources.Identifier;
import net.minecraft.world.entity.player.PlayerModelType;
import net.minecraft.world.entity.player.PlayerSkin;

import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Locale;
import java.util.UUID;

/**
 * The skin you picked in the Ember launcher for an offline account. The launcher puts the picture
 * in config/ember-skin.png when you start a profile with that account. It is shown only on your
 * own player, on your own screen: offline accounts have no skin on Minecraft's servers, so other
 * players still see a default skin.
 */
public final class OfflineSkin {
    private static final Identifier TEXTURE = EmberClient.id("offline_skin");

    private static boolean tried;
    private static String uuid;
    private static PlayerModelType model;
    private static ClientAsset.Texture texture;

    private OfflineSkin() {
    }

    /** Loads the picture once, on the game's main thread, where textures can be made. */
    public static void tick(Minecraft client) {
        if (tried) {
            return;
        }
        tried = true;
        Path dir = FabricLoader.getInstance().getConfigDir();
        Path json = dir.resolve("ember-skin.json");
        Path png = dir.resolve("ember-skin.png");
        if (!Files.isRegularFile(json) || !Files.isRegularFile(png)) {
            return;
        }
        try {
            JsonObject o = JsonParser.parseString(Files.readString(json)).getAsJsonObject();
            String id = o.has("uuid") ? o.get("uuid").getAsString() : "";
            boolean slim = o.has("slim") && o.get("slim").getAsBoolean();
            NativeImage image;
            try (InputStream in = Files.newInputStream(png)) {
                image = NativeImage.read(in);
            }
            if (image.getWidth() != 64 || image.getHeight() != 64) {
                image.close();
                EmberClient.LOGGER.warn("The offline skin isn't 64 by 64 pixels; not using it");
                return;
            }
            client.getTextureManager().register(TEXTURE, new DynamicTexture(() -> "Ember offline skin", image));
            texture = new ClientAsset.DownloadedTexture(TEXTURE, "");
            model = slim ? PlayerModelType.SLIM : PlayerModelType.WIDE;
            uuid = clean(id);
            EmberClient.LOGGER.info("Offline skin ready");
        } catch (Exception e) {
            EmberClient.LOGGER.warn("Couldn't load the offline skin", e);
        }
    }

    /** The skin to show for this player: yours when it's you, otherwise the one the game chose. */
    public static PlayerSkin apply(UUID player, PlayerSkin original) {
        if (texture == null || player == null || original == null || !clean(player.toString()).equals(uuid)) {
            return original;
        }
        return new PlayerSkin(texture, original.cape(), original.elytra(), model, false);
    }

    private static String clean(String id) {
        return id.replace("-", "").toLowerCase(Locale.ROOT);
    }
}
