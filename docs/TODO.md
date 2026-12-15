# To 1.0

The working list from now to the 1.0 public beta. Ticked as things are done; anything that
runs out of time moves to "Moved to after 1.0" at the bottom, on the user's call.

Last updated: 1.1.3 (2026-11-30). Dates assume the Friday 27 November release; for
Wednesday the 25th, about two days earlier.

## 1. Starts and exits (now to about 19 Nov)

- [x] Start prediction from the game's own dialogue camera rule (0.9.6)
- [x] First-person exit: no steep-up frame (0.9.8)
- [x] `bEnabled=0` turns the whole mod off (0.9.11)
- [x] First-person exits on 0.9.12 (five, one clip): no steep-up frame, starts clean; one
      zoomed frame, and one or two frames of the last shot without you
- [ ] The zoomed frame gone (0.9.13's fix didn't run; 0.9.15)
- [x] True vanilla with the mod disabled in Mod Organizer: the sitting camera's swing is the
      game's; vanilla third-person exits have their own in-between frame; the first-person
      exit is clean
- [x] Exit style compared (0.9.14 clips): 2, the cut back to your view, is "far superior"
      (the user); the default
- [x] Exit style 2's cut (0.9.16 clip): clean at the cut in first and third person, starts
      clean; "probably good for release" (the user). Smoother transition styles: after 1.0
- [x] 0.9.17: no zoom at the hand-back; after a bartender's menu (8 s) your body there and the
      exit on the normal path; seated third person: a second cut from the game's seated camera
      (0.9.18: the game's camera takes those exits)
- [x] 0.9.18 (test): a seated third-person exit in one cut; filming people talking started
      while you walk, no shaking; once stopped, moving ends it more readily (all three in the
      INI and on the settings page)
- [x] Settings page tested (0.9.14): works; found the options bug below
- [x] F1 mid-conversation (0.9.15): the conversation waits and carries on, options stay
- [x] First person on a bar stool with a drink (0.9.15): your body there after the drink, the
      person next to you didn't block you
- [ ] Seen once (0.9.14 clip): a cut to over-the-shoulder showed the NPC without hair for
      one frame (Muria); watch for it
- [ ] Third-person exit: the one frame of the camera easing in (if vanilla is clean: keep your
      view drawn until the camera has settled)
- [x] Third-person exits (the user, 2026-11-21, nice before release): a noticeable shift and
      turn as the camera settles back, sometimes your body moving as if hit. 0.9.45 logs the
      game's view against the one drawn over the second after the hand-back, and your body's
      turn and movement. 0.9.45 log: your view from before sat 20-24 degrees off your body's
      heading, the game's camera behind your body, the swing on frame 1; your body still.
      0.9.46 turns the cut round your feet to behind you. Tested 2026-11-22 (three exits,
      log and clip): the game's view within 0.04 degrees of the one drawn, the clip clean
      frame by frame at both hand-backs. The user: still a small but noticeable jolt of your
      character. Measured in the clip: the camera still (background under 0.15 px), your
      character's pose changing over three frames as the game ends the conversation. 0.9.47
      puts a trial `iExitStyle=3` (the cut on the hand-back frame, third person) to compare.
      0.9.47 test (the user): style 3 cleaner, a clean exit, the bars flickering (a frame
      without them as the menu closed, a frame early once); 0.9.48 makes the hand-back cut
      standard for third person and fixes the bars to the frame. 0.9.48 clips: third person
      clean (bars and cut on one frame, the cut sharp); the frame without bars as the menu
      closed still there, and first person a frame of bars over its cut. The user
      (2026-11-22): clean exits over bars kept to the cut; 0.9.49 takes the stand-in bars out
      (post-1.0 Mulling). Confirmed 2026-11-22 (the user: exits clean; 0.9.49 clip, two
      first-person and two third-person exits: the bars go once with the menu, then one cut).
- [x] Furniture camera swing when sitting and standing: vanilla does it too and the game's
      `bDisableFurnitureCamera` doesn't stop it; left for after 1.0, under Mulling (the
      user, 2026-11-17)
- [x] Seated next to someone at a bar, third person (0.9.12, twice): their head didn't block
      you; the tally of your lines works
- [ ] Check the 0.9.10 fix in first person: the bar stool with the drink (your body after the
      conversation picks up again)
- [ ] Optional: the extra frame on the first conversation after loading a save

## 2. Remaining features and tests (about 18 to 21 Nov)

