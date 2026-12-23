#pragma once
#include <algorithm>

// A driver can accept vsync but return every picture immediately. Detect that
// before rate measurement can mistake the application's own clock for vsync.
// Then the pictures keep to a fixed 60 a second: each one due a 60th after the one
// before (Until), not a 60th after the work ended. Waiting "a 60th less the work"
// drifted with every sleep's overshoot, so the game's frames came two at a time and
// its sound ran short between them: slow, crackling GBA sound with fast forward off
// (#271). A picture already late is not waited for again, and one late by more than
// two 60ths starts the schedule again from then.
struct PresentClock
{
    int quick = 0;
    bool unpaced = false;
    double next = -1; // (when the next picture is due, in seconds on the caller's clock)

    // `elapsed`: seconds from the picture's start to Present returning (0 when unknown).
    // A picture that already took nearly a 60th of a second (fast forward, a heavy scene)
    // missed the refresh on its own, so Present returning at once is not proof that vsync
    // is off (#352).
    bool Observe(double blocked, double elapsed = 0.0)
    {
        if (!unpaced)
        {
            if (elapsed >= 0.012) quick = 0;
            else
            {
                quick = blocked < 0.0005 ? quick + 1 : 0;
                unpaced = quick >= 12;
            }
        }
        return unpaced;
    }

    // Seconds to wait from now (seconds on a steady clock) for the next picture.
    double Until(double now)
    {
        if (!unpaced) return 0.0;
        const double step = 1.0 / 60.0;
        if (next < 0 || now - next > 2 * step || next - now > 2 * step) next = now;
        next += step;
        return std::max(0.0, next - now);
    }
};

// Fast-forward batch pacing for the GBA loop (#352):
// - When paced by the clock (!lockToVsync), catch-up ticks (`run > 1`) must never be
//   multiplied by `speed` (e.g. 4 catch-up ticks x 4x = 16 frames per picture -> ~7.5 Hz
//   visual stutter even at 120 emulated FPS). Clamp `run` to 1 when `speed > 1`.
// - Within a fast-forward picture, run hidden frames only while another hidden frame plus
//   the final shown frame and Draw still fit in one display refresh, so pictures keep
//   hitting the refresh smoothly instead of dropping vsyncs or oscillating between 60 and
//   30 pictures a second. Always run at least 2 frames when `speed >= 2`.
struct FastForwardPace
{
    double hiddenSec = 0.0; // EMA of a hidden RunFrame (video skipped)
    double shownSec = 0.0;  // EMA of the shown RunFrame + Draw

    static int ClampRun(int run, int speed, double& due)
    {
        if (speed > 1 && run > 1)
        {
            due = 0.0;
            return 1;
        }
        return run;
    }

    static double Budget(double refreshSec)
    {
        const double margin = std::min(0.0015, refreshSec * 0.15);
        return std::max(0.0, refreshSec - margin);
    }

    // Whether to run another hidden frame (after `hiddenDone` have already run) before
    // the final shown frame, given `elapsed` seconds spent so far in this picture.
    bool AnotherHidden(int hiddenDone, int speed, double elapsed, double refreshSec) const
    {
        if (speed < 2 || hiddenDone >= speed - 1) return false;
        if (hiddenDone == 0) return true; // (at least 1 hidden + 1 shown = 2x while fast forwarding)
        const double estHidden = hiddenSec > 0.0 ? hiddenSec : elapsed / hiddenDone;
        const double estShown = shownSec > 0.0 ? shownSec : estHidden * 2.0;
        return elapsed + estHidden + estShown <= Budget(refreshSec);
    }

    void NoteHidden(double secs)
    {
        secs = std::max(0.00005, std::min(secs, 0.05));
        hiddenSec = hiddenSec > 0.0 ? hiddenSec * 0.75 + secs * 0.25 : secs;
    }

    void NoteShown(double secs)
    {
        secs = std::max(0.00005, std::min(secs, 0.05));
        shownSec = shownSec > 0.0 ? shownSec * 0.75 + secs * 0.25 : secs;
    }
};
