# Handoff notes

For picking this project up in a new Claude session (for example one linked to the gaming PC).
Updated at milestones (each minor version) and whenever a test changes what we know. No personal folder paths here:
the repository is public.
Read README.md (plan), CHANGELOG.md (what each version did) and CREDITS.md first.

Last updated: 1.2.0 (2026-12-01).

## Working rules

- The `starfield-sfse-modding` skill (the user, 2026-12-14): use the one from the claude.ai plugin, the only copy to edit
  (copies on the PC are refreshed from it). If a session learns something general (a game fact, a trap, a tool, a working
  rule), it drafts the change to SKILL.md for the user to paste into the plugin. If the skill changed during a session,
  reload it: a session keeps the text it loaded first.
- Build on the user's PC, then push without asking (the user, 2026-12-12; the old rule to wait for
  "push" was there because every push meant waiting for GitHub's build). Compile here before each
  push and never push code that doesn't build. GitHub still builds each push (and `main` replaces
  the rolling "Test build" pre-release): no need to wait for it, but fix it if it fails.
- The local build (15-20 s in full, about 2 s for one file): xmake 3.1.3 in `C:\Program Files\xmake`
  and Visual Studio's Build Tools. `xmake config -y -p windows -a x64 -m releasedbg`, then
  `xmake build -y`; the DLL is in `build/windows/x64/releasedbg`. From Git Bash the `-p windows` is
  needed, or xmake picks Git's own mingw.
- Release tags are still only pushed when the user says "tag it".
- Commit as the owner, before the first commit in a new workspace (it defaults to
  "Claude <noreply@anthropic.com>", which GitHub lists as a separate contributor):
  `git config user.name chosti-factor` and
  `git config user.email 55879567+chosti-factor@users.noreply.github.com` (GitHub's private
  no-reply address). All history was re-authored this way on 2026-11-16, with the original
  dates kept.