- [x] Filming people talking (0.9.17 test): starts on its own, cuts between them, skips
      blocked angles, stops when they stop or you move; shook when started on momentum (0.9.18: the game camera's
      root held while filming; starting while you walk stays, the user's call)
- [x] The CCC SF presets reviewed from the 2026-11-18 run (Muria, Sam, Barrett, Andreja; the
      user's decisions in HANDOFF.md), built in 0.9.23
- [ ] Test 0.9.23 (Barrett, then Andreja): close-up limits, room shots as your angle,
      Frontier's listening reactions, Starborn towards Interstellar, Nebula's low angles
      (NebulaTest), the tagged option's close-up, no one-frame flashes; 0.9.24's added shots
      in Frontier, Starborn and Constellation (keep or take out)
- [x] Large speakers (Vasco): his back hid you in the narrower shots of you (0.9.18 clip);
      0.9.19 keeps those to 38 degrees or wider with a large speaker. 0.9.21 test: still hidden
      in Starborn, by the plain over-the-shoulder shot it fell back on (no Starborn shot of you
      was wide enough); 0.9.22 swings that one out too, settings in the INI and F1. To check
- [x] SFSE Menu Framework settings page (0.9.12; tested 0.9.14-0.9.18: pages, writes to the
      `_user.ini` (with Mod Organizer, in its overwrite folder), Reset, F1 mid-conversation)
- [x] The tally of your lines started (0.9.12; while the detailed log is on)
- [x] Compatibility with UI mods: the testing pool of five in docs/COMPATIBILITY.md (rbtUI2,
      Enhanced Dialogue Interface, Enhanced Subtitles, Venworks HUD and StarUI HUD all work),
      and AutoZoom with its plugin on (compatible, 0.9.29; partially compatible in the 1.0 test:
      freezes of your body and the ship)
- [x] Quest scenes: what each one is made of is logged (0.9.20: its actions by type, and
      whether it directs a camera). Using it to keep this mod's camera on quest scenes that
      are just people talking moved to after 1.0
- [ ] Optional: `fCuttingPace` +2/-2 feel test (half steps since 0.9.26); seated over-the-shoulder side 0.6 to 0.75

## 3. Feature freeze (about 21 to 22 Nov)

- [x] Features frozen (2026-11-19, after the 0.9.29 test; two days early)

## 4. Final polish passes (about 22 to 25 Nov), a build and a test round after each

- [x] Take out the temporary "Nebula test" preset (done in 0.9.25)
- [x] Redundancy: dead code, finished experiments, old exit modes, spent diagnostics (0.9.30; tested with 0.9.31, 2026-11-20: all good; removed parts in docs/MEMORY.md)
- [x] Debugging: every INI setting against its comment; edge cases (loading or a menu
      mid-conversation, ships, scenes, combat, death, fast travel, back-to-back
      conversations); thread safety, crashes (0.9.35-0.9.36, tested 2026-11-21: build warnings
      gone, filming ends at a loading screen, the conversation waits through a trade)
- [x] Optimization: per-frame and scan costs measured with the log off, then cheaper (0.9.37:
      the cost meters; 0.9.39: the log written every 3 s, stalls of 15-27 ms still there;
      0.9.40: the HUD's parts timed; 0.9.41: the INI read only after a change and the HUD's
      idle work skipped, both written up in 0.9.38 but never in the build; 0.9.43 log: the
      main-thread task 16-40 us a frame outside conversations, 100-260 in them (the HUD's
      subtitle 65-120 of it); one spike, 14.8 ms, the INI re-read after an edit on the
      settings page; with the log off (0.9.44-0.9.45): 16-27 us outside conversations, 50-310
      in them, no spike over 5 ms but the INI read after an edit. Done 2026-11-22)
- [x] Before the INI review (the user, 2026-11-22; carried on and done in the next item): the shot-to-shot cuts that aren't clean
      (some flicker or "teleport"; most are instant). Lead: in the 0.9.47 clip 2 of 6 cuts
      showed the old shot a frame with the new shot's focus before the camera moved. Next: a
      session with the detailed log on, longer conversations (Nebula cuts most), clips; every
      cut measured frame by frame and sorted by cause. (0.9.50 clips: two causes, the focus
      a frame early and the lens one or two late. 0.9.51 sets the lens with the camera and
      the focus a frame after: 20 of 31 cuts clean, 7 with the blurred frame now after the
      cut, 4 zooms. 0.9.52: no blur on a cut's frame, the lens written on the render camera
      with its position; to check with new clips. A passer-by close past the camera, seen
      in the clip, is fine: the user, they add life to a scene)
- [x] Compare `bCutFocusBridge` 0 and 1: 0 kept, the switch gone (0.9.55)
- [ ] Before 1.0: the odd frames at some cuts (a frame with bodies or hedges missing, the old
      lens for a frame, the new focus a frame early). Not frame generation (it was off) and not
      DLSS (0.9.55 test with it off: the same). 0.9.56: the cut timing trace (detailed log):
      the zooms were cuts from shots over 60 degrees, taken for the start's gameplay lens
      (fixed 0.9.57). 0.9.57 clips: 15 of 15 cuts clean outdoors, then about 45 at the Lodge
      with no zoom and one mild early softening. Done; the trace came out in 0.9.59. Post-1.0
      Mulling if the early focus ever bothers: how the game's quest-scene cameras cut
      cleanly (the user)
- [x] Cora's lines overlapping: listed as a known issue for 1.0 (README; the user, 2026-11-22),
      the hunt post-1.0 (Mulling). Notes kept below.
- Cora's lines overlapping at the Lodge (0.9.57 runs), the 0.9.43 bug back. The user's
      tests: filming off, Cora clean; filming Walter and Vasco (stopped by moving), Cora
      overlapping; mod off, clean. Both broken runs had the filming stopped mid-scene by moving;
      0.9.43's tests let scenes play out. 2026-11-22 22:48: the filming of Walter and Vasco
      left to end on its own ("they've stopped talking"), then Cora: clean. So the trigger is
      stopping a filming mid-line (moving while someone in the scene talks): the view and
      first person snap back while a line plays. 0.9.58: `bFilmTestStopAfterLine` holds the
      view to the line's end (controls back at once); test it the same way. 0.9.58 tests: on,
      clean; off, mid-line stops twice, clean both times. So intermittent: 2 broken of 7
      conversations after a filming, same steps. Clues for later: Player Camera During
      Dialogue lists "rare dialogue voice-line overlap" as a known issue, and its code holds
      off any camera change from a dialogue choice until the NPC's whole response (its voice
      fragments, with up to 1.5 s gaps) has played, against what it calls the dialogue-skip
      bug: the game's sequencing of a multi-part response seems fragile to camera-state or
      dialogue-target changes. Cora's responses are multi-part; filming switches the game's
      camera state (first to third person and back). CCC (Skyrim) has nothing on it
- [x] INI and defaults review, first pass (0.9.60; docs/INI_HISTORY.md): the page trimmed to
      the main choices, defaults (log, messages, start on its own off), comment fixes
- [x] With it, a review of the settings page's layout and options (the user, 2026-11-21): the
      design isn't clear enough for people; which options to keep on the page, which to hide
      (INI only), and which belong in a future preset editor (post-1.0, Mulling). First pass in
      0.9.60; a second look after the user has used the new page

## 5. Release candidate (about 25 to 26 Nov)

- [x] SFSE Menu Framework: a global way to set the F1 menu's font and its size or scaling (the
      user plays at 4K, where it can be too small). Found on the user's PC (framework 1.2.0):
      `SFSEMenuFramework.ini` [Fonts] has `PrimaryFont`, `FontWeight`, `FontSizeMedium` (40)
      and `UIScale` (1), for every mod's page; in the README (0.9.67)
- [x] Quest-scene pacing (the user, 2026-11-22): 0.9.67-0.9.75 (holds, speaker changes, merchants
      in scenes, the flash at speaker changes), tested on Ularu Chen's and Benjamin Bayu's
      scenes; `bGameCameraInScenes` off by default (0.9.76, the user)
- [x] Pre-1.0 code review (0.9.66, 2026-11-23): no warnings, no leftovers of the experiments,
      INI, code and page agree, defaults match the INI. Fixed: the sway slider's tooltip, the
      preset reset under a preset key choice; the preset key only while filming; sway's
      "preset's own" a switch; the page's unused widget kinds out. The `.pdb` already ships
      (crash logs), now in the README

