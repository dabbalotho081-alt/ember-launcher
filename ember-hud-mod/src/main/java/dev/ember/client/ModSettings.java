package dev.ember.client;

import net.fabricmc.loader.api.FabricLoader;
import net.fabricmc.loader.api.ModContainer;
import net.fabricmc.loader.api.entrypoint.EntrypointContainer;
import net.fabricmc.loader.api.metadata.CustomValue;
import net.fabricmc.loader.api.metadata.ModMetadata;
import net.minecraft.client.gui.screens.Screen;

import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * Finds every installed mod and, where the mod has one, its settings screen. Mods publish their
 * settings screen through Mod Menu's "modmenu" entry point; Ember reads that entry point itself,
 * so a mod's settings open from Ember's menu whether or not Mod Menu is installed.
 * Reflection keeps Ember from needing Mod Menu to build or run.
 */
final class ModSettings {
    /** One mod in the list. */
    record Entry(String id, String name, String version, Object factory) {
        boolean hasSettings() {
            return factory != null;
        }
    }

    private static final Set<String> HIDDEN = Set.of("java", "minecraft", "fabricloader", "mixinextras", EmberClient.MOD_ID);
    private static List<Entry> cache;

    private ModSettings() {
    }

    static synchronized List<Entry> all() {
        if (cache != null) {
            return cache;
        }
        Map<String, Object> factories = new HashMap<>();
        Map<String, Object> provided = new HashMap<>();
        for (EntrypointContainer<Object> ep : safeEntrypoints()) {
            String owner = ep.getProvider().getMetadata().getId();
            try {
                Object api = ep.getEntrypoint();
                Object own = call(api, "getModConfigScreenFactory");
                if (own != null && !factories.containsKey(owner)) {
                    factories.put(owner, own);
                }
                Object more = call(api, "getProvidedConfigScreenFactories");
                if (more instanceof Map<?, ?> m) {
                    m.forEach((k, v) -> {
                        if (k instanceof String s && v != null) {
                            provided.putIfAbsent(s, v);
                        }
                    });
                }
            } catch (Throwable t) {
                EmberClient.LOGGER.warn("Couldn't read the settings entry of {}", owner, t);
            }
        }
        provided.forEach(factories::putIfAbsent);

        List<Entry> list = new ArrayList<>();
        for (ModContainer mod : FabricLoader.getInstance().getAllMods()) {
            ModMetadata m = mod.getMetadata();
            String id = m.getId();
            if (HIDDEN.contains(id) || isLibrary(mod)) {
                continue;
            }
            list.add(new Entry(id, m.getName(), m.getVersion().getFriendlyString(), factories.get(id)));
        }
        // Mods with settings first, then by name.
        list.sort(Comparator.comparing((Entry e) -> !e.hasSettings())
                .thenComparing(e -> e.name().toLowerCase(Locale.ROOT)));
        cache = List.copyOf(list);
        return cache;
    }

    /** Opens the mod's settings; returns null when it has none or the mod refused. */
    static Screen open(Entry e, Screen parent) {
        if (e.factory() == null) {
            return null;
        }
        try {
            for (Method m : e.factory().getClass().getMethods()) {
                if (m.getName().equals("create") && m.getParameterCount() == 1) {
                    m.setAccessible(true);
                    Object s = m.invoke(e.factory(), parent);
                    return s instanceof Screen screen ? screen : null;
                }
            }
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't open the settings of {}", e.id(), t);
        }
        return null;
    }

    /** Mod Menu's own full list, when Mod Menu is installed. */
    static Screen modMenu(Screen parent) {
        try {
            Class<?> c = Class.forName("com.terraformersmc.modmenu.gui.ModsScreen");
            return (Screen) c.getConstructor(Screen.class).newInstance(parent);
        } catch (Throwable t) {
            return null;
        }
    }

    static boolean hasModMenu() {
        return FabricLoader.getInstance().isModLoaded("modmenu");
    }

    @SuppressWarnings({"unchecked", "rawtypes"})
    private static List<EntrypointContainer<Object>> safeEntrypoints() {
        try {
            return (List) FabricLoader.getInstance().getEntrypointContainers("modmenu", Object.class);
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("Couldn't list mod settings entries", t);
            return List.of();
        }
    }

    private static Object call(Object target, String name) {
        try {
            Method m = target.getClass().getMethod(name);
            m.setAccessible(true);
            return m.invoke(target);
        } catch (NoSuchMethodException e) {
            return null;
        } catch (Throwable t) {
            EmberClient.LOGGER.warn("{} failed in {}", name, target.getClass().getName(), t);
            return null;
        }
    }

    /** Fabric API's parts, mods nested inside other mods and mods marked as libraries stay out of the list. */
    private static boolean isLibrary(ModContainer mod) {
        if (mod.getContainingMod().isPresent()) {
            return true;
        }
        ModMetadata m = mod.getMetadata();
        if (m.getId().startsWith("fabric-") && !m.getId().equals("fabric-api")) {
            return true;
        }
        CustomValue mm = m.getCustomValue("modmenu");
        if (mm != null && mm.getType() == CustomValue.CvType.OBJECT) {
            CustomValue badges = mm.getAsObject().get("badges");
            if (badges != null && badges.getType() == CustomValue.CvType.ARRAY) {
                for (CustomValue b : badges.getAsArray()) {
                    if (b.getType() == CustomValue.CvType.STRING && b.getAsString().equals("library")) {
                        return true;
                    }
                }
            }
            if (mm.getAsObject().get("parent") != null) {
                return true;
            }
        }
        return false;
    }
}
