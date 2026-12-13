package dev.ember.client;

import java.util.ArrayDeque;

/**
 * Counts clicks per second by watching a button go from up to down.
 * Polled once per rendered frame, which is far faster than anyone can click.
 */
final class ClickCounter {
    private final ArrayDeque<Long> clicks = new ArrayDeque<>();
    private boolean wasDown;

    void update(boolean down) {
        long now = System.currentTimeMillis();
        if (down && !wasDown) {
            clicks.addLast(now);
        }
        wasDown = down;
        while (!clicks.isEmpty() && now - clicks.peekFirst() > 1000L) {
            clicks.removeFirst();
        }
    }

    int cps() {
        return clicks.size();
    }
}