- [x] Before release (the user, 2026-11-21): lip sync out of step in the conversation that
      follows filming people talking. Twice in MQ102 at the MAST: filming Tuala and Sarah,
      then Tuala's conversation with you (a quest scene, the game's camera), with his lines out
      of lip sync, and you came back in third person after it (0.9.38 fixes that one, and the
      filming lens on its first frame). Suspected: the hand-over from filming to the game's
      camera, the game in third person with you hidden as the conversation starts. First an
      A/B test from a save before it: auto filming off, then on. 0.9.39 test (auto filming off
      before loading, the Vanguard ceremony and the MAST scene nearby, not filmed): no overlap.
      So filming starts it. The 0.9.38 run after its reload filmed the ceremony to its end, no
      interruption, and Tuala's (unfilmed) conversation still had it; loading another save
      cleared it. Next test: film the ceremony to its end only, then Tuala with auto filming off.
      0.9.40: overlapping again. 0.9.41 (a switch per part of filming), the camera left out:
      clean, so not third person, your hiding, the hold, the HUD, the lens or the bars. 0.9.42
      splits the camera: the view moved, or the game's camera root held. 0.9.42, the root
      hold left out: clean. Found: filming's hold on the game's camera root; gone in 0.9.43
      (docs/MEMORY.md). 0.9.43 test (the user, 2026-11-21): clean. To confirm once more on the release candidate. The user's rule
      (2026-11-21): story-quest
      scenes stay filmed (the Constellation members' conversation at the Lodge "amazing to
      see"); only a scene or quest shown to conflict is left to the game, never quest scenes
      as a group.
- [x] Nice before release, else after 1.0 (the user, 2026-11-21): first-person exits, a small
      shift of the NPC to the right as the game takes over. 0.9.38's log: the game's heading
      differs from the view drawn (9.4, -3.4, -2.0 degrees across); 0.9.39 turns the view to
      your current facing. 0.9.39 test: still there (two Sarah exits, one shifted); your body
      hadn't turned, but your first-person view sat 0-5 degrees off your body's heading, and
      the game takes over along your body (matched to 0.05 degrees on all five exits). 0.9.40
      cuts to your body's heading. Tested 2026-11-21: pristine.

- [x] Testing messages and the detailed log off by default (0.9.60)
- [x] Take out the measuring code once the optimization pass is done (the user, 2026-11-21; done in 0.9.50, before the INI review, with the finished diagnostics):
      the cost meters and their log lines (0.9.37), the HUD's parts (0.9.40), the main-thread
      task's parts (0.9.43); and the diagnostics that only fed finished investigations (the
      exit frame comparison, 0.9.38). Into docs/MEMORY.md with what they measured.
- [x] Take out the lip-sync test switches (`bFilmTest*`, 0.9.41) once it's found; into docs/MEMORY.md (0.9.43)
- [x] Full test round on the release candidate (starts, exits, every preset, seated,
      merchants, filming, the settings page): 2026-11-24, six sessions; what it found is in
      CHANGELOG 1.0.0 (two crashes as conversations started, talking to someone being filmed,
      speaker changes between people close together, the seated sway, the camera cycle while
      seated, Karl Fielding taken for a robot, the settings page), the rest below
- [x] Nexus page and its credits section (from CREDITS.md). 2026-11-26: set up by the user but
      for images and media
- [x] Video: three clips on YouTube, linked on the Nexus page's videos tab (2026-11-28), instead of one 60-90 s edit
- [ ] Outreach a few days before (machinima podcast, Starfield mod YouTubers, the Starfield
      Modding Discord)

## 6. Release

- [x] The `v1.0.0` tag pushed by the user (2026-11-25); the release has
      CinematicConversationCameraSF-1.0.0.zip. Tag pushes are refused
      from the Claude session (the tag push got HTTP 403; branch pushes work), so the user pushes
      it: `git tag -a v1.0.0 -m "Cinematic Conversation Camera SF 1.0.0 (public beta)"` on the
      release commit, then `git push origin v1.0.0`
- [x] The `v1.1.0` tag pushed by the user (the release built from it goes on Nexus): on the
      1.1.0 commit, `git tag -a v1.1.0 -m "Cinematic Conversation Camera SF 1.1.0 (public beta)"`,
      then `git push origin v1.1.0`
- [x] 1.1.1 released (the user, 2026-11-28; GitHub's latest release, the zip with SFSE at the top). Translations: wait for players to volunteer theirs (the user); optional files on Nexus later. The user pushes the `v1.1.1` tag
      (`git pull`, `git tag -a v1.1.1 -m "Cinematic Conversation Camera SF 1.1.1 (public beta)"`,
      `git push origin v1.1.1`) and uploads its zip to Nexus
- [x] Live on Nexus, 2026-11-27: https://www.nexusmods.com/starfield/mods/18926. Public beta on Nexus with 1.1.0 (the user, 2026-11-26: 1.0.3 tested, so the launch build is
      1.1.0, not 1.0.0): Friday 27 Nov, 9-11 am Central. The page is set up but for images and
      media; courtesy notes sent to hashhbbrown and rrrafau (2026-11-26)
- [x] Reddit: posted on r/starfieldmods and r/NoSodiumStarfieldMods (2026-11-29, images and the YouTube clip linked; uploaded video isn't allowed there)

## 1.1.4 (not released; goes out in 1.2.0. Tested: next shot, a tight spot, U's name on screen, filming from first person, the settings page, fix 1, Masako's desk)

- [x] (tested 2026-11-30: works, a conversation at the space station) Filming people talking from first person: shots that show the empty space where you stand
      (the user, 2026-11-30). From first person the game's view goes to third person for the
      filming with you hidden (no full body built), so a shot meant to have you in it, or past
      you (over your shoulder, a two-shot, a room shot), shows nobody there. Filming is meant to
      keep to shots without you: check which shots the filming director still picks with you in
      frame or between the camera and them (OverPlayerShoulder, room shots, the opening), and
      leave those out from first person (or build your body, as conversations do, if that's
      cheap and doesn't flicker).
      Written (1.1.4 build): the cause found in the code: filming starts only on NPC-to-NPC lines,
      but a later line addressed to you made you the filmed listener (0x14), and the shots
      kOverPlayerShoulder and kTwoShot are built on the listener: your hidden shoulder, or the
      middle between them and nobody. From first person (g_filmThirdPerson) with you as the
      listener, those two are left out. To test: a scene where someone turns to you while it
      films from first person; the log "speaks to you; you're hidden (filming from first
      person), so only shots of them alone".
- [x] (closed with the 1.2.0 release) The camera inside a wall and a vent (the user's 1.1.4 test, 2026-11-30, a Freestar guard
      in scene RI06_1200_Guard_IntroScene): every shot logged "Obstacle check ... clear" (CloseUp
      1.9 m, TwoShot pulled in to 4.0 m, ExtremeClosePlayer 1.0 m, Profile 3.5 m with the TwoShot
      at about the same spot blocked 3.3 m beside the lens). So the cast from the face missed it:
      a surface seen from behind or the lens inside something, or no collision at all. Written
      (1.1.4 build): a cast back from the lens to the face; the first thing it meets short of
      the people counts (pulled in 0.3 m short of it; another shot if the lens is inside); and a
      hit whose fraction reads clear uses the safe point. To test: the same guard; which shot
      and line it was; the log's "seen from the lens" / "the lens inside something". If it still
      goes in with nothing logged, the vent has no collision for the dialogue camera's query.
      The user (2026-11-30): doesn't remember the line, but the camera seemed to start inside
      the wall at some point (the "lens inside something" case).
- [x] (closed with the 1.2.0 release) PlayerLow into a cabinet and the desk (the user's 1.1.4 test, 2026-11-30, Masako Imada in
      her office, clip 23-19-55: at 0:22-0:26 a grey cabinet side, at 0:46-0:50 the desk's top,
      both PlayerLow "2.0 m away at 33-34 degrees; Push in tilt up 22", check clear). The check
      runs to the face; a low camera looks at the chest and tilts up, over the desk. Written
      (1.1.4 build): a cast along the way the lens looks (pose lookAt, start and end of the
      move) out to 0.4 m short of the person in shot; blocked there = "where the lens looks".
      To test: Masako again; PlayerLow skipped or pulled in, the log's "where the lens looks".
      The 1.1.4 lens-back cast worked: DirtyPlayer "the lens inside something" there, TwoShot
      "seen from the lens" with Yuko.
- [x] (closed with the 1.2.0 release) Chronicles5's request was another shot on the fly, not presets (the user, 2026-11-30).
      Written (1.1.4 build): iShotKey cuts to another angle of whoever's in shot
      (Director::NextShot; the log "your next-shot key"). Not on the plain shots (seated,
      merchants). Then (the user): one binding per action, a key or a button, set on the
      settings page (Director, On the fly; click, then press): iShotKey (default 65544, D-pad
      right held) and iPresetKey (U); 65536 + the XInput mask = a button. The preset button off
      (iPresetButton and iShotButton gone). To test: the page's recorder (a key, a button, Esc,
      None, the Default button), both in a conversation.
