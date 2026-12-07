# 53: Show bg111_10 in the game: every angle, and a video of the turns

**What to build:** A page (plain HTML, private artifact) that shows `bg111_10_c0_t00` in the game as the mod draws it today, with the user's own edits file (the floating bridge from ticket 48, kept at the user's request in commit b115c88): screenshots at the four Quarter Angles, and a video of the camera turning from angle to angle.

Asked by the user, 2026-12-07, after seeing ticket 48's grid of in-game shots: "show it to me in an html, all screenshots plus a video of the camera going from angle to angle".

**Blocked by:** none (game lane: after ticket 50)

**Status:** done (2026-12-07), accepted by the user; their finding is ticket 55

## What the page holds

- A statement at the top: what is shown (the mod at its current commit, the user's `mod/edits/` as exported by `make install`, the map file swapped in for Almorica's for one session), and what isn't.
- Screenshots at 0°, 90°, 180°, 270°, at the game's closest zoom and at its farthest, so the whole map shows; full size, each labelled with the angle as the game counts it.
- A video (MP4, played in the page with controls) of the camera turning 0° → 90° → 180° → 270° → 0° with a pause of about 2 s at each angle, at the farthest zoom; and one at the closest zoom if it fits.
- Ticket 48's earlier shots (`analysis/harness/t48-on-*.png`) are not reused: everything new, from today's build.

## What was shown (2026-12-07, one session)

- **Build:** `dinput8.dll` 0.1.0 from git `2e8300e` (code as `ec246a1`), sha256 `dc92de6b…120e2`, copy in `analysis/ticket53/build/`. The user's `mod/edits/` exported as `make install` does (`meshes.py check`, then `meshes.py export`: 237 maps' edits files, 56 cut-out masks, `story-rooms.txt`) into `analysis/ticket53/export/`, installed as `tor-free-camera-edits/`. `mod/edits/` read only; its hashes are the same before and after (`analysis/ticket53/edits-before.sha256`).
- **Map in place:** save folder, Almorica's two map files, the game's log and settings file backed up first (`analysis/ticket53/game/save-backup`, `bg-backup`, `saves-before.sha256`, `bg-before.sha256`, `log-before.log`, `ini-before.ini`). `bg111_10_c0_t00.dat` copied over `bg003_01_c0_t00.dat` and `_t20.dat`. Muted. Load list with 001 highlighted: `analysis/ticket53/shots/t53-list.png`. So the units are Almorica's.
- **Log** (`analysis/ticket53/game/mod-game.log`): "a floating map (ticket 34): base built; a turned view draws 159717 new vertices and leaves out 937 of the game's 4634 triangles"; "bg111_10_c0_t00.txt: 1 painted tiles and 40 cuts of the base applied (ticket 48), 0 found no new face". Same counts as ticket 48.
- **Angles** are the mod's Yaw Offset as logged: R adds 90°, T takes 90° away (0° is the game's start).
- **Shots** (1920×1080, `analysis/ticket53/shots/t53-*.png`; page copies as JPEG in `analysis/ticket53/page/img/`): farthest zoom at 0°, 90°, 180°, 270°, each panned to centre the map (`far-000` … `far-270`); the map is taller than the screen at every angle at this zoom, so a second shot per angle is panned down to the base (`far-*-base`); closest zoom at the four angles, turning about Denam's cell on the bridge (`close-*`).
- **Videos** (`tor.sh rec`, 960×540 H.264, faststart, no re-encode needed): `analysis/ticket53/page/video/turns-farthest.mp4` (17.5 s, 1.9 MB) and `turns-closest.mp4` (18 s, 2.1 MB), 0° → 90° → 180° → 270° → 0°, one R every 3 s. Raw copies in `analysis/ticket53/video/`.
- **Page:** private artifact https://claude.ai/artifact/3LUL2Z5sp3FdYGKsL7sJbK (source `analysis/ticket53/page/index.html`).
- **Afterwards:** game stopped; `dinput8.dll` and `tor-free-camera-edits/` removed; Almorica's files restored (hashes match `bg-before.sha256`), the saves' hashes unchanged, the game's log put back, `tor-free-camera.ini` unchanged.

## What I saw

- 270°: the bridge floats with Denam on it, thin and stepped, its undersides showing; no hole or open side seen.
- 90°, 180°, 270°: the base is closed and flat-bottomed; no curtain or gap.
- 90°: the waterfall stops partway down the wall (its texture ends where the game's own wall ends; the new wall below is plain brick). A thin dark jagged line runs down between two light-stone columns on the left of `far-090-base`; hairline gap or texture edge, not clear at this size.
- 180°: a darker diagonal band crosses the light-stone face of the base, and one tile near its bottom shows a dark rock-point pattern unlike its neighbours (`far-180-base`).
- The turns are clean in the in-between frames.

## Comments

- 2026-12-07, the user, with two screenshots (`analysis/ticket55/user/`): "for 53 my fears are confirmed. this side angle i show in the screenshot is a floating island. you can see the map climbing up and having no bottom to it (the bottom also climbs). but when turned, for that very same face, it gains that entire face and bottom. ideally, it is consistent with the default view. where the bottom also climbs. the 2 views aren't consistent, and the game's default is much better." Written as ticket 55.
