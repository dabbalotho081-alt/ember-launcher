package dev.ember.client.mixin;

import dev.ember.client.CameraTools;
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import net.minecraft.client.player.ClientInput;
import net.minecraft.client.player.KeyboardInput;
import net.minecraft.world.entity.player.Input;
import net.minecraft.world.phys.Vec2;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** During free cam the movement keys fly the camera, so your player gets no movement from them. */
@Mixin(KeyboardInput.class)
public abstract class KeyboardInputMixin {
    @Unique
    private static Input emberclient$empty;
    @Unique
    private static boolean emberclient$looked;

    @Inject(method = "tick", at = @At("TAIL"), require = 0)
    private void emberclient$freeCam(CallbackInfo ci) {
        if (!CameraTools.freeCamActive()) {
            return;
        }
        ClientInput self = (ClientInput) (Object) this;
        Input empty = emberclient$emptyInput();
        if (empty != null) {
            self.keyPresses = empty;
        }
        ((ClientInputAccessor) self).emberclient$setMoveVector(Vec2.ZERO);
    }

    /** Input's "no keys pressed" constant, found once by type so a renamed field does not break the build. */
    @Unique
    private static Input emberclient$emptyInput() {
        if (!emberclient$looked) {
            emberclient$looked = true;
            try {
                for (Field f : Input.class.getDeclaredFields()) {
                    if (Modifier.isStatic(f.getModifiers()) && f.getType() == Input.class) {
                        f.setAccessible(true);
                        emberclient$empty = (Input) f.get(null);
                        break;
                    }
                }
            } catch (ReflectiveOperationException | RuntimeException e) {
                emberclient$empty = null;
            }
        }
        return emberclient$empty;
    }
}
