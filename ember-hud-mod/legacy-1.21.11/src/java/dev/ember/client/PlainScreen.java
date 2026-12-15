package dev.ember.client;

import net.minecraft.client.gui.GuiGraphics;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

/** A screen with no darkening or blur, so the game and the HUD stay visible under it. 1.21.11 copy. */
abstract class PlainScreen extends Screen {
    protected PlainScreen(Component title) {
        super(title);
    }

    @Override
    public void renderBackground(GuiGraphics g, int mouseX, int mouseY, float partialTick) {
    }
}
