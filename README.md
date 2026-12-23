# Satu Layar DS

An **unofficial** Android build of [FullDex](https://github.com/mamesj/fulldex) (branch `fulldex-2.0`,
commit `320f4489`, 22 December 2026), made for playing Boundless Black 2 on one screen. It is not made
or supported by FullDex's authors: please don't report its problems to them.

What is different here:

- Fast forward in Boundless Black 2 keeps the music at normal speed **and** the sound effects
  (`frontend/steady_mix.h`, `frontend/game_music.h`), with a way back when a song can't be followed.
- Five cheats for Boundless Black 2 built in, all off (`frontend/builtin_cheats.h`).
- A Boundless Black 2 ROM whose header says Black 2 (`IREO`) is recognised as the hack.
- Its own name, icon and app id; FullDex's updates are not offered.
- No access to notifications (the pause menu shows no music-app songs) and no right to install other apps.
- Built without any ROM, so SoulSilver and HeartGold are not playable in this build.

No ROM, save or game code is included. GNU GPL version 3 (`LICENSE`); see `NOTICE` for everyone whose
work this is. FullDex's own README: [docs/FULLDEX-README.md](docs/FULLDEX-README.md).
