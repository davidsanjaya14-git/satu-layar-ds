#pragma once
// Fast forward's sound for Boundless Black 2: the song at its own speed (ff_music.h's copy) with the
// game's sound effects over it, time-stretched (their pitch kept); without a song to follow, all of
// the game's sound time-stretched. GNU GPL version 3.
#include <algorithm>
#include <cstdint>
#include <vector>
#include "time_stretcher.h"

struct SteadyMix
{
    TimeStretcher Game;
    std::vector<int16_t> Fx;
    double Fraction = 0, InRate = 0, OutRate = 0;
    float Ratio = 0, Gain = 0;

    void Reset()
    {
        Game.reset();
        Fraction = InRate = OutRate = 0;
        Ratio = Gain = 0;
    }

    // live: the game's sound this picture (liveFrames, stereo). song: the copy's, songFrames of it, or
    // null when there is none. seconds: how long the picture is shown. out is resized; returns its frames.
    int Run(const int16_t* live, int liveFrames, const int16_t* song, int songFrames, double seconds, int rate, std::vector<int16_t>& out)
    {
        if (liveFrames > 0) Game.push(live, liveFrames);
        Game.trimInput(32768);
        // (The song keeps to the clock: a picture has as much sound as the song has.)
        int n = songFrames;
        if (!song)
        {
            Fraction += seconds * rate;
            n = std::max(0, (int)Fraction);
            Fraction -= n;
        }
        InRate += (liveFrames - InRate) * (InRate > 0 ? 0.1 : 1.0);
        OutRate += (n - OutRate) * (OutRate > 0 ? 0.1 : 1.0);
        if (n <= 0) return 0;
        if ((int)out.size() < n * 2) out.resize((size_t)n * 2);
        Fx.assign((size_t)n * 2, 0);
        const float speed = (float)std::clamp(OutRate > 1 ? InRate / OutRate : 1.0, 1.0, 16.0);
        const float target = 3648.0f + n * speed;
        const float correction = std::clamp(1.0f + 0.35f * ((float)Game.pendingInputFrames() - target) / target, 0.75f, 1.5f);
        const float ratio = speed * correction;
        Ratio = Ratio <= 0 ? ratio : Ratio + (ratio - Ratio) * 0.15f;
        Game.pull(Fx.data(), n, Ratio);
        for (int i = 0; i < n; i++)
        {
            // (In over 60 ms: under it the last of the game's own music leaves the queue.)
            Gain = song ? std::min(1.0f, Gain + 1.0f / (0.06f * rate)) : 0.0f;
            for (int ch = 0; ch < 2; ch++)
            {
                const float s = Fx[(size_t)i * 2 + ch] + (song ? song[(size_t)i * 2 + ch] * Gain : 0.0f);
                out[(size_t)i * 2 + ch] = (int16_t)std::clamp(s, -32768.0f, 32767.0f);
            }
        }
        return n;
    }
};