- [x] (closed with the 1.2.0 release) The headless body, caught (the user, 2026-12-01 02:54, Akila, Ethan Nash at Aggies, from
      first person, PDO with loose voice files and Horizon loaded): the request taken after 24 ms;
      1.2 s in your head at 1.17 m (the body coming apart for the rebuild; that session's
      rebuilds took 0.9-1.2 s), asked again; 2.0 s, the camera cycle; headless in the shots.
      Fixed by "Fix my character's body" (it ran at the exit, in first person) and the clean
      rebuild after a retried one (third person); root bound 0.96 m headless, 1.06 after (normal
      0.99-1.06: no use as a test). The same pattern as 1.1.2's Neon case (1.17 m at 1.2 s, ready
      at 1.33). Written (1.1.4 build): standing, a head more than 0.3 m below where it started,
      once the game has taken the request, is the game building: no new request and no camera
      cycle until 6 s ("the game is building your body ... waiting"). To test: the same setup
      (PDO, loose voice files), first-person conversations; that line, then "full body ready"
      with no "asking again", and no headless body.
- [x] (closed with the 1.2.0 release) The headless body still now and then with 1.1.3 (a player's reports, 2026-11-30; asked for
      his log). Written (1.1.4 build): fix 1, the settings page's "Fix my character's body" (Debug
      page): one rebuild once the menu is closed. Tested (the user, 2026-12-01): the rebuild ran
      in third person, the body fine after ("fix 1" in the log). Fix 2 (the head node's world
      bound, to spot a missing face) taken out: the bound read 0.00 m always (the face doesn't
      hang under the head bone), so it could never fire. The real fix is 1.2.0's switch to
      third person (no rebuild). Right after the fix-1 test, an elevator to the spaceport hung on
      an endless loading screen; the user sees those now and then with elevators and the NAT
      without it; the log quiet through the loading (only the 10 s overheard scan, "loading").
- [x] (closed with the 1.2.0 release) (Player feedback, T90TankHero on Nexus, 2026-11-30) After a conversation, the Starborn power's
      shortcut (Z) does nothing until the power is chosen again in the menu; not without this mod.
      Asked which power (Precognition?); waiting for the answer. Likely something the
      conversation's start or exit does to the player (the body rebuild's 3D update, the camera
      switches) clearing the equipped power's quick slot.
- [x] (moved to 1.2.0 with the third-person switch) DarkStar Astrodynamics' notes at each
      conversation from first person (see 1.1.3 below): iBodyUpdateFlags=60, then 32; or what
      DSA's scripts listen to. Tested (the user, 2026-12-01): 60 kept adding the notes too (as 62
      did), so any rebuild sets them off, whatever its parts. 32 not tried (likely the same).
      The 1.2.0 switch to third person needs no rebuild: the likely fix.

## To 1.2.1 (high priority, the user, 2026-12-01)

- [ ] Open items carried over from the claude.ai chat (2026-12-01 to 12-04), written here when
      the work moved to Claude Code:
      - The 1.2.1 test build (presets by place) was pushed and built on 2026-12-04; no in-game
        test reported yet (the test list is in the next item).
      - Ship hails: after choosing an option, the subtitles and options fade at once. Seen with
        Planets, Not Balls loaded as well; not yet known which mod. Not in COMPATIBILITY or
        Known issues until it is.
      - The user's own INI still had `iBodyUpdateFlags=60` from a test: back to 63 (or remove it).
      - Nexus posts answered by 1.2.0 (Stormie and MemoryKill, FelipiComI, Jimmbalaya,
        T90TankHero, Chronicles5, A2zlackz, Janrith), and three not about it (tilcir: the mod
        not loading; neosquall777: no lip movement in dialogue, not the 0.9.43 bug; LAwburrrr:
        lighting): replies drafted in the chat, the user posts them. Ask for neosquall777's and
        tilcir's logs if they answer.
      - An idea, not planned: lighting for conversations (a soft light on faces; LAwburrrr).

- [ ] Presets by location (the user, 2026-12-04): a different preset for exteriors, interiors
      and ships to start with; later per city, type of POI or type of planet. Adapted from the
      latest original CCC's presets by location. First: how CCC does it, and how this mod can
      tell where you are (interior cell, your ship or another ship, planet or space).
      The user's choices (2026-12-04): three settings (not CCC's rule files yet); Next preset for
      that conversation only when any is set; any ship you're aboard. CCC 1.5.5 does it with
      preset files carrying "when"/"unless"/"priority" rules (PresetRules.h, Situational.cpp:
      inside, location and its parents' names and keywords, time, weather, who, race, faction,
      keyword, conversation, chance), put on for one conversation and taken off after.
      Written (1.2.1 build): sPresetInterior/sPresetExterior/sPresetShip ([Director], settings
      page Director, Presets by place, "Same as Preset" = empty); the place read on the main
      thread every 250 ms outside conversations (Director::SetPlace): aboard a ship = the
      game's IsInSpaceship condition's function, 119881 (TESObjectREFR::GetSpaceship, checked:
      the condition 0x1338 calls it with dl=1 on its subject and returns 1 on non-null),
      checked first; then the cell's interior flag. Director::ChoosePreset at Reset: the key's
      choice for this conversation, else the place's, else sPreset; the log "Director: preset X
      (indoors, sPresetInterior)". To test: each of the three, the Next preset key (this
      conversation only, then back), the settings page's choices and Default button; the log's
      "Place: ..." (detailed log) in the Lodge, Akila outdoors, your ship landed and in space,
      the Vigilance, the Eye and the Key (stations: do they count as ships?), and an outpost.
      Later: per city, kind of place (location keywords up the parent chain, as CCC) or planet.
