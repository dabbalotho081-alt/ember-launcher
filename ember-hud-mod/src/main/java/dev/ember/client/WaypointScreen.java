package dev.ember.client;

import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.components.StringWidget;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

import java.util.List;

/** Lists this world's waypoints: show or hide each one, delete it, or clear death points. */
public final class WaypointScreen extends Screen {
    private static final int PER_PAGE = 7;
    private final Screen parent;
    private int page;

    public WaypointScreen(Screen parent) {
        super(Component.literal("Waypoints"));
        this.parent = parent;
    }

    @Override
    protected void init() {
        List<Waypoints.Waypoint> wps = Waypoints.current();
        int pages = Math.max(1, (wps.size() + PER_PAGE - 1) / PER_PAGE);
        page = Math.min(page, pages - 1);

        int bh = 20;
        int gap = 4;
        int rowW = 300;
        int left = this.width / 2 - rowW / 2;
        int top = 40;

        this.addRenderableWidget(new StringWidget(0, 16, this.width, 9, this.title, this.font));

        if (wps.isEmpty()) {
            this.addRenderableWidget(new StringWidget(0, top + 10, this.width, 9,
                    Component.literal("No waypoints yet. Press B in game to add one here."), this.font));
        }

        int y = top;
        for (int i = page * PER_PAGE; i < Math.min(wps.size(), (page + 1) * PER_PAGE); i++) {
            Waypoints.Waypoint wp = wps.get(i);
            this.addRenderableWidget(Button.builder(rowLabel(wp), b -> {
                wp.visible = !wp.visible;
                Waypoints.save();
                b.setMessage(rowLabel(wp));
            }).bounds(left, y, rowW - 64, bh).build());
            this.addRenderableWidget(Button.builder(Component.literal("Delete"), b -> {
                Waypoints.remove(wp);
                this.rebuildWidgets();
            }).bounds(left + rowW - 60, y, 60, bh).build());
            y += bh + gap;
        }

        int bottom = top + PER_PAGE * (bh + gap) + 8;
        if (pages > 1) {
            this.addRenderableWidget(Button.builder(Component.literal("<"), b -> {
                page = (page + pages - 1) % pages;
                this.rebuildWidgets();
            }).bounds(left, bottom, 40, bh).build());
            this.addRenderableWidget(new StringWidget(left + 44, bottom + 6, rowW - 88, 9,
                    Component.literal("Page " + (page + 1) + " of " + pages), this.font));
            this.addRenderableWidget(Button.builder(Component.literal(">"), b -> {
                page = (page + 1) % pages;
                this.rebuildWidgets();
            }).bounds(left + rowW - 40, bottom, 40, bh).build());
            bottom += bh + gap;
        }

        this.addRenderableWidget(Button.builder(Component.literal("Add here"), b -> {
            Waypoints.addManual(this.minecraft);
            this.rebuildWidgets();
        }).bounds(left, bottom, (rowW - gap) / 2, bh).build());
        this.addRenderableWidget(Button.builder(Component.literal("Clear death points"), b -> {
            Waypoints.clearDeaths();
            this.rebuildWidgets();
        }).bounds(left + (rowW + gap) / 2, bottom, (rowW - gap) / 2, bh).build());

        this.addRenderableWidget(Button.builder(Component.literal("Done"), b -> this.onClose())
                .bounds(this.width / 2 - 100, bottom + bh + gap * 2, 200, bh).build());
    }

    private static Component rowLabel(Waypoints.Waypoint wp) {
        String eye = wp.visible ? "Shown" : "Hidden";
        return Component.literal(wp.name + "  " + wp.x + ", " + wp.y + ", " + wp.z
                + "  (" + wp.dimensionName() + ")  " + eye);
    }

    @Override
    public void onClose() {
        Waypoints.save();
        this.minecraft.gui.setScreen(this.parent);
    }
}
