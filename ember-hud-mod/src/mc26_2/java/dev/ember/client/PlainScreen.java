package dev.ember.client;

import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

/** A screen with no darkening or blur, so the game and the HUD stay visible under it. 26.2 copy. */
abstract class PlainScreen extends Screen {
    protected PlainScreen(Component title) {
        super(title);
    }

    @Override
    public void extractBackground(GuiGraphicsExtractor g, int mouseX, int mouseY, float partialTick) {
    }
}
