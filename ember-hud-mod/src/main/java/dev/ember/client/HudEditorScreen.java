package dev.ember.client;

import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.Font;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.input.MouseButtonEvent;
import net.minecraft.network.chat.Component;

/**
 * Drag the parts of the Ember HUD around the screen. The HUD keeps drawing under this screen, and
 * EmberHud draws the boxes and labels (see {@link #drawOverlay}), so this class only handles the mouse.
 */
public final class HudEditorScreen extends PlainScreen {
    private final Screen parent;
    private HudLayout.Part dragging;
    private double startX;
    private double startY;
    private int[] startOffset;
    private static double mouseX = -1;
    private static double mouseY = -1;

    public HudEditorScreen(Screen parent) {
        super(Component.literal("Move the Ember HUD"));
        this.parent = parent;
    }

    @Override
    protected void init() {
        int y = this.height / 2 - 10;
        this.addRenderableWidget(Button.builder(Component.literal("Reset positions"), b -> {
            HudLayout.resetAll();
            EmberConfig.save();
        }).bounds(this.width / 2 - 102, y, 100, 20).build());
        this.addRenderableWidget(Button.builder(Component.literal("Done"), b -> this.onClose())
                .bounds(this.width / 2 + 2, y, 100, 20).build());
    }

    @Override
    public void mouseMoved(double x, double y) {
        mouseX = x;
        mouseY = y;
    }

    @Override
    public boolean mouseClicked(MouseButtonEvent event, boolean doubleClick) {
        if (super.mouseClicked(event, doubleClick)) {
            return true;
        }
        if (event.button() != 0) {
            return false;
        }
        HudLayout.Part part = partAt(event.x(), event.y());
        if (part == null) {
            return false;
        }
        dragging = part;
        startX = event.x();
        startY = event.y();
        startOffset = HudLayout.offset(part).clone();
        return true;
    }

    @Override
    public boolean mouseDragged(MouseButtonEvent event, double dx, double dy) {
        mouseX = event.x();
        mouseY = event.y();
        if (dragging == null) {
            return super.mouseDragged(event, dx, dy);
        }
        int[] base = HudLayout.base(dragging);
        int nx = startOffset[0] + (int) Math.round(event.x() - startX);
        int ny = startOffset[1] + (int) Math.round(event.y() - startY);
        if (base != null) {
            // Keep the whole part on screen.
            nx = Math.max(-base[0], Math.min(this.width - base[2], nx));
            ny = Math.max(-base[1], Math.min(this.height - base[3], ny));
        }
        HudLayout.setOffset(dragging, nx, ny);
        return true;
    }

    @Override
    public boolean mouseReleased(MouseButtonEvent event) {
        if (dragging != null) {
            dragging = null;
            EmberConfig.save();
            return true;
        }
        return super.mouseReleased(event);
    }

    @Override
    public void onClose() {
        EmberConfig.save();
        Minecraft.getInstance().gui.setScreen(parent);
    }

    private static HudLayout.Part partAt(double x, double y) {
        HudLayout.Part[] parts = HudLayout.Part.values();
        for (int i = parts.length - 1; i >= 0; i--) {
            int[] b = HudLayout.box(parts[i]);
            if (b != null && x >= b[0] - 2 && x <= b[2] + 2 && y >= b[1] - 2 && y <= b[3] + 2) {
                return parts[i];
            }
        }
        return null;
    }

    static boolean open() {
        return Minecraft.getInstance().gui.screen() instanceof HudEditorScreen;
    }

    /** Boxes and labels over each part; drawn by EmberHud after the parts while this screen is open. */
    static void drawOverlay(GuiGraphicsExtractor g, Font font, int screenW, int screenH) {
        String hint = "Drag a box to move that part of the HUD. Positions save when you let go.";
        g.text(font, hint, screenW / 2 - font.width(hint) / 2, 40, 0xFFFFFFFF, true);
        HudLayout.Part hover = partAt(mouseX, mouseY);
        for (HudLayout.Part part : HudLayout.Part.values()) {
            int[] b = HudLayout.box(part);
            if (b == null) {
                continue;
            }
            int color = part == hover ? 0xFFFF8A3D : 0xC0FFFFFF;
            g.fill(b[0] - 2, b[1] - 2, b[2] + 2, b[3] + 2, part == hover ? 0x30FF8A3D : 0x20FFFFFF);
            g.outline(b[0] - 2, b[1] - 2, b[2] - b[0] + 4, b[3] - b[1] + 4, color);
            int ly = b[3] + 4 + font.lineHeight > screenH ? b[1] - 4 - font.lineHeight : b[3] + 4;
            g.text(font, part.label, b[0], ly, color, true);
        }
    }
}