- [x] (closed with the 1.2.0 release) The exit in 3+ person conversations: cut to your view from a shot of someone across the room
      (15:53:21: ended on Camden, you 2.5 m from Masako). Options offered: as is; a short shot of
      the one you stand with first (group scenes only); a quick dip to black.
- [x] (closed with the 1.2.0 release) Focus in long shots with several people (Veena soft behind Masako, LongNpc 5.0 m, the deep
      sharp zone). Options: no background blur on long shots with 3+ people; the zone stretched
      to the farthest face in frame.

## 1.2.0 (released 2026-12-01; `v1.2.0` tag pushed by the user, GitHub's latest release, the zip with SFSE at the top. Tested 19:14-19:37: everything fine, merchants not fading, the opening single leaving you out; one start during a filming of people talking used the rebuild, 86 ms)

- [x] (closed with the 1.2.0 release) You popping in at the start of most conversations (the user, 2026-12-01 18:09; the build that
      showed you once the body was ready, 53-131 ms in). Every switched start: pending 3D update
      0 and the head at standing height at the first sample. Written: with the switch, bodyReady
      from frame 1 (no hiding, no opening single); StepSwitchWait only logs. To test: several
      conversations from first person, frame by frame at the start (a broken or headless body
      in the first frames would mean the game's build isn't there yet; then back to a hold).
      Then (the user: safer with the safe opening shots, as setups may take longer): the opening
      single as with the rebuild, plus LeavesYouOut (your head, chest, waist, shoulders projected
      through the angle's lens, the bars counted, at the start and end of its move); held until
      StepSwitchWait says ready; shown from the first cut after.
- [x] (closed with the 1.2.0 release) Merchants still fading (the user, 2026-12-01 17:51-18:00: Ken Bright at Arboron, the ship
      services technician at Gagarin; Masako and others fine). All plain-shot conversations
      (merchant); the fade setting override was on ("Actor fade ... off"). The clip: Ken ghosted
      (the wall through him) after a cut to his emotion close-up. A different fade from the one
      near the camera: to find, with our own tools. Leads: BGSFadeManager (vtable 394090/394092);
      fActorAlphaFadeSeconds (1.0, a GMST); what the merchant's dialogue camera does differently
      (its vanilla shot close over the counter).
- [x] (closed with the 1.2.0 release) You missing from the opening shot with the switch (the user, 2026-12-01 16:21, Sam Coe and the
      Marshal in Akila; the intercom fine, the game's camera starting and ending it in third
      person). The opening ThreeQuarterNpc (2.4 m, 40 degrees) has you at its edge, and you were
      shown only from the first cut after the body was ready (the rebuild's rule, against a half-
      built body popping in); the first cut came seconds later. Written: with the switch, shown
      as soon as it's ready (shownYet), the wait 40 ms at least (was 100). To test: Sam Coe; you
      at the opening shot's edge from its first frames.
- [x] (tested 2026-12-01, the user: gone since the first 1.2.0 build) The side effects of the rebuild
      with the switch on: the Starborn power's shortcut (Z) kept after a first-person conversation;
      Darkstar Astrodynamics' notes no longer taken and given back. Tell T90TankHero and Jimmbalaya.
- [x] (the user, 2026-12-01) The settings page's Experimental switch and "Fix my character's body" taken
      out: the switch works; bThirdPersonSwitch stays, hidden ([Debug], not in the INI); the rebuild stays as the fallback.
- [x] (tested 2026-12-01, the user: "all seems good"; the log: switched, body ready after 107-124
      ms, back to first person, every first-person conversation) The third-person switch.
- [x] (closed with the 1.2.0 release) People fading in (the user, 2026-12-01: Masako a couple of shots, the Arboron merchant most;
      the clip, Frank Renick: dithered for most of a second after cuts). The game's actor fade
      near its camera (73306: the camera within fActorFadeOutLimit:Camera 0.429 + the actor's
      bound radius, capped at fActorFadeOutBoundMax:Camera 1.429; back over
      fActorAlphaFadeSeconds 1.0). Written (1.2.0 build): both at 0 while this mod films
      (KeepActorsOpaque). To test: the merchant, Masako; no dither after cuts.
      Tested (2026-12-01 15:50-15:58): Masako fine; the merchant (Ken Bright, Arboron) still: the
      clip shows your own character see-through in the close shots of you (the wall through the
      face, for seconds), not seen with the first 1.2.0 build (Frank Renick). Likely the bound cap
      at 0: 73303 reads it too (+0x1DF: the actor's bound radius against it picks which point is
      used). Now only the limit, at minus the cap (the near distance = radius - 1.429). To test:
      the merchant again; you and them solid. If you're still see-through: KeepActorsOpaque off
      (bNoActorFade=0) to tell.
- [ ] (to watch in 1.2.1: not seen again by the release) A desk's top filling an over-the-shoulder shot of you (OverNpcShoulderWide, 3.8 m, Masako's
      office, 15:54:31; every check clear). Written: four casts from the lens towards the picture's
      edges (12 degrees up and down, 18 sideways, 1.2 m): a hit within 0.9 m (not the near person)
      makes the shot unusable ("beside the lens").
- [ ] (moved to 1.2.1) Veena soft in the long shots (LongNpc 5.0 m, the deep sharp zone; she's farther back). Not
      done: the sharp zone around the one in shot; ideas: no blur on the long shots with three or
      more people, or the zone stretched to the farthest face in the picture.
- [ ] (moved to 1.2.1) The exit "from far from Masako to right next to her" (the user): which one? The clip
      15-53-56 ends a filming of Veena and Masako (15:54:10: from a MediumNpc to your view, where
      you stood next to her). Asked.
- [x] (closed with the 1.2.0 release) Your character looking at whoever spoke last in 3+ person conversations (the user,
      2026-12-01, Masako, Veena and another; also turning to them). Written (1.2.0 build): the
      game's head tracking (102223, found from the Papyrus native SetLookAt 116764; the game's
      own dialogue priority 3, cleared at the end by 102808 through 102225) set to the speaker
      while this mod films (LookAtSpeaker). To test: that conversation; the log "You look at X
      (speaking)" with the detailed log.
