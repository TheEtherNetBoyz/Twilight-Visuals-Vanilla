# Custom music for Twilight Visuals (vanilla Dusklight)

This directory only documents the external music files. They are not bundled
inside the `.dusk` archive and are not loaded from this `res/music` directory.

Place the MP3 files in this shared custom-asset structure:

- Windows: `<Dusklight folder>\\custom assets\\music\\`
- macOS: `~/Library/Application Support/TwilitRealm/Dusklight/Twilight Visuals/custom assets/music/`
- Android: Dusklight's per-mod data directory, in `custom assets/music/` (the exact
  path is logged when the mod loads)

The folder is created automatically when the mod starts. Previous music
locations are not checked.

Use these exact filenames:

- `Astral Plane.mp3` — Astral Plane ambient music
- `Astral Plane CM.mp3` — Astral Plane ordinary combat music
- `tartarus 0d06.mp3` — The Dark Hour ambient music
- `Mass Destruction.mp3` — The Dark Hour ordinary combat music
- `finalhours.mp3` — Final Hours exploration music
- `Master of Shadow.mp3` — optional boss music replacement

Restart Dusklight after adding or replacing files. In the Twilight Visuals
settings, select `Astral Plane`, `The Dark Hour`, or `Final Hours` under
`Visual Style & Music`. Use `Custom Music Volume` for the replacement volume
and enable `Override Temple Music` for temple and dungeon scenes. Final Hours
uses `finalhours.mp3` for ordinary exploration; vanilla battle and boss music
remain active because there is no separate Final Hours combat file. Missing,
empty, unreadable, or unsupported files are reported in the Dusklight log with
the checked path and reason.
