#include "../gba/frontend/present_clock.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main()
{
    PresentClock clock;
    for (int frame = 0; frame < 11; ++frame) assert(!clock.Observe(0.0001));
    assert(clock.Observe(0.0001));
    // A driver returning at once must not produce 500 presentations/second, and a sleep
    // that overshoots by a millisecond must not slow the pictures below 60 (#271).
    double now = 0;
    for (int frame = 0; frame < 600; ++frame)
    {
        now += frame % 2 ? 0.002 : 0.003;  // the work
        now += clock.Until(now) + 0.001;   // the wait, a millisecond long
    }
    assert(std::abs(now - 10.0) < 0.02);
    // A late picture is not waited for again, and the schedule catches up to it.
    PresentClock late;
    late.Observe(0); for (int i = 0; i < 12; ++i) late.Observe(0);
    double t = 0;
    late.Until(t);
    t += 0.025;                            // a 60th and a half of work
    assert(late.Until(t) < 0.0084 + 1e-9); // the next due a 60th after the one before
    t += 0.5;                              // a stall
    assert(late.Until(t) > 0.0166 && late.Until(t + 0.0167) >= 0); // started again from then
    PresentClock blocking;
    for (int frame = 0; frame < 600; ++frame)
    {
        assert(!blocking.Observe(1.0 / 240));
        assert(blocking.Until(frame / 240.0) == 0); // working high-refresh vsync keeps its rate
    }
    PresentClock mixed;
    for (int frame = 0; frame < 600; ++frame)
        assert(!mixed.Observe(frame % 8 ? 0.0001 : 0.004));

    // (#352) A slow picture (fast forward or heavy frame taking >= 12 ms) that misses
    // vsync makes Present return immediately, which must not falsely mark vsync unpaced.
    PresentClock slow;
    for (int frame = 0; frame < 60; ++frame)
        assert(!slow.Observe(0.0001, 0.020));
    // Fast frames on an ignored-vsync driver still trip detection in 12 frames.
    for (int frame = 0; frame < 11; ++frame)
        assert(!slow.Observe(0.0001, 0.003));
    assert(slow.Observe(0.0001, 0.003));

    // (#352) Fast-forward catch-up must never multiply `run > 1` by `speed`.
    {
        double due = 0.7;
        assert(FastForwardPace::ClampRun(3, 1, due) == 3);
        assert(std::abs(due - 0.7) < 1e-9);
        assert(FastForwardPace::ClampRun(0, 4, due) == 0);
        assert(std::abs(due - 0.7) < 1e-9);
        assert(FastForwardPace::ClampRun(4, 4, due) == 1);
        assert(due == 0.0);
    }

    // (#352) Fast-forward refresh budget keeps pictures hitting 60 Hz cleanly.
    auto runBatch = [](FastForwardPace& p, int speed, double hiddenCost, double shownCost, double refreshSec) {
        double elapsed = 0.0;
        int hidden = 0;
        while (p.AnotherHidden(hidden, speed, elapsed, refreshSec))
        {
            elapsed += hiddenCost;
            p.NoteHidden(hiddenCost);
            hidden++;
        }
        p.NoteShown(shownCost);
        return hidden + 1;
    };
    {
        // Fast PC: full 4x and 8x fit comfortably inside 60 Hz.
        FastForwardPace pc;
        for (int i = 0; i < 10; ++i) assert(runBatch(pc, 4, 0.0002, 0.0008, 1.0 / 60.0) == 4);
        for (int i = 0; i < 10; ++i) assert(runBatch(pc, 8, 0.0002, 0.0008, 1.0 / 60.0) == 8);

        // Switch V1 boosted + hidden video skipped: 4x fits at 60 visual FPS; 8x caps smoothly within 16.67 ms.
        FastForwardPace sw;
        for (int i = 0; i < 10; ++i) assert(runBatch(sw, 4, 0.0018, 0.0045, 1.0 / 60.0) == 4);
        int capped8 = 0;
        for (int i = 0; i < 10; ++i) capped8 = runBatch(sw, 8, 0.0018, 0.0045, 1.0 / 60.0);
        assert(capped8 == 6);
        assert((capped8 - 1) * 0.0018 + 0.0045 < 1.0 / 60.0);

        // Heavier scene (4 ms hidden, 7 ms shown): caps 4x to 3 frames (< 16.67 ms) so vsync stays smooth.
        FastForwardPace heavy;
        int cappedHeavy = 0;
        for (int i = 0; i < 10; ++i) cappedHeavy = runBatch(heavy, 4, 0.0040, 0.0070, 1.0 / 60.0);
        assert(cappedHeavy == 3);
        assert((cappedHeavy - 1) * 0.0040 + 0.0070 < 1.0 / 60.0);

        // Very slow device: fast forward still runs at least 2 frames (1 hidden + 1 shown).
        FastForwardPace verySlow;
        for (int i = 0; i < 10; ++i) assert(runBatch(verySlow, 4, 0.0060, 0.0120, 1.0 / 60.0) == 2);

        // 120 Hz screen (8.33 ms refresh): respects the shorter refresh budget.
        FastForwardPace hz120;
        int capped120 = 0;
        for (int i = 0; i < 10; ++i) capped120 = runBatch(hz120, 4, 0.0015, 0.0030, 1.0 / 120.0);
        assert(capped120 == 3);
        assert((capped120 - 1) * 0.0015 + 0.0030 < 1.0 / 120.0);
    }

    std::cout << "Ignored vsync paced to a fixed 60 presentations; working vsync, slow frames and fast-forward pacing preserved\n";
}