- [x] (closed with the 1.2.0 release) Your full body from first person without a rebuild (the user, 2026-12-01, 11:10: 1.1.4 held
      back, 1.2 today). Written (1.2.0 build): the two write_calls (102807 +0xCB4 start, 102808
      +0xA5 end; HANDOFF), bThirdPersonSwitch ([Debug], on, read at load). To test, from first
      person: the log's "Third-person switch: ... switched to third person for it", the
      conversation "(from first person; in third person for it, no body rebuild)", no "Body
      rebuild" lines; your body and face right in the shots (eyes, animations); the exit back
      to first person with no third-person frame ("back to first person"); seated; merchants;
      quest scenes where the view is locked (the rebuild then); filming people talking from
      first person (unchanged); the Starborn power (Z) after; DSA's notes (Jimmbalaya); heavy
      setup (PDO, loose voice files) for the headless body.
      Then (code review, 2026-12-01): the body waited for after the switch (StepSwitchWait: no
      pending 3D update, head still at standing height, 100 ms to 2 s; "Third-person switch: your
      body ready after N ms"), so the opening single and the first cut work as with the rebuild;
      the switch back owed across a restart of the dialogue camera (not cleared at the start);
      SwitchBackIfMissed (0.5 s in gameplay with it still owed); the hooks always installed and
      the setting read at each start, on the settings page (Debug, Experimental; both taken out before the release). To watch: an
      intercom or a terminal from first person (the switch happens before the game knows it's an
      object: its own camera then in third person); a menu mid-conversation (the bar's drink);
      quest scenes that end the dialogue camera some other way (the "without the game's usual
      end" warning).
- [x] (closed with the 1.2.0 release) (the plan, kept) Your full body from first person without a rebuild (parked for 1.2, the user, 2026-12-01):
      switch to third person for the conversation and back after it, as CCC does in Skyrim
      (Skyrim keeps the third-person body loaded; Starfield builds it on the view switch). Our
      own code, CCC as the model: trace where the game enters its conversation camera (the
      "Camera mode 0 -> 17" moment) with our own tools, ForceThirdPerson there (before the
      first frame is drawn) and ForceFirstPerson as it leaves. First test whether the real
      switch already sets the body's third-person animations and face (as the view key does)
      before looking for anything more. Not from PDO's source (its addresses, IDs or structure;
      the user, after the report). An opt-in setting first, the rebuild staying the default;
      retire the rebuild only in a later version. Would remove the retries and the race (the
      headless body) and likely DSA's notes. To check: the exit styles from first person (the
      game ending in third, then the switch back), filming from first person (unchanged).
      Credit line: "as CCC does in Skyrim".
      DSA (DarkStar Astrodynamics): its notes come back with every rebuild (flags 62 and 60
      tested, 2026-11-30 and 12-01); this would end them. Tell Jimmbalaya when it's in.

## 1.1.3 (released 2026-11-30; the user pushes the `v1.1.3` tag)


Written 2026-11-29 (build 1.1.3, to test):
- [x] (tested 2026-11-30: works; reactions of you are their own setting) Stay on them while you choose (`bStayOnNpcWhileChoosing`, Director page): on, the camera
      stays on the NPC while the options are up; with Player Voice, a cut to you as you speak.
      Off: as before. With Reaction shots of you off too: Mass Effect style.
- [x] (tested 2026-11-30: voices level on wide shots) Hearing from your head (`bListenFromYou`, hidden, on): the log "Listener: you hear from
      your character's head..." at the start. A wide shot (Ikande's interrogation): your voice
      (Player Voice) and theirs at the same level as in close shots; quest scenes left to the
      game's camera as before. Hook: 82754 +0x178, the call to 82753 (places the Wwise listener
      from the camera node's world rotation +0x80 and position +0xB0); a copy of the node with
      your head's position goes in while this mod films.
- [ ] The body: conversations from first person (busy places especially, Akila). The log adds
      "the game took the request after N ms" when a rebuild is slow, "Body: your 3D: ..." when
      one needed asking again, and in third person after a first-person conversation "Body: in
      third person ... your 3D: root shown, head node shown". (A first version walked the 3D's
      child nodes and crashed on a freshly rebuilt body, the 1.1.3 test 2026-11-30 00:48: no walk.) Retries
      now only once the game has taken the request (its pending flags, [[player+0x228]+8]+0x582,
      cleared) and had a second with it; a conversation that needed one gets one clean rebuild
      in your own view after it. A root or head node left hidden in third person is shown again
      (the log warns). If the head goes missing again: that log section tells which part.
      Second case (1.1.2, 2026-11-29 23:54, Neon: Sakura, the Ryujin robot merchant, from first
      person): the request at head 1.62 m (full body still standing), 1.2 s later the head at
      1.17 m (the game rebuilding), asked again then, "ready" at 1.33 s, and you headless after.
      The same pattern as Akila: a second request landing on a rebuild under way. 1.1.3 would not
      have asked again there.
- [ ] Horizon UI (Solus543 and others): its Comms Dialogue module hides the game's DialogueList_mc and
      PersuasionList_mc with alpha 0 and mouseEnabled/mouseChildren off (its source on GitHub,
      moragar360/HorizonUI-Starfield, actionscript/imp/dimp/scripts/DialogueMenu.as, hzdVanillaHide),
      and our options fade wrote alpha 1 when the game showed the list. Now a list with its mouse
      off and alpha 0 (that we hadn't faded) is left alone. To test with Horizon: only Horizon's
      options; the log "is hidden by another UI mod"; the choice still read ("HUD: chose ...").
      Also check the bars and bSubtitlesInBars with its Comms subtitles.
      Tested 2026-11-30: its options alone, ours hidden (works). bSubtitlesInBars didn't move its
      subtitles: Horizon hides the game's SubtitleText_mc (alpha 0) and draws a card (hzcSub, the
      first child of an unnamed, mouse-off layer added to HUDMessagesMenu's Menu_mc; two text
      fields, the line multiline). Now that layer is moved so the card is centred in the bottom bar
      (Horizon places the card itself each line). Tested the same day: didn't appear in the bars.
      Dropped (the user): bSubtitlesInBars is for the game's own subtitles; a UI mod's own are
      placed in its settings (noted on the settings page, the INI, the README, COMPATIBILITY).
- [x] (tested 2026-11-30: works well) The obstacle check beside the lens (a 25 cm cast over the last
      metre before the camera; the Masako and Veena conversation had views blocked by a wall or
      someone close, every shot having passed the thin check).
- [x] (tested 2026-11-30: works) Surround sound (the user's home theater: voices sometimes from behind): the listener now
      faces the speaker from your head (rows: front +0x80, up +0x90, side +0xA0 of the copy).
- [x] (2026-11-30, the user's test with DSA: iBodyUpdateFlags=62 built the full body, head and all,
      but the notes still came back; not the model part. Left at 63. Next: ask Jimmbalaya whether it
      happens in conversations started from third person too, where no rebuild happens; if not,
      try other subsets (2 skin alone, 4|8 head and face) or find what DSA listens to.)
      Then (the same day): from third person, no notes (no rebuild there). The rebuild sets it off,
      not its model part. Moved to 1.1.4 (the user). Ideas: iBodyUpdateFlags=60, then 32; or
      DSA's scripts (what it listens to).
      Darkstar Astrodynamics (Jimmbalaya): likely the rebuild's model part (flag 1) reloading
      your 3D, which fires the game's 3D-loaded event that mod probably answers. To test (with
      DSA): `iBodyUpdateFlags=62` under [Advanced]: does the full body still build from first
      person (head and all), and do the notes stop? If yes, make 62 the default.

