package dev.ember.client;

import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.components.StringWidget;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

import java.util.function.Consumer;
import java.util.function.Supplier;

/** Simple settings screen built only from vanilla buttons. Open it with Right Shift. */
public final class EmberSettingsScreen extends Screen {
    private final Screen parent;

    public EmberSettingsScreen(Screen parent) {
        super(Component.literal("Ember Client"));
        this.parent = parent;
    }

    @Override
    protected void init() {
        EmberConfig cfg = EmberConfig.get();
        int bw = 150;
        int bh = 20;
        int gap = 4;
        int left = this.width / 2 - bw - gap / 2;
        int right = this.width / 2 + gap / 2;
        int top = this.height / 4;

        this.addRenderableWidget(new StringWidget(0, top - 24, this.width, 9, this.title, this.font));

        toggle(left, top, bw, bh, "FPS", () -> cfg.showFps, v -> cfg.showFps = v);
        toggle(right, top, bw, bh, "CPS", () -> cfg.showCps, v -> cfg.showCps = v);
        toggle(left, top + (bh + gap), bw, bh, "Keystrokes", () -> cfg.showKeystrokes, v -> cfg.showKeystrokes = v);
        toggle(right, top + (bh + gap), bw, bh, "Armor", () -> cfg.showArmor, v -> cfg.showArmor = v);
        toggle(left, top + (bh + gap) * 2, bw, bh, "Coordinates", () -> cfg.showCoords, v -> cfg.showCoords = v);
        toggle(right, top + (bh + gap) * 2, bw, bh, "Background", () -> cfg.showBackground, v -> cfg.showBackground = v);
        toggle(left, top + (bh + gap) * 3, bw, bh, "Zoom", () -> cfg.zoomEnabled, v -> cfg.zoomEnabled = v);

        this.addRenderableWidget(Button.builder(zoomLabel(cfg), b -> {
            cfg.zoomFactor = cfg.zoomFactor >= 6 ? 2 : cfg.zoomFactor + 2;
            b.setMessage(zoomLabel(cfg));
        }).bounds(right, top + (bh + gap) * 3, bw, bh).build());

        toggle(left, top + (bh + gap) * 4, bw, bh, "Waypoints", () -> cfg.showWaypoints, v -> cfg.showWaypoints = v);
        toggle(right, top + (bh + gap) * 4, bw, bh, "Death points", () -> cfg.deathWaypoints, v -> cfg.deathWaypoints = v);
        toggle(left, top + (bh + gap) * 5, bw, bh, "Build name", () -> cfg.showVersion, v -> cfg.showVersion = v);
        this.addRenderableWidget(Button.builder(Component.literal("Waypoint list..."), b -> {
            EmberConfig.save();
            this.minecraft.gui.setScreen(new WaypointScreen(this));
        }).bounds(right, top + (bh + gap) * 5, bw, bh).build());

        this.addRenderableWidget(Button.builder(Component.literal("Done"), b -> this.onClose())
                .bounds(this.width / 2 - 100, top + (bh + gap) * 6 + gap, 200, bh).build());
    }

    private void toggle(int x, int y, int w, int h, String name, Supplier<Boolean> get, Consumer<Boolean> set) {
        this.addRenderableWidget(Button.builder(label(name, get.get()), b -> {
            set.accept(!get.get());
            b.setMessage(label(name, get.get()));
        }).bounds(x, y, w, h).build());
    }

    private static Component label(String name, boolean on) {
        return Component.literal(name + ": " + (on ? "ON" : "OFF"));
    }

    private static Component zoomLabel(EmberConfig cfg) {
        return Component.literal("Zoom strength: " + cfg.zoomFactor + "x");
    }

    @Override
    public void onClose() {
        EmberConfig.save();
        this.minecraft.gui.setScreen(this.parent);
    }
}