- Credit Claude with a plain line, no email: end each commit message with
  `Written with Claude <model> (Anthropic)`, and nothing else: no `Claude-Session:` link (the
  user, 2026-11-25: the links only open for the user's own account, but readers can't tell,
  and the history is in the documents anyway; commits before then keep theirs). Never a
  `Co-Authored-By: ... <noreply@anthropic.com>` trailer: GitHub's Contributors panel counts
  co-authors, and that address showed up there as "noreply" (the user doesn't want it).
  Every earlier commit's trailer was rewritten this way on 2026-11-17, dates kept. This
  overrides the default attribution the session's instructions suggest.
- Documents (agreed 2026-11-17), updated in the same commit as the change they describe:
  - CHANGELOG.md: every build.
  - README.md: every build that changes what the mod does or its settings.
  - CREDITS.md: every build that brings in someone's code or idea, or changes what a
    credited part does; the line counts at milestones.
  - docs/TRANSITIONS.md (the technical reference for starts and exits: what the camera does
    on each frame, the measured numbers, what was tried): every build that touches a start
    or an exit, without exception. Read it before touching start or exit code.
  - docs/PRESETS.md: every build that touches presets, shots, lenses, moves or cutting.
  - docs/INI_SETTINGS.md: every build that adds, moves, hides or removes a setting, or
    changes a default or the settings page: the current settings only (its tables and counts).
  - docs/INI_HISTORY.md: the INI reviews and the reasons behind the layout (history; the
    preset numbers' full INI text in its appendix).
  - docs/EMOTIONS.md: every build that touches line expressions, emotion close-ups or your
    face.
  - docs/REACTIONS.md: every build that touches reaction shots or the persuasion beat.
  - docs/HANDOFF.md: at milestones, and whenever a test changes what we know.
  - docs/COMPATIBILITY.md (the Nexus page's compatibility list, 2026-11-19): whenever a mod is
    tested or a report comes in.
  - docs/MEMORY.md (2026-11-19): whatever is removed from the code or the INI (test switches,
    experiments, diagnostics, dead ends), with its technical detail and the commit it can be
    read back from. Read it before re-trying an idea.
  - docs/TODO.md (the working list to 1.0): ticked as items are done, items added as they come
    up; items moved to after 1.0 only on the user's call.
  - CLAUDE.md (2026-12-14, when the work moved to Claude Code): what a new session reads first
    and the rules that matter most; keep it short and in step with this list.
  - Each document has a "Last updated: version" line near the top; bump it whenever the
    document is checked against a build, even with nothing to change, so one that fell
    behind is easy to spot.
- A pure SFSE DLL, no .esp. Minor versions mark milestones (0.6 obstacle detection, 0.7 the
  interface, 0.8 room shots, the lens and filming people talking, 0.9 polish and
  optimization); 1.0 is the public beta.
- In a cloud workspace the code can't be compiled; there the GitHub build is the compiler. Watch the run with `gh run watch` and read errors with `gh run view --log-failed`
  (in the cloud session GitHub's GraphQL is refused: use the REST API, `gh api
  repos/{owner}/{repo}/actions/runs`, `.../releases`).
- Versions (the user, 2026-11-26): test builds go under the next version (`xmake.lua` bumped
  with each test round's first code change, the CHANGELOG entry marked "test build" or
  "unreleased (in testing)"); a public release gets its CHANGELOG entry dated, then the tag.
  After 1.2.0 the next is 1.2.1. A version tested but held back (1.1.4) goes out in the next
  one, and the CHANGELOG says so.
- Releases: a `v` tag (`v1.0.0`) builds the versioned release zip, checked against the
  version in `xmake.lua`; pushed only when the user says "tag it". From the cloud session a
  tag push was refused (HTTP 403, 2026-11-25; branch pushes work), so the user pushes the tag.
- The session's stop hook flags the owner-authored commits as "Unverified" and asks for them to
  be re-authored as Claude: they stay the owner's (the rule above); say so briefly and go on.

## Answers for players (Nexus)

Answers that worked, to reuse:
- **A browser warning on the download** (Firefox, 1.1.3): Google Safe Browsing flags new files
  few people have downloaded, and SFSE plugins that patch game code can trip heuristics. The
  zip is built by GitHub Actions from the public source and Nexus's scan marks it safe; give the
  DLL's SHA-256 (`Get-FileHash`) so they can check it on VirusTotal. It cleared on its own as
  downloads grew.
- **The mod does nothing / no settings page:** start the game with sfse_loader.exe; the game is
  1.16.244; the files in Data\SFSE\Plugins; then look for the mod's log in
  Documents\My Games\Starfield\SFSE\Logs (no log = not loading; otherwise ask for it on
  pastebin).
- **A bug report:** ask for the detailed log (F1, Debug) from a session where it happened, the
  mod list, and whether it happens with the mod off.
- **Tactical Cover:** works out of the box in its newest version; older ones need
  CinematicConversationCameraSF.dll added to `sCameraChainModules` in its INI.

## Where things stand (2026-12-04, 1.2.0)

- 1.2.0 (released 2026-12-01, tested by the user): 1.1.4 was never released (the user, 2026-12-01: the headless body on
  heavy setups too significant); its changes go out in 1.2.0 with the third-person switch:
  write_call at 102807 +0xCB4 (call 113405, PlayerCamera's dialogue camera start, which sets
  state 0x11 through SetCameraState 113375) does ForceThirdPerson first when you're in first
  person; write_call at 102808 +0xA5 (call 113406, its end; 102808 is what SetCameraState calls
  leaving the dialogue state) does ForceFirstPerson after. Found from SetCameraState's 30
  callers (the one with edx=0x11). Start() skips the rebuild when switched
  (g_switchedForConversation). Not from PDO's source (the user's rule). The opening single
  checked to leave you out (Director's LeavesYouOut), you held until the game's body is there
  (StepSwitchWait), shown from the first cut. The actor fade near the game's camera off while
  filming (fActorFadeOutLimit:Camera = -fActorFadeOutBoundMax:Camera; zeroing the cap made you
  see-through: 73303 reads it too). Your look at the speaker (102223, priority 3, found from the
  Papyrus SetLookAt native 116764). The settings page's Experimental switch and "Fix my
  character's body" button went (the switch made them unneeded; `bThirdPersonSwitch` is
  hidden, [Debug]). Docs reviewed for 1.2.0 on 2026-12-04 (README, INI comments, INI_SETTINGS,
  TRANSITIONS, COMPATIBILITY, CREDITS). Next, 1.2.1: the exit in group conversations, focus in
  long group shots; then presets by location (exterior, interior, ship; the user, 2026-12-04,
  from CCC's latest).
- What 1.1.4 had (tested by the user): Next shot (`iShotKey`, default 65544 = D-pad
  right held 0.5 s; Director::NextShot) and Next preset (`iPresetKey`, U), each one binding,
  a key or 65536 + an XInput mask, recorded on the settings page (Director, On the fly;
  Menu.cpp Kind::kBinding); filming from first person leaves out OverPlayerShoulder and TwoShot
  when you're the hidden listener; the obstacle check also casts back from the lens to the face
  ("seen from the lens", "the lens inside something": the Freestar guard's wall) and along the
  way the lens looks, to 0.4 m short of the subject ("where the lens looks": PlayerLow into
  Masako's desk); a cast reporting a hit with a clear fraction uses its safe point; the
  settings page's "Fix my character's body" (Debug; one rebuild once the menu closes, "fix 1";
  removed in 1.2.0).
  Learned: the head node's world bound (+0x100) is 0.00 m always (the face isn't under the head
  bone), so it can't tell a missing face; DSA's notes come with any rebuild (flags 62 and 60
  tested). Next, 1.2.0: the body from first person by a real switch to third person around the
  conversation camera (our own code, CCC as the model; not PDO's source), which ends both.

## Where things stood (2026-11-30, 1.1.3)

- 1.1.3 (released 2026-11-30, tested by the user): stay on them while you choose
  (`bStayOnNpcWhileChoosing`); your background's expression as its own switch
  (`bBackgroundFacePlayer`); Starborn the default preset; hearing from your head, facing the
  speaker (`bListenFromYou`, hidden: a write_call at 82754 +0x178 on the call to 82753, which
  places the Wwise listener from the render camera's world rotation rows +0x80/+0x90 and
  position +0xB0; we pass a copy with your head and a front toward the speaker); the body
  rebuild asks again only once the game has taken the request (its pending flags,
  [[player+0x228]+8]+0x582) and had a second with it, one clean rebuild after a conversation
  that needed one, and a root or head node left hidden in third person shown again (the
  headless body: Akila and the Neon robot merchant, both a second request over a slow rebuild;
  the slowness came with Player Dialogue Overhaul loaded); the obstacle check also casts 25 cm
  wide over the last metre before the lens; Horizon UI's dialogue options left to it (a list
  with alpha 0 and its mouse off). Known: DarkStar Astrodynamics' notes come back at each
  first-person conversation (the rebuild, not its model part; 1.1.4). A 1.1.3 test build
  crashed walking the 3D's child nodes (NiNode::children isn't safe there): don't walk it.

## Where things stood (2026-11-29, 1.1.2)

- 1.1.2 (released 2026-11-29, tested with Ikande): NPCs look at you, not into the camera, while
  this mod films. Three patches on one switch (NpcsLookAtYou sets it from the main thread when a
  conversation is live; written at load after checking the bytes; `bNpcsLookAtYou`): the actors'
  look routine (ID 100797 +0xC23, skips the camera swap), your own look-at point (ID 102782
  +0x3B, head path instead of the camera from first person), and the eyes' own target (ID 81954
  +0x123: a camera-node target gets your head, written into the cave each frame). The third was
  the one that fixed it; the first two turn the head. Also
  conversations with an object speaker (intercoms) are left to the game's camera (they crashed).
  Reverse engineering: Starfield.exe and the Address Library bin are in the session uploads
  (`/mnt/user-data/uploads/Starfield/Starfield.exe`, versionlib v5 = a header of 96 bytes then
  one uint32 RVA per ID); objdump disassembles.

## Where things stood (2026-11-26, 1.1.0)

- Translations (1.1.1, 2026-11-28, a player's request): every text the settings page and the
  listen prompt show goes through `T()`/`Fmt()` (src/Strings.h; table text marked `N_()`), read
  from `CinematicConversationCameraSFStrings.json`. After changing any shown text, run
  `python tools/strings.py`: the build checks the file is current. docs/TRANSLATING.md.

- Live on Nexus since 2026-11-27: https://www.nexusmods.com/starfield/mods/18926 (mod 18926,
  "Cinematic Conversation Camera for Starfield"). Next: Reddit r/starfieldmods (Saturday
  9 am-1 pm Central), the clip, outreach, then players' reports.

- Zip layout (the user, 2026-11-26): `SFSE/Plugins/...` at the top of the zip, never `Data/`
  (MO2; the licence and readme go in `SFSE/Plugins` under the mod's name). Set in
  `.github/workflows/build.yml`'s packaging step.
- Releases can't be created, edited or deleted from the session (HTTP 403, 2026-11-27), like tag
  pushes: the user replaces release files on GitHub's release page. The 1.1.0 zip was repacked
  (SFSE at the top, the same DLL) and handed to the user for that.

- 1.1.0 is the Nexus launch build (Friday 2026-11-27, 9-11 am Central): 1.0.0 with the tested
  fixes of 1.0.1-1.0.3. The user pushes the `v1.1.0` tag; the Nexus page is set up but for
  images and media.

- Test builds 1.0.1-1.0.3 since the release: the elevator carry (works), standing still lets a
  scene you walked away from start again, no filming while you sit or lie in first person, and
  since 1.0.3 nothing of this mod's camera in the game's opening until character creation is
  done (told by MQ101's scene names; `g_beforeCharGen`, `NoteCharGenScene`). Still to check:
  the Watchtower start and the Ryujin operation (TODO).

## Where things stood (2026-11-25, 1.0.0)

- 1.0.0 is built and tested (the release-candidate test, six sessions on 2026-11-24, then the
  last fixes; CHANGELOG 1.0.0). The `v1.0.0` tag is the user's to push (above); then the Nexus
  page, the clip and the outreach (TODO 5-6). Release Friday 2026-11-27.
- What the release-candidate test changed, in short: a new menu movie is left alone for half a
  second (two Scaleform crashes as conversations started); a conversation that starts while
  this mod films people talking gets 1.5 s for the game's dialogue camera; the head is taken
  afresh at every speaker change (close speakers slid); someone sitting sways the camera only
  so far (`fSeatedSwayCap`); no camera cycle while you sit; someone sitting low isn't a small
  speaker; overheads are accents; the settings page's pages named after the INI sections, with
  default buttons, and `bDebugLog` and `bShowMessages` in [Debug].
- Known for after 1.0 (TODO "Moved to after 1.0", README Roadmap): cleaner speaker changes with three or
  more people; you out of frame while seated from first person; more testing in ships; your
  character looking at the wrong person; NPCs now and then fading in; overlapping lines after
  filming (rare). AutoZoom is partially compatible (COMPATIBILITY.md).

## Earlier (2026-11-22, 0.9.59)

- Polish passes done: redundancy, debugging, optimization (2026-11-22), measuring code and
  diagnostics removed (0.9.50, 0.9.59). Next: the INI and defaults review with the settings
  page's layout and options (some hidden, some for a post-1.0 preset editor); then the RC
  (testing messages off, a full test round); 1.0 beta Friday 2026-11-27.
- Exits: first person cuts early (`fExitCutSeconds` 0.4 s) to your view turned to your body;
  third person holds the last shot to the game's hand-back and cuts on that frame
  (`iExitStyle=2`, the user's standard). Bars go before the cut (accepted; stand-ins Mulling).
- Shot-to-shot cuts (2026-11-22, 0.9.51-0.9.57): the zooms at some cuts were the first-frames
  check taking the mod's own wide lenses (over 60 degrees) for your gameplay lens, so the new
  lens wasn't set with the camera (fixed 0.9.57, ~60 cuts measured clean since). The focus at a
  cut is on the cut's own frame (0.8.10's way; four other timings tried and dropped, MEMORY.md).
  A rare soft frame left (1 in ~60). Clip method: per-frame sharpness, difference and zoom
  (ORB scale between frames), sequential decode; clips over 400 MB can't be fetched.
- Known issue for 1.0: overlapping lines in a conversation after filming people talking,
  intermittent (README, MEMORY.md); the hunt post-1.0.

## Earlier (2026-11-19, 0.9.29): feature freeze

- Features frozen on 2026-11-19 (the user), after the 0.9.29 test. From here: the four
  polish passes in the release plan below (redundancy, debugging, optimization, INI
  review), each followed by a build and a test round; then testing messages and the debug
  log off; then a full test round on the release candidate. 1.0 public beta Friday
  2026-11-27. New ideas go to the README's Roadmap (High priority, Medium priority, or Mulling last) on the
  user's call.
- Presets settled through the 2026-11-18/19 reviews (docs/PRESETS.md): Nebula (space opera)
  is the default and calmer (what a pace of -1.5 gave; 0.9.31 half a step back, +0.5, a touch more varied); Constellation frames people larger
  and never cuts from a shot to the same shot (every preset); Frontier's extreme close-ups
  25%, others 40%; close-up limits per preset (`fCloseUpLimitSecondsNpc`); per-preset
  cutting pace (`fCuttingPace<Preset>`, half steps); room shots skip the 2.5x cap.
- Your conversations: the tagged-choice close-up comes as you pick; no one-frame flash cuts
  (0 in the last runs); large speakers (Vasco) keep shots of you swung wide (to be replaced
  by a body-bounds check after 1.0).
- Filming people talking: starts on its own while you walk or jog past (only sprinting, over
  6.5 m/s, holds it back; the 0.9.31 test measured your jog at 4.6-5.0 m/s), and then holds you still (movement
  switched off through an input layer) until you let go of every movement input; moving again
  ends it (the user's rule, 0.9.31); the subtitle in the bar while
  filming (0.9.31). The game's HUD is hidden while it films (the crosshair 0.9.29, all of HUDMenu 0.9.34, tested: works); looking around is off while it films (0.9.33, tested); over-the-shoulder
  shots keep the camera at least 1.4 m from the near person (0.9.29), as the game's
  third-person camera hides anyone close to it (Walter vanished and faded back in after
  the cut); the 0.9.29 test: no fade-ins, shots barely different. The log gives each
  shot's distance.
- Quest scenes: those you take part in go to the game's camera unless their name starts
  "Dialogue" or "CREW_" (everyday scenes, such as Noel's greeting at the Lodge, keep ours).
  The scene-action log has its first Camera action ('MQ101_035_SarahMorganScene'); two other
  MQ scenes had none, so the after-1.0 per-scene rule looks workable (docs/TODO.md).
- Subtitles: off by default (`bSubtitlesInBars=0`), vanilla positioning, which can overlap
  the top edge of the bottom bar (said in the INI and on the settings page, 0.9.29; the
  user's call, for compatibility).
- UI mods: all five in the pool tested compatible (rbtUI2, Enhanced Dialogue Interface,
  Enhanced Subtitles, Venworks Customizable HUD with Canvas, StarUI HUD); see
  docs/COMPATIBILITY.md. AutoZoom (Nexus 10543) with its plugin on: compatible in 0.9.29; partially compatible in the 1.0 test (freezes of the body and the ship; the user).
- After CCC SF (the user, 2026-11-19): a project of their own, a DLL version of AutoZoom,
  to avoid some of its bugs. Separate from this repository.
- 0.9.30 test (the redundancy pass): Tuala's lines out of lip sync in 'MQ102_003_JohnSaveaScene'
  right after filming him with Sarah from first person. That scene was on the game's camera
  (a quest scene) and the mod never touched Tuala; taken as the game's own lip-sync drift
  unless it shows up elsewhere.
- 0.9.31 test: all good (the user). At TerraBrew a third person (a Citizen) cut into the
  filmed scene with a line of its own, and the Adoring Fan's force greet
  ('TraitUnwantedHero_ForceGreetScene', a quest scene, the game's camera) came right after,
  twice in a row, then Guillaume's quest scene started, broke off after 12 frames and started
  again: the game's own scenes interrupting each other; nothing for the mod to change.
- 0.9.31 test, holding you still: the picture slid while the stick was held, and stopped the
  moment it was let go (TerraBrew and Patient & Husband, both jogged into; the NPCs still).
  That points at you still moving while held, the input layer not stopping you (or not
  fully), with the shot following. 0.9.32 logged how far you went while held: 0.56-0.60 m
  in 0.8-0.9 s after jogging in, the glide to a stop, so the hold works (the user: probably a
  camera drift seen as a slide). Sprinting measured 7.7 m/s, jogging 4.5-5.0. The mouse still
  turned the camera's angles while filming: 0.9.33 switches looking off while it films.
  Nebula stays as it is for 1.0 (the user); presets revisited after 1.0. For the debugging
  pass: scale the 6.5 m/s sprint limit by your speed multiplier (buffs, powers, mods); moved
  to after 1.0 (0.9.35: needs an actor value read not confirmed for 1.16.244).
- 0.9.35 edge-case tests (2026-11-21): a quick load (F9) while filming ends it at the
  loading screen ("stopped (a loading screen)"), controls and HUD back after; combat near a
  filming ends it (4.8 s in); conversations back to back clean (three in 25 s). The pause
  menu can't be opened during a conversation, in vanilla either, so that case doesn't exist.
  Found: the trade menu ("Let's see what you have for sale") stops the game's dialogue
  camera, so the conversation ended 0.25 s in (the stopped-updating rule), and when the
  trade closed the game's dialogue camera came back for a moment before ending: about 0.8 s
  of a new opening shot, then the exit cut. 0.9.36: the conversation waits while the trade,
  container, crew or ship builder menu is open, as for the F1 menu (tested: waited 10 s
  through a trade with Anya, then the normal exit). Debugging pass done.
- Optimization pass, 0.9.37's measurement (debug log on): the main-thread task 0.3-0.5 ms a
  frame, of it the HUD 0.25-0.35 ms (even outside conversations: the letterbox looking up
  both menus every frame), the nearby-people scan 70-90 us at 10 a second, the conversation
  camera 10-70 us a frame and the filming camera 7-10 us. Spikes: up to 20-28 ms on the main
  thread about every 2 s (the full INI re-read) and 16-20 ms on each conversation's first
  frame (the same re-read on the camera thread, also a data race). 0.9.38's CHANGELOG said it
  re-read only on a change and skipped idle HUD work, but that code never reached a commit
  (found on 0.9.40, whose HUD timing by part showed the idle work still running): it's in
  0.9.41. To measure again with the debug log off.
- 0.9.37 test (the user, 2026-11-21): Tuala's lip sync off again after filming him with
  Sarah, the second time, so likely the mod (pre-release item in docs/TODO.md, A/B test
  first). First-person exits: a small shift of the NPC to the right at the hand-back
  (0.9.38 logs the game's first frames against the view drawn). Nebula's high angle of you
  craned too far down (half of Sarah's head under the bar): 26 to 13. After Tuala's
  conversation you came back in third person: filming had forced it, and the conversation
  that interrupted it (a quest scene) never put first person back; 0.9.38 does, and keeps
  filming's lens off that conversation's first frame.
- 0.9.38 A/B (2026-11-21): lines overlapping and out of lip sync with Tuala after the Vanguard
  recruits' group scene had been filmed (also during that filmed scene); a save without the
  group scene nearby, filming off, was clean. Not yet separated: the group scene being
  filmed, or the group scene running nearby at all (needs the save with it, filming off from
  before loading). First-person exit shift confirmed as heading: fixed in 0.9.39. The cost
  meters still showed 16-29 ms stalls (the INI re-read wasn't gone after all, see above):
  0.9.39 stops flushing the log on every line. `bAutoListenSprinting` added (off).
- 0.9.39-0.9.40 tests (2026-11-21): the listen prompt no longer shows as your conversations
  end. Lip sync: filming off from before loading, the group scene and MQ102's scene running
  unfilmed: clean. Then the group scene and a city-life scene filmed to their ends, no
  interruption, filming off, Tuala's conversation: overlapping again, less. So filming
  itself sets it off; next a diagnostic build with a switch per part of filming. The user's
  rule: story-quest scenes stay filmed; only a scene or quest shown to conflict is left out.
  First-person exits pristine on 0.9.40 (the cut to your body's heading). HUD timing by
  part (0.9.40): once filming had happened, the filming bars (50 us), subtitles (45 us) and
  the prompt (75-145 us) kept working every frame with nothing on screen; the main-thread
  stalls (16-24 ms every minute) stayed with the log flushed every 3 s.
- Lip sync found (2026-11-21, 0.9.41-0.9.42 test switches): filming's hold on the game's camera
  root (every frame, since 0.9.18) broke the game's dialogue timing for later conversations
  until a load. Gone in 0.9.43; details in docs/MEMORY.md. 0.9.41 put in the INI-on-change
  read and the HUD idle guards (0.9.38's write-up without the code): main-thread task 14-42 us
  a frame outside conversations (was 100-500), stalls now rare. Some 16-22 ms spikes remain in
  minutes with filming; to look at.
- Known for the debugging pass: the build warnings (an unused `s` in Director.cpp, signed and
  unsigned comparisons in Plugin.cpp, a `now` hiding another); the "no DialogueList_mc" warning on a conversation's first
  frame is a false alarm (the list isn't built yet); quieten it.

## Earlier (2026-11-17, 0.9.13)

- Starts: the first frame is placed against a prediction of the game's dialogue camera,
  fitted in the 0.9.5 distance test: on the line from the NPC's head through your feet,
  2.02 m from the head (less when something's in the way), 0.07 m above it, aimed 2.75
  degrees below the head; learned further from each start. Clean in the 0.9.6 and 0.9.12
  clips. The first conversation after a load can take 2-3 frames to switch (known).
- First-person exit (full detail in docs/TRANSITIONS.md): the steep-up frame is gone
  (`iExitMode=5` holds the first first-person update back one frame). The 0.9.12 clip (five
  exits) left two things: one zoomed frame, which is the game easing its lens from 30 back to
  94 degrees (about 60 on that frame; 0.9.13 keeps your lens through the ease, untested), and
  one or two frames of the last shot without you. That frame is the held-back one, built
  before our hook runs, so it can't be drawn over; 0.9.14 adds `iExitStyle` to compare two
  ways round it (2: cut back to your view 0.4 s after the last line, default; 1: a closing
  shot of the NPC alone). The 0.9.14 test: style 2 "far superior" (the user; the default).
  Its clip: the hand-back is clean; the camera move lands a frame after the body, blur and
  lens changes during the hold, so 0.9.15 stages the cut (`bExitCutStaged`). The 0.9.15
  clips: the order varies by a frame from exit to exit (one exit lens first, another camera
  first), so 0.9.16 makes the cut order-proof (lens with the camera and the game's lens
  update kept off; first person 12 cm ahead easing back, body hidden from frame 3; blur off
  from frame 2).
- The F1 menu mid-conversation (0.9.14 test): the game's camera stops, so the 250 ms rule
  ended the conversation, and a restart on the same dialogue left the options list invisible
  for the session (its alpha stuck at 0 in the persistent dialogue menu). 0.9.15: the rule
  waits while `Menu::IsOpen()`, and the list's alpha is written each time it's shown. The exit lens fix only runs from 0.9.15 (the lens update isn't called
  outside conversations).
- Third-person exit: one in-between frame. 0.9.13's lens fix applies there too; whether
  vanilla has a frame like it waits on the true-vanilla test (mod disabled in MO2).
- In-game settings page (SFSE Menu Framework) and the tally of your lines: 0.9.12, tested.
- The 0.9.17 session: starts and exits clean ("probably good for release", the user; smoother
  transition styles after 1.0). A crash before talking to Vasco was Favorites Banks
  (FavoritesBanks.dll on the game's IO thread), not this mod.
- Cutting styles retired; `iCuttingPace` (-2..+2) nudges the preset's own rhythm.
- Sitting down/standing up on stools: the mod doesn't touch the camera (furniture state).
- Still to do in 0.9.x: the long Sarah test for CCC SF preset tweaks (below), the bar-stool
  and filming tests, Vasco, UI-mod compatibility, and the
  last step (testing messages and debug log off).

## Earlier (2026-11-16, 0.8.17)

- Sway test over: CCC's presets on a tripod (0), Frontier 50, Constellation 70 plus a
  handheld wander at 0.5, Nebula 40, Starborn 0; the sway key is gone.
- Your side's angle now counts your turns (the player is silent; it never counted before).
- Chosen option: read by its highlight or the list's selectedIndex (all options are at full
  opacity, so 0.8.16 always took the first); persuasion panel options read too. The log's
  "HUD: chose ..." line lists every option's state: check it in the 0.8.17 test.
- Persuasion beat on every round's answer (the verdict comes while the panel is open);
  seated people get it in every preset. CCC's presets keep it (CCC ships it on).
- Seated NPC, you standing: the plain shot stands wider and lower behind you.
- Filming others: ends on a move only after you've stopped.
- To test in 0.8.17: tagged choices and persuasion close-ups, seated framing, your angle
  changing in Standard/Starborn/Constellation. The Neon ranger fading in moved to
  the README Roadmap (the user, 2026-11-19: very infrequent).

## Earlier (2026-11-15, 0.8.14)

- Lenses settled: each angle has its own, CCC 1.5.0's numbers as written (CCC's exported
  presets; two Skyrim clips measured: close-ups 26%/23% and extreme close-ups ~59% of the
  picture's height, as CCC's numbers give in Starfield's measure). CCC 1.5.0's shot table,
  read from SceneDirector.dll (a switch of stores at file offset ~0x9e270), matches ours.
- CCC's presets keep CCC's vision (no reactions; emotion close-ups only in Close, strong
  lines); CCC SF's presets rebuilt with film flavours (Frontier space western, Starborn
  Kubrick/Interstellar, Constellation documentary, Nebula trailer): lenses, moves, cutting,
  sway (`iCameraSway=-1`) and Starborn's centred framing per preset.

## Earlier (2026-11-15, 0.8.10)

- 0.8.10 finishes 0.8.x, filming people talking: one scene at a time (nearest first, then
  the next), followed into the game's next scene with the same people, handed back when it
  repeats (two lines in a row already filmed), group shots with three or more, the
  letterbox on HUDMessagesMenu, no prompt with bAutoListen. From first person the game goes
  to third person while it films (the first-person body can't be hidden:
  "Player1stPersonBody" is a label, not a node).
- Conversation-start flashes: "extremely minimal" after 0.8.10 (tester, 2026-11-15); left
  as they are, polished only if there's time before 1.0.
- Next, 0.9.x polish, earlier first in line: conversation-start transitions (flashes). 0.8.10 sets the
  blur focus on the camera thread on the frame of each cut (it lagged a frame or two on the
  main thread, and the opening frame had the game's 1.5 m focus); if flashes remain, get a
  60 fps clip of a start.

## Earlier (2026-11-14, 0.8.0)

- 0.8.0 is the current Test build, not yet tested in game:
  - The conversation lens (`fConversationLens`, 45): the game's camera FOV update
    (Starfield.exe +BCB990, ID 64682) passes `fDialogueCameraFailsafeFPFOV` (30) to
    PlayerCamera's set-FOV (+1E92650, ID 113443; writes PlayerCamera +0x280 and the
    frustum) every frame. THook call-site hooks at its three callers (IDs 64682 +0xF43,
    113316 +0x1FD, 113488 +0x498) swap the value while the mod films. Shots are framed for
    the lens via `Director::LensDegrees()`.
  - Room shots: MeasureRoom (16 bearings, ceiling from the cast's safe point) gives each of
    Wide/Master/Distant an angle on the conversation's side, a distance and a ceiling
    limit; `Shots::Solve` places them from that (`Input::roomAngle/roomDistance/roomRise`).
  - Filming people talking near you, first step (`[Overhear]`): prompt, listen key (N),
    `FilmFrame()` applies the render camera from the first/third-person update hooks.
  - Your face (`src/Face.cpp`): ChangeAnimFaceArchetype (ID 100510); background from the
    perk-rank lookup behind HasPerk (ID 101224); tables in docs/EMOTIONS.md.
- Earlier: the game's high-process actor list is at ProcessLists +0x60, not CommonLibSF's
  +0x58 (reported upstream, libxse/commonlibsf#57, confirmed by another modder). The fix is
  libxse/commonlibsf#59 (2026-11-25, from the user's fork, branch fix/processlists-offsets-v2;
  #58 closed by mistake: a commit amended in a shallow clone lost its parent, and GitHub closes
  a pull request whose branch no longer shares history; amend only in a full-depth clone). If
  it's merged and this project's CommonLibSF is updated, the code that reads +0x60 directly
  can use the header's `highActorHandles` again.
- Actor::IsInCombat is vtable slot 0x16B (+0xB58) in 1.16.244, not CommonLibSF's 0x16C
  (Papyrus natives at RVA 0x1F1F690 and 0x1FC6DE0); GetCombatGroup likewise looks one
  slot early (+0xAF8). Don't trust CommonLibSF's Actor virtual indices near there.
- Crash lessons: don't read the lower-process actor lists or the cell's references (0.7.9
  and 0.7.10 crashed on load); only high-process actors are asked anything, guarded.

## Next, with access to the gaming PC

1. Done: the actor list is at ProcessLists +0x60 (count) / +0x68 (handles) in 1.16.244,
   found in Starfield.exe (loads of the singleton, RVA 0x5FD9B88, ID 937584). The exe is on
   the gaming PC (the Steam install folder); the Address Library is in Mod Organizer's mods
   folder ("Address Library for SFSE Plugins"). With pefile
   and capstone (pip through the proxy: NO_PROXY=localhost) code can be read directly.
2. Read test logs straight from `Documents\My Games\Starfield\SFSE\Logs` on the gaming PC, and crash
   logs from Mod Organizer's `overwrite\SFSE\Plugins` folder.
3. Then: NPC-to-NPC filming (prompt / seated / standing still triggers, see README),
   room shots with Starfield framing (CCC's need 18-27 m at this 30 degree lens), your
   character's face (ChangeAnimFaceArchetype at RVA 0x18E0220; credit rrrafau), polish.

## Release plan

- 1.0 public beta on Nexus: moved (2026-11-15) from Friday 2026-11-20 to Friday 2026-11-27
  (Thanksgiving weekend), 9-11 am US Central (15:00-17:00 UTC), or Wednesday 2026-11-25 if
  that serves views better (decided closer to the date). Polish first: conversation-start
  transitions (flashes) are the priority. Features frozen by Tuesday, testing
  Wednesday, Nexus page and a 60-90 s clip Thursday. Reddit (r/starfieldmods) the Saturday
  after, 9 am-1 pm Central. Outreach a few days before (machinima podcast, Starfield mod
  YouTubers, the Starfield Modding Discord). Be stable well before the Steam Winter Sale
  (2026-12-17).
- 0.9.x: an in-game settings page through SFSE Menu Framework (QTR-Modding, Nexus 18201,
  github.com/QTR-Modding/SFSE-Menu-Framework; a port of SKSE Menu Framework, targets
  1.16.244, xmake, C++23). Plugins use its MIT SDK (SFSE-MCP, single header or vcpkg) and
  register pages at kPostLoad; see its example mod repo. Optional: the INI stays the
  source when it isn't installed.
  The user has the latest from Nexus (2026-11-16). SDK HEAD then: ea48af1 (2026-10-29); the
  example pins abeee13. The SDK checks the host's exports at run time
  (GetMenuFrameworkAPIVersion), and its header pulls in clib-utils-qtr's Signing headers
  (Authenticode check of the host DLL): vendor both, MIT, with their notices. Settings
  changed on the page go to the _user.ini (read before every conversation).
  Built in 0.9.12 (untested): `src/Menu.cpp`, a table of about 45 curated keys
  (page, heading, section, key, label, kind, range, help). Kinds: bool, tri (-1 preset's own /
  0 / 1), int, float, own-int and own-float (-1 = preset's own, a checkbox then a slider),
  zero-float (0 = preset's own), choice (sPreset, sFocusStyle). Values come from the _user.ini
  if set there, else the main INI, re-read every 2 s; writes go to the _user.ini at once
  (sliders on release) and Reset deletes the user key. A preset choice clears the preset key's
  override. Since 1.0: 24 settings on six pages named after the INI sections (General,
  Director, Camera, Interface, Scene filming, Debug), white bold headings, a "Default: X"
  button while a setting isn't at the shipped INI's value (it and setting the default by hand
  delete the user key), lists and sliders a third of the width, the notes bulleted at the end. Registered at SFSE kPostLoad; returns quietly without the framework. The SDK is in
  `extern/` (xmake adds its include dirs and `_SILENCE_CXX23_ALIGNED_STORAGE_DEPRECATION_WARNING`).
  Keep its ranges in step with Settings.cpp's clamps (the lens is 20-70).
- After 1.0, planned (see the README Roadmap): smoother start and exit styles (the user,
  2026-11-17: 1.0's clean cuts are good for release); large speakers measured from the
  actor's bounds rather than head height (the user, 2026-11-18); Gameplay Options (below); objects the obstacle
  check can't see (plants by nearby objects' bounding boxes along the camera-to-face line,
  like the bystander check; planned by the user, 2026-11-17); more of the text of your lines for your face (high-confidence cues from a
  tally of real options, English only, own setting; moved from "maybe" to planned by the
  user, 2026-11-17; the tally ran 0.9.12-0.9.49, 2,913 options and 676 picks: the data is in
  docs/research/your-lines-tally.tsv and summed up in docs/EMOTIONS.md). Mulling, not decided: traits setting your face's temperament (trait
  unlocking mods, precedence among several traits, a setting); the game's sitting camera
  (swings round to your face sitting down and standing up, vanilla too, not stopped by
  `bDisableFurnitureCamera`; whether to steady it, outside conversations); walls the sphere cast passes through (Tuala at the MAST) by a navmesh
  check (Starvegas's walkable-floor snap). The navmesh was looked at for 1.0 and not adopted
  for now (user, 2026-11-17): it can't see plants either, rejects good spots over counters
  and tables, and its functions aren't mapped in CommonLibSF.
- After 1.0: most settings in the game's own Settings menu as Gameplay Options (GPOF records,
  added to the game in 2024, shown when in a Gameplay Option Group), from a small (light)
  ESM; the plugin reads what each sets (to find: globals or otherwise). Likely choices, not free
  values, so presets of each setting; the INI and the SFSE Menu Framework page stay.
- Done in 0.9.0: `iCloseUpDistance` removed; old INI names and `sPreset=Stardust` no
  longer read.
- Final polish once feature complete (agreed 2026-11-17), in this order, each followed by a
  build and a test round:
  1. Redundancy pass: remove code no longer in use and remnants of earlier versions
     (finished experiments such as the FOV experiment switch and exit modes 0-4 if 5 holds,
     the exit value search and object dumps, test switches). First, so the later passes
     review less code and dead paths can't hide bugs.
  2. Debugging pass: every INI setting checked against what its comment says (bEnabled and
     iMinLines were both wrong for a while); edge cases: a save loaded or a menu opened
     mid-conversation, ships, scenes, combat, death, fast travel, conversations back to back,
     the game paused; thread safety and lock order; anything that could crash.
  3. Optimization pass: measure first (time spent in each hook per frame, per conversation,
     with the debug log off); then the scans (nearby actors 10 times a second, bystanders 4),
     per-frame string formatting and logging, allocations, obstacle casts per cut.
     After debugging, so only correct code is tuned, and tuned code gets re-tested.
  4. INI and defaults review: last, since the passes above may remove or rename settings;
     comments, defaults, the _user.ini, the settings page matching the INI.
  Then the very last step (testing messages and debug log off), then a full test round on
  the release candidate.
- 0.9.x order agreed 2026-11-16: seated conversations (start jitter, side-on framing, bar
  stool body), large speakers (Vasco), the SFSE Menu Framework page, UI-mod compatibility
  testing. Quest scenes (2026-11-18): 0.9.20 only logs each scene's actions by type and
  whether it directs a camera (Camera or Timeline action; types read from the game's class
  names through the vtable's run-time type information, no address IDs); using that to keep
  this mod's camera on scenes that are just talking moved to after 1.0. The testing messages and the
  detailed log stay ON by default until the very last step before 1.0 (the user's call:
  they keep evaluating with them).

## CCC SF preset review from the 2026-11-18 run (built in 0.9.23)

Data: 0.9.21, the Lodge, about 10 minutes per preset with Muria, Sam, Barrett and Andreja.
Reaction timing is fine in every preset (the user). Room bounds limited almost nothing (every
obstacle check clear; room shots got 97-99% of the distance they wanted). Companions are very
expressive (Frontier: 54 of 74 NPC lines tagged), and runs of emotional lines held one
close-up up to 28 s in every preset.

Decisions (all built in 0.9.23; the NebulaTest preset comes out before 1.0):
- B, all presets: a cap on how long one close-up holds over a run of emotional lines, then a
  cut to a three-quarter or medium of them (or a reaction of you); a value per preset, to be
  settled preset by preset. Frontier 12 s, Starborn 18 s, Constellation 14 s, Nebula 12 s (all confirmed by the user).
- C, Frontier: listening reactions in mediums and three-quarters, not close-ups; close-ups
  of you kept for when your face shows an expression. Other presets: to discuss.
- Starborn, less Kubrick and more Interstellar (the user, all five):
  1. Sway 0 -> 30 (a touch of handheld; Frontier is 50).
  2. Faces off-centre instead of centred (look room halfway, 0.5, unless the user prefers
     full).
  3. Push-ins only on the emotion close-ups (their strength unchanged); the regular close-ups
     of them and of you held still.
  4. More room shots for scale: Distant 10 -> 25, Master 8 -> 20 (about one every few
     minutes instead of one in ten); the crane-up reveal stays on the Master.
  5. Close-up lenses one step wider: close-up of them 45 -> 50, of you 40 -> 45, extreme
     close-ups 40 -> 45 and 35 -> 40. The user isn't sold yet: to judge in the test.
- Bug, all presets (fix approved): 22 shots in the run lasted under 0.2 s (mostly one frame):
  two decisions on the same frame (a fresh angle, then a reaction or an emotion close-up at a
  line's start) cut twice. Settle the final shot before cutting.
- Constellation: the faces share (21% measured, 7% designed) is fine with the user ("dialogue
  is not a real sci-fi documentary"); a little lower at most, never down to 7%. B: 14 s
  proposed (trims the 26 s and 21 s holds; faces about 18%). No extreme close-ups of you in
  Constellation (the user: "not for this preset"; an expression reaction is a regular
  close-up). Room and full-figure share left as it is (38%).
- Your angle held for many turns (Constellation's Distant for 5 of your turns), all presets:
  a room or shared shot (Distant, Master, Wide, overhead, two-shot) stays as your angle for 2
  of your turns at most; the next turn gets another angle (for that turn; the room shot can
  come back later). Over-the-shoulder, close-ups, mediums and three-quarters keep each
  preset's rhythm (the user: room shots only).
- Nebula: no longer "a trailer" but a space opera (Guardians of the Galaxy, The Fifth
  Element, Valerian, the original Star Wars): the variety of angles is its identity, not
  trailer pacing; the user likes its pacing, so cutting stays. B: 12 s proposed (trims the
  17-28 s holds only). Extreme share of close-ups of you stays 40% (the user). Describe it as
  space opera in README and PRESETS.
- Nebula's low angles (low angle on them, low profile, low angle on you): the tilt-up sank the
  person to the bottom of the frame under the subtitles (3 cuts in the run, up to 9.5 s).
  Hybrid approved by the user: a push-in at Nebula's strength plus about a third
  of the old tilt (about 0.13 m instead of 0.4), with a guard that stops the tilt once their
  eyes reach the lower third of the frame. To judge it: a temporary "Nebula test" preset
  (the user chose this over a testing setting or [Shots] weights): Nebula with the three low
  angles making half of the angles picked; sPreset and the U key. Taken out before 1.0.
- Overhead shots: kept in Nebula as a flourish, weight 15 -> 12 each (the user); back to 15 in 1.0, as accents. In every
  preset, the overhead of you is never used for a reaction (the user; old proposal 1).
- Bug, all presets: the close-up of you for a tagged choice ([Commerce] in the run) came one
  turn late, at your next reply (the player is silent, so the NPC answers at once), and only
  as long as you took to pick (2.75 s and 2.05 s), a flick to your face and back. Fix (the
  user, option 1): the close-up of you right when you pick, about 2 s over the start of their
  answer, then their shot; with a skill check, then the persuasion beat.
- 0.9.24 (the user): more shots at low weights, as proposed: Frontier dirty singles (30 each),
  low angles on them and you (20, the push-in-and-tilt move), wide over-the-shoulders (20);
  Starborn dirty singles (10), close profile (8), mediums (6), all still; Constellation dirty
  singles (25), profile of you both (25), medium profile (20), drifting. Out again if testing
  doesn't pan out.
- Considered and kept for now (the user, 2026-11-18): removing Constellation's two overhead
  shots (a documentary operator isn't above people; they read as surveillance). Its master
  drifts instead of craning up since 0.9.25 (the user); its long shots still crane.
- 0.9.24 test (the user): NebulaTest's low angles looked great, one still a bit much (the low
  angle on them: a sixth of the tilt in 0.9.25); Starborn overshot (sway 15, faces a quarter
  off-centre and close-up lenses halfway back in 0.9.25: each from its own original, close-up
  of them 45 -> 47.5, of you 40 -> 42.5, extreme 42.5 and 37.5); Vasco's plain shot of you to 45 degrees ("good enough for 1.0"); Frontier's
  extreme close-ups 25% (20 first, then 25, the user). Muria's blocked shots were inside a ship and looked good.
  NebulaTest taken out in 0.9.25 (the user). Still to see in the game: the tagged option's
  close-up as you pick it.
- Starborn's and Close's wide shots were never picked until 0.9.26: the 2.5x-cap check (meant
  for a framing that would turn into another shot) also caught the room shots; Starborn's and
  Close's 5 m cap gives a 12.5 m line, and their Distant (40-degree lens) wants 16.5 m,
  Starborn's Master 12.7 m. Room shots skip it now. Found by the user's doubt about the odds
  (11 fresh angles, no wide shot). Reactions left as they are (the user, 2026-11-19).
- After 1.0, Mulling (the user, 2026-11-19): a close-up of you on your own turn when your face
  shows a strong expression, for players who click quickly (expression close-ups of you come
  almost only from reactions; 0.9.25: close-ups of you 9% of the time, 1.4 a minute, mostly
  your turn's angle and tagged choices).
- Nebula is the default preset since 0.9.26 (the user: "becoming my favorite"), its pace a
  little calmer (fresh angle 60% of turns, every 2-4 lines, hold 2 s; was 75%, 2-3, 1.6).
- 0.9.27 (the user): sway Constellation 50, Frontier 45; Constellation's weights back towards
  the room (wide 47% -> 55% of its weights, faces unchanged), as "Room, but filmed by a
  handheld operator with a long lens". To check its measured wide share next test.
- 0.9.27 test: Constellation's room-heavy mix hit 47% wide outdoors but felt too far, slow
  and repetitive (the user agreed: too far, rhythm, less connection; "sometimes the same shot
  followed the same shot"). 0.9.28: never a cut to the shot on screen (the new side takes a
  closer angle; every preset), and Constellation's room share framed larger (Distant 65,
  Master 95, long shots 80). Enhanced Dialogue Interface: bars, options fade and subtitle all
  worked in the log (choice read by the list's selectedIndex, as EDI highlights every option);
  the "no DialogueList_mc" log line on its first frame is a false alarm, to quieten in the
  debugging pass. Awaiting the user's visual OK before listing it as tested compatible.
- Nebula's default pace = what -1.5 gave (30% fresh, 3-6 lines, 2.9 s; the user kept choosing
  it). The user's _user.ini has fCuttingPaceNebula=-1.5: to reset to 0 after 0.9.28.
- After 1.0, Mulling (the user): a new angle of you once you've spent about 10 s choosing a
  reply (CCC has a choosing-reply timer, off by default).
- Scrapped: A (no mild-tier emotion close-ups in Frontier: it would narrow the range of
  emotions) and D (Frontier's two-shot of you for one turn: not seen again).

## CCC SF preset tweaks, proposals only, waiting on the long Sarah test (2026-11-16)

Not to be built until the user has seen the data and decided on each one. 0.9.19 built them
without that decision (a mistake); 0.9.21 took them back out, so the presets are as in 0.9.18.
The proposals stay on the table (the user, 2026-11-18): the data comes from the next test,
long conversations with Sarah, Sam and other quest NPCs through the presets as they are.

Proposed from partial data (0.8.16 Constellation/Nebula extracts, 0.8.17 your-side shots);
the user wants a long conversation with Sarah through the CCC SF presets first, then
confirm or change each:
1. Reactions never on overhead shots of you (Constellation reused PlayerOverhead for three
   reactions in a row: reads as surveillance).
2. Constellation: over-the-shoulder weight 30 -> 15 (a documentary rarely shoots over a
   shoulder; more room for Distant, Master, Long).
3. Extreme share of your reaction close-ups per preset: Constellation 0, Starborn 40,
   Frontier 40, Nebula 50 (now 40 everywhere).
4. Frontier: a two-shot as your angle for one turn only, then back to a single of you
   (it held one for four of your turns; Constellation keeps long holds).
5. Starborn and Nebula: nothing seen to change.
(6, keeping the previous session's log, was done in 0.9.1.)

## Open observations from testing

- Many lines are emotion close-ups (0.8.3: every expression but Neutral and Friendly, at
  50%; reactions may interrupt them after their minimum time), which take priority over
  reactions; maybe let a reaction win now and then.
- Large speakers (Vasco): 0.9.19 keeps the shots of you to 38 degrees or wider when the
  speaker's head is 1.70 m or more above their feet (Vasco 1.75; the 0.9.18 clip: hidden at
  22-27, half at 34, clear at 40). The user (2026-11-18): the height rule stays for 1.0 but
  must be REPLACED after 1.0, since height is only part of the problem: robots are wide and
  bulky. A check from the actor's bounds is planned after 1.0
  (CCC 1.5.0's Keep Subject Visible does it that way: every actor's head and torso as capsules,
  bulkier actors' scaled by their bound against the player's). 0.9.21 test: Starborn still
  hid you, through the plain over-the-shoulder fallback, which skipped the rule; 0.9.22 swings
  it out to the same angle. Settings `fLargeSpeakerHeightNpc` (1.70, 0 off) and
  `fLargeSpeakerAnglePlayer` (38); a "Large speaker" log line names each one it applies to.
