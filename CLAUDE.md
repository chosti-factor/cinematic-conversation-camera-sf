# CCC SF (Cinematic Conversation Camera for Starfield)

An SFSE plugin for Starfield 1.16.244 (CommonLibSF, Address Library). Nexus: starfield/mods/18926.

## Read first, every session

1. `docs/HANDOFF.md`: working rules, where things stand, how it's built and released.
2. `docs/TODO.md`: what's open (the newest section near the top of the 1.x lists: "To 1.2.1").
3. `docs/MEMORY.md`: lessons learned, the reverse-engineered addresses and why things are as they are.
4. The `starfield-sfse-modding` skill, for RE and SFSE know-how shared with the other Starfield mods
   (the RE tool `tools/re/sf.py` lives in the planets-not-balls-space-camera repo).

`CHANGELOG.md`, `README.md` and `docs/INI_SETTINGS.md` are for players: keep them in step with each change.

## The rules that matter most (HANDOFF has them all)

- Build on this PC before pushing, never push code that doesn't build; then push without asking.
  `xmake config -y -p windows -a x64 -m releasedbg`, then `xmake build -y`.
- Commit as the owner: `git -c user.name=chosti-factor -c user.email=55879567+chosti-factor@users.noreply.github.com commit ...`,
  the message ending with exactly `Written with Claude Opus 5.5 (Anthropic)` (or the model in use).
  No Co-Authored-By, no session link. If a hook calls the commits "Unverified", say briefly that they
  stay under the owner's name; never rewrite authorship.
- Release tags only when the owner says "tag it". Zips: `SFSE/Plugins/...` at the top, no `Data` folder.
- No "the user" in CHANGELOG or README (players read them).
- Ask before style decisions (presets, defaults that change the look). Keep the presets' feel.
- Don't copy Player Dialogue Overhaul's code, addresses or structure. The original CCC (Skyrim, GPL,
  by hashhbbrown) is the inspiration, credited in CREDITS.md.
- Never ask for or accept passwords.
- Say plainly what was tested in game and what wasn't.
