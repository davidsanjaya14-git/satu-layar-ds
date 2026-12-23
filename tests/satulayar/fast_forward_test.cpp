// Checks without a ROM: the fast-forward mix, the songs' silencing and giving back, Boundless's header.
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../../frontend/game_music.h"
#include "../../frontend/steady_mix.h"
#include "../../frontend/ds_hack_profiles.h"
#include "../../frontend/builtin_cheats.h"
static double Tone(const std::vector<int16_t>& v, size_t from, size_t to, double hz)
{
    double re = 0, im = 0;
    for (size_t i = from; i < to; i++) { double a = 2 * M_PI * hz * i / 48000; re += v[i*2] * cos(a); im += v[i*2] * sin(a); }
    return 2 * std::sqrt(re*re + im*im) / (to - from);
}
// The stretch joins its pieces at slightly different phases, which cancel over a whole second: measured
// in windows of 40 ms instead, averaged.
static double Level(const std::vector<int16_t>& v, size_t from, size_t to, double hz)
{
    double sum = 0; int n = 0;
    for (size_t at = from; at + 1920 <= to; at += 1920, n++) sum += Tone(v, at, at + 1920, hz);
    return sum / n;
}
static int Run(int speed, bool withSong, double slowPicture)
{
    SteadyMix mix; std::vector<int16_t> out, all; double tl = 0, ts = 0, due = 0;
    for (int pic = 0; pic < 600; pic++)
    {
        const int live = 802 * speed;
        std::vector<int16_t> l(live * 2), s;
        for (int i = 0; i < live; i++, tl++) l[i*2] = l[i*2+1] = (int16_t)(6000 * sin(2*M_PI*1000*tl/48000));
        due += slowPicture; int k = (int)due; due -= k;
        s.resize((size_t)std::max(1, k * 802) * 2);
        for (int i = 0; i < k * 802; i++, ts++) s[i*2] = s[i*2+1] = (int16_t)(6000 * sin(2*M_PI*440*ts/48000));
        const int n = mix.Run(l.data(), live, withSong ? s.data() : nullptr, k * 802, slowPicture / 59.8261, 48000, out);
        all.insert(all.end(), out.begin(), out.begin() + n * 2);
    }
    const size_t N = all.size() / 2; const size_t a = N/2, b = N/2 + 48000;
    const double fx = Level(all, a, b, 1000), song = Level(all, a, b, 440), sped = Level(all, a, b, 1000.0*speed);
    int silentRun = 0, worst = 0;
    for (size_t i = 24000; i < N; i++) { silentRun = std::abs(all[i*2]) < 40 ? silentRun + 1 : 0; worst = std::max(worst, silentRun); }
    printf("speed %d song %d slow %.2f: %.2f s out, effects@1000 %.0f, song@440 %.0f, longest silence %d samples, pending %d\n",
        speed, withSong, slowPicture, N/48000.0, fx, song, worst, mix.Game.pendingInputFrames());
    const bool ok = fx > 3500 && sped < 600 && (!withSong || song > 5500) && (withSong ? true : song < 300) && worst < 48 && mix.Game.pendingInputFrames() < 16000;
    return ok ? 0 : 1;
}
int main()
{
    int bad = 0;
    for (int sp : {2, 3, 4, 8}) for (bool song : {false, true}) for (double slow : {1.0, 1.37, 2.0}) bad += Run(sp, song, slow);
    // Songs silenced and given back, also when a player's flags hold more than at rest (a battle).
    auto nds = std::make_unique<melonDS::NDS>(); GameMusic g; g.Nds = nds.get(); g.Songs = true;
    melonDS::u8* pl = nds->ARM7WRAM + 0x1000;
    for (int p = 0; p < 16; p++) { pl[p*0x24+1] = p; memset(pl + p*0x24 + 8, 0xFF, 16); }
    auto vol = [&](int p) { int16_t v; memcpy(&v, pl + p*0x24 + 6, 2); return v; };
    auto set = [&](int p, int16_t v) { memcpy(pl + p*0x24 + 6, &v, 2); };
    pl[0] = 1; for (int t = 0; t < 8; t++) pl[8+t] = t; set(0, -60);          // a song
    pl[2*0x24] = 1; pl[2*0x24+8] = 9; set(2, -30);                               // an effect
    g.Apply(); bool paused; assert(g.players == pl && g.musicOn == 1 && g.SongSounding(paused) && !paused);
    g.Hold(true); assert(vol(0) == -32768 && vol(2) == -30 && g.SongVolume(0) == -60);
    pl[0] = 0x11; for (int i = 0; i < 5; i++) g.Apply(); assert(g.players == pl && vol(0) == -32768); // flags over 7
    g.Hold(false); assert(vol(0) == -60 && vol(2) == -30);
    pl[0] = 5; assert(!g.SongSounding(paused) && paused);                         // paused: not to be copied yet
    pl[0] = 1; set(0, -32768); g.gameVolume[0] = 0; g.Resumed(); g.Apply(); assert(vol(0) == 0);       // a state saved while silent
    // The header.
    uint8_t h[0x200] = {}; memcpy(h, "POKEMON B2\0\0IREO", 16); h[0x21] = 0x40;
    assert(!DsHackProfiles::BoundlessUnderBlack2(h)); h[0x23] = 0x1D; assert(DsHackProfiles::BoundlessUnderBlack2(h));
    std::vector<uint8_t> rom(h, h + 0x200); assert(DsHackProfiles::FixHeartGoldUnderPlatinum(rom) && !memcmp(&rom[12], "IMWE", 4));
    assert(DsHackProfiles::Match(rom.data(), rom.size()));
    const auto* c = BuiltinCheats::Find("IMWE"); assert(c && c->count == 5 && BuiltinCheats::Find("IREO") != c);
    puts(bad ? "MIX FAILED" : "all passed"); return bad;
}