- [ ] Your character's head missing after a first-person conversation (the user's 1.1.2 test,
      2026-11-29, Akila: the three-way talk with Marshal Blake and Sam Coe). Seen in the shots,
      then in third-person play too; not back after switching view or the helmet; a reloaded
      save fixed it. The log: the body rebuild needed three more requests (3.6 s, not the usual
      0.1 s), right after one that failed (Akila City Security, 4 s). Likely one of the repeated
      3D updates (flags 63) built the first-person, headless model. First a diagnostic build:
      the player's 3D (head bone, face geometry, culled flags) after each rebuild and back in
      third person after a first-person conversation; then, if confirmed, one clean rebuild in
      third person after a rebuild that needed retries. Linked: Darkstar Astrodynamics' notes
      re-added at each rebuild (fewer rebuilds help both).
- [ ] A wide shot "all blurry" in the same talk (not sure which): likely the 6.2 m
      over-your-shoulder shot of Sam, focused on him with your head and shoulder close to the
      lens. Check with a clip next time.
- [ ] The NAT T-pose (2026-11-29): CCC SF stood aside (no speaker); the game went to third person
      after the ride and the body froze. Probably AutoZoom (its known body freezes); to confirm,
      the NAT with AutoZoom off.

## From players (Nexus, 2026-11-28; 45 posts read, no bug reports)

In order (the README Roadmap has the same):
- [x] (2026-11-29: works, Ikande's eyes on you) 1.1.2's second part to test: Ikande's second conversation (from first person) still had his eyes
      in the lens (the clip, 14:36): your own look-at point (PlayerCharacter::GetLookingAtLocation,
      ID 102782 +0x3B) is the camera's position when a camera test (ID 113408) says so, as from
      first person. A second patch, on the same switch, takes its head path. Tested: Ikande still
      at the lens (both patches logged, the switch on). The eyes have their own target (ID 81954
      +0x123: when the target is the camera node or its child, the camera's position + fEyeTrackCameraZDeltaMeters);
      a third patch, same switch, writes your head (C_Head, refreshed each frame by the Watchdog)
      there instead. Test Ikande again; the log should add "NPCs' eyes: their eyes too".
- [x] 1.1.2 tested (2026-11-29: eyes on you, the intercom fine twice, a hail untouched): NPCs' eyes on you (close-ups especially; Ikande's interrogation), the log
      saying "NPCs' eyes: NPCs look at your character"; a ship hail (the other captain still
      looks at you through the screen); the Akila bank intercom (no crash, the
      game's camera; the log "isn't a person"); ordinary conversations unchanged. Then release.
- [x] (1.1.2, written; to test) NPCs' eyes on the camera, not on you (Srcharles313, mach1991 with Ikande's interrogation,
      TheDragonborn99; the most reported). Find the game's eye/head tracking target for
      1.16.244 and point it at your character's head; also covers your character looking at
      the wrong person. Promised to look into.
      Lead (2026-11-29, Player Dialogue Overhaul's source, GPL, Nexus 18966; credit it if used):
      the actors' look routine (Address Library ID 100797) swaps the point from
      PlayerCharacter::GetLookingAtLocation (ID 102782, vtable slot 0x9E: your head when your
      model is shown) for the camera's position whenever the dialogue camera is active and the
      target is you, unless the dialogue camera state's flag +0x37E (a scene's imposed shot) is
      set. They patch one byte at routine +0xC23 (`cmp byte ptr [rax+0x37E], 0`) to read a
      padding byte, +0x383, which they keep equal to +0x37E, and set to 1 while you're on
      screen: then NPCs look at your head. Setting +0x37E itself stopped the game choosing shots.
      1.1.2 (the user: use the idea, no code from it, no credit): our own way, checked against
      Starfield.exe (tools in the session scratchpad: Address Library v5 reader + objdump): the
      test at +0xC23 jumps to 32 bytes of ours (in the trampoline) that also take the jne's
      keep-the-point path while a switch is on: on only while this mod films the conversation,
      so the game's own camera (quest scenes, intercoms, ship hails) is as vanilla.
      PatchNpcsLookAtYou at load (bytes checked first), NpcsLookAtYou from the main thread;
      bNpcsLookAtYou ([Director], hidden). Test a ship hail too.
- [ ] A switch to keep the camera on the NPC while your options are open (InterGalacThicc:
      "like in the vanilla game"). Promised "in the coming days". Easy.
- [ ] Your character's voice quieter at a distance (mach1991, a player voice mod, Ikande in
      Ops): the audio listener follows the camera? Keep it at your character, or the voices'
      volume steady. Investigate first.
      Lead (Player Dialogue Overhaul's source; credit it if used): Wwise's per-emitter output bus
      volume (SetGameObjectOutputBusVolume) isn't exported, but its message is: the engine's
      queue (ID 874897), reserve a message (ID 150737), type 0x14 with emitter +4, listener +0xC
      (-1 = all), value +0x14 (gain 0-16), handled by ID 150730 / 151181. The line's sound is the
      actor's high process +0x3C8, its audio object from WwiseActiveEventMgr (ID 938679) via ID
      73423. Our case is likely distance attenuation from the listener at the camera, so first
      find where the listener is placed.
- [x] (1.1.2, written; to test) An intercom crash (Akila's bank hostage quest; three reports
      on the Bugs tab) and a crash or hang in the mod Double Out's dartboard conversation
      (Chronicles5): the speaker was an object, cast to an Actor (seat, race, voice reads). Now
      an object speaker leaves the conversation to the game's camera to its end. If Double Out
      still hangs, ask for the log: it may be a scene camera action on an object instead.
- [ ] From players, 2026-11-29 (Nexus page 1-3): your character invisible but for the clothes
      in conversations from first person (MemoryKill; switching to third person first avoids
      it); Darkstar Astrodynamics' notes removed and re-added at each conversation start, with a
      stutter and messages (Jimmbalaya; likely the full-body rebuild's 3D refresh, which reloads
      the player's model and its inventory items); a patch for Horizon UI (Solus543: it shows the
      vanilla and its own dialogue options); camera height on wide shots (absentpassenger:
      the preset editor); "Mass Effect" style, the camera on whoever speaks, on you only once
      you've picked (NeoKingArthur; ties in with the camera on the NPC while you choose).
      Russian translation from kopasov: optional file on Nexus (the user).
- [x] Tactical Cover (its update after 1.0.0 has CCC SF on its default list): its custom camera and shoulder swap stopped working (Srcharles313). Its own
      design: it hooks slot 12 of ThirdPersonState's vtable too, finds CCC SF there (loaded
      first) and stands down unless the owner is on its sCameraChainModules (DDC.dll only).
      CCC SF's hook always calls the original first, so chaining is safe. Fixed by the line
      `sCameraChainModules=DDC.dll,CinematicConversationCameraSF.dll` in TacticalCover.ini
      (tested 2026-11-28: chained, cover and conversations work). Its author asked to make it
      the default; if not, CCC SF could hook after it (it would log the slot as lost).
- [ ] Camera Noise and Head Bob Edition: incompatible (Chronicles5). CameraNoiseSF is in the
      test setup (its log is there), so it can be tested directly.
