package io.github.mamesj.omeganx;

import java.util.Arrays;

public final class UltraSunPanelTest {
    public static void main(String[] args) {
        Panel panel = new Panel();
        int[] frame = new int[224 * 126];
        assert !panel.update(frame);
        assert !panel.update(frame);
        for (int y = 27; y < 99; y++) {
            Arrays.fill(frame, y * 224, y * 224 + 128, 0xff406080);
        }
        frame[63 * 224 + 176] = -1; // centered touch cursor
        frame[122 * 224 + 8] = -1; // clock
        assert !panel.update(frame);
        assert panel.update(frame);
        // Pause replaces the picture with the full-screen hub. Resuming restores
        // the cursor at the last touched position, not necessarily the center.
        frame[0] = -1;
        assert !panel.update(frame);
        frame[0] = frame[63 * 224 + 176] = 0;
        for (int y = 114; y <= 122; y++) {
            Arrays.fill(frame, y * 224 + 16, y * 224 + 32, 0xff333333);
        }
        int cursor = 73 * 224 + 193;
        frame[cursor] = 0xffa3a3a3;
        frame[cursor + 1] = 0xff686868;
        frame[cursor - 224] = 0xff151515;
        frame[cursor + 224] = 0xff404040;
        assert !panel.update(frame);
        assert panel.update(frame);
        panel.reset();
        assert !panel.update(frame);
        assert panel.update(frame);
        frame[cursor] = 0xffff4000;
        assert !panel.update(frame);
        frame[cursor] = -1;
        assert !panel.update(frame);
        assert panel.update(frame);
        frame[40 * 224 + 150] = 0xff181818; // lower panel text
        assert !panel.update(frame);
        frame[cursor] = frame[cursor + 1] = frame[cursor - 224] = frame[cursor + 224] = 0;
        assert !panel.update(frame);
        assert !panel.update(frame);
        frame[40 * 224 + 150] = 0;
        assert !panel.update(frame);
        assert panel.update(frame);
        frame[8 * 224 + 110] = -1; // overlay
        assert !panel.update(frame);
        Arrays.fill(frame, -1); // already full width
        assert !panel.update(frame);
        assert !panel.update(frame);
    }
}
