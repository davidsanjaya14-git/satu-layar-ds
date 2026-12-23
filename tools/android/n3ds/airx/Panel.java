package io.github.mamesj.omeganx;

/** Ultra Sun's 16:9 + 4:3 fallback layout at 224x126. */
final class Panel {
    static final int W = 224, H = 126, TOP_WIDTH = 128, BAR = 27;
    private int consecutive;

    void reset() {
        consecutive = 0;
    }

    boolean update(int[] pixels) {
        if (!onlyTop(pixels)) {
            reset();
            return false;
        }
        // Don't zoom for a single dark frame. Reveal choices on the first visible frame.
        consecutive = Math.min(2, consecutive + 1);
        return consecutive == 2;
    }

    private static boolean onlyTop(int[] pixels) {
        int lit = 0, left = 0, right = 0, above = 0, below = 0;
        int minX = W, maxX = -1, minY = H, maxY = -1, peak = 0;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                if ((pixels[y * W + x] & 0x00f8f8f8) == 0) continue;
                // Touch Resume leaves a Menu hint above the clock's usual bounds.
                if (y >= H - 13 && x >= 15 && x <= 32) continue;
                if (y >= H - 10 && x < 60) continue;
                if (y < BAR - 1 || y >= H - BAR + 1) return false;
                if (x > TOP_WIDTH) {
                    // The touch cursor stays at its last position across pause/resume.
                    // At this sample size it is one white dot with a small gray fringe.
                    int rgb = pixels[y * W + x];
                    int r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
                    if (Math.max(r, Math.max(g, b)) - Math.min(r, Math.min(g, b)) > 8) return false;
                    minX = Math.min(minX, x);
                    maxX = Math.max(maxX, x);
                    minY = Math.min(minY, y);
                    maxY = Math.max(maxY, y);
                    if (maxX - minX > 2 || maxY - minY > 2) return false;
                    peak = Math.max(peak, r);
                    continue;
                }
                lit++;
                if (x < 8) left++;
                if (x >= TOP_WIDTH - 8) right++;
                if (y < BAR + 8) above++;
                if (y >= H - BAR - 8) below++;
            }
        }
        return (maxX < 0 || peak >= 64)
                && lit > 600 && left > 10 && right > 10 && above > 10 && below > 10;
    }
}