- [x] (1.1.4: iShotButton D-pad right, iPresetButton D-pad left) A controller button for presets (and maybe the shot) on the fly (Chronicles5: the D-pad).
- [ ] A key to switch to the vanilla camera and back mid-conversation (yazdaann; what was meant
      is to be confirmed: the reply on Nexus explained the listen settings).
- [ ] NPCs in the background stuttering or skipping during dialogue (Chronicles5; DDC had it
      too). Maybe people far from the game's camera updated less often; low.
- [ ] Mulling: a cinematic camera for wait, sleep, sitting and idle (Chronicles5: maybe out of
      scope).
- [x] Docs: COMPATIBILITY.md has Camera Noise and Head Bob, Tactical Cover, Player Voice, and
      Player Camera During Dialogue named as incompatible.

## Open tests (carried past 1.1.0)

- [x] Test 1.1.1's translations (the user, 2026-11-28: a Spanish test file, working well): the settings page and the listen prompt as before in English
      (the log: "Translations: 0 of 92 texts translated"); then change a few values in
      CinematicConversationCameraSFStrings.json (a label, "Default: {}", "Hold"/"Press") and see
      them on the page and the prompt; a broken JSON (a missing comma) leaves it all English with
      a warning in the log.

- [ ] Test filming in an elevator after character creation (the Lodge or MAST lifts): the people
      stay in the picture as it rises (in the mine it worked, 1.0.2; the mine isn't filmed since 1.0.3).

- [x] Test the opening (1.0.3, new game; the user, 2026-11-26: working fine, with the tilt limit): nothing filmed in the mine and no conversation camera
      of this mod until character creation is done (the log: "Opening: before character
      creation (scene 'MQ101_001_MiningScene')", "... not filmed, you haven't made your
      character yet"); after it, "Opening: past it (scene 'MQ101_005B_FaceGenComplete')" and
      Lin's conversation in this mod's camera. Also load a save from the mine, then a later one.
      History: 1.0.1's view lock covered only a moment (FFFFF818; the walk had POVSwitch on,
      FFFFFE3F); 1.0.2's "first person and lying on something" missed the stretcher (the game
      passed through third person for 164 ms as it laid you there). The elevator carry worked in
      the mine (the user: shots followed the ride), but you were missing from them there.
- [ ] Later (the user, 2026-11-26): other scenes where you wake on a stretcher or table. The
      Watchtower start (it reuses the stretcher scene) and the Ryujin questline where you wake
      from an operation: check whether you're filmed missing or lying empty, and whether the
      opening's check (or the first-person and furniture blocks) covers them.
- [ ] The CF01 brig, if you get there: the guards not filmed while the game keeps you in first
      person (the POVSwitch flag read is marked unconfirmed in CommonLibSF; the log shows the flags).

## Moved to after 1.0

- From first person, seated (the brig in CF01 with Kibwe, twice; aboard the Cryoknox): your head
  stays at 1.22-1.24 m above your feet through three requests for the full body, so it's never
  taken as built and you stay out of frame (since 1.0.0 without the camera cycle, which made the
  camera bounce aboard the Cryoknox). Find out whether the body there is already the full one
  (then the seated check needs another test) or the game won't build it while you sit.
- Your shot when you answer quickly: about 1 s on screen (four times in the 1.0 test's last
  session) before the cut back to the NPC. Holding it to the preset's shortest hold would start
  the NPC's line off screen; try it if those cuts feel abrupt.
- Inside ships: more testing (the user, 1.0 test).
- The rules for filming people talking, looked at as a whole (the user, 2026-11-26; README
  Roadmap, high priority): when it starts on its own, what ends it, when a scene you walked away
  from may start again, sitting or lying in first person, the first-person lock, the sprint limit.
- The SFSE Menu Framework crashed once in the 1.0 test (21:49, its own code: MenuOwnership
  SetLayerDisabled, in the window's message handling; none of this mod on the stack). Its build is
  the window-blur one; worth reporting to its author if it comes back.

- Cleaner transitions in conversations with three or more people (the user, 1.0 release-candidate
  test: good overall, but the cuts at speaker changes should be cleaner).
- Speaker changes with you seated: the spot predicted for the game's camera 0.2-0.4 m off at the
  Wilcox table (1-4 cm standing, Bayu and Yannick); the game seems to place its camera from
  something else when you sit. Log your head and feet at the change to find out.

- The Ranger fading in at Neon (the user, 2026-11-19: very infrequent; README Roadmap, high priority)
- Watch for: crashes in the game's UI engine (Scaleform's ActionScript, on another thread,
  DialogueMenu on the stack) as a conversation starts. Two in the release-candidate test
  (2026-11-24): Tank at the Trackers Alliance HQ (02:43, BSJobs, 50 ms after the letterbox bars
  went into the new dialogue menu) and Nyx at Neon (15:31, IOManager, the first conversation
  after starting the game; this mod's first call into the new dialogue menu faulted at 30 ms and
  the game froze). Fixed in 1.0.0 as far as we can tell: a new menu movie is left alone for its
  first half second (Hud.cpp, kSettle), the HUD messages menu's bars stand in meanwhile. If it
  comes back: a longer wait, or the calls moved onto the menu's own update.
- Speaker changes in scenes of three or more: where the game reports its camera's move at once,
  two frames of the new speaker in a slightly wrong framing just after the cut (0.9.75; the
  0.9.74 guess was wrong; docs/MEMORY.md)
- Your character looking at the wrong person in conversations with three or more people (the
  user, 2026-11-23: after 1.0 unless easy; it isn't: needs the game's head tracking; README Roadmap, high priority)
- [x] Filming people talking: the near person in over-the-shoulder shots hidden by the game's
  camera and fading back in after the cut (Walter, 0.9.29 test). The camera kept 1.4 m from
  them (0.9.29); to check in the next test, with the distance in the log
- Replace the large-speaker height rule (decided 2026-11-18; it stays until then) with a
  check of the speaker's actual body: width and bulk, not only height (robots like Vasco are
  wide and bulky). The line from the camera to your face tested against the speaker's body
  shapes, as CCC 1.5.0's Keep Subject Visible does (head and torso capsules, sized from
  each actor's bound against the player's).
- Quest scenes that are just people talking keep this mod's camera (decided 2026-11-18):
  first per scene (a scene with no Camera or Timeline action keeps ours), later per phase
  (the game's camera only while a camera action runs). Needs the 0.9.20 logs from many
  quest scenes first, to confirm the Camera action is what takes the camera over.
  First data (0.9.29 test, MQ101/MQ102 at the Lodge): the first Camera action seen,
  'MQ101_035_SarahMorganScene' (1 Camera among 14 actions); 'MQ101_040_SarahFinalScene' and
  'MQ102_001_PlayerScene' had none, so the per-scene rule would have kept this mod's camera
  on them. Everyday 'Dialogue...' scenes (Noel's greeting) keep it already, by name.
