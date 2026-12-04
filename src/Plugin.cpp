// Cinematic Conversation Camera SF
//
// Starfield port of Cinematic Conversation Camera by hashhbbrown
// (https://github.com/fatalCMD/ccc, GPL-3.0-or-later).
// Dialogue camera hook locations for Starfield 1.16.244 come from
// Player Camera During Dialogue by rrrafau
// (https://github.com/rrrafau1337/player-camera-during-dialogue, GPL-3.0-or-later).
//
// Milestone 1: prove we can take the dialogue camera, frame over-the-shoulder
// shot/reverse-shot, and give the camera back cleanly.

#include "Camera.h"
#include "Director.h"
#include "Face.h"
#include "Hud.h"
#include "Settings.h"
#include "Strings.h"
#include "Menu.h"
#include "Visibility.h"

#include <deque>
#include <numbers>
#include <spdlog/spdlog.h>
#include <random>

namespace CCC
{
	namespace
	{
		// --- Starfield 1.16.244 only -------------------------------------------------
		constexpr REL::Version         kSupportedRuntime{ 1, 16, 244, 0 };
		constexpr std::uintptr_t       kDialogueStateVtableRva = 0x4C27500;
		constexpr std::size_t          kDialogueUpdateVtableIndex = 12;
		// -----------------------------------------------------------------------------

		enum class Subject
		{
			kNone,
			kNpc,    // camera over the player's shoulder, NPC in frame
			kPlayer  // camera over the NPC's shoulder, player in frame
		};

		constexpr const char* SubjectName(Subject a_s)
		{
			switch (a_s) {
			case Subject::kNpc:
				return "NPC";
			case Subject::kPlayer:
				return "player";
			default:
				return "none";
			}
		}

		struct State
		{
			bool                                  active{ false };
			Subject                               subject{ Subject::kNone };
			std::chrono::steady_clock::time_point lastFrame{};
			std::chrono::steady_clock::time_point npcQuietSince{};
			std::chrono::steady_clock::time_point speakerChangedAt{};  // another NPC took the line (0.9.67)
			std::chrono::steady_clock::time_point reaimAt{};           // ... while an NPC was on screen: the shot turned to them (0.9.69)
			bool                                  speakerHoldLogged{ false };
			bool                                  questScene{ false };  // you're in a quest scene (not an everyday one) (0.9.72)
			std::optional<Camera::Pose>           lastReportedRoot;     // the game's camera root as reported last frame (0.9.72)
			std::optional<Camera::Pose>           rootBeforeChange;     // ... on the frame before a speaker change
			int                                   rootWatch{ 0 };       // frames since that change, watched
			bool                                  rootLearned{ false }; // the new spot learned from this change (0.9.74)
			bool                                  npcWasTalking{ false };
			std::uint32_t                         framesThisConversation{ 0 };
			std::uint32_t                         failuresLogged{ 0 };
			std::chrono::steady_clock::time_point started{};
			bool                                  needsBodyRepair{ false };  // started from first person
			bool                                  startRootCaughtUp{ false };
			bool                                  smallSpeaker{ false };
			bool                                  largeSpeaker{ false };  // 0.9.22: head at fLargeSpeakerHeightNpc or above
			bool                                  handedBack{ false };       // quest scene: leave it to the game
			bool                                  plainShots{ false };       // seated speaker or merchant: plain over-the-shoulder shot
			bool                                  merchant{ false };         // speaker is a merchant (faction vendor flag)
			bool                                  speakerWasTalking{ false };
			bool                                  lineIntense{ false };      // current line's expression is in sCloseUpEmotions
			std::chrono::steady_clock::time_point lineStart{};
			bool                                  lineBeat{ false };         // this line answers a persuasion: held close-up
			bool                                  replyBeat{ false };        // ... and so does the rest of their reply, until your turn (0.8.5)
			std::int64_t                          beatConsumed{ 0 };         // the persuasion outcome already used
			bool                                  reactionOwed{ false };     // the roll said yes: the next line that can take it (0.8.3, as CCC)
			int                                   beatLines{ 0 };            // lines of a persuasion's answer held so far (0.8.18)
			bool                                  afterBeat{ false };        // the hold on their answer just ended: you, reacting, on this line
			bool                                  reactionActive{ false };   // this NPC line is shown on the player
			std::chrono::steady_clock::time_point reactionFrom{};            // on you from then (0.8.3: after an emotion close-up's minimum)
			std::chrono::steady_clock::time_point reactionOnAt{};            // when the camera cut to you (0.8.3: the time counts from the cut)
			float                                 reactionHold{ 2.5f };      // seconds on you from the cut; < 0 = the rest of the line
			bool                                  reactionShownLine{ false };  // a reaction was on screen during this line (0.8.10)
			bool                                  reactionCloseUp{ false };  // ...as your emotion close-up
			bool                                  choiceCloseUp{ false };    // you chose a tagged option: a close-up of you for it (0.8.16)
			bool                                  choiceExtreme{ false };    // ... an extreme one
			// 0.9.23: shown as you pick, over the start of their answer, until this time (it came a
			// turn late before: at your next reply, for only as long as you took to pick it).
			std::chrono::steady_clock::time_point choiceInsertUntil{};
			bool                                  yourTurn{ false };         // the camera is on you for your turn (not a reaction)
			bool                                  reactionPending{ false };  // waiting for this line's subtitle to decide
			float                                 monoSeconds{ 0.0f };       // their talking since the camera last showed you (0.8.5)
			int                                   npcLinesStarted{ 0 };      // their lines so far in this conversation (0.8.6)
			bool                                  lineExtreme{ false };      // this emotion line's close-up is an extreme one (0.8.3)
			bool                                  closeUpGoesOn{ false };    // this emotion line carries on the last line's close-up, no new cut (0.8.8)
			const char*                           msgShot{ nullptr };        // shot messages: the last one shown
			int                                   msgSubject{ -1 };
			std::uint32_t                         msgCuts{ 0 };
			std::string                           lastLineText{};
			std::optional<RE::NiPoint3>           lastRawNpcHead{};
			std::optional<RE::NiPoint3>           slackNpcHead{};    // head point after the dead band
			std::optional<RE::NiPoint3>           slackPlayerHead{};
			std::optional<RE::NiPoint3>           restNpcHead{};     // seated: where the head rests, the sway capped around it (1.0)
			std::optional<RE::NiPoint3>           restPlayerHead{};
			bool                                  seatedCapLoggedNpc{ false };
			bool                                  seatedCapLoggedPlayer{ false };
			Camera::FaceTrack                     npcFace{};         // which way each face points
			Camera::FaceTrack                     playerFace{};
			float                                 side{ 1.0f };      // side of the eyeline this conversation is staged on
			bool                                  sideChosen{ false };
			float                                 npcHeadSpeed{ 0.0f };      // smoothed, m/s
			bool                                  npcHeadBusy{ false };      // walking: steadier following
			const char*                           castShot{ nullptr };       // obstacle check: last shot checked
			int                                   castSubject{ -1 };
			bool                                  roomMeasured{ false };     // room measurement (room shots, 0.8)
			float                                 roomSide{ 0.0f };          // the side it was measured for
			std::array<float, 3>                  roomAngle{ std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::quiet_NaN() };
			std::array<float, 3>                  roomDistance{ 0.0f, 0.0f, 0.0f };
			float                                 roomRise{ 10.0f };
			RE::NiPoint3                          roomAt{};
			std::chrono::steady_clock::time_point roomTime{};
			int                                   plainCheckSubject{ -1 };   // obstacle check of the plain shot: whose turn it was done for
			float                                 plainLimit{ std::numeric_limits<float>::infinity() };
			bool                                  plainEyeLine{ false };     // plain shot blocked: shoot from the other person's eyes
			int                                   busySwitches{ 0 };
			float                                 busySeconds{ 0.0f };
			bool                                  backgroundScene{ false };  // speaker is in a background scene (no mid-conversation camera switching)
			std::uint32_t                         speakerId{ 0 };
			bool                                  lateRetryDone{ false };
			bool                                  directRequested{ false };
			bool                                  directFailed{ false };
			int                                   directStable{ 0 };
			std::chrono::steady_clock::time_point directAt{};
			int                                   directRetries{ 0 };    // 3D update requests repeated while waiting
			bool                                  directTaken{ false };  // the game took the last request (1.1.3)
			std::chrono::steady_clock::time_point directTakenAt{};
			bool                                  everRetried{ false };  // a rebuild this conversation needed asking again (1.1.3)
			std::optional<RE::NiPoint3>           smoothNpcFeet{};       // where each stands, steadied (the eyeline's bearing)
			std::optional<RE::NiPoint3>           smoothPlayerFeet{};
			std::chrono::steady_clock::time_point directLastSample{};
			std::optional<RE::NiPoint3>           directLastHead{};
			float                                 directStartHead{ 0.0f };  // head above feet when the rebuild was asked for (0.9.3)
			bool                                  directBuildingLogged{ false };  // "the game is building your body" said (1.2.0)
			bool                                  bodyReady{ true };         // safe to show the player
			float                                 startFov{ 0.0f };          // the gameplay field of view at the start (0.8.18)
			float                                 cutLens{ 0.0f };           // the lens last put on with the camera (0.9.51)
			int                                   lensSteady{ 0 };           // frames since the lens last changed (0.9.52)
			bool                                  lensScaleLogged{ false };
			bool                                  readySeen{ false };        // from first person: your body seen ready (0.9.4)
			std::uint32_t                         cutsAtReady{ 0 };          // the director's cuts by then
			std::chrono::steady_clock::time_point readySeenAt{};
			bool                                  restoreFirstPerson{ false };
			std::optional<Camera::Pose>           lastPose{};       // last shot we showed
			bool                                  npcEverTalked{ false };
			std::chrono::steady_clock::time_point lastCut{};
			std::chrono::steady_clock::time_point bodyReadyAt{};   // earliest time the player may be shown
			std::uint32_t                         lowHeadChecks{ 0 };
			std::uint32_t                         reRepairs{ 0 };
			std::optional<RE::NiPoint3>           smoothNpcHead{};
			std::optional<RE::NiPoint3>           smoothPlayerHead{};
			bool                                  startedFirstPerson{ false };
			bool                                  switchWait{ false };   // 1.2.0: switched to third person; waiting for the game's own build of your body
			bool                                  switched{ false };     // 1.2.0: this conversation runs in third person for you (the switch)
			std::chrono::steady_clock::time_point switchAt{};
			std::uint32_t                         switchStable{ 0 };
			bool                                  hidePlayer{ false };   // rebuild failed: keep the broken body out of frame
			bool                                  povNpcShot{ false };   // shoot the NPC from the player's eyes until the first cut
			std::chrono::steady_clock::time_point npcTalkStart{};
			bool                                  loggedReturnPose{ false };
			bool                                  holdingExit{ false };
			bool                                  lastDirected{ false };  // the shot on screen came from the director, not the plain shot (0.9.14)
			bool                                  closingDone{ false };   // iExitStyle 1: the closing shot decided for this hold
			bool                                  exitCut{ false };       // iExitStyle 2: cut back to your view
			std::chrono::steady_clock::time_point exitCutAt{};
			int                                   exitCutFrames{ 0 };     // ... frames since (0.9.15: staged)
			bool                                  menuSeen{ false };      // the dialogue menu has been open in this conversation (0.9.15)
			bool                                  seatedAtStart{ false }; // you were sitting on something when it started (0.9.18)
			RE::NiPoint3                          startAngle{};      // your angles (pitch, roll, yaw) when the conversation started (0.9.2)
			bool                                  startAngleKnown{ false };
			std::chrono::steady_clock::time_point holdStarted{};
		} g_state;

		// --- First-person body repair -------------------------------------------------
		// In first person the player's body is a cut-down rig; seen from outside it looks
		// broken (head at waist height, limbs detached). Before the first shot of the player
		// we cycle the game through real first person -> real third person -> back to the
		// dialogue camera, which makes it build the full third-person body, and we put first
		// person back after the conversation. Sequence and timings follow Player Camera
		// During Dialogue by rrrafau (GPL-3.0). Runs on the main thread (Watchdog).
		enum class RepairStage
		{
			kIdle,
			kAcquireFirst,
			kHoldFirst,
			kAcquireThird,
			kHoldThird,
			kRestoreDialogue,
			kSettle
		};
		struct Repair
		{
			RepairStage                           stage{ RepairStage::kIdle };
			std::chrono::steady_clock::time_point stageStart{};
			std::chrono::steady_clock::time_point nextRetry{};
			std::chrono::steady_clock::time_point deadline{};
			std::uint32_t                         settleFrames{ 0 };
			std::uint32_t                         cycle{ 0 };
			std::uint32_t                         attempts{ 0 };
			bool                                  early{ false };  // started on the conversation's first frames
			std::optional<Camera::Pose>           earlyHeld{};     // what to show during an early rebuild
			// After asking for a camera mode: where its camera root will be and what to show,
			// used until that mode's own hook has run once (or briefly timed out).
			int                                   pendingMode{ -1 };
			std::optional<Camera::Pose>           pendingRoot{};
			std::optional<Camera::Pose>           pendingShot{};
			std::chrono::steady_clock::time_point pendingSince{};
			std::chrono::steady_clock::time_point nextAttemptAt{};
			std::optional<RE::NiPoint3>           lastHead{};
			std::chrono::steady_clock::time_point lastHeadSample{};
			std::uint32_t                         stableSamples{ 0 };
		} g_repair;

		using namespace std::chrono_literals;
		constexpr auto kRepairStartDelay = 250ms;  // never sooner than this after the conversation opens
		// The direct rebuild asks for every part (1 model, 2 skin, 4 head, 8 face, 16 scale, 32
		// skeleton): 63 was best in testing, 33 left the head missing (was iBodyUpdateFlagsPlayer).
		// 1.1.3: iBodyUpdateFlags ([Advanced], hidden) for tests: Darkstar Astrodynamics (Jimmbalaya on
		// Nexus) gives its notes again at each conversation from first person. The user's test with 62
		// (no model part): the full body still built, and the notes still came back.
		std::uint32_t BodyUpdateFlags() { return static_cast<std::uint32_t>(Settings::Get().bodyUpdateFlags); }
		constexpr auto kRepairFallbackStart = 1200ms;  // start anyway if the NPC hasn't spoken by then
		constexpr auto kRepairAcquire = 150ms;         // how long a requested camera mode may take to appear
		constexpr auto kRepairBackoff = 900ms;         // wait between attempts
		constexpr std::uint32_t kRepairMaxAttempts = 4;
		constexpr auto kRepairHoldFirst = 48ms;
		constexpr auto kRepairHoldThird = 150ms;     // minimum; then until the pose is stable
		constexpr auto kRepairHoldThirdMax = 700ms;
		constexpr auto kRepairSettle = 150ms;
		// Head above feet: measured 1.62 m with the full third-person body posed, 1.52 m while
		// the body is still in its first-person form (0.3.5 log). Anything under this is not ready.
		constexpr float kStandingHeadHeight = 1.58f;
		constexpr float kSeatedRestSeconds = 3.0f;  // seated sway cap: how slowly the rest point follows the head (1.0)
		constexpr auto kRepairTimeout = 1800ms;
		constexpr std::uint32_t kRepairSettleFrames = 6;

		// SFSE runs our per-frame task on whichever thread drains its queue: sometimes the
		// main thread, sometimes a job thread (the 0.3.9 crash was on "BSJobs 9"). Changing
		// camera modes or visibility is only done on ticks that land on the main thread.
		DWORD g_mainThreadId = 0;

		bool                                  g_lastGameplayFirstPerson = false;
		// 1.0.1 (the user's new game): the game has switched off changing view, as it does in
		// first person until you've made your character (MQ101's opening in the mine). Sampled in
		// gameplay only (the dialogue menu switches it off too), held 1 s before it counts.
		std::atomic<bool>                     g_viewLocked{ false };
		std::atomic<bool>                     g_switchedForConversation{ false };  // 1.2.0: this conversation switched you to third person
		// 1.0.3 (the user's third new-game test): the game's opening, before you've made your
		// character. Your character has no body the game will build yet, so the shots showed empty
		// space where you should be (the mine, the lift, the stretcher). Set by a line from one of
		// MQ101's opening scenes (MQ101_001 to MQ101_005, the stretcher), cleared by a line from any
		// later or other scene (MQ101_005B_FaceGenComplete follows character creation) and by a
		// loading screen (a later save loaded). Until then this mod neither films people talking
		// nor takes the conversation camera.
		std::atomic<bool>                     g_beforeCharGen{ false };
		void NpcsLookAtYou(bool a_on);  // 1.1.2: NPCs' eyes on you while this mod films (defined at the end)
		void ListenFromYou(bool a_on);  // 1.1.3: you hear from your character's head while this mod films (defined at the end)
		bool                                  g_restoreFirstPersonPending = false;
		bool                                  g_filmThirdPerson = false;  // filming from first person: the game is in third person for it (0.8.8)
		// Your own conversation started while filming had put the game in third person (0.9.38:
		// the 0.9.37 test, Tuala at the MAST: a quest scene, and you came back in third person).
		std::atomic<bool>                     g_filmLeftThirdPerson{ false };
		std::chrono::steady_clock::time_point g_restoreFirstPersonDeadline{};
		std::chrono::steady_clock::time_point g_restoreFirstPersonNext{};
		std::atomic_bool                      g_pilotingShip{ false };
		std::atomic<float>                    g_shotDistance{ 0.0f };  // camera to the person in shot, this frame
		constexpr float                       kNoBlurBeyond = 8.0f;    // metres from the camera to the person in shot
		std::uint32_t                         g_repairMaskedFrames = 0;
		// The player's own third-person view, refreshed every frame they are in third person
		// outside a conversation. Used to return to it seamlessly when a conversation ends.
		std::optional<Camera::Pose> g_thirdPersonView;
		// Which way the game's third-person camera looks against your body's heading when it takes
		// over after a conversation, in radians (0.9.46): -1.14 degrees in all four exits of the
		// 0.9.45 log; measured again at each exit (another mod may set its own camera).
		std::atomic<float> g_thirdPersonAim{ -1.14f * 0.017453292f };
		std::atomic<bool>  g_thirdPersonAimPending{ false };

		// Your saved third-person view, turned round your feet to behind your body (0.9.46).
		void TurnThirdPersonViewBehindYou()
		{
			auto* you = RE::PlayerCharacter::GetSingleton();
			if (!g_thirdPersonView || !you) {
				return;
			}
			auto&       v = *g_thirdPersonView;
			const auto  feet = you->GetPosition();
			const float viewYaw = std::atan2(v.lookAt.x - v.position.x, v.lookAt.y - v.position.y);
			const float turn = std::remainder(you->GetAngle().z + g_thirdPersonAim.load(std::memory_order_relaxed) - viewYaw, 2.0f * std::numbers::pi_v<float>);
			if (!std::isfinite(turn) || std::abs(turn) <= 0.002f) {
				return;
			}
			const float c = std::cos(turn), sn = std::sin(turn);
			const auto  around = [&](RE::NiPoint3& a_p) {
				const float dx = a_p.x - feet.x, dy = a_p.y - feet.y;
				a_p.x = feet.x + dx * c + dy * sn;
				a_p.y = feet.y - dx * sn + dy * c;
			};
			around(v.position);
			around(v.lookAt);
			REX::INFO("Exit: your third-person view turned {:+.1f} degrees round you, to behind your body as the game will have it", turn * 57.29578f);
		}
		std::optional<Camera::Pose> g_firstPersonView;  // likewise for first person

		// Where the third-person camera sits relative to the first-person view (offset and
		// aim, in the first-person view's own forward/right/up axes). Learned during a body
		// rebuild and used to predict the third-person camera on the next one.
		struct RelativeView
		{
			float offset[3]{};
			float aim[3]{};
		};
		std::optional<RelativeView> g_thirdFromFirst;

		bool                                  g_viewCandidateKnown = false;
		bool                                  g_viewCandidateFirst = false;
		std::chrono::steady_clock::time_point g_viewCandidateSince{};
		// -------------------------------------------------------------------------------

		// Short pause after an NPC line ends before cutting to the player,
		// so we don't flick back and forth between consecutive NPC lines.
		constexpr auto kPlayerCutDelay = std::chrono::milliseconds(350);

		bool g_hooksSafe = false;
		// 1.0: a conversation that started with the game not (yet) in its dialogue camera: when
		// you talk to someone while this mod films people talking (its third-person view).
		std::chrono::steady_clock::time_point g_startedOutsideDialogueAt{};

		// The hook runs on engine worker threads and the watchdog on the main thread.
		// The hook never waits for this lock (it skips the frame instead), so the engine's
		// worker threads can never be held up by us.
		std::timed_mutex                      g_lock;
	std::atomic<DWORD>                    g_lockHolder{ 0 };  // main thread while it holds g_lock
	std::atomic<int>                      g_hookLockMisses{ 0 };
	void*                                 g_dialogueStateObject = nullptr;

	// The camera hooks run on engine worker threads (sometimes on the main thread). When the
	// main thread has our state locked they used to skip their frame, which left one frame
	// of a stale camera on screen at mode changes. Wait briefly instead; only give up at once
	// when this very thread holds the lock (the game called the hook from inside our own call).
	std::unique_lock<std::timed_mutex> HookLock()
	{
		if (g_lockHolder.load() == ::GetCurrentThreadId()) {
			++g_hookLockMisses;
			return std::unique_lock<std::timed_mutex>{};
		}
		std::unique_lock<std::timed_mutex> lock{ g_lock, std::chrono::milliseconds(4) };
		if (!lock.owns_lock()) {
			++g_hookLockMisses;
		}
		return lock;
	}

		std::chrono::steady_clock::time_point g_lastHookTime{};

		// Player visibility changes go through the engine's scene graph, which isn't safe to
		// touch from the dialogue camera hook's worker threads (0.2.0 froze doing that). The
		// hook only records what it wants; the main-thread watchdog applies it.
		bool g_wantRevealPlayer = false;
		bool g_tpExitPending = false;  // the third-person exit's switch frame is drawn from your view (0.9.4)
		std::atomic<float> g_waitingLens{ 0.0f };  // your own view's field of view while it's shown (0.8.18)
		bool g_wantHidePlayer = false;
		std::mt19937 g_reactionRng{ std::random_device{}() };

		Director::Clearance TestShot(const RE::NiPoint3& a_subjectHead, const RE::NiPoint3& a_camera, const RE::NiPoint3& a_nearHead, bool a_overShoulder, const RE::NiPoint3* a_lookAt = nullptr);
		void                OnOptionChosen(const std::string& a_text, bool a_persuasion);
		void                FilmFrame();
		void                FocusOnShot(float a_distance);
		void                LensNow();

		// A handheld camera's wander (0.8.15): a slow, smooth drift of where the camera stands
		// (up to 2 cm) and where it aims (up to 0.35 degrees), from a few slow sine waves at
		// unrelated speeds, so it never repeats visibly; a_strength 0-1. A few sines a frame.
		void ApplyHandheld(Camera::Pose& a_pose, float a_strength, std::chrono::steady_clock::time_point a_now)
		{
			if (a_strength <= 0.0f) {
				return;
			}
			static const auto start = a_now;
			const float       t = std::chrono::duration<float>(a_now - start).count();
			const auto        wave = [t](float a, float b, float c) {
                return 0.5f * std::sin(t * 0.83f + a) + 0.3f * std::sin(t * 1.37f + b) + 0.2f * std::sin(t * 2.11f + c);
			};
			RE::NiPoint3 f{ a_pose.lookAt.x - a_pose.position.x, a_pose.lookAt.y - a_pose.position.y, a_pose.lookAt.z - a_pose.position.z };
			const float  d = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
			if (d < 0.05f) {
				return;
			}
			f = { f.x / d, f.y / d, f.z / d };
			RE::NiPoint3 r{ f.y, -f.x, 0.0f };
			const float  rl = std::sqrt(r.x * r.x + r.y * r.y);
			if (rl < 1e-3f) {
				return;
			}
			r = { r.x / rl, r.y / rl, 0.0f };
			const RE::NiPoint3 u{ r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x };
			const float        move = 0.02f * a_strength;
			const float        aim = std::tan(0.35f * a_strength * 0.017453292f) * d;
			const float        px = wave(0.0f, 1.3f, 2.9f) * move, pz = wave(4.1f, 0.7f, 5.3f) * move;
			const float        ax = wave(2.2f, 3.7f, 0.4f) * aim, az = wave(5.8f, 2.6f, 1.9f) * aim;
			a_pose.position = { a_pose.position.x + r.x * px + u.x * pz, a_pose.position.y + r.y * px + u.y * pz, a_pose.position.z + r.z * px + u.z * pz };
			a_pose.lookAt = { a_pose.lookAt.x + r.x * ax + u.x * az, a_pose.lookAt.y + r.y * ax + u.y * az, a_pose.lookAt.z + r.z * ax + u.z * az };
		}
		std::atomic<float>  g_filmLens{ 50.0f };  // the lens of the shot filming people talking (0.8.15)

		// Filming people talking (0.8.15): each shot on Standard's lens for it (CCC's numbers).
		float FilmLens(Shots::ShotType a_type, bool a_group)
		{
			if (a_group) {
				return 72.0f;
			}
			switch (a_type) {
			case Shots::ShotType::kCloseUp: return 50.0f;
			case Shots::ShotType::kOverPlayerShoulder: return 55.0f;
			case Shots::ShotType::kThreeQuarterNpc: return 58.0f;
			case Shots::ShotType::kMediumNpc: return 62.0f;
			case Shots::ShotType::kTwoShot: return 72.0f;
			default: return 50.0f;
			}
		}
		bool                FilmingActive();
		std::atomic<bool>   g_playerFaceShown{ false };  // your face answers the NPC's current line (set on the main thread)
		std::atomic<int>    g_lineSerial{ 0 };          // counts their lines, parts included (0.8.3)
		std::atomic<bool>   g_remeasureRoom{ false };    // the preset key changed the preset: measure the room again (0.8.3)
		std::atomic<bool>   g_reactionStarted{ false };  // a reaction shot began (worker -> main: give a blank face a look)
		std::atomic<std::int64_t> g_faceLineAt{ 0 };    // when the main thread last set your face for a line (steady_clock ticks)
		void                QueueHudMessage(std::string a_text);
		void                ShowHudMessage(const std::string& a_text);

		// Bystanders (0.7.5): people standing still near the conversation, other than the two
		// of you. Gathered on the main thread a few times a second; the camera's shot test
		// (worker threads) reads the list.
		struct Bystander
		{
			RE::NiPoint3 feet{};
			RE::NiPoint3 head{};
		};
		std::mutex             g_bystanderLock;
		std::vector<Bystander> g_bystanders;
		float g_standingHeadHeight = 1.62f;  // the player's head above their feet with the full body; refined as observed
		bool g_needVisibilityRestore = false;
		bool g_restoreVisible = true;  // with g_needVisibilityRestore: leave the player shown
		int  g_exitSkipped = 0;      // the exit's first-person updates held back so far (0.9.8, iExitMode 5)
		float g_lastBuiltHead = 0.0f;  // your head above your feet when your full body was last built (0.9.9)
		std::chrono::steady_clock::time_point g_lastBuiltAt{};  // and when it was last known built
		// 1.1.3 (the user's 1.1.2 test in Akila: your head missing after a conversation started from
		// first person, until a reload; MemoryKill on Nexus: your body hidden but for the clothes).
		// After a conversation this mod filmed from first person, for a while: back in third person,
		// your character's root or head node left hidden is shown again, and the log says what of
		// your 3D is shown. If that conversation's rebuild needed asking again, one clean rebuild in
		// the game's own view once you're back in gameplay (as a reload does).
		std::chrono::steady_clock::time_point g_afterFirstPersonUntil{};
		bool                                  g_afterFirstPersonLogged = false;
		bool                                  g_cleanRebuildPending = false;
		std::chrono::steady_clock::time_point g_cleanRebuildAt{};
		// The conversation lens (see LensFor): kept on by the main thread while a conversation is
		// filmed; turned off at once by End() too (0.9.9).
		std::atomic<bool>  g_lensActive{ false };
		std::atomic<float> g_lensWanted{ 0.0f };
		std::atomic<int>   g_lensCalls{ 0 };
		// 0.9.13: the lens the game last set outside conversations, first person [0] and third
		// person [1], and the camera it set it on, to put it back ourselves at an exit.
		std::atomic<float> g_gameplayLens[2]{ 0.0f, 0.0f };
		std::atomic<void*> g_lensCamera{ nullptr };
		std::atomic<int>   g_exitLensFrames{ 0 };  // lens updates after an exit still to keep on your gameplay lens
		float              g_lensScale = 0.0f;  // the game's frustum for a lens against the plain maths (0.9.52)
		std::atomic<bool>  g_cutOwnsLens{ false };  // exit style 2's cut sets the lens itself, with the camera (0.9.16)
		float              g_lastStartFov[2]{ 0.0f, 0.0f };  // the gameplay lens at the last conversation start seen, first/third person
		std::atomic<float> g_exitLensValue{ 0.0f };  // the lens kept on through this exit
		std::atomic<std::int64_t> g_exitLensUntil{ 0 };  // and never past this (steady clock), a quarter of a second
		void  PutGameplayLensBack(bool a_firstPerson);
		void  SetGameLens(float a_degrees);
		float ExitLens(float a_fov, bool a_main);
		// Where the game's dialogue camera sits, as measured on earlier conversations (start
		// at the 0.9.5 test values, then learned from each start).
		float g_learnedDistance = 2.02f;  // from the NPC's head, towards your feet
		float g_learnedUp = 0.07f;        // above the NPC's head
		// Where the dialogue camera looks compared with straight at the NPC's head (radians).
		// 0.9.5: the 0.9.4 clips showed the first frame tilted and shifted; the game's
		// dialogue camera looks 2.75 degrees below the line to the head, not at it.
		float g_learnedPitch = -0.048f;  // 0.9.5 test: -2.7 to -2.8 degrees in all ten starts
		float g_learnedYaw = 0.0f;

		// A point 5 m along the predicted dialogue camera's aim: towards the NPC's head, turned
		// by the learned pitch and yaw.
		RE::NiPoint3 PredictedAim(const RE::NiPoint3& a_from, const RE::NiPoint3& a_head)
		{
			const float dx = a_head.x - a_from.x, dy = a_head.y - a_from.y, dz = a_head.z - a_from.z;
			const float h = std::sqrt(dx * dx + dy * dy);
			if (h < 1e-3f) {
				return a_head;
			}
			const float yaw = std::atan2(dy, dx) + g_learnedYaw;
			const float pitch = std::atan2(dz, h) + g_learnedPitch;
			const float c = std::cos(pitch);
			return { a_from.x + 5.0f * c * std::cos(yaw), a_from.y + 5.0f * c * std::sin(yaw), a_from.z + 5.0f * std::sin(pitch) };
		}

		// Diagnostic for the frames right after we ask for the dialogue camera back: where the
	// game's camera really is, against where we assumed it would be.

	RE::TESObjectREFR* Speaker()
		{
			auto* topics = RE::MenuTopicManager::GetSingleton();
			if (!topics) {
				return nullptr;
			}
			auto speaker = topics->speaker.get();
			return speaker ? speaker.get() : nullptr;
		}

		void LogFailure(std::string_view a_what)
		{
			if (Settings::Get().debugLog && g_state.failuresLogged < 20) {
				++g_state.failuresLogged;
				REX::WARN("frame {}: {}", g_state.framesThisConversation, a_what);
			}
		}

		// ---- Data collection for the test builds -------------------------------------------
		int  g_conversationNumber = 0;
		bool g_menusLogged = false;

		bool SafeWrite(void* a_to, const void* a_from, std::size_t a_bytes)
		{
			__try {
				std::memcpy(a_to, a_from, a_bytes);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		std::size_t SafeCopy(void* a_to, const void* a_from, std::size_t a_bytes)
		{
			__try {
				std::memcpy(a_to, a_from, a_bytes);
				return a_bytes;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		// Raw contents of a game object, 16 values per line, to compare between situations
		// (standing or seated speaker, first or third person) and find what differs.
		// Main thread only. Game settings listed in the INI's [GameSettings] section, applied
		// (and put back when removed from the INI) so their effect on the camera can be tried
		// without restarting the game.
		struct SavedGameSetting
		{
			RE::Setting* setting;
			double       original;
		};
		std::vector<std::pair<std::string, SavedGameSetting>> g_savedGameSettings;

		RE::Setting* FindAnySetting(const std::string& a_key)
		{
			for (auto* collection : { static_cast<RE::INISettingCollection*>(RE::INISettingCollection::GetSingleton()),
					 static_cast<RE::INISettingCollection*>(RE::INIPrefSettingCollection::GetSingleton()) }) {
				if (!collection) {
					continue;
				}
				for (const auto& setting : collection->settings) {
					if (setting && setting->GetKey() == a_key) {
						return setting;
					}
				}
			}
			if (a_key.find(':') == std::string::npos) {
				if (auto* games = RE::GameSettingCollection::GetSingleton()) {
					return games->GetSetting(a_key.c_str());
				}
			}
			return nullptr;
		}

		std::optional<double> ReadSettingValue(RE::Setting* a_setting)
		{
			switch (a_setting->GetType()) {
			case RE::Setting::Type::kFloat:
				return a_setting->GetFloat();
			case RE::Setting::Type::kInt:
				return a_setting->GetInt();
			case RE::Setting::Type::kUInt:
				return a_setting->GetUInt();
			case RE::Setting::Type::kBool:
				return a_setting->GetBool() ? 1.0 : 0.0;
			default:
				return std::nullopt;
			}
		}

		void WriteSettingValue(RE::Setting* a_setting, double a_value)
		{
			switch (a_setting->GetType()) {
			case RE::Setting::Type::kFloat:
				a_setting->SetFloat(static_cast<float>(a_value));
				break;
			case RE::Setting::Type::kInt:
				a_setting->SetInt(static_cast<std::int32_t>(a_value));
				break;
			case RE::Setting::Type::kUInt:
				a_setting->SetUInt(static_cast<std::uint32_t>(a_value));
				break;
			case RE::Setting::Type::kBool:
				a_setting->SetBool(a_value != 0.0);
				break;
			default:
				break;
			}
		}

		void ApplyGameSettings()
		{
			const auto& wanted = Settings::Get().gameSettings;
			// Put back settings no longer listed.
			std::erase_if(g_savedGameSettings, [&](auto& a_saved) {
				const bool listed = std::ranges::any_of(wanted, [&](const auto& a_w) { return a_w.first == a_saved.first; });
				if (!listed) {
					WriteSettingValue(a_saved.second.setting, a_saved.second.original);
					REX::INFO("Game setting {} put back to {}", a_saved.first, a_saved.second.original);
				}
				return !listed;
			});
			for (const auto& [key, text] : wanted) {
				double value = 0.0;
				try {
					value = std::stod(text);
				} catch (...) {
					static std::vector<std::string> warned;
					if (std::ranges::find(warned, key) == warned.end()) {
						warned.push_back(key);
						REX::WARN("Game setting {}: value '{}' is not a number", key, text);
					}
					continue;
				}
				auto it = std::ranges::find_if(g_savedGameSettings, [&](const auto& a_s) { return a_s.first == key; });
				RE::Setting* setting = it != g_savedGameSettings.end() ? it->second.setting : FindAnySetting(key);
				if (!setting) {
					static std::vector<std::string> warned;
					if (std::ranges::find(warned, key) == warned.end()) {
						warned.push_back(key);
						REX::WARN("Game setting {} not found (check the name and the :Section part)", key);
					}
					continue;
				}
				const auto current = ReadSettingValue(setting);
				if (!current) {
					continue;
				}
				if (it == g_savedGameSettings.end()) {
					g_savedGameSettings.emplace_back(key, SavedGameSetting{ setting, *current });
				}
				if (*current != value) {
					WriteSettingValue(setting, value);
					REX::INFO("Game setting {}: {} -> {}", key, *current, value);
				}
			}
		}

		// 1.2.0 (the user: people fading in on many shots, Masako a couple of times, a merchant
		// across his counter on most): the game fades out an actor its camera comes near, and fades
		// them back in over fActorAlphaFadeSeconds (1 s), in a dither. Read from the executable
		// (Address Library 73306 +0x339 and +0x754): an actor counts as near when the camera is
		// within fActorFadeOutLimit:Camera (0.429) plus its bound's radius (capped at
		// fActorFadeOutBoundMax:Camera, 1.429) of it. The camera the game measures from is its own
		// conversation camera, which this mod doesn't draw from: often close to the person talking
		// (the merchant), so they faded on shots from elsewhere. While this mod films, the limit
		// is minus the cap (see below), then put back. Not when the INI's [GameSettings] lists them.
		// bNoActorFade ([Advanced], hidden).
		void KeepActorsOpaque(bool a_on)
		{
			static bool                                       on = false;
			static std::vector<std::pair<RE::Setting*, double>> saved;
			a_on = a_on && Settings::Get().noActorFade;
			if (a_on == on) {
				return;
			}
			if (a_on) {
				static std::array<RE::Setting*, 2> found{};
				static bool                        looked = false;
				constexpr std::array<const char*, 2> kKeys{ "fActorFadeOutLimit:Camera", "fActorFadeOutBoundMax:Camera" };
				// Only the limit is changed, to minus the bound cap: the near distance becomes the
				// bound's radius less 1.429, so no one fades unless the camera is inside them. The
				// first 1.2.0 test build set both to 0 and the bound cap is read elsewhere too
				// (73303: which point of an actor the camera aims at); with it at 0, your character
				// showed see-through in close shots of you (the merchant, Ken Bright).
				if (!looked) {
					looked = true;
					for (std::size_t i = 0; i < kKeys.size(); ++i) {
						found[i] = FindAnySetting(kKeys[i]);
					}
					REX::INFO("Actor fade near the game's camera: {} (off while this mod films)", found[0] && found[1] ? "found" : "settings not found; left as the game has it");
				}
				const auto& listed = Settings::Get().gameSettings;
				for (std::size_t i = 0; i < kKeys.size(); ++i) {
					if (!found[i] || std::ranges::any_of(listed, [&](const auto& a_w) { return a_w.first == kKeys[i]; })) {
						continue;
					}
					if (i != 0) {
						continue;  // the bound cap stays as the game has it
					}
					const auto value = ReadSettingValue(found[0]);
					const auto cap = found[1] ? ReadSettingValue(found[1]) : std::nullopt;
					if (value && cap) {
						saved.emplace_back(found[0], *value);
						WriteSettingValue(found[0], -*cap);
					}
				}
			} else {
				for (const auto& [setting, value] : saved) {
					WriteSettingValue(setting, value);
				}
				saved.clear();
			}
			on = a_on;
			if (Settings::Get().debugLog) {
				REX::INFO("Actor fade near the game's camera: {}", on ? "off (this mod films the conversation)" : "as the game has it");
			}
		}

		// 1.2.0 (the user: in the quest conversation with Masako, Veena and another, your character
		// kept looking, and turning, at whoever spoke last while the next one talked, until your
		// options came up): your head's target in a conversation is the game's to set (its look
		// priority 3, which it clears as the conversation ends: 102808 calls 102225 with 3). While
		// this mod films, it's set to whoever is speaking, a few times a second. The game's own head
		// tracking, found from the Papyrus natives SetLookAt (116764, which calls 102223 with
		// process, actor, target, priority 4) and ClearLookAt (116677, 102225). bYouLookAtSpeaker
		// ([Director], hidden).
		void LookAtSpeaker(bool a_on)
		{
			static RE::TESObjectREFR*                    last = nullptr;
			static std::chrono::steady_clock::time_point lastAt{};
			if (!a_on || !Settings::Get().youLookAtSpeaker) {
				last = nullptr;
				return;
			}
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* speaker = Speaker();
			if (!player || !speaker || speaker == player || !speaker->IsActor() || !player->currentProcess) {
				return;
			}
			const auto now = std::chrono::steady_clock::now();
			if (speaker == last && now - lastAt < 250ms) {
				return;
			}
			using SetHeadtrack_t = void (*)(void*, RE::Actor*, RE::TESObjectREFR*, std::int32_t);
			static REL::Relocation<SetHeadtrack_t> setHeadtrack{ REL::ID(102223) };
			setHeadtrack(player->currentProcess, player, speaker, 3);
			if (speaker != last && Settings::Get().debugLog) {
				REX::INFO("You look at {} (speaking)", speaker->GetDisplayFullName() ? speaker->GetDisplayFullName() : "the speaker");
			}
			last = speaker;
			lastAt = now;
		}

		// Main thread only. Which of the game's menus are open during a conversation (for
		// the letterbox bars and subtitle placement to come).
		void LogOpenMenus()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return;
			}
			std::string text;
			std::size_t total = 0;
			for (const auto& entry : ui->menuMap) {
				++total;
				if (ui->IsMenuOpen(entry.key)) {
					text += ' ';
					text += entry.key.c_str();
				}
			}
			REX::INFO("Open menus ({} registered):{}", total, text);
		}

		// The camera's current horizontal field of view (degrees), inside the player camera
		// object (found in the 0.3.28 dumps).
		constexpr std::size_t kPlayerCameraFovOffset = 0x280;

		// Someone sitting on something (a chair, a bar stool): their process's occupied furniture.
		bool OnFurniture(RE::Actor* a_actor)
		{
			if (!a_actor || !a_actor->currentProcess || !a_actor->currentProcess->middleHigh) {
				return false;
			}
			return static_cast<bool>(a_actor->currentProcess->middleHigh->occupiedFurniture.get());
		}

		bool PlayerOnFurniture()
		{
			return OnFurniture(RE::PlayerCharacter::GetSingleton());
		}

		void Begin()
		{
			g_exitLensFrames.store(0, std::memory_order_relaxed);
			g_cutOwnsLens.store(false, std::memory_order_relaxed);
			g_shotDistance.store(0.0f, std::memory_order_relaxed);  // no blur until the first shot's focus is due (0.9.51)
			g_state = State{};
			g_state.active = true;
			g_state.lastFrame = std::chrono::steady_clock::now();
			g_state.started = g_state.lastFrame;
			g_state.startedFirstPerson = g_lastGameplayFirstPerson;
			g_state.seatedAtStart = PlayerOnFurniture();
			if (auto* player = RE::PlayerCharacter::GetSingleton()) {
				g_state.startAngle = player->GetAngle();
				g_state.startAngleKnown = true;
			}
			// From first person, the conversation opens straight on the preset's first shot of
			// them, as from third person, but one with no one else in the picture (a close-up, a
			// three-quarter...), so your body is built off screen (0.9.2). 0.8.14 opened over your
			// shoulder, with you popping in a tenth of a second later; 0.8.15-0.9.0 held your own
			// view meanwhile (a zoom, frames from inside your head, a frame of the game's camera);
			// 0.9.1 opened on a shot from your eyes, which looked like the game's own camera. The
			// shot from your eyes is left to the older body method, the camera cycle.
			g_state.povNpcShot = false;  // set if the camera-cycle fallback runs (the direct refresh first)
			// 1.2.0: switched to third person for the conversation, the game has built your body.
			const bool switched = g_switchedForConversation.load(std::memory_order_acquire);
			g_state.needsBodyRepair = Settings::Get().fixFirstPersonBody && g_lastGameplayFirstPerson && !switched;
			// The game builds your body as the view switches, but maybe not on the first frame:
			// as with the rebuild, you're out of frame (the opening single) until it's done, and
			// shown from the first cut after (StepSwitchWait).
			g_state.switchWait = switched && g_lastGameplayFirstPerson;
			g_state.switched = g_state.switchWait;
			g_state.switchAt = std::chrono::steady_clock::now();
			g_state.switchStable = 0;
			// 1.2.0 (the user: you popping in, and "safer to use the safe opening shots; setups may
			// take longer"): as with the rebuild, the opening shot is a single of them that leaves
			// you out of the picture (LeavesYouOut), you're kept out until the game's body is there
			// (StepSwitchWait: about a tenth of a second in every test so far, 2 s at most), and
			// shown from the first cut after: never popping in, and never missing from a shot.
			g_state.bodyReady = !g_state.needsBodyRepair && !g_state.switchWait;
			g_repair = Repair{};
			g_exitSkipped = 0;
			++g_conversationNumber;
			g_menusLogged = false;
			REX::INFO("Conversation {} started (from {} person{})", g_conversationNumber, g_lastGameplayFirstPerson ? "first" : "third",
				switched && g_lastGameplayFirstPerson ? "; in third person for it, no body rebuild" : "");
			if (Settings::Get().director) {
				Director::SetObstacleTest(&TestShot);
				Hud::SetChoiceListener(&OnOptionChosen);
				Director::Reset();
			}
		}

		void End()
		{
			g_cutOwnsLens.store(false, std::memory_order_relaxed);  // the game's lens update back on the camera (0.9.16)
			if (g_state.active) {
				if (Settings::Get().debugLog) {
					REX::INFO("Steadier following (speaker's head above {:.2f} m/s): switched on {} times, {:.1f} s in all", Settings::Get().busyHeadSpeed, g_state.busySwitches,
						g_state.busySeconds);
				}
				REX::INFO("Conversation ended after {} camera frames", g_state.framesThisConversation);
				if (g_state.startedFirstPerson && g_state.bodyReady) {
					g_lastBuiltAt = std::chrono::steady_clock::now();  // the body was still built when it ended (0.9.9)
				}
				// 0.9.9: the conversation lens goes off now, not on the main thread's next tick: the
				// 0.9.8 clips showed the first first-person frame after an exit drawn through it
				// (your view, zoomed in) when the game's first update came before that tick.
				// (Filming people talking turns it back on from the main thread if it's running.)
				g_lensActive.store(false, std::memory_order_relaxed);
				// Third person (0.9.4): the frame on which the game switches back to its third-person
				// camera is drawn from where its dialogue camera stands (one frame of the game's own
				// conversation shot in the 0.9.3 clips). Draw your third-person view on that frame
				// instead; the render camera goes back to the game just before the third-person
				// camera's own first update.
				bool tpExit = false;
				// 0.9.68: none of this for a conversation the game's own camera filmed (a quest scene,
				// bGameCameraInScenes): its exit is the game's. Walking away from Ularu Chen's scene
				// (the 0.9.67 test) ended it with the game's conversation camera still on for 0.8 s,
				// and your view drawn for a frame and the gameplay lens forced on that camera: the
				// scene's shot widened, out of focus, at an odd angle, before the game's own exit.
				const bool ourExit = !g_state.handedBack;
				if (ourExit && !g_state.startedFirstPerson && !g_state.restoreFirstPerson && g_thirdPersonView && !g_state.seatedAtStart) {
					// From third person the cut to your view is this frame (0.9.48), turned to behind
					// your body here (with style 1, too, after its closing shot).
					if (g_state.exitCutFrames == 0) {
						TurnThirdPersonViewBehindYou();
						REX::INFO("Exit: from third person, the last shot held to the game's hand-back; your view cut to on its frame");
					}
					if (auto* camera = RE::PlayerCamera::GetSingleton(); camera && Camera::ShowGameplayView(camera->cameraRoot.get(), *g_thirdPersonView)) {
						tpExit = true;
						g_tpExitPending = true;
						PutGameplayLensBack(false);
						REX::INFO("Exit: your third-person view drawn on the switch frame");
						g_thirdPersonAimPending.store(true, std::memory_order_relaxed);
					}
				}
				// First person, iExitMode 5 (0.9.10): the game's first first-person update was held
				// back this frame with your view drawn, and the game's dialogue camera update ends the
				// conversation on that same frame. Putting the render camera back here drew the
				// game's dialogue camera on it (0.9.9 clips: one frame from your eyes through the
				// conversation lens, which looked like your view zoomed in). Keep your view drawn
				// until the first-person camera's own next update instead, as the third-person exit
				// does.
				if (ourExit && !tpExit && g_state.startedFirstPerson && g_exitSkipped > 0 && g_firstPersonView) {
					if (auto* camera = RE::PlayerCamera::GetSingleton(); camera && Camera::ShowGameplayView(camera->cameraRoot.get(), *g_firstPersonView)) {
						tpExit = true;
						g_tpExitPending = true;
						PutGameplayLensBack(true);
						REX::INFO("Exit: your first-person view kept drawn until the first-person camera's next update");
					}
				}
				if (ourExit && !tpExit && !g_state.startedFirstPerson && g_state.seatedAtStart) {
					PutGameplayLensBack(false);
					REX::INFO("Exit: seated in third person; the game's seated camera takes over (0.9.18)");
				}
				if (!tpExit) {
					Camera::RestoreRender();
				}
				if (g_wantRevealPlayer || g_wantHidePlayer) {
					g_needVisibilityRestore = true;
				}
				g_restoreVisible = !g_state.startedFirstPerson;
				if (ourExit && g_state.startedFirstPerson) {
					g_afterFirstPersonUntil = std::chrono::steady_clock::now() + 120s;
					g_afterFirstPersonLogged = false;
					if (g_state.everRetried) {
						g_cleanRebuildPending = true;
						g_cleanRebuildAt = std::chrono::steady_clock::now() + 1500ms;
						REX::INFO("Body: this conversation's rebuild needed asking again; one clean rebuild once you're back in the game's own view");
					}
				}
				if (g_state.restoreFirstPerson || g_filmLeftThirdPerson.exchange(false)) {
					g_restoreFirstPersonPending = true;
					g_restoreFirstPersonDeadline = std::chrono::steady_clock::now() + 1500ms;
					g_restoreFirstPersonNext = {};
				}
			}
			g_repair = Repair{};
			g_wantRevealPlayer = false;
			g_wantHidePlayer = false;
			g_waitingLens.store(0.0f, std::memory_order_relaxed);
			g_state = State{};
		}

		// 0.9.67 (quest scenes, the user: shots that cycle too fast, some too short): how long the
		// shot on screen has been up (since the last cut of either kind: to the other person, or
		// the director's own), and the least it stays up before a cut that nothing forces: the
		// preset's shortest hold, paced, so each preset keeps its rhythm.
		// a_reaim: the shot on them turning to a new speaker counts too (0.9.69: not for a
		// reaction, which takes that turn's place).
		float OnScreenSeconds(std::chrono::steady_clock::time_point a_now, bool a_reaim)
		{
			float on = std::chrono::duration<float>(a_now - g_state.lastCut).count();
			if (Settings::Get().director && !g_state.plainShots) {
				on = (std::min)(on, Director::SinceCut(a_now));
			}
			if (a_reaim) {
				on = (std::min)(on, std::chrono::duration<float>(a_now - g_state.reaimAt).count());
			}
			return on;
		}

		float LeastHold()
		{
			return Settings::Get().director ? Director::ShortestHold() : 0.0f;
		}

		Subject ChooseSubject(RE::TESObjectREFR* a_speaker, std::chrono::steady_clock::time_point a_now)
		{
			const auto& s = Settings::Get();
			switch (s.shotMode) {
			case ShotMode::kOverPlayerShoulder:
				return Subject::kNpc;
			case ShotMode::kOverNpcShoulder:
				return Subject::kPlayer;
			default:
				break;
			}

			// Shot/reverse-shot: the NPC holds the camera while talking; once they've been
			// quiet briefly it's the player's turn, so cut to the player.
			const bool talking = a_speaker->IsTalking();
			// Your tagged choice (0.9.23): a close-up of you as you pick, over the start of their
			// answer, for fChoiceCloseUpSecondsPlayer; then their shot (or the persuasion beat).
			if (g_state.choiceCloseUp && g_state.choiceInsertUntil != std::chrono::steady_clock::time_point{}) {
				if (a_now < g_state.choiceInsertUntil) {
					g_state.reactionShownLine = true;  // (their line was seen on you)
					return Subject::kPlayer;
				}
				g_state.choiceCloseUp = false;
				g_state.choiceInsertUntil = {};
			}
			// The choice is noticed a moment after their answer starts (0.22 s in the 2026-11-18
			// log): on your turn, stay on you for the first 0.3 s of it, so the close-up follows
			// on with no flash of them in between.
			if (talking && g_state.yourTurn && Director::ChoiceCloseUps() && a_now - g_state.lineStart < 300ms) {
				return Subject::kPlayer;
			}
			if (talking) {
				g_state.yourTurn = false;
			}
			// 0.9.71: another NPC takes the line while you're on screen: stay on you until their line
			// is decided (half a second at most), then one cut: to them, their emotion close-up, or a
			// reaction of you. Cut to them at once, the shot of them came first and their close-up a
			// frame or three later (the 0.9.69 clip, Benjamin Bayu after Yannick Legrande).
			if (g_state.subject == Subject::kPlayer && !g_state.choiceCloseUp && g_state.speakerChangedAt != std::chrono::steady_clock::time_point{} &&
				a_now - g_state.speakerChangedAt < 500ms && (g_state.lineStart < g_state.speakerChangedAt || g_state.reactionPending)) {
				return Subject::kPlayer;
			}
			// 0.9.67: no reaction until the shot on them has been up the preset's shortest hold (the
			// log: one 1.6 s after a cut). 0.9.69: not waited for but left to a later line, as one the
			// chance roll said no to. Waiting cut into the line late: the 0.9.68 test had reactions of
			// 0.4 s and 1.0 s, cut to just before the line ended, in scenes with three people.
			if (talking && g_state.reactionActive && a_now >= g_state.reactionFrom && g_state.reactionOnAt == std::chrono::steady_clock::time_point{} &&
				g_state.subject == Subject::kNpc && OnScreenSeconds(a_now, false) < LeastHold()) {
				g_state.reactionActive = false;
				g_state.reactionCloseUp = false;
				g_state.reactionOwed = true;
				if (s.debugLog) {
					REX::INFO("Reaction: left to a later line (the shot on them has been up {:.1f} s, under the {:.1f} s shortest hold)", OnScreenSeconds(a_now, false), LeastHold());
				}
			}
			if (talking && g_state.reactionActive && a_now >= g_state.reactionFrom) {
				// A reaction shot: you, listening, for reactionHold seconds from the cut to you.
				if (g_state.reactionOnAt == std::chrono::steady_clock::time_point{}) {
					g_state.reactionOnAt = a_now;
				}
				g_state.reactionShownLine = true;
				const float on = std::chrono::duration<float>(a_now - g_state.reactionOnAt).count();
				if (g_state.reactionHold < 0.0f || on < g_state.reactionHold) {
					return Subject::kPlayer;
				}
				g_state.reactionActive = false;  // the reaction's done: back to the speaker
				g_state.reactionCloseUp = false;
			}
			if (talking) {
				g_state.npcWasTalking = true;
				if (!g_state.npcEverTalked) {
					g_state.npcEverTalked = true;
					g_state.npcTalkStart = a_now;
				}
				return Subject::kNpc;
			}
			// Opening: the NPC usually speaks first but their line starts a moment after the
			// conversation does. Stay on them instead of flicking to the player and back.
			if (!g_state.npcEverTalked && a_now - g_state.started < 1200ms) {
				return Subject::kNpc;
			}
			if (g_state.npcWasTalking) {
				g_state.npcWasTalking = false;
				g_state.npcQuietSince = a_now;
			}
			// 1.1.3 (InterGalacThicc and NeoKingArthur on Nexus): bStayOnNpcWhileChoosing keeps the
			// camera on them while your options are up, as the game's own camera does; your turn is a
			// shot of you only once you speak your line (a player voice mod). Close-ups and reactions
			// of you are as before.
			if (s.stayOnNpcWhileChoosing) {
				auto* player = RE::PlayerCharacter::GetSingleton();
				if (!player || !player->IsTalking()) {
					return Subject::kNpc;
				}
			}
			// 0.9.67: and not before the shot on them has been up the preset's shortest hold. Your
			// turn (picking an option) can wait a moment; the 0.9.60 log had their close-up for
			// 0.8 s, cut in as the line ended and straight back to you for the options.
			if (g_state.subject == Subject::kNpc && (a_now - g_state.npcQuietSince < kPlayerCutDelay || OnScreenSeconds(a_now, true) < LeastHold())) {
				return Subject::kNpc;
			}
			if (g_state.subject == Subject::kNone) {
				return Subject::kNpc;
			}
			g_state.monoSeconds = 0.0f;  // your turn: the camera is on you (0.8.5)
			g_state.reactionOwed = false;  // 0.8.6 test: one owed from before your turn cut to you 0.6 s into their reply
			g_state.replyBeat = false;   // their answer to a persuasion is over
			g_state.yourTurn = true;
			return Subject::kPlayer;
		}

		// Which camera state the game is in, as an index into CameraState, or -1 if unknown.
		int CurrentCameraStateIndex(RE::PlayerCamera* a_camera)
		{
			for (std::uint32_t i = 0; i < RE::CameraState::kTotal; ++i) {
				if (a_camera->QCameraEquals(static_cast<RE::CameraState>(i))) {
					return static_cast<int>(i);
				}
			}
			return -1;
		}

		// Logs why a frame was skipped, but only when the reason changes, so the log
		// shows each transition once instead of every frame.
		std::string g_lastSkipReason;
		void Skip(std::string a_reason)
		{
			if (a_reason != g_lastSkipReason) {
				REX::INFO("Skipping camera frames: {}", a_reason);
				g_lastSkipReason = std::move(a_reason);
			}
			End();
		}

		std::uint64_t g_hookCalls = 0;

		bool ReadFormInfo(std::uintptr_t a_ptr, std::uint32_t& a_type, std::uint32_t& a_id, const char*& a_editorId);

		// 1.0.3: a scene heard or joined tells whether you're still in the game's opening (see
		// g_beforeCharGen). The opening's scenes are MQ101_001 to MQ101_005 (the 1.0.2 log:
		// 001_MiningScene, 001b_MiningWalkScene, 002_LinSupervisorScene, 004_WallDownScene,
		// 004b_WaitingAtTunnelScene, 005_FaceGenScene); 005B_FaceGenComplete and on come after.
		void NoteCharGenScene(const void* a_scene)
		{
			if (!a_scene) {
				return;
			}
			std::uint32_t type = 0, id = 0;
			const char*   editorId = nullptr;
			if (!ReadFormInfo(reinterpret_cast<std::uintptr_t>(a_scene), type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kSCEN)) || !editorId) {
				return;
			}
			const std::string_view name{ editorId };
			bool before = false;
			if (name.size() >= 10 && name.starts_with("MQ101_00") && name[8] >= '1' && name[8] <= '5') {
				const char next = name[9];
				before = !(name[8] == '5' && (next == 'B' || next == 'b'));
			}
			if (g_beforeCharGen.exchange(before, std::memory_order_relaxed) != before) {
				REX::INFO("Opening: {} (scene '{}'){}", before ? "before character creation" : "past it", name,
					before ? "; this mod neither films people talking nor takes conversations until you've made your character" : "; this mod's camera is back on");
			}
		}

		std::string LineEmotion(RE::Actor* a_speaker);
		std::uintptr_t LineInfo(RE::Actor* a_speaker);

		// Is this expression tag one of the INI's close-up emotions (case doesn't matter)?
		// Which emotion close-up tier a line's expression is in (0.8.6): 0 none, 1 mild, 2 medium,
		// 3 strong; with the chance for it.
		int CloseUpTier(std::string_view a_emotion, int* a_chance = nullptr, bool a_player = false)
		{
			if (a_emotion.empty() || a_emotion == "none") {
				return 0;
			}
			auto lower = [](std::string_view a_text) {
				std::string out;
				for (const char c : a_text) {
					if (c != ' ') {
						out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
					}
				}
				return out;
			};
			const auto wanted = lower(a_emotion);
			const auto inList = [&](const std::string& a_list) {
				const std::string list = lower(a_list);
				std::size_t       start = 0;
				while (start <= list.size()) {
					const auto end = list.find(',', start);
					if (list.substr(start, end == std::string::npos ? std::string::npos : end - start) == wanted) {
						return true;
					}
					if (end == std::string::npos) {
						break;
					}
					start = end + 1;
				}
				return false;
			};
			const auto& s = Settings::Get();
			const std::array<std::pair<const std::string*, int>, 3> tiers{
				std::pair{ &s.closeUpEmotionsStrong, a_player ? s.closeUpChanceStrongPlayer : s.closeUpChanceStrong },
				std::pair{ &s.closeUpEmotionsMedium, a_player ? s.closeUpChanceMediumPlayer : s.closeUpChanceMedium },
				std::pair{ &s.closeUpEmotionsMild, a_player ? s.closeUpChanceMildPlayer : s.closeUpChanceMild } };
			for (int i = 0; i < 3; ++i) {
				if (inList(*tiers[i].first)) {
					if (a_chance) {
						*a_chance = tiers[i].second;
					}
					return 3 - i;
				}
			}
			return 0;
		}

		RE::BGSScene* CurrentSceneUnsafe(RE::TESObjectREFR* a_ref)
		{
			__try {
				return a_ref->GetCurrentScene();
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		// The class name the compiler recorded for an object with a vtable (its run-time type
		// information: the vtable's entry before the first points at a record that names the
		// class), e.g. "BGSSceneActionCamera". Read under guards and with no address IDs, so an
		// unexpected object only gives an empty name. 0.9.20.
		std::string ClassName(std::uintptr_t a_object)
		{
			if (a_object < 0x10000 || a_object > 0x7FFFFFFFFFFF || (a_object & 7) != 0) {
				return {};
			}
			std::uintptr_t vtable = 0, locator = 0;
			if (!SafeCopy(&vtable, reinterpret_cast<const void*>(a_object), sizeof(vtable)) || vtable < 0x10000 || vtable > 0x7FFFFFFFFFFF ||
				!SafeCopy(&locator, reinterpret_cast<const void*>(vtable - 8), sizeof(locator)) || locator < 0x10000 || locator > 0x7FFFFFFFFFFF) {
				return {};
			}
			struct Locator
			{
				std::uint32_t signature, offset, cdOffset, typeDescriptor, classDescriptor, self;
			} l{};
			if (!SafeCopy(&l, reinterpret_cast<const void*>(locator), sizeof(l)) || l.signature != 1 || l.self == 0 || l.self > locator) {
				return {};
			}
			std::array<char, 96> raw{};
			if (!SafeCopy(raw.data(), reinterpret_cast<const void*>(locator - l.self + l.typeDescriptor + 0x10), raw.size() - 1)) {
				return {};
			}
			std::string name(raw.data());
			if (!name.starts_with(".?AV") && !name.starts_with(".?AU")) {
				return {};
			}
			name = name.substr(4);
			return name.substr(0, name.find("@@"));
		}

		// What a scene is made of (0.9.20, logging only): its list of actions, counted by type
		// (Dialogue, PlayerDialogue, Camera, Timeline, Move...), to learn which quest scenes
		// direct a camera of their own and which are just people talking. Found by looking for
		// a list among the scene's first values whose entries are scene actions; the list's
		// size sits just before it. (0.9.20-0.9.49 also dumped the first Camera and Timeline
		// action of each scene: docs/MEMORY.md.)
		std::string SceneActions(const std::array<std::uintptr_t, 0x40>& a_words)
		{
			std::string out;
			for (std::size_t k = 1; k < a_words.size(); ++k) {
				const auto data = a_words[k];
				if (data < 0x10000 || data > 0x7FFFFFFFFFFF || (data & 7) != 0) {
					continue;
				}
				std::uintptr_t first = 0;
				if (!SafeCopy(&first, reinterpret_cast<const void*>(data), sizeof(first)) || !ClassName(first).starts_with("BGSSceneAction")) {
					continue;
				}
				const auto size = static_cast<std::uint32_t>(a_words[k - 1]);
				const auto capacity = static_cast<std::uint32_t>(a_words[k - 1] >> 32);
				const bool sizeKnown = size > 0 && size <= capacity && size <= 256;
				std::map<std::string, int> counts;
				std::uint32_t              n = 0;
				for (; n < (sizeKnown ? size : 64u); ++n) {
					std::uintptr_t action = 0;
					if (!SafeCopy(&action, reinterpret_cast<const void*>(data + n * 8), sizeof(action))) {
						break;
					}
					auto type = ClassName(action);
					if (!type.starts_with("BGSSceneAction")) {
						break;
					}
					type = type.substr(14);
					++counts[type.empty() ? "?" : type];
				}
				std::string list;
				for (const auto& [type, count] : counts) {
					list += std::format("{}{} {}", list.empty() ? "" : ", ", count, type);
				}
				out += std::format("; actions at scene +{:X}: {} of {}{} ({})", k * 8, n, sizeKnown ? size : 0u, sizeKnown ? "" : " (size not found)", list);
				const bool camera = counts.contains("Camera") || counts.contains("Timeline");
				out += camera ? ", directs a camera" : ", no camera actions";
			}
			return out.empty() ? "; actions not found" : out;
		}

		// The quest scene this reference is playing a part in, if any.
		std::string SceneLabel(RE::TESObjectREFR* a_ref, bool& a_inScene, bool a_actions = false)
		{
			a_inScene = false;
			auto* scene = a_ref ? CurrentSceneUnsafe(a_ref) : nullptr;
			if (!scene) {
				return "not in a scene";
			}
			std::uint32_t type = 0, id = 0;
			const char*   editorId = nullptr;
			if (!ReadFormInfo(reinterpret_cast<std::uintptr_t>(scene), type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kSCEN))) {
				return std::format("unrecognised value {:p} (not counted)", static_cast<void*>(scene));
			}
			a_inScene = true;
			// Diagnostic (0.4.14): the quest this scene belongs to, and its type, to recognise
			// story scenes by their quest rather than by the scene's name.
			std::string quest;
			std::array<std::uintptr_t, 0x40> words{};
			if (SafeCopy(words.data(), scene, sizeof(words))) {
				for (std::size_t k = 0; k < words.size() && quest.empty(); ++k) {
					std::uint32_t qType = 0, qId = 0;
					const char*   qEditorId = nullptr;
					if (ReadFormInfo(words[k], qType, qId, qEditorId) && qType == static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kQUST))) {
						std::array<std::uint8_t, 8> data{};
						SafeCopy(data.data(), reinterpret_cast<const void*>(words[k] + 0x108), data.size());
						quest = std::format("; quest {:08X} '{}' at scene +{:X}, quest data {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X} {:02X}", qId, qEditorId ? qEditorId : "", k * 8,
							data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7]);
					}
				}
			}
			// The actions go last: the hand-back check reads the scene's name as everything
			// before "; quest".
			return std::format("in scene {:08X} '{}'{}{}", id, editorId ? editorId : "", quest.empty() ? "; quest not found" : quest,
				a_actions ? SceneActions(words) : std::string{});
		}

		// A merchant, judged by the speaker's factions (the game's vendor factions are named
		// for it). Every faction pointer is checked as a real form before it is read.
		std::string MerchantFaction(RE::Actor* a_actor, bool a_log)
		{
			auto* npc = a_actor ? a_actor->GetNPC() : nullptr;
			if (!npc) {
				return {};
			}
			std::string found;
			std::string all;
			// Copied out under a guard: if this game version's layout differed, a bad list
			// must not crash the game.
			const auto* first = npc->factions.data();
			const auto  count = (std::min)(static_cast<std::size_t>(npc->factions.size()), std::size_t{ 200 });
			for (std::size_t i = 0; first && i < count; ++i) {
				RE::FACTION_RANK entry{};
				if (!SafeCopy(&entry, first + i, sizeof(entry))) {
					break;
				}
				std::uint32_t type = 0, id = 0;
				const char*   editorId = nullptr;
				if (!entry.faction || !ReadFormInfo(reinterpret_cast<std::uintptr_t>(entry.faction), type, id, editorId) ||
					type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kFACT))) {
					continue;
				}
				const char* name = static_cast<const RE::TESFullName*>(entry.faction)->GetFullName();
				// The faction's flags (1.16.244: +0x68) carry the vendor bit 0x4000, as in
				// Fallout 4. Found in 0.4.11 by comparing shop factions (Jemison Mercantile,
				// Viewport, Ryujin Industries) with ordinary ones.
				std::uint32_t flags = 0;
				SafeCopy(&flags, reinterpret_cast<const std::uint8_t*>(entry.faction) + 0x68, sizeof(flags));
				const bool  vendor = (flags & 0x4000) != 0;
				std::string label = std::format("{:08X} '{}' rank {}{}", id, name ? name : "", entry.rank, vendor ? " (vendor)" : "");
				if (a_log && all.size() < 1500) {
					all += (all.empty() ? "" : "; ") + label;
				}
				if (found.empty() && entry.rank > -1 && vendor) {
					found = label;
				}
			}
			if (a_log) {
				REX::INFO("Speaker factions: {}", all.empty() ? "none listed" : all);
			}
			return found;
		}

		// Seated speakers and merchants get the plain over-the-shoulder shot (0.4.10).
		void DecidePlainShots(RE::Actor* a_speaker, float a_headHeight, bool a_log)
		{
			const auto& s = Settings::Get();
			std::string reason;
			if (s.plainShotsSeated && a_headHeight < s.seatedHeadHeight) {
				reason = std::format("they're sitting (head {:.2f} m above their feet)", a_headHeight);
			}
			const auto merchant = MerchantFaction(a_speaker, a_log && s.debugLog);
			g_state.merchant = !merchant.empty();
			// 0.9.72 (the user): not in a quest scene you take part in. There the merchant is one of
			// several people taking turns (Yannick Legrande in Benjamin Bayu's scene), and the
			// switches between the plain shots and the shot library at each speaker change made
			// the rough cuts in the 0.9.69 clips. The counter is in the way less than that.
			if (reason.empty() && s.plainShotsMerchants && !merchant.empty() && !g_state.questScene) {
				reason = "merchant (faction " + merchant + ")";
			}
			if (reason.empty() && s.plainShotsMerchants && !merchant.empty() && g_state.questScene && (a_log || s.debugLog)) {
				REX::INFO("Shots: a merchant, but in a quest scene with you: the shot library (0.9.72)");
			}
			if (!reason.empty() != g_state.plainShots || a_log) {
				REX::INFO("Shots: {}", reason.empty() ? "shot library" : "plain over-the-shoulder shot; " + reason);
			}
			g_state.plainShots = !reason.empty();
		}

		// ---- Obstacle detection ---------------------------------------------------------------
		// The game's dialogue camera checks for obstacles with a sphere cast (found in 0.5.1):
		//   Starfield.exe+1E8DC20(query, &from, &to, radius, &outHit, nullptr, 0.0f) -> bool hit
		// where query = [dialogue camera state + 0x48], and the hit's fraction along the line
		// is then at [query + 0x2B4]. The cast also moves `to` back to the last safe spot
		// (0.5.2 logs: the lengths measured after the call were the blocked lengths), so it is
		// always given copies. The game casts from the speaker to its camera; we cast from the
		// person in shot to each candidate camera spot (0.5.3: the Director skips or pulls in
		// blocked shots), and once more per shot for the log.
		constexpr std::uintptr_t kSphereCastRva = 0x1E8DC20;
		bool                     g_castBroken = false;

		bool SphereCastUnsafe(void* a_query, const RE::NiPoint3* a_from, const RE::NiPoint3* a_to, float a_radius, bool& a_hit, float& a_fraction, void*& a_what)
		{
			__try {
				using func_t = bool (*)(void*, const RE::NiPoint3*, const RE::NiPoint3*, float, void**, void*, float);
				const auto fn = reinterpret_cast<func_t>(reinterpret_cast<std::uintptr_t>(::GetModuleHandleW(nullptr)) + kSphereCastRva);
				void*      out = nullptr;
				a_hit = fn(a_query, a_from, a_to, a_radius, &out, nullptr, 0.0f);
				a_fraction = *reinterpret_cast<const float*>(reinterpret_cast<std::uintptr_t>(a_query) + 0x2B4);
				a_what = out;
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		void* CollisionQuery()
		{
			if (g_castBroken || !g_dialogueStateObject) {
				return nullptr;
			}
			std::uintptr_t query = 0;
			if (!SafeCopy(&query, static_cast<const std::uint8_t*>(g_dialogueStateObject) + 0x48, sizeof(query)) || query < 0x10000 || query > 0x7FFFFFFFFFFF) {
				static bool warned = false;
				if (!warned) {
					warned = true;
					REX::WARN("Obstacle check: the dialogue camera's collision query isn't there ({:#x}); not checking", query);
				}
				return nullptr;
			}
			return reinterpret_cast<void*>(query);
		}

		// One cast from a_from towards a_to. Returns false when it couldn't be done; a_fraction
		// is how far along the line the first hit is (1 = clear).
		bool Cast(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to, float& a_fraction, float a_radius = -1.0f)
		{
			void* query = CollisionQuery();
			if (!query) {
				return false;
			}
			RE::NiPoint3 from = a_from, to = a_to;  // the cast writes into them
			bool         hit = false;
			void*        what = nullptr;
			a_fraction = 1.0f;
			if (!SphereCastUnsafe(query, &from, &to, a_radius > 0.0f ? a_radius : Settings::Get().obstacleRadius, hit, a_fraction, what)) {
				g_castBroken = true;
				REX::WARN("Obstacle check: the game's sphere cast failed; obstacle checks are off for this session");
				return false;
			}
			if (!hit || !std::isfinite(a_fraction)) {
				a_fraction = 1.0f;
			}
			// 1.2.0: a hit whose fraction reads clear (the fraction at +0x2B4 isn't always the
			// cast's: straight up it reads 0 while the safe point is right). The safe point the
			// cast writes back into `to` says where it stopped.
			if (hit && a_fraction >= 0.999f) {
				const float whole = std::sqrt((a_to.x - a_from.x) * (a_to.x - a_from.x) + (a_to.y - a_from.y) * (a_to.y - a_from.y) + (a_to.z - a_from.z) * (a_to.z - a_from.z));
				const float got = std::sqrt((to.x - a_from.x) * (to.x - a_from.x) + (to.y - a_from.y) * (to.y - a_from.y) + (to.z - a_from.z) * (to.z - a_from.z));
				if (whole > 0.01f && std::isfinite(got) && got < whole - 0.01f) {
					a_fraction = got / whole;
					static int told = 0;
					if (told < 5) {
						++told;
						REX::INFO("Obstacle check: the cast hit with its fraction reading clear; {:.2f} of the way from the safe point", a_fraction);
					}
				}
			}
			a_fraction = std::clamp(a_fraction, 0.0f, 1.0f);
			return true;
		}

		// As Cast, plus what the cast reports beside the fraction (room measurement diagnostics):
		// whether it hit, and the safe point it writes back into the end of the line.
		bool CastDetail(const RE::NiPoint3& a_from, const RE::NiPoint3& a_to, float& a_fraction, bool& a_hit, RE::NiPoint3& a_safe)
		{
			void* query = CollisionQuery();
			if (!query) {
				return false;
			}
			RE::NiPoint3 from = a_from, to = a_to;
			void*        what = nullptr;
			a_fraction = 1.0f;
			if (!SphereCastUnsafe(query, &from, &to, Settings::Get().obstacleRadius, a_hit, a_fraction, what)) {
				return false;
			}
			a_safe = to;
			return true;
		}

		float Distance(const RE::NiPoint3& a, const RE::NiPoint3& b)
		{
			const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
			return std::sqrt(dx * dx + dy * dy + dz * dz);
		}

		// The Director's question: can the camera stand at a_camera to shoot a_subjectHead?
		//  - clear: yes;
		//  - the line touches the near person (an over-the-shoulder shot shows their shoulder
		//    on purpose): check again from their head to the camera, past them;
		//  - blocked near the camera (a wall behind it): pull the camera in to just before the
		//    obstacle, if that keeps at least 70% of the distance (and, over a shoulder, keeps
		//    the camera behind that shoulder);
		//  - blocked closer to the subject (a ladder in front of their face): skip the shot.
		// Shortest distance between segments P0-P1 and Q0-Q1; a_t: where on P (0-1).
		float SegmentDistance(const RE::NiPoint3& a_p0, const RE::NiPoint3& a_p1, const RE::NiPoint3& a_q0, const RE::NiPoint3& a_q1, float& a_t)
		{
			const RE::NiPoint3 d1{ a_p1.x - a_p0.x, a_p1.y - a_p0.y, a_p1.z - a_p0.z };
			const RE::NiPoint3 d2{ a_q1.x - a_q0.x, a_q1.y - a_q0.y, a_q1.z - a_q0.z };
			const RE::NiPoint3 r{ a_p0.x - a_q0.x, a_p0.y - a_q0.y, a_p0.z - a_q0.z };
			auto        dot = [](const RE::NiPoint3& a, const RE::NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
			const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
			float       t = 0.0f, u = 0.0f;
			if (a <= 1e-6f && e <= 1e-6f) {
				a_t = 0.0f;
				return std::sqrt(dot(r, r));
			}
			if (a <= 1e-6f) {
				u = std::clamp(f / e, 0.0f, 1.0f);
			} else {
				const float c = dot(d1, r);
				if (e <= 1e-6f) {
					t = std::clamp(-c / a, 0.0f, 1.0f);
				} else {
					const float b = dot(d1, d2), denom = a * e - b * b;
					t = denom > 1e-6f ? std::clamp((b * f - c * e) / denom, 0.0f, 1.0f) : 0.0f;
					u = (b * t + f) / e;
					if (u < 0.0f) {
						u = 0.0f;
						t = std::clamp(-c / a, 0.0f, 1.0f);
					} else if (u > 1.0f) {
						u = 1.0f;
						t = std::clamp((b - c) / a, 0.0f, 1.0f);
					}
				}
			}
			a_t = t;
			const RE::NiPoint3 cp{ a_p0.x + d1.x * t - (a_q0.x + d2.x * u), a_p0.y + d1.y * t - (a_q0.y + d2.y * u), a_p0.z + d1.z * t - (a_q0.z + d2.z * u) };
			return std::sqrt(dot(cp, cp));
		}

		// Where a still bystander blocks the line from the subject to the camera, in metres from
		// the subject, or -1 for none.
		float BystanderBlock(const RE::NiPoint3& a_subjectHead, const RE::NiPoint3& a_camera, const RE::NiPoint3& a_dir, float a_length)
		{
			if (!Settings::Get().avoidBystanders) {
				return -1.0f;
			}
			std::vector<Bystander> people;
			{
				std::scoped_lock lock{ g_bystanderLock };
				people = g_bystanders;
			}
			float closest = -1.0f;
			for (const auto& p : people) {
				const RE::NiPoint3 top{ p.head.x, p.head.y, p.head.z + 0.2f };  // 0.9.9: hair (was 0.12)
				const RE::NiPoint3 bottom{ p.feet.x, p.feet.y, p.feet.z + 0.3f };
				// Along the line from the subject, between them and the camera?
				const RE::NiPoint3 mid{ (top.x + bottom.x) * 0.5f, (top.y + bottom.y) * 0.5f, (top.z + bottom.z) * 0.5f };
				const float along = (mid.x - a_subjectHead.x) * a_dir.x + (mid.y - a_subjectHead.y) * a_dir.y + (mid.z - a_subjectHead.z) * a_dir.z;
				if (along < 0.4f || along > a_length + 0.3f) {
					continue;
				}
				bool  blocks = false;
				float t = 0.0f;
				// Their body (a capsule about 0.3 m wide) across the line to the face in shot.
				if (SegmentDistance(a_subjectHead, a_camera, bottom, top, t) < 0.32f) {
					blocks = true;
				} else {
					// Or close enough to the camera to fill most of the picture (the lens is about
					// 30 degrees wide: someone 0.6 m wide within 1.7 m of it takes up most of it).
					// 0.9.9: measured to their head as well as their middle. A seated bystander's
					// middle is low, well out of the picture, while their head sits right in front
					// of a camera at head height (0.9.8 test, the Viewport bar: the person on the
					// next stool filled two shots with her hair; the line to the bartender passed
					// just over her head).
					const auto fills = [&](const RE::NiPoint3& a_point, float a_reach) {
						const RE::NiPoint3 to{ a_point.x - a_camera.x, a_point.y - a_camera.y, a_point.z - a_camera.z };
						const float        d = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
						const float        cosine = d > 1e-3f ? -(to.x * a_dir.x + to.y * a_dir.y + to.z * a_dir.z) / d : 0.0f;
						return d < a_reach && cosine > std::cos(0.30f);
					};
					blocks = fills(mid, 1.7f) || fills(p.head, 1.2f);
				}
				const float at = (std::max)(0.0f, along - 0.35f);  // just short of their body
				if (blocks && (closest < 0.0f || at < closest)) {
					closest = at;
				}
			}
			return closest;
		}

		Director::Clearance TestShot(const RE::NiPoint3& a_subjectHead, const RE::NiPoint3& a_camera, const RE::NiPoint3& a_nearHead, bool a_overShoulder, const RE::NiPoint3* a_lookAt)
		{
			constexpr float kMargin = 0.25f;  // stop this far short of the obstacle
			Director::Clearance result;
			result.length = Distance(a_subjectHead, a_camera);
			if (!Settings::Get().obstacleCheck || result.length < 0.05f) {
				return result;
			}
			float              fraction = 1.0f;
			const bool         cast = Cast(a_subjectHead, a_camera, fraction);
			const float        length = result.length;
			const RE::NiPoint3 dir{ (a_camera.x - a_subjectHead.x) / length, (a_camera.y - a_subjectHead.y) / length, (a_camera.z - a_subjectHead.z) / length };
			// Bystanders standing still: one whose body crosses the line to the person in shot, or
			// who fills most of the picture from close to the camera, blocks like a wall at their
			// distance (0.7.4: Sarah standing still covered most of a shot in the Viewport).
			const float bystanderAt = BystanderBlock(a_subjectHead, a_camera, dir, length);
			if ((!cast || fraction >= 0.999f) && bystanderAt < 0.0f) {
				return result;
			}
			const bool hit = cast && fraction < 0.999f;
			float      blockedAt = hit ? fraction * length : length + 1.0f;  // past the camera = clear
			if (hit) {
				const RE::NiPoint3 hitPoint{ a_subjectHead.x + dir.x * blockedAt, a_subjectHead.y + dir.y * blockedAt, a_subjectHead.z + dir.z * blockedAt };
				const float        fromNear = std::sqrt((hitPoint.x - a_nearHead.x) * (hitPoint.x - a_nearHead.x) + (hitPoint.y - a_nearHead.y) * (hitPoint.y - a_nearHead.y));
				if (fromNear < 0.45f && hitPoint.z < a_nearHead.z + 0.3f && hitPoint.z > a_nearHead.z - 1.8f) {
					// The near person's body. What matters is whether the rest of the way is clear.
					result.pastNear = true;
					float rest = 1.0f;
					if (!Cast(a_nearHead, a_camera, rest) || rest >= 0.999f) {
						blockedAt = length + 1.0f;
					} else {
						const RE::NiPoint3 p{ a_nearHead.x + (a_camera.x - a_nearHead.x) * rest, a_nearHead.y + (a_camera.y - a_nearHead.y) * rest,
							a_nearHead.z + (a_camera.z - a_nearHead.z) * rest };
						blockedAt = (p.x - a_subjectHead.x) * dir.x + (p.y - a_subjectHead.y) * dir.y + (p.z - a_subjectHead.z) * dir.z;
					}
				}
			}
			if (bystanderAt >= 0.0f && bystanderAt < blockedAt) {
				blockedAt = bystanderAt;
				result.pastNear = false;
				result.bystander = true;
			}
			// 1.1.3 (the user's test, Masako Imada and Veena Kalra in Ryujin Tower: the view blocked
			// by a wall or something several times, every shot having passed the check): the line
			// above is thin (fObstacleRadius, 5 cm) and runs to the face in shot, so what stands just
			// beside the lens (a wall's edge, a pillar, a screen, someone standing close) can fill
			// much of the picture without touching it. A wider cast too, over the last metre before
			// the lens: anything within 25 cm of the line there is in front of the lens. Over a
			// shoulder, the near person's shoulder is meant to be there.
			// 1.2.0 (code review): each check below can only bring the obstacle closer. Once the shot
			// is already beyond use (not usable, and no fallback either), the rest are skipped: the
			// Director tests every angle twice at each cut, five casts each otherwise.
			const float keepNeeded = (std::max)((std::max)(1.0f, 0.7f * length), a_overShoulder ? Distance(a_subjectHead, a_nearHead) + 0.6f : 0.0f);
			const float fallbackNeeded = (std::max)((std::max)(1.5f, 0.4f * length), a_overShoulder ? Distance(a_subjectHead, a_nearHead) + 0.6f : 0.0f);
			const auto  beyondUse = [&] { return blockedAt <= length && blockedAt - kMargin < (std::min)(keepNeeded, fallbackNeeded); };
			if (cast && length > 1.2f && !beyondUse()) {
				constexpr float    kLensRadius = 0.25f;
				const float        span = (std::min)(1.0f, 0.5f * length);
				const RE::NiPoint3 start{ a_camera.x - dir.x * span, a_camera.y - dir.y * span, a_camera.z - dir.z * span };
				float              lens = 1.0f;
				if (Cast(start, a_camera, lens, kLensRadius) && lens < 0.999f) {
					const float        at = length - span + lens * span;
					const RE::NiPoint3 p{ start.x + dir.x * lens * span, start.y + dir.y * lens * span, start.z + dir.z * lens * span };
					const float        fromNear = std::sqrt((p.x - a_nearHead.x) * (p.x - a_nearHead.x) + (p.y - a_nearHead.y) * (p.y - a_nearHead.y));
					const bool nearPerson = a_overShoulder && fromNear < 0.6f && p.z < a_nearHead.z + 0.4f && p.z > a_nearHead.z - 1.8f;
					// Nor the body of the person in shot (a low camera's line passes by their shoulder).
					const float fromSubject = std::sqrt((p.x - a_subjectHead.x) * (p.x - a_subjectHead.x) + (p.y - a_subjectHead.y) * (p.y - a_subjectHead.y));
					const bool  subjectBody = fromSubject < 0.5f && p.z < a_subjectHead.z + 0.3f && p.z > a_subjectHead.z - 1.8f;
					if (!nearPerson && !subjectBody && at < blockedAt) {
						blockedAt = at;
						result.pastNear = false;
						result.bystander = false;
						result.besideLens = true;
					}
				}
			}
			// 1.2.0 (the user's test, a Freestar guard: the camera went into a wall and a vent, every
			// shot having passed the check): the casts above all start at the face in shot, and
			// a cast doesn't always see a surface from behind or from inside, so a lens standing
			// behind a wall, or inside a vent or a pillar, can come out clear. Once more the
			// other way, from the lens to the face: what it meets first, short of the people, is
			// in front of the lens.
			if (cast && length > 0.6f && !beyondUse()) {
				float      back = 1.0f;
				const bool backCast = Cast(a_camera, a_subjectHead, back);
				if (backCast && back < 0.999f) {
					const float        fromLens = back * length;
					const RE::NiPoint3 p{ a_camera.x - dir.x * fromLens, a_camera.y - dir.y * fromLens, a_camera.z - dir.z * fromLens };
					const float        fromNear = std::sqrt((p.x - a_nearHead.x) * (p.x - a_nearHead.x) + (p.y - a_nearHead.y) * (p.y - a_nearHead.y));
					const bool         nearPerson = fromNear < 0.6f && p.z < a_nearHead.z + 0.4f && p.z > a_nearHead.z - 1.8f;
					const float        fromSubject = std::sqrt((p.x - a_subjectHead.x) * (p.x - a_subjectHead.x) + (p.y - a_subjectHead.y) * (p.y - a_subjectHead.y));
					const bool         subjectBody = fromSubject < 0.5f && p.z < a_subjectHead.z + 0.3f && p.z > a_subjectHead.z - 1.8f;
					// The face in shot's side of what it met: a wall's thickness short of it.
					const float at = (std::max)(0.0f, length - fromLens - 0.3f);
					if (!nearPerson && !subjectBody && at < blockedAt) {
						blockedAt = at;
						result.pastNear = false;
						result.bystander = false;
						result.besideLens = false;
						result.fromLens = true;
						result.insideSomething = fromLens < 0.05f;
					}
				}
			}
			// 1.2.0 (the user's test, Masako Imada at her desk: the low shot of you, PlayerLow,
			// filled with a cabinet's side and then the desk, twice, every check clear): a low or
			// high camera doesn't look at the face, it looks past it (at the chest, tilting up to
			// the face), and the casts above all run to the face, over what's in the way below.
			// Once more along the way the lens looks, out to where the person in shot stands.
			if (cast && a_lookAt && length > 1.2f && !beyondUse()) {
				const float vx = a_lookAt->x - a_camera.x, vy = a_lookAt->y - a_camera.y, vz = a_lookAt->z - a_camera.z;
				const float vl = std::sqrt(vx * vx + vy * vy + vz * vz);
				// Only when it looks somewhere else than the face (more than 3 degrees off).
				const float offFace = vl > 0.1f ? 1.0f - (-dir.x * vx - dir.y * vy - dir.z * vz) / vl : 0.0f;
				if (vl > 0.1f && offFace > 0.0014f) {
					const float        reach = length - 0.4f;  // short of their body
					const RE::NiPoint3 end{ a_camera.x + vx / vl * reach, a_camera.y + vy / vl * reach, a_camera.z + vz / vl * reach };
					float              seen = 1.0f;
					if (Cast(a_camera, end, seen) && seen < 0.999f) {
						const float        d = seen * reach;
						const RE::NiPoint3 p{ a_camera.x + vx / vl * d, a_camera.y + vy / vl * d, a_camera.z + vz / vl * d };
						const float        fromNear = std::sqrt((p.x - a_nearHead.x) * (p.x - a_nearHead.x) + (p.y - a_nearHead.y) * (p.y - a_nearHead.y));
						const bool         nearPerson = fromNear < 0.6f && p.z < a_nearHead.z + 0.4f && p.z > a_nearHead.z - 1.8f;
						const float        fromSubject = std::sqrt((p.x - a_subjectHead.x) * (p.x - a_subjectHead.x) + (p.y - a_subjectHead.y) * (p.y - a_subjectHead.y));
						const bool         subjectBody = fromSubject < 0.5f && p.z < a_subjectHead.z + 0.3f && p.z > a_subjectHead.z - 1.8f;
						const float        at = length - d;
						if (!nearPerson && !subjectBody && at < blockedAt) {
							blockedAt = at;
							result.pastNear = false;
							result.bystander = false;
							result.besideLens = false;
							result.fromLens = false;
							result.insideSomething = d < 0.05f;
							result.alongView = true;
						}
					}
				}
			}
			// 1.2.0 (the user's test, Masako, Veena and Camden: an over-the-shoulder shot of you
			// filled with the desk's top in front of the lens, every check clear): what fills the
			// edges of the picture close to the lens is off the line to the face by more than the
			// 25 cm cast above. Four short casts from the lens towards the picture's edges (12
			// degrees up and down, 18 left and right of where it looks), 1.2 m: met within 0.9 m,
			// it fills that edge of the picture, and counts as in front of the lens.
			bool edgeBlocked = false;
			if (cast && length > 1.5f && !beyondUse()) {
				RE::NiPoint3 view{ -dir.x, -dir.y, -dir.z };  // towards the face
				if (a_lookAt) {
					const float vx = a_lookAt->x - a_camera.x, vy = a_lookAt->y - a_camera.y, vz = a_lookAt->z - a_camera.z;
					const float vl = std::sqrt(vx * vx + vy * vy + vz * vz);
					if (vl > 0.1f) {
						view = { vx / vl, vy / vl, vz / vl };
					}
				}
				const float hl = std::sqrt(view.x * view.x + view.y * view.y);
				if (hl > 0.05f) {
					const RE::NiPoint3 right{ view.y / hl, -view.x / hl, 0.0f };
					const RE::NiPoint3 up{ right.y * view.z - right.z * view.y, right.z * view.x - right.x * view.z, right.x * view.y - right.y * view.x };
					const float        tv = std::tan(12.0f * std::numbers::pi_v<float> / 180.0f), th = std::tan(18.0f * std::numbers::pi_v<float> / 180.0f);
					const std::array<std::pair<float, float>, 4> edges{ { { 0.0f, tv }, { 0.0f, -tv }, { th, 0.0f }, { -th, 0.0f } } };
					constexpr float kReach = 1.2f, kFills = 0.9f;
					for (const auto& [h, v] : edges) {
						RE::NiPoint3 d{ view.x + right.x * h + up.x * v, view.y + right.y * h + up.y * v, view.z + right.z * h + up.z * v };
						const float  dl = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
						d = { d.x / dl * kReach, d.y / dl * kReach, d.z / dl * kReach };
						float edge = 1.0f;
						if (!Cast(a_camera, { a_camera.x + d.x, a_camera.y + d.y, a_camera.z + d.z }, edge, 0.05f) || edge >= 0.999f || edge * kReach > kFills) {
							continue;
						}
						const RE::NiPoint3 p{ a_camera.x + d.x * edge, a_camera.y + d.y * edge, a_camera.z + d.z * edge };
						const float        fromNear = std::sqrt((p.x - a_nearHead.x) * (p.x - a_nearHead.x) + (p.y - a_nearHead.y) * (p.y - a_nearHead.y));
						if (fromNear < 0.6f && p.z < a_nearHead.z + 0.4f && p.z > a_nearHead.z - 1.8f) {
							continue;  // the near person: over a shoulder, meant to be there
						}
						// Pulling in along the line to the face could take the lens into it: another shot.
						edgeBlocked = true;
						const float at = (std::max)(0.0f, length - edge * kReach);
						if (at < blockedAt) {
							blockedAt = at;
							result.pastNear = false;
							result.bystander = false;
							result.besideLens = true;
							result.fromLens = false;
							result.alongView = false;
						}
						if (beyondUse()) {
							break;
						}
					}
				}
			}
			if (blockedAt > length) {
				return result;  // clear (past the near person, if it touched them)
			}
			result.blockedAt = blockedAt;
			const float safe = blockedAt - kMargin;
			float       keep = (std::max)(1.0f, 0.7f * length);
			if (a_overShoulder) {
				keep = (std::max)(keep, Distance(a_subjectHead, a_nearHead) + 0.6f);
			}
			result.limit = safe;
			result.usable = safe >= keep;
			// When nothing in the preset passes, the Director takes the blocked shot that still
			// has the most room, pulled in (0.5.3 test: Barrett beside the ladder got a shot
			// from his eyes through the ladder while the side-on Profile had 3.8 m clear).
			result.fallbackOk = safe >= (std::max)(1.5f, 0.4f * length) && (!a_overShoulder || safe >= Distance(a_subjectHead, a_nearHead) + 0.6f);
			if (result.insideSomething || edgeBlocked) {
				result.usable = false;  // inside it, or it fills the picture's edge: another shot
				result.fallbackOk = false;
			}
			return result;
		}

		// The shot on screen, once per shot, for the log: what the check says about it now.
		void LogShotObstacles(const char* a_shot, const RE::NiPoint3& a_subjectHead, const RE::NiPoint3& a_camera, const RE::NiPoint3& a_nearHead, bool a_overShoulder, const char* a_who, const RE::NiPoint3* a_lookAt = nullptr)
		{
			if (!Settings::Get().obstacleCheck || !CollisionQuery()) {
				return;
			}
			const auto c = TestShot(a_subjectHead, a_camera, a_nearHead, a_overShoulder, a_lookAt);
			if (c.blockedAt < 0.0f) {
				REX::INFO("Obstacle check ({}, {} in shot, {:.1f} m): clear{}", a_shot, a_who, c.length, c.pastNear ? " (past the near person)" : "");
			} else {
				REX::INFO("Obstacle check ({}, {} in shot, {:.1f} m): blocked {:.1f} m from them{}, {}", a_shot, a_who, c.length, c.blockedAt,
					c.bystander ? " (someone standing there)" : c.insideSomething ? " (the lens inside something)" : c.alongView ? " (where the lens looks)" : c.fromLens ? " (seen from the lens)" : c.besideLens ? " (beside the lens)" : c.pastNear ? " (beyond the near person)" : "", c.usable ? std::format("could pull in to {:.1f} m", c.limit) : std::string{ "blocked" });
			}
		}

		// Room measurement (groundwork for CCC's room shots, Wide, Master and Distant; log
		// only, nothing is filmed differently yet). From between the two people: the ceiling,
		// and how far it's open in 16 directions at eye height and 1.5 m higher, with the
		// game's collision check. Then, for each room shot, how far back it wants to be (at
		// this lens), the best place it could actually stand, how big the people would be from
		// there, and whether both faces are in clear view. Measured once per conversation and
		// again when the two move more than 1.5 m.
		void MeasureRoom(const RE::NiPoint3& a_npcHead, const RE::NiPoint3& a_playerHead, float a_ground, float a_side, bool a_log)
		{
			constexpr int   kBearings = 16;
			constexpr float kReach = 25.0f;
			constexpr float kSky = 15.0f;
			constexpr float kWallMargin = 0.5f;
			constexpr float kPeople = 1.8f;                  // height of a standing person
			// Each room shot at its own lens (0.8.12: CCC's lens per angle): the one its distance is
			// worked out for, and the one drawn.
			const auto verticalOf = [](float a_lens) { return 2.0f * std::atan(std::tan(a_lens * 0.5f * std::numbers::pi_v<float> / 180.0f) / 1.7778f); };
			Shots::ShotType current = Shots::ShotType::kWide;  // (set for each shot below)
			const auto      share = [&](float a_distance) {  // of the frame's height, a person standing there
                const float vertical = verticalOf(Director::LensFor(current));
                return a_distance > 0.1f ? kPeople / (2.0f * a_distance * std::tan(vertical * 0.5f)) : 1.0f;
			};
			const auto wants = [&](float a_fill) {  // distance for a 0.6 m extent filling a_fill (as Shots)
				return 0.3f / std::tan(verticalOf(Director::LensFor(current)) * a_fill * 0.5f);
			};

			const RE::NiPoint3 mid{ (a_npcHead.x + a_playerHead.x) * 0.5f, (a_npcHead.y + a_playerHead.y) * 0.5f, (a_npcHead.z + a_playerHead.z) * 0.5f };
			const float        eyeline = std::atan2(a_npcHead.y - a_playerHead.y, a_npcHead.x - a_playerHead.x);  // towards them

			// The ceiling. 0.7.5 test: every roofed place measured 1.6 m (the cast's fraction
			// came back 0 going straight up). Now from the safe point the cast writes back,
			// cross-checked by casts from higher up, and the floor straight down.
			float        up = 1.0f;
			bool         upHit = false;
			RE::NiPoint3 upSafe{};
			if (!CastDetail(mid, { mid.x, mid.y, mid.z + kSky }, up, upHit, upSafe)) {
				return;
			}
			float        down = 1.0f, up2 = 1.0f;
			bool         downHit = false, up2Hit = false;
			RE::NiPoint3 downSafe{}, up2Safe{};
			CastDetail(mid, { mid.x, mid.y, mid.z - 4.0f }, down, downHit, downSafe);
			const RE::NiPoint3 higher{ mid.x, mid.y, mid.z + 0.8f };
			CastDetail(higher, { mid.x, mid.y, mid.z + kSky }, up2, up2Hit, up2Safe);
			if (a_log) REX::INFO("Room: straight up from between you: hit {} at fraction {:.3f}, safe point {:.2f} m up; from 0.8 m higher: hit {} at {:.3f}, safe point {:.2f} m up; "
					  "straight down: hit {} at {:.3f}, safe point {:.2f} m down (your feet {:.2f} m down)",
				upHit, up, upSafe.z - mid.z, up2Hit, up2, up2Safe.z - mid.z, downHit, down, mid.z - downSafe.z, mid.z - a_ground);
			// The safe point is the better reading when it's sensible (the fraction may be
			// measured differently going up).
			float rise = kSky;
			if (upHit) {
				rise = upSafe.z - mid.z > 0.05f && upSafe.z - mid.z < kSky ? upSafe.z - mid.z : up * kSky;
				if (rise < 0.3f && up2Hit && up2Safe.z - mid.z > 0.85f) {
					rise = up2Safe.z - mid.z;
				}
			}
			const bool  roofed = upHit && rise < kSky - 0.01f;
			const float ceiling = roofed ? mid.z + rise - a_ground : 0.0f;
			const float highRise = roofed ? std::clamp(ceiling - (mid.z - a_ground) - 0.4f, 0.0f, 1.5f) : 1.5f;

			// Towards either person the cast meets their body first; past them it starts again.
			const float personZone = Distance(a_npcHead, a_playerHead) * 0.5f + 0.45f;
			const auto  open = [&](const RE::NiPoint3& a_from, float a_dx, float a_dy, bool a_nearLine) {
                float f = 1.0f;
                Cast(a_from, { a_from.x + a_dx * kReach, a_from.y + a_dy * kReach, a_from.z }, f);
                if (a_nearLine && f * kReach < personZone) {
                    const RE::NiPoint3 past{ a_from.x + a_dx * personZone, a_from.y + a_dy * personZone, a_from.z };
                    float              g = 1.0f;
                    Cast(past, { a_from.x + a_dx * kReach, a_from.y + a_dy * kReach, a_from.z }, g);
                    return personZone + g * (kReach - personZone);
                }
                return f * kReach;
			};
			std::array<float, kBearings> low{}, high{};
			for (int i = 0; i < kBearings; ++i) {
				const float a = eyeline + i * 2.0f * std::numbers::pi_v<float> / kBearings;
				const bool  nearLine = i <= 2 || i >= kBearings - 2 || std::abs(i - kBearings / 2) <= 2;  // within 45 degrees of the line
				low[i] = open(mid, std::cos(a), std::sin(a), nearLine);
				high[i] = open({ mid.x, mid.y, mid.z + highRise }, std::cos(a), std::sin(a), nearLine);
			}
			std::string around, above;
			for (int i = 0; i < kBearings; ++i) {
				around += std::format("{}{}:{:.1f}", i ? " " : "", i * 360 / kBearings, low[i]);
				above += std::format("{}{}:{:.1f}", i ? " " : "", i * 360 / kBearings, high[i]);
			}
			const float along = low[0] + low[kBearings / 2];
			const float across = low[kBearings / 4] + low[3 * kBearings / 4];
			if (a_log) REX::INFO("Room: {}; {:.1f} m along the eyeline, {:.1f} m across it (wall to wall through the pair)", roofed ? std::format("ceiling {:.1f} m", ceiling) : "no ceiling within 15 m",
				along, across);
			if (a_log) REX::INFO("Room: open from the pair (degrees from the line towards them, anticlockwise: metres) at eye height {}; {:.1f} m higher {}", around, highRise, above);

			// Each room shot: its setup's fill and height (Shots' SpecFor: Wide 0.11 and 24
			// units up, Master 0.075 and 76 up, Distant 0.09 and 28 up), placed (0.8) at the
			// direction with the most room on the conversation's side of the line (0 to 165
			// degrees off it, as the solver counts), both faces in clear view, as far back as
			// CCC's framing wants or the room allows; no room shot where the room gives less than
			// iRoomShotMinRoom percent of that.
			struct RoomShot
			{
				const char* name;
				float       fill;
				float       rise;
				float       angle;  // CCC's own, preferred where the room allows
			};
			constexpr std::array kShots{ RoomShot{ "Wide", 0.11f, 24.0f / 70.0f, 0.0f }, RoomShot{ "Master", 0.075f, 76.0f / 70.0f, 24.0f },
				RoomShot{ "Distant", 0.09f, 28.0f / 70.0f, 0.0f } };
			constexpr std::array kShotTypes{ Shots::ShotType::kWide, Shots::ShotType::kMaster, Shots::ShotType::kDistant };
			const float lineSide = a_side < 0.0f ? -1.0f : 1.0f;
			const float minShare = static_cast<float>(Settings::Get().roomShotMinRoom) / 100.0f;
			g_state.roomAngle.fill(std::numeric_limits<float>::quiet_NaN());
			g_state.roomDistance.fill(0.0f);
			g_state.roomRise = roofed ? (std::max)(0.2f, ceiling - (mid.z - a_ground) - 0.4f) : 10.0f;
			std::string summary;
			// No further back than the preset allows (0.8.1: CCC's presets as far as CCC's
			// framing wants, 12 to 18 m at this lens; CCC SF's 9 m indoors, 12 m outdoors), or
			// fRoomShotMaxIndoors / fRoomShotMaxOutdoors.
			auto*       roomPlayer = RE::PlayerCharacter::GetSingleton();
			const bool  interior = roomPlayer && roomPlayer->parentCell && roomPlayer->parentCell->IsInterior();
			const float roomCap = Director::RoomShotLimit(interior);
			// The limit applies to the furthest of them (Master), and the others keep their
			// distance from it in proportion (0.8.1 test: capped one by one, Wide and Distant
			// came out the same, 12 m on the line).
			float furthest = 0.0f;
			for (std::size_t n = 0; n < kShots.size(); ++n) {
				current = kShotTypes[n];
				furthest = (std::max)(furthest, wants(kShots[n].fill));
			}
			const float roomScale = roomCap > 0.0f && furthest > roomCap ? roomCap / furthest : 1.0f;
			for (std::size_t n = 0; n < kShots.size(); ++n) {
				const auto& shot = kShots[n];
				current = kShotTypes[n];
				const float wanted = wants(shot.fill) * roomScale;
				const auto  room = [&](int i) { return (shot.rise > 0.7f ? (std::min)(low[i], high[i]) : low[i]) - kWallMargin; };
				// The solver's angle for a bearing (bearings from the line towards the NPC,
				// anticlockwise; the solver turns from the line towards you, by side).
				const auto angleOf = [&](int i) {
					float a = (static_cast<float>(i) * 360.0f / kBearings - 180.0f) * lineSide;
					while (a <= -180.0f) {
						a += 360.0f;
					}
					while (a > 180.0f) {
						a -= 360.0f;
					}
					return a;
				};
				std::vector<int> order;
				for (int i = 0; i < kBearings; ++i) {
					const float a = angleOf(i);
					if (a >= 0.0f && a <= 165.0f) {
						order.push_back(i);
					}
				}
				// Most room first (as far as the shot wants: past that, more doesn't help), then
				// nearest CCC's own angle for the shot, then away from where the other room shots
				// already stand (0.8.0 test: outdoors all three stood at the same place).
				std::array<int, kBearings> used{};
				for (std::size_t m = 0; m < n; ++m) {
					if (!std::isnan(g_state.roomAngle[m])) {
						for (int i = 0; i < kBearings; ++i) {
							if (std::abs(angleOf(i) - g_state.roomAngle[m]) < 1.0f) {
								++used[i];
							}
						}
					}
				}
				const auto score = [&](int i) {
					const float space = (std::min)(room(i), wanted);
					return space - 0.02f * std::abs(angleOf(i) - shot.angle) - (used[i] > 0 ? 3.0f : 0.0f);
				};
				std::ranges::sort(order, [&](int a, int b) { return score(a) > score(b); });
				float bestDistance = 0.0f;
				int   bestBearing = -1;
				bool  bestClear = false;
				for (std::size_t k = 0; k < order.size() && k < 4; ++k) {
					const int   i = order[k];
					const float d = std::clamp(room(i), 0.0f, wanted);
					if (d < 1.0f) {
						continue;  // ordered by score now, not by room: a later one can still have room
					}
					const float        a = eyeline + i * 2.0f * std::numbers::pi_v<float> / kBearings;
					const RE::NiPoint3 cam{ mid.x + std::cos(a) * d, mid.y + std::sin(a) * d, mid.z + (std::min)(shot.rise, g_state.roomRise) };
					const auto         toNpc = TestShot(a_npcHead, cam, a_playerHead, false);
					const auto         toYou = TestShot(a_playerHead, cam, a_npcHead, false);
					const bool         clear = toNpc.blockedAt < 0.0f && toYou.blockedAt < 0.0f;
					if ((clear && !bestClear) || (clear == bestClear && (bestBearing < 0 || score(i) > score(bestBearing)))) {
						bestDistance = d;
						bestBearing = i;
						bestClear = clear;
					}
				}
				const bool usable = bestBearing >= 0 && bestClear && bestDistance >= minShare * wanted;
				if (usable) {
					g_state.roomAngle[n] = angleOf(bestBearing);
					g_state.roomDistance[n] = bestDistance;
				}
				if (!a_log) {
					continue;
				}
				if (bestBearing < 0) {
					REX::INFO("Room shot {}: wants {:.1f} m back (people {:.0f}% of the picture's height); no room for it on this side", shot.name, wanted, 100.0f * share(wanted));
					summary += std::format("{}{} no room", summary.empty() ? "" : ", ", shot.name);
					continue;
				}
				REX::INFO("Room shot {}: wants {:.1f} m back (people {:.0f}% of the picture's height); best {:.1f} m at {:.0f} degrees off the line (people {:.0f}%), {}; {}",
					shot.name, wanted, 100.0f * share(wanted), bestDistance, angleOf(bestBearing), 100.0f * share(bestDistance),
					bestClear ? "both faces in clear view" : "a face is blocked from there", usable ? "available" : "not used");
				summary += std::format("{}{} {:.1f}/{:.0f} m{}", summary.empty() ? "" : ", ", shot.name, bestDistance, wanted, usable ? "" : " (no)");
			}
			if (a_log && Settings::Get().showMessages) {
				QueueHudMessage(std::format("Room: {:.0f} x {:.0f} m, {} | {}", along, across, roofed ? std::format("ceiling {:.1f} m", ceiling) : std::string{ "open sky" }, summary));
			}
		}

		// iExitStyle 1: the closing shot of the NPC alone (0.9.14), taken once per hold.
		void TakeClosingShot(const char* a_when)
		{
			g_state.closingDone = true;
			const char* name = nullptr;
			float       distance = 0.0f;
			if (const auto closing = Director::ClosingShot(!g_state.lastDirected, name, distance)) {
				g_state.lastPose = *closing;
				LensNow();
				g_shotDistance.store(distance, std::memory_order_relaxed);
				FocusOnShot(distance);
				REX::INFO("Exit style 1: closing shot of them alone ({}, {:.1f} m), {}", name ? name : "?", distance, a_when);
			} else {
				REX::INFO("Exit style 1: no closing shot (the shot on screen shows them alone, or none fits), {}", a_when);
			}
		}

		void DirectFrame()
		{
			const auto& s = Settings::Get();
			if (++g_hookCalls == 1) {
				REX::INFO("Dialogue camera update hook is running");
			}

			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!s.enabled) {
				return Skip("disabled in INI");
			}
			if (!camera) {
				return Skip("no PlayerCamera");
			}

			auto* speaker = Speaker();
			auto* player = RE::PlayerCharacter::GetSingleton();
			const int  stateIndex = CurrentCameraStateIndex(camera);
			const bool inDialogueState = stateIndex == static_cast<int>(RE::CameraState::kDialogue);

			if (g_pilotingShip.load(std::memory_order_acquire)) {
				return Skip("piloting a ship; leaving the game's camera alone");
			}
			// When the conversation ends, the game keeps its dialogue camera running for most of
			// a second before returning to gameplay. Hold our last shot through that instead of
			// flashing the vanilla dialogue view; the main thread ends the conversation the
			// moment the game leaves its dialogue camera.
			// 0.9.15: the game closes its dialogue menu (and the letterbox with it, which lives in
			// that menu) a couple of frames before it lets go of the speaker; the 0.9.14 clip showed
			// the last shot two frames without its bars before the closing shot. So the closing shot
			// comes as the menu closes, once it has been open in this conversation.
			if (g_state.active && g_state.lastPose && inDialogueState && s.exitStyle == 1 && s.director) {
				static const RE::BSFixedString dialogueMenu{ "DialogueMenu" };
				auto*                          ui = RE::UI::GetSingleton();
				const bool                     open = ui && ui->IsMenuOpen(dialogueMenu);
				if (open) {
					g_state.menuSeen = true;
				} else if (g_state.menuSeen && speaker) {
					if (!g_state.closingDone) {
						TakeClosingShot("as the dialogue menu closed");
					}
					if (Camera::ApplyRender(camera->cameraRoot.get(), *g_state.lastPose, 0.0f)) {
						return;
					}
				}
			}
			if (!speaker && g_state.active && g_state.lastPose && inDialogueState) {
				const auto now = std::chrono::steady_clock::now();
				if (!g_state.holdingExit) {
					g_state.holdingExit = true;
					g_state.holdStarted = now;
					REX::INFO("Speaker gone; holding the last shot until the game takes over (3 s at most)");
				}
				const float held = std::chrono::duration<float>(now - g_state.holdStarted).count();
				// iExitStyle 1 (0.9.14): when the game hands the camera back it swaps your body
				// back and turns the blur off, and the last shot showed you gone from it for a frame
				// or two (0.9.12 clips; the frame can't be drawn over: it's built before our hook
				// runs). End on the NPC alone instead, cut to as the last line ends.
				if (s.exitStyle == 1 && s.director && !g_state.closingDone) {
					TakeClosingShot("as the speaker went");
				}
				// iExitStyle 2 (0.9.14): cut back to your own view before the game takes over, so
				// nothing is left to change on screen when it does: from first person your body is
				// hidden first (as the game's own conversation view has it), your gameplay lens,
				// no blur.
				// 0.9.18: not seated in third person. Your view from before the conversation isn't
				// where the game's seated camera comes back (0.9.17 test at the bar: a second cut,
				// lower and closer, a moment after the hand-back), so the last shot stays and the
				// game's camera takes over in one cut.
				const bool seatedThird = g_state.seatedAtStart && !g_state.startedFirstPerson;
				// 0.9.48: from third person, no cut during the hold; the last shot stays and your view
				// comes on the frame the game takes over (End's switch frame). The 0.9.46 clip: your
				// character's pose changes over three frames as the game ends the conversation, and
				// the view sharpens (the game's conversation image effect goes), with the camera
				// still since the early cut; in vanilla the game's camera moves on that frame. Tried
				// as iExitStyle 3 in 0.9.47 (the user: cleaner, a clean exit); the standard now.
				const bool cutEarly = s.exitStyle == 2 && g_state.startedFirstPerson;
				if (cutEarly && !seatedThird && held >= s.exitCutSeconds && held < 3.0f) {
					const auto& view = g_state.startedFirstPerson ? g_firstPersonView : g_thirdPersonView;
					const int   which = g_state.startedFirstPerson ? 0 : 1;
					float       lens = g_state.startFov;
					if (lens < 40.0f) {
						lens = g_lastStartFov[which];  // 0.9.16: picked up again after a menu (the bar's drink): never saw it
					}
					if (lens < 40.0f) {
						lens = g_gameplayLens[which].load(std::memory_order_relaxed);
					}
					if (view) {
						const int k = g_state.exitCutFrames;
						if (k == 0) {
							g_state.exitCutAt = now;
							// From first person, your view turned to where your body faces (0.9.40). In
							// first person your view can sit a few degrees off your body's heading, and the
							// game takes over looking straight along your body; the view from before the
							// conversation showed the NPC shifting sideways at the hand-back. 0.9.39's log:
							// the game's view after it matched your body's heading every time (93.5 and 78.6
							// degrees), the view drawn was 0-5 degrees off it, and your body hadn't turned
							// (0.9.39 turned by your body's turn, which was none).
							auto* you = RE::PlayerCharacter::GetSingleton();
							// Third person (0.9.46), the same at heart: the game takes over with its camera
							// straight behind your body, and your view from before the conversation was
							// orbited off it (0.9.45 log: about 21 degrees in all four exits, your body
							// not turning): the camera swung round you as the game took over, which read
							// as your body jolting. The view is turned round your feet to behind your
							// body, as the game's camera will be.
							if (!g_state.startedFirstPerson) {
								TurnThirdPersonViewBehindYou();
							}
							if (g_state.startedFirstPerson && g_firstPersonView && you) {
								auto&       v = *g_firstPersonView;
								const float dx = v.lookAt.x - v.position.x, dy = v.lookAt.y - v.position.y;
								const float turn = std::remainder(you->GetAngle().z - std::atan2(dx, dy), 2.0f * std::numbers::pi_v<float>);
								if (std::isfinite(turn) && std::abs(turn) > 0.002f && std::abs(turn) < 0.6f) {
									const float c = std::cos(turn), sn = std::sin(turn);
									v.lookAt.x = v.position.x + dx * c + dy * sn;
									v.lookAt.y = v.position.y - dx * sn + dy * c;
									REX::INFO("Exit: your view turned {:+.1f} degrees, to where your body faces", turn * 57.29578f);
								}
							}
						}
						bool drawn = false;
						// 0.9.16: the 0.9.15 clips showed the order in which the camera move, the lens,
						// the blur and your body's hiding reach the screen varies by a frame from exit
						// to exit, so the cut is built to look right in any order:
						// - the lens is set on the camera with the move, and the game's lens update
						//   kept off it meanwhile (they can't land on different frames);
						// - from first person the camera lands 12 cm in front of your eyes and eases
						//   back over a quarter of a second, and your body is hidden from the third
						//   frame: while it's there, the camera is in front of your face;
						// - the blur goes off from the second frame (your view a frame soft at most,
						//   rather than the last shot a frame sharp).
						Camera::Pose pose = *view;
						if (g_state.startedFirstPerson) {
							const float t = std::clamp(std::chrono::duration<float>(now - g_state.exitCutAt).count() / 0.25f, 0.0f, 1.0f);
							const float ahead = 0.12f * (1.0f - t * t * (3.0f - 2.0f * t));
							RE::NiPoint3 dir{ pose.lookAt.x - pose.position.x, pose.lookAt.y - pose.position.y, pose.lookAt.z - pose.position.z };
							const float  len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
							if (len > 1e-4f && ahead > 0.0f) {
								const RE::NiPoint3 step{ dir.x / len * ahead, dir.y / len * ahead, dir.z / len * ahead };
								pose.position = { pose.position.x + step.x, pose.position.y + step.y, pose.position.z + step.z };
								pose.lookAt = { pose.lookAt.x + step.x, pose.lookAt.y + step.y, pose.lookAt.z + step.z };
							}
						}
						drawn = Camera::ApplyRender(camera->cameraRoot.get(), pose, 0.0f, false);
						if (drawn && lens >= 40.0f) {
							g_cutOwnsLens.store(true, std::memory_order_relaxed);
							g_state.cutLens = 0.0f;  // a shot after this puts its own lens back on (0.9.51)
							// 0.9.17: through the game's own set-FOV, not our frustum maths: 0.9.16's
							// SetRenderLens(94) came out much narrower than the game's 94 (the clip:
							// your view zoomed in about 1.8 times, then widening at the hand-back).
							SetGameLens(lens);
						}
						if (k >= 1) {
							g_shotDistance.store(0.0f, std::memory_order_relaxed);
							FocusOnShot(0.0f);
						}
						if (g_state.startedFirstPerson && k >= 2) {
							g_wantRevealPlayer = false;
							g_wantHidePlayer = true;
							Visibility::HidePlayer();
						}
						if (drawn) {
							++g_state.exitCutFrames;
							if (!g_state.exitCut) {
								g_state.exitCut = true;
								REX::INFO("Exit style 2: cut to your {} view {:.2f} s after the last line (lens {:.1f}{})",
									g_state.startedFirstPerson ? "first-person" : "third-person", held, lens,
									g_state.startedFirstPerson ? "; 12 cm ahead easing back, body hidden from frame 3, blur off from frame 2" : "; blur off from frame 2");
							}
							return;
						}
					}
				}
				// Keep the last shot until the game leaves its dialogue camera, then cut straight
				// to the player's view: first person (the first-person hook cuts there) and, since
				// 0.7.6, third person too.
				const bool holdToEnd = held < 3.0f && (g_state.startedFirstPerson ? g_firstPersonView.has_value() : true);
				if (holdToEnd && Camera::ApplyRender(camera->cameraRoot.get(), *g_state.lastPose, 0.0f)) {
					return;
				}
				// Third-person conversations: the game would now show its eye-level dialogue view
				// for about half a second before going back to third person. Show the third-person
				// view the player had before the conversation instead, until the game gets there.
				if (!g_state.startedFirstPerson && g_thirdPersonView && held < 3.0f &&
					Camera::ApplyRender(camera->cameraRoot.get(), *g_thirdPersonView, 0.0f)) {
					if (!g_state.loggedReturnPose) {
						g_state.loggedReturnPose = true;
						REX::INFO("Showing the saved third-person view until the game leaves its dialogue camera");
					}
					return;
				}
			}
			// 1.1.2 (players' reports on Nexus: a crash on talking through the intercom in Akila's bank
			// hostage quest; a crash or a hang in a mod's quest whose conversation turns to a dartboard):
			// the one talking isn't a person but an object (an intercom, a terminal, a sign). The shots
			// are built around a person's head, and what follows reads a person's seat, race, voice and
			// face, which an object doesn't have (the reads went into whatever lay past its record). So
			// the game's own camera keeps the conversation, to its end.
			static bool objectSpoke = false;
			// 1.2.0 (code review): and forgotten after a pause in these updates (a conversation that
			// ended without a frame with no speaker would otherwise leave the next one, with a
			// person, to the game's camera).
			static auto objectSeenAt = std::chrono::steady_clock::time_point{};
			if (objectSpoke && std::chrono::steady_clock::now() - objectSeenAt > 1s) {
				objectSpoke = false;
			}
			if (objectSpoke) {
				objectSeenAt = std::chrono::steady_clock::now();
			}
			if (!speaker || !player || speaker == player) {
				objectSpoke = false;
				return Skip(std::format("no dialogue speaker (camera state {}, speaker {:p})", stateIndex, static_cast<void*>(speaker)));
			}
			if (!speaker->IsActor() || objectSpoke) {
				if (!objectSpoke) {
					objectSpoke = true;
					objectSeenAt = std::chrono::steady_clock::now();
					std::uint32_t type = 0, id = 0;
					const char*   editorId = nullptr;
					const auto    base = speaker->GetBaseObject();
					ReadFormInfo(reinterpret_cast<std::uintptr_t>(base.get()), type, id, editorId);
					REX::INFO("Speaker {:08X} isn't a person (form type {}, base {:08X} '{}'): the game's camera keeps this conversation",
						speaker->GetFormID(), std::to_underlying(speaker->GetFormType()), id, editorId ? editorId : "");
				}
				return Skip("the speaker isn't a person (an intercom or another object); the game's camera keeps the conversation");
			}
			if (!inDialogueState) {
				// Not fatal: the hook only runs while the dialogue camera updates, so a state
				// mismatch most likely means our enum is off for this game version. Log it and
				// keep going so the test build still tells us whether placement works.
				if (g_state.framesThisConversation == 0) {
					REX::WARN("Camera state is {} (expected {} for dialogue); continuing anyway", stateIndex, static_cast<int>(RE::CameraState::kDialogue));
					g_startedOutsideDialogueAt = std::chrono::steady_clock::now();
				}
			}
			g_lastSkipReason.clear();
			// Back in the dialogue camera after the body rebuild. The camera root still reports
			// the third-person position for a couple of frames after the switch (measured in
			// 0.3.22: 1.7 m behind the eyes), while the picture is already drawn from the eyes;
			// placing the shot against the reported root put it 1.7 m too far forward for two
			// frames. Keep using the predicted root until the reported one has caught up.
			const Camera::Pose* predictedRoot = nullptr;
			if (g_repair.pendingMode == 17 && inDialogueState && g_repair.pendingRoot) {
				const auto actual = Camera::PoseOf(camera->cameraRoot.get());
				const auto& p = *g_repair.pendingRoot;
				bool        caughtUp = false;
				if (actual) {
					const float dx = actual->position.x - p.position.x, dy = actual->position.y - p.position.y, dz = actual->position.z - p.position.z;
					caughtUp = dx * dx + dy * dy + dz * dz < 0.3f * 0.3f;
				}
				const bool expired = std::chrono::steady_clock::now() - g_repair.pendingSince > 400ms;
				if (caughtUp || expired) {
					g_repair.pendingMode = -1;
				} else {
					predictedRoot = &p;
				}
			}

			if (!g_state.active) {
				Begin();
			}

			const auto now = std::chrono::steady_clock::now();
			const float delta = std::chrono::duration<float>(now - g_state.lastFrame).count();
			g_state.lastFrame = now;
			++g_state.framesThisConversation;
			// The game keeps drawing with the gameplay field of view (about 94 degrees) for the
			// first frame or few of a conversation before switching to its narrow dialogue
			// one (about 30). Measured in 0.3.31: one frame from third person, three from
			// first person. A conversation shot drawn that wide flashes on screen, so on those
			// frames we show the view the player had just before instead.
			float gameFov = 0.0f;
			SafeCopy(&gameFov, reinterpret_cast<std::uint8_t*>(camera) + kPlayerCameraFovOffset, sizeof(float));
			// The gameplay lens still on the camera (a conversation's first frames, 0.9.4). Not the
			// lens this mod put on (0.9.57): shots with a lens over 60 degrees (MediumPlayer's 62, the
			// two-shots) passed for it, so a cut away from them skipped the lens set with the camera,
			// and the new shot's first frame or two came out through the old lens (the 0.9.56 cut
			// timing trace: three cuts from MediumPlayer, the old 62 degrees left on until the game's
			// own lens update, which runs every other frame).
			const float ourLens = g_lensWanted.load(std::memory_order_relaxed);
			const bool  wideFrame = gameFov > 60.0f && gameFov < 170.0f && !(ourLens >= 10.0f && std::abs(gameFov - ourLens) < 0.5f);
			if (wideFrame && g_state.startFov <= 0.0f) {
				Camera::RememberGameplayFrustum(camera->cameraRoot.get());
				g_state.startFov = gameFov;
				g_lastStartFov[g_state.startedFirstPerson ? 0 : 1] = gameFov;
			}
			if (s.debugLog && g_conversationNumber <= 40 && g_state.framesThisConversation <= 12) {
				REX::INFO("FOV frame {} (+{} ms): game's field of view {:.2f}{}", g_state.framesThisConversation,
					std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_state.started).count(), gameFov,
					wideFrame ? "; showing the gameplay view" : "");
			}

			auto npcHead = Camera::HeadPosition(speaker);
			auto playerHead = Camera::HeadPosition(player);
			if (!npcHead || !playerHead) {
				LogFailure("head position unavailable; leaving vanilla camera");
				return;
			}
			// Small speakers (robots and the like): the shots are built around a head at
			// human height and would miss them, so leave the game's own camera on them.
			if (g_state.framesThisConversation == 1) {
				const float height = npcHead->z - speaker->GetPosition().z;
				// 1.0 (the log of the user's last test: Karl Fielding, a man, taken for a robot with
				// his head 0.76 m above his feet, and left to the game's camera): someone sitting
				// isn't small, however low the seat.
				const bool sitting = OnFurniture(static_cast<RE::Actor*>(speaker));
				g_state.smallSpeaker = !Camera::HasHeadBone(speaker) || (height < s.minSpeakerHeight && !sitting);
				if (height < s.minSpeakerHeight && s.debugLog) {
					const auto* race = static_cast<RE::Actor*>(speaker)->race;
					const char* raceId = race ? race->GetFormEditorID() : nullptr;
					REX::INFO("Low head: {:.2f} m above their feet; {}; race {:08X} '{}'", height, sitting ? "sitting on something, so not a small speaker" : "not sitting on anything",
						race ? race->formID : 0u, raceId ? raceId : "");
				}
				g_state.largeSpeaker = !g_state.smallSpeaker && s.largeSpeakerHeight > 0.0f && height >= s.largeSpeakerHeight;
				if (g_state.largeSpeaker) {
					REX::INFO("Large speaker: head {:.2f} m above their feet (fLargeSpeakerHeightNpc {:.2f}); shots of you keep to {:.0f} degrees off the line or wider, the plain one included",
						height, s.largeSpeakerHeight, s.largeSpeakerAngle);
				}
				if (g_state.smallSpeaker) {
					REX::INFO("Speaker {} (head bone {}, {:.2f} m tall); leaving the game's camera on this conversation",
						Camera::HasHeadBone(speaker) ? "is short" : "has no head bone", Camera::HasHeadBone(speaker) ? "found" : "missing", height);
					g_state.needsBodyRepair = false;
				}
				// Quest scenes (someone walks up and starts talking, several people taking turns):
				// the game directs its own camera there, so leave it to the game from the start.
				bool        speakerInScene = false, playerInScene = false;
				// The scene's actions are listed once: for your scene, and for the speaker's when
				// it's a different one (0.9.20, logging only).
				const bool  sameScene = CurrentSceneUnsafe(speaker) == CurrentSceneUnsafe(player);
				const auto  speakerScene = SceneLabel(speaker, speakerInScene, !sameScene);
				const auto  playerScene = SceneLabel(player, playerInScene, true);
				const char* name = speaker->GetDisplayFullName();
				REX::INFO("Scene check: speaker '{}' {:08X}: {}; you: {}", name ? name : "", speaker->formID, speakerScene, playerScene);
				// Only quest scenes the player takes part in. Everyday background scenes (people
				// chatting, a receptionist's greeting) are named "Dialogue..." in the game's data and
				// keep this mod's camera, as do scenes the speaker is in without you.
				// Crew recruits (CREW_Generic_Recruit and the like) are everyday chats too.
				const auto sceneName = playerScene.substr(0, playerScene.find("; quest"));  // the scene's own name, not its quest's
				NoteCharGenScene(CurrentSceneUnsafe(speaker));
				NoteCharGenScene(CurrentSceneUnsafe(player));
				if (!g_state.smallSpeaker && g_beforeCharGen.load(std::memory_order_relaxed)) {
					g_state.handedBack = true;
					g_state.needsBodyRepair = false;
					g_lensActive.store(false, std::memory_order_relaxed);
					REX::INFO("Before character creation: leaving the game's camera on this conversation");
				}
				const bool ambient = sceneName.find("'Dialogue") != std::string::npos || sceneName.find("'CREW_") != std::string::npos;
				if (!g_state.smallSpeaker && !g_state.handedBack && s.gameCameraInScenes && playerInScene && !ambient) {
					g_state.handedBack = true;
					g_state.needsBodyRepair = false;
					g_lensActive.store(false, std::memory_order_relaxed);  // 0.9.38: not even a frame through filming's lens (the 0.9.37 log: 50 for 29.6)
					REX::INFO("Quest scene: leaving the game's camera on this conversation");
				}
				g_state.backgroundScene = speakerInScene && !g_state.handedBack;
				g_state.questScene = playerInScene && !ambient;  // 0.9.72: merchants filmed with the shot library in it
				if (!g_state.smallSpeaker && !g_state.handedBack) {
					DecidePlainShots(static_cast<RE::Actor*>(speaker), height, true);
				}
			}
			// Who is speaking: in scenes the line can pass to someone else mid-conversation.
			if (speaker->formID != g_state.speakerId) {
				if (g_state.speakerId != 0) {
					const auto  feet = speaker->GetPosition();
					const auto  pf = player->GetPosition();
					const float dx = feet.x - pf.x, dy = feet.y - pf.y;
					const char* name = speaker->GetDisplayFullName();
					REX::INFO("Speaker changed (frame {}): {:08X} -> {:08X} '{}', {:.2f} m from you", g_state.framesThisConversation, g_state.speakerId, speaker->formID,
						name ? name : "", std::sqrt(dx * dx + dy * dy));
				}
				if (g_state.speakerId != 0 && !g_state.smallSpeaker && !g_state.handedBack) {
					DecidePlainShots(static_cast<RE::Actor*>(speaker), npcHead->z - speaker->GetPosition().z, false);
					// 0.9.67: the shot on them now frames the new speaker, a cut on screen; a new angle
					// or a wider shot waits as after any other (the log: a wider shot 0.1 s later).
					// 0.9.69: not counted as a cut for their emotion close-up or a reaction, which
					// come at the line's start (0.9.68: an emotion close-up 0.7 s after the turn).
					g_state.speakerChangedAt = now;
					// 1.0: the new speaker's head from this frame, not glided to. The head is
					// followed smoothly (fFollowSmoothing, 0.35 s), snapping only for 2 m or more,
					// so with two speakers closer than that the framing slid from the last one's
					// head to the new one's for about a second after the cut, and the spot predicted
					// for the game's camera was worked out from the wrong head (the release-candidate
					// test: Emma Wilcox and Sarah at one table, a messy cut to Sarah; the prediction
					// 0.5 m off, against 1-8 cm with speakers further apart).
					g_state.smoothNpcHead.reset();
					g_state.slackNpcHead.reset();
					g_state.restNpcHead.reset();
					g_state.lastRawNpcHead.reset();
					g_state.npcHeadSpeed = 0.0f;
					g_state.npcHeadBusy = false;
					g_state.rootBeforeChange = g_state.lastReportedRoot;
					g_state.rootWatch = 0;
					g_state.rootLearned = false;
					if (g_state.subject == Subject::kNpc) {
						g_state.reaimAt = now;
						if (s.director && !g_state.plainShots) {
							Director::NoteSpeakerChange(now);
						}
					}
				}
				g_state.speakerId = speaker->formID;
			}

			if (g_state.smallSpeaker || g_state.handedBack) {
				// The game's own camera throughout. From first person, keep the player hidden (the
				// game's camera is at their eyes); from third person, leave visibility to the game,
				// so nothing pops in when it ends.
				Camera::RestoreRender();
				if (g_state.startedFirstPerson) {
					g_wantHidePlayer = true;
					Visibility::HidePlayer();
				}
				return;
			}

			float rawPlayerHeadHeight = 0.0f;

			// The heads as smoothed but before the dead band: what iCameraSway lets the camera
			// follow (the "handheld" part of the motion).
			RE::NiPoint3 npcSwayHead{}, playerSwayHead{};
			// Follow the heads through a short low-pass filter instead of frame by frame. Raw
			// bone positions are sampled mid-animation on a worker thread, so tracking them
			// directly made the picture vibrate when someone walked; this also steadies the
			// shot against idle head bob. Large jumps (teleports, body rebuild) snap.
			{
				const float k = 1.0f - std::exp(-(std::clamp(delta, 0.0f, 0.1f)) / (std::max)(s.followSmoothing, 0.001f));
				// How fast the speaker's head moves (smoothed over about 0.3 s). Walking makes the
				// head bob with each step; follow it more steadily then (0.4.20).
				{
					const float dt = std::clamp(delta, 0.0f, 0.1f);
					if (g_state.lastRawNpcHead && dt > 0.0f) {
						const float mx = npcHead->x - g_state.lastRawNpcHead->x, my = npcHead->y - g_state.lastRawNpcHead->y, mz = npcHead->z - g_state.lastRawNpcHead->z;
						const float step = std::sqrt(mx * mx + my * my + mz * mz);
						if (step < 0.5f) {
							const float a = 1.0f - std::exp(-dt / 0.3f);
							g_state.npcHeadSpeed += (step / dt - g_state.npcHeadSpeed) * a;
						}
					}
					g_state.lastRawNpcHead = *npcHead;
					const bool busy = g_state.npcHeadBusy ? g_state.npcHeadSpeed > s.busyHeadSpeed * 0.6f : g_state.npcHeadSpeed > s.busyHeadSpeed;
					if (g_state.npcHeadBusy) {
						g_state.busySeconds += dt;
					}
					if (busy != g_state.npcHeadBusy) {
						g_state.npcHeadBusy = busy;
						if (busy) {
							++g_state.busySwitches;
						}
						if (s.debugLog) {
							REX::INFO("Speaker's head {} ({:.2f} m/s): following with {:.2f} s of smoothing", busy ? "moving fast" : "settled", g_state.npcHeadSpeed,
								busy ? s.busyFollowSmoothing : s.followSmoothing);
						}
					}
				}
				const float kNpc = g_state.npcHeadBusy ?
				                       1.0f - std::exp(-(std::clamp(delta, 0.0f, 0.1f)) / (std::max)(s.busyFollowSmoothing, 0.001f)) :
				                       k;
				auto follow = [](std::optional<RE::NiPoint3>& a_state, const RE::NiPoint3& a_raw, float a_k) {
                    if (!a_state) {
                        a_state = a_raw;
                    } else {
                        const float dx = a_raw.x - a_state->x, dy = a_raw.y - a_state->y, dz = a_raw.z - a_state->z;
                        if (dx * dx + dy * dy + dz * dz > 4.0f) {
                            a_state = a_raw;
                        } else {
                            a_state->x += dx * a_k;
                            a_state->y += dy * a_k;
                            a_state->z += dz * a_k;
                        }
                    }
                    return *a_state;
				};
				if (g_state.framesThisConversation == 1) {
					REX::INFO("Head heights: npc {:.3f}, player {:.3f} (difference {:+.3f} m)", npcHead->z, playerHead->z, playerHead->z - npcHead->z);
				}
				rawPlayerHeadHeight = playerHead->z - player->GetPosition().z;
				if (g_state.bodyReady && rawPlayerHeadHeight >= kStandingHeadHeight && rawPlayerHeadHeight < 2.2f) {
					g_standingHeadHeight = rawPlayerHeadHeight;
				}
				// Until the first-person body has been rebuilt, the head bone sits lower and
				// jumps when the rebuild happens, which made the camera (placed relative to it)
				// swing. Use where the head will be instead: standing height above the feet.
				if (g_state.startedFirstPerson && !g_state.bodyReady) {
					auto feet = player->GetPosition();
					feet.z += g_standingHeadHeight;
					playerHead = feet;
				}
				npcHead = follow(g_state.smoothNpcHead, *npcHead, kNpc);
				playerHead = follow(g_state.smoothPlayerHead, *playerHead, k);
				// Dead band (0.6.1, CCC's face framing): the framed point only moves once the head
				// has gone further than fFaceDeadband from it, so idle sway and the bob of
				// someone working at a bench don't move the camera; leaning and walking do.
				npcSwayHead = *npcHead;
				playerSwayHead = *playerHead;
				if (s.faceDeadband > 0.0f) {
					auto slack = [band = s.faceDeadband](std::optional<RE::NiPoint3>& a_held, const RE::NiPoint3& a_live) {
						if (!a_held) {
							a_held = a_live;
						} else {
							const float dx = a_live.x - a_held->x, dy = a_live.y - a_held->y, dz = a_live.z - a_held->z;
							const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
							if (dist > band) {
								const float f = (dist - band) / dist;
								a_held->x += dx * f;
								a_held->y += dy * f;
								a_held->z += dz * f;
							}
						}
						return *a_held;
					};
					npcHead = slack(g_state.slackNpcHead, *npcHead);
					playerHead = slack(g_state.slackPlayerHead, *playerHead);
					// iCameraSway: put that share of the small head motion back (0 = steady, 100 =
					// the camera follows the heads exactly, as in 0.6.0). 0.6.1-0.6.2 applied the
					// percentage only to the angle, after the dead band had already removed most
					// of the motion, so even 100% hardly swayed.
					const float w = std::clamp(Director::CameraSway(), 0, 100) / 100.0f;
					npcHead = RE::NiPoint3{ npcHead->x + (npcSwayHead.x - npcHead->x) * w, npcHead->y + (npcSwayHead.y - npcHead->y) * w,
						npcHead->z + (npcSwayHead.z - npcHead->z) * w };
					playerHead = RE::NiPoint3{ playerHead->x + (playerSwayHead.x - playerHead->x) * w, playerHead->y + (playerSwayHead.y - playerHead->y) * w,
						playerHead->z + (playerSwayHead.z - playerHead->z) * w };
				}
				// 1.0 (the user): someone sitting sways with the camera as before, but only so far.
				// Leaning on a table and back (your character's seated idle at the Wilcox table)
				// went past the dead band, so the camera followed the whole lean. The framed point
				// now stays within fSeatedSwayCap of where the head rests up and down, and half that
				// sideways (the user's second test: the side-to-side sway the one still noticeable;
				// a head moving sideways also turns the line between the two people, which every
				// shot is set from, so it shows more); the rest point follows the head over a few
				// seconds, so a new posture is taken up gently.
				if (s.seatedSwayCap > 0.0f) {
					const float dt = std::clamp(delta, 0.0f, 0.1f);
					const float capUp = s.seatedSwayCap, capSide = s.seatedSwayCap * 0.5f;
					auto cap = [&](std::optional<RE::NiPoint3>& a_rest, const RE::NiPoint3& a_point, bool& a_logged, const char* a_who) {
						if (!a_rest) {
							a_rest = a_point;
							return a_point;
						}
						float dx = a_point.x - a_rest->x, dy = a_point.y - a_rest->y, dz = a_point.z - a_rest->z;
						if (dx * dx + dy * dy + dz * dz > 1.0f) {  // a jump (a new speaker, a teleport): start again from here
							a_rest = a_point;
							return a_point;
						}
						const float a = 1.0f - std::exp(-dt / kSeatedRestSeconds);
						a_rest->x += dx * a;
						a_rest->y += dy * a;
						a_rest->z += dz * a;
						dx = a_point.x - a_rest->x;
						dy = a_point.y - a_rest->y;
						dz = a_point.z - a_rest->z;
						const float side = std::sqrt(dx * dx + dy * dy);
						if (side <= capSide && std::abs(dz) <= capUp) {
							return a_point;
						}
						if (!a_logged && s.debugLog) {
							a_logged = true;
							REX::INFO("Seated sway: {} leaning {:.0f} cm sideways, {:.0f} cm up or down from where the head rests; the camera follows {:.0f} and {:.0f} cm at most",
								a_who, side * 100.0f, std::abs(dz) * 100.0f, capSide * 100.0f, capUp * 100.0f);
						}
						const float f = side > capSide ? capSide / side : 1.0f;
						return RE::NiPoint3{ a_rest->x + dx * f, a_rest->y + dy * f, a_rest->z + std::clamp(dz, -capUp, capUp) };
					};
					if (OnFurniture(static_cast<RE::Actor*>(speaker))) {
						npcHead = cap(g_state.restNpcHead, *npcHead, g_state.seatedCapLoggedNpc, "the speaker");
					} else {
						g_state.restNpcHead.reset();
					}
					if (OnFurniture(player)) {
						playerHead = cap(g_state.restPlayerHead, *playerHead, g_state.seatedCapLoggedPlayer, "you");
					} else {
						g_state.restPlayerHead.reset();
					}
				}
			}

			if (g_repair.stage == RepairStage::kSettle) {
				++g_repair.settleFrames;
			}

			// Each line the NPC starts (read once per line): its expression tag (emotion
			// close-ups), whether it answers a persuasion's outcome or a skill check (the
			// persuasion beat), and whether it's shown on you listening (a reaction shot).
			{
				const bool talkingNow = speaker->IsTalking();
				// The end of one of their lines (or of a part of it: below).
				const auto endLine = [&]() {
						g_state.lineBeat = false;
						// How long the line really lasted, to check the 14-characters-a-second guess
						// reactions are planned with (0.8.3).
						if (s.debugLog && !g_state.lastLineText.empty()) {
							const float lasted = std::chrono::duration<float>(now - g_state.lineStart).count();
							if (lasted > 0.3f) {
								REX::INFO("Line length: {} characters, {:.1f} s ({:.1f} characters a second; the guess is 14)", g_state.lastLineText.size(), lasted,
									static_cast<float>(g_state.lastLineText.size()) / lasted);
							}
						}
						// 0.8.5: their talking adds to the time the camera has been on them without a
						// cut to you; a reaction (it lasts the line) ends here, with the line.
						const float lastedNow = std::chrono::duration<float>(now - g_state.lineStart).count();
						// 0.8.9 test: a long line's reaction (on you for its first 4 s) had ended by the
						// line's end, so it didn't count as shown: the time on them went on adding
						// up (16, 24, 36 s) and the next four lines were all reactions.
						const bool shown = g_state.reactionShownLine;
						g_state.reactionShownLine = false;
						if (shown || g_state.replyBeat) {
							g_state.monoSeconds = 0.0f;  // (their answer to a persuasion doesn't count towards a reaction)
						} else if (lastedNow > 0.0f && lastedNow < 60.0f) {
							g_state.monoSeconds += lastedNow;  // (a reaction planned for later in the line that never came counts as time on them)
						}
						g_state.reactionActive = false;
						g_state.reactionCloseUp = false;
				};
				// 0.8.3 test: several of their lines can play back to back without the game ever
				// reporting a pause (one record, several responses: 74 characters "lasting" 38 s).
				// A new subtitle while they keep talking is a new line too.
				bool newPart = false;
				if (talkingNow && g_state.speakerWasTalking && !g_state.reactionPending && now - g_state.lineStart > 800ms && !g_state.lastLineText.empty()) {
					if (auto* actor = static_cast<RE::Actor*>(speaker); actor->currentProcess && actor->currentProcess->high) {
						const char* raw = actor->currentProcess->high->strVoiceSubtitle.c_str();
						newPart = raw && *raw && g_state.lastLineText != raw;
					}
					if (newPart) {
						if (s.debugLog) {
							REX::INFO("Line: a new line while they keep talking (a new subtitle)");
						}
						endLine();
					}
				}
				if (talkingNow && (!g_state.speakerWasTalking || newPart)) {
					// Their answer: your tagged choice's close-up is over (0.8.16), unless it's being shown
					// over its start (0.9.23).
					if (now >= g_state.choiceInsertUntil) {
						g_state.choiceCloseUp = false;
					}
					g_lineSerial.fetch_add(1, std::memory_order_acq_rel);
					++g_state.npcLinesStarted;
					// An emotion close-up: a line tagged with one of sCloseUpEmotions, iCloseUpChance
					// of the time (0.8.3: every expression but Neutral and Friendly, at 67%). A line
					// that rolls no is an ordinary line (it can be a reaction).
					{
						const auto emotion = LineEmotion(static_cast<RE::Actor*>(speaker));
						int        chance = 0;
						// The preset's own (0.8.13): none in CCC's Standard and Room, strong lines
						// only in Close (CCC's "full intensity"), every tier in CCC SF's.
						const int  mode = Director::EmotionCloseUps();
						int        tier = mode != 0 ? CloseUpTier(emotion, &chance) : 0;
						if (mode == 3 && tier != 3) {
							tier = 0;
						}
						const bool listed = tier > 0;
						const bool rolled = listed && std::uniform_int_distribution<int>{ 0, 99 }(g_reactionRng) < chance;
						// 0.8.7 test: two emotion lines in a row held one close-up for 17 s, the due
						// reaction waiting at the second. When the last line was a regular close-up
						// on screen at least fShortestHold, this one carries it on with no new cut,
						// so a due reaction can take it like any line.
						// (monoSeconds > 0: no turn of yours or reaction since, which cut away.)
						const bool wasCloseUp = g_state.lineIntense && !g_state.lineExtreme && g_state.monoSeconds > 0.0f &&
						                        std::chrono::duration<float>(now - g_state.lineStart).count() >= Director::ShortestHold();
						// An extreme close-up holds one line only (0.8.9): the line after one, on the
						// camera without a cut since, is never an extreme one too.
						const bool afterExtreme = g_state.lineIntense && g_state.lineExtreme && g_state.monoSeconds > 0.0f;
						g_state.lineIntense = rolled;
						// Extreme or not decided here (0.8.3), so a reaction knows not to interrupt it.
						g_state.lineExtreme = rolled && !afterExtreme && std::uniform_int_distribution<int>{ 0, 99 }(g_reactionRng) < Director::ExtremeCloseUpChanceNpc();
						g_state.closeUpGoesOn = rolled && wasCloseUp && !g_state.lineExtreme;
						if (listed && !rolled && s.debugLog) {
							REX::INFO("Emotion close-up: '{}' line ({}), the {}% roll said no", emotion, tier == 3 ? "strong" : tier == 2 ? "medium" : "mild", chance);
						}
					}
					g_state.lineStart = now;
					// The opening shot from your eyes ends with their next line once your body is
					// built: a cut at the edge of a line, to the director's shot (0.9.1).
					if (g_state.povNpcShot && g_state.bodyReady && g_state.lineStart - g_state.started > 300ms) {
						g_state.povNpcShot = false;
					}
					g_state.lineBeat = false;
					// 0.8.17 test: after the persuasion was won, Sieghart's whole 23 s reply stayed on
					// him and you were barely seen. With reaction shots on (CCC SF's presets), the
					// hold covers their answer and the line after it (the verdict); the next line is
					// you, reacting. CCC's presets hold the whole reply, as CCC does.
					if (g_state.replyBeat && ++g_state.beatLines >= 3 && Director::ReactionShots()) {
						g_state.replyBeat = false;
						g_state.afterBeat = true;
						REX::INFO("Persuasion beat: held for their answer and the verdict; now you, reacting");
					}
					g_state.reactionActive = false;
					g_state.reactionCloseUp = false;
					g_state.reactionPending = true;
				}
				// Reaction shots (CCC; rules since 0.8.5 below). The subtitle text is only there a
				// moment after the line starts (0.7.1 never saw it at the start), so this waits up
				// to half a second for it to change.
				if (talkingNow && g_state.reactionPending) {
					std::string text;
					if (auto* actor = static_cast<RE::Actor*>(speaker); actor->currentProcess && actor->currentProcess->high) {
						if (const char* raw = actor->currentProcess->high->strVoiceSubtitle.c_str()) {
							text = raw;
						}
					}
					const bool fresh = !text.empty() && text != g_state.lastLineText;
					// 0.7.11 test: the decision came before your face was set for this line, so a close-up
					// of you followed the previous line's face. Wait for it (at most 0.8 s).
					const auto faceAt = std::chrono::steady_clock::time_point{ std::chrono::steady_clock::duration{ g_faceLineAt.load(std::memory_order_acquire) } };
					const bool faceReady = !s.playerFace || faceAt >= g_state.lineStart - 150ms || now - g_state.lineStart > 800ms;
					if ((fresh || now - g_state.lineStart > 500ms) && faceReady) {
						g_state.reactionPending = false;
						if (fresh) {
							g_state.lastLineText = text;
						}
						const bool afterBeat = std::exchange(g_state.afterBeat, false);
						if (fresh && Director::ReactionShots() && s.director && s.shotMode == ShotMode::kFollowSpeaker && g_state.bodyReady &&
							!g_state.lineBeat && !g_state.replyBeat && !(g_state.choiceCloseUp && now < g_state.choiceInsertUntil)) {
							// 0.8.5, reactions break the monotony of long stretches: once the camera
							// has been on them for fReactionAfterSecondsPlayer of their talking without
							// a cut to you, a reaction is due (iReactionChancePlayer of the time; a no
							// waits another stretch). It's taken by the next line that suits it: one
							// that starts here and lasts fReactionLineMinSecondsPlayer to
							// fReactionLineMaxSecondsPlayer (guessed from the subtitle, about 14
							// characters a second), not an emotion close-up line. It lasts the whole
							// line, so the cuts are at the line's edges, never in the middle (0.8.4
							// test: some reactions were too abrupt). Then the time starts again.
							const float lineSeconds = static_cast<float>(text.size()) / 14.0f;
							const float reactionAfter = Director::ReactionAfterSeconds();  // the preset's own (0.8.15)
							const float onThem = g_state.monoSeconds;
							const auto  secs = [](float a_seconds) {
								return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(a_seconds));
							};
							const auto take = [&](bool a_intoCloseUp, float a_from, float a_hold = -1.0f) {
								// 0.8.6: a close-up of you by your expression's tier (the same lists as theirs):
								// iCloseUpChanceMildPlayer 25%, ...Medium 40%, ...Strong 100% (0.8.9; were 30 and 50).
								const std::string face = s.playerFace && g_playerFaceShown.load(std::memory_order_acquire) ? Face::Shown() : std::string{};
								int               faceChance = 0;
								const int         faceTier = face.empty() ? 0 : CloseUpTier(face, &faceChance, true);
								const bool        closeUp = faceTier > 0 && std::uniform_int_distribution<int>{ 0, 99 }(g_reactionRng) < faceChance;
								REX::INFO("Reaction shot: '{}' ({:.1f} s) shown on you {}{}", text.substr(0, 60), lineSeconds,
									closeUp ? std::format("close (your {} expression, {})", faceTier == 3 ? "strong" : faceTier == 2 ? "medium" : "mild", face) :
									          face.empty() ? std::string{ "listening" } : std::format("listening ({}, the {}% roll said no or no tier)", face, faceChance),
									a_intoCloseUp ? std::format(", {:.1f} s into their emotion close-up", a_from) :
									a_hold > 0.0f ? std::format(", its first {:.1f} s (a long line), then back to them", a_hold) : std::string{});
								g_state.reactionOwed = false;
								g_state.reactionActive = true;
								g_state.reactionCloseUp = closeUp;
								g_state.reactionFrom = g_state.lineStart + secs(a_from);
								g_state.reactionOnAt = {};
								g_state.reactionHold = a_hold;  // < 0: to the end of the line
								g_reactionStarted.store(true, std::memory_order_release);
							};
							if (afterBeat) {
								// Right after the hold on a persuasion's answer (0.8.18): you, on this
								// line, whatever it is; a long one only for its first part.
								const float longest = s.reactionLongLineHold > 0.0f ? s.reactionLineMax + 1.0f : s.reactionLineMax;
								take(false, 0.0f, lineSeconds > longest && s.reactionLongLineHold > 0.0f ? s.reactionLongLineHold : -1.0f);
							} else if (g_state.lineIntense && !g_state.closeUpGoesOn) {
								// An emotion close-up is part of the stretch on them (0.8.5): the
								// reaction cuts into a regular one when the time on them reaches
								// fReactionAfterSecondsPlayer during it, and stays to the end of the line
								// (the rest has to suit). Never an extreme close-up; and one that was
								// already due before the line waits for the next line, so the close-up
								// isn't cut away from at once.
								if (!g_state.lineExtreme && !g_state.reactionOwed && onThem < reactionAfter) {
									const float crossAt = reactionAfter - onThem;
									const float onYou = lineSeconds - crossAt;
									// 0.8.5 test: the 7 s came 0.4 s into a close-up, a cut away at once.
									// Within its minimum time on screen (fShortestHold), the reaction
									// waits for the next line instead, as one already due does.
									if (crossAt >= Director::ShortestHold() && onYou >= s.reactionLineMin && onYou <= s.reactionLineMax &&
										std::uniform_int_distribution<int>{ 0, 99 }(g_reactionRng) < s.reactionChance) {
										take(true, crossAt);
									}
								}
							} else {
								if (!g_state.reactionOwed && onThem >= reactionAfter) {
									g_state.reactionOwed = std::uniform_int_distribution<int>{ 0, 99 }(g_reactionRng) < s.reactionChance;
									if (!g_state.reactionOwed) {
										g_state.monoSeconds = 0.0f;
									}
									if (s.debugLog) {
										REX::INFO("Reaction: {:.1f} s on them without a cut to you; {}", onThem,
											g_state.reactionOwed ? "one is due" : "the chance roll said no, another stretch first");
									}
								}
								// 0.8.7 test: a line guessed at 7.4 s lasted 6.0, and its split left 2 s on
								// them between you and your turn. Up to a second over the longest, a line
								// is shown on you whole; longer ones are split.
								const float wholeMax = s.reactionLongLineHold > 0.0f ? s.reactionLineMax + 1.0f : s.reactionLineMax;
								if (g_state.reactionOwed && lineSeconds >= s.reactionLineMin && lineSeconds <= wholeMax) {
									take(false, 0.0f);
								} else if (g_state.reactionOwed && lineSeconds > wholeMax && s.reactionLongLineHold > 0.0f) {
									// 0.8.6 test: Sarah's lines run 8 to 12 s, none suited, and she went on for
									// 49 s without one. A long line takes it too: on you from its start for
									// fReactionLongLineSecondsPlayer, then back to them for the rest.
									take(false, 0.0f, s.reactionLongLineHold);
								} else if (g_state.reactionOwed && s.debugLog) {
									REX::INFO("Reaction: due, but this line doesn't suit it ({:.1f} s); waiting for the next", lineSeconds);
								}
							}
						}
					}
				}
				// The persuasion beat: a persuasion's outcome or a chosen skill check ([Intimidate],
				// [Manipulation]...) noticed by the HUD just before or as this line starts.
				if (talkingNow && s.persuasionBeat && !g_state.lineBeat && now - g_state.lineStart < 1500ms) {
					const auto outcome = Hud::PersuasionOutcomeAt();
					const auto age = now.time_since_epoch().count() - outcome;
					// Only outcomes from this conversation (0.7.1: a hire at the end of one carried
					// into the next).
					if (outcome != 0 && outcome != g_state.beatConsumed && age >= 0 && outcome > g_state.started.time_since_epoch().count() &&
						age < std::chrono::duration_cast<std::chrono::steady_clock::duration>(8s).count()) {
						g_state.beatConsumed = outcome;
						g_state.lineBeat = true;
						g_state.replyBeat = true;
						g_state.beatLines = 1;
						g_state.afterBeat = false;
						g_state.monoSeconds = 0.0f;
						g_state.reactionActive = false;
						g_state.reactionCloseUp = false;
						REX::INFO("Persuasion beat: this answer is held on a close-up of the NPC");
					}
				}
				if (!talkingNow && g_state.speakerWasTalking) {
					endLine();
				}
				g_state.speakerWasTalking = talkingNow;
			}
			auto subject = ChooseSubject(speaker, now);
			if (!g_state.bodyReady || now < g_state.bodyReadyAt) {
				subject = Subject::kNpc;  // don't show the player until their body is rebuilt
			}
			// Never cut again within a fraction of a second of the last cut.
			if (subject != g_state.subject && g_state.subject != Subject::kNone && now - g_state.lastCut < 600ms &&
				!(subject == Subject::kNpc && !g_state.bodyReady)) {
				subject = g_state.subject;
			}
			if (subject != g_state.subject) {
				REX::INFO("Cut to {} (frame {}; player head {:.2f} m above feet)", SubjectName(subject), g_state.framesThisConversation, rawPlayerHeadHeight);
				if (subject == Subject::kPlayer) {
					g_state.povNpcShot = false;  // from the next NPC shot on, over the shoulder
				}
				g_state.subject = subject;
				g_state.lastCut = now;
			}

			// The game can put the player back into the first-person body form mid-conversation.
			// If we're showing them and their head drops to that height, rebuild the body again.
			if (g_state.restoreFirstPerson && g_state.bodyReady && g_state.framesThisConversation % 10 == 0) {
				g_state.lowHeadChecks = rawPlayerHeadHeight < kStandingHeadHeight ? g_state.lowHeadChecks + 1 : 0;
				if (g_state.lowHeadChecks >= 3 && g_state.reRepairs < 2) {
					++g_state.reRepairs;
					g_state.lowHeadChecks = 0;
					REX::WARN("Player body is back in first-person form (head {:.2f} m above feet); rebuilding it again", rawPlayerHeadHeight);
					g_state.bodyReady = false;
					g_state.needsBodyRepair = true;
					g_state.started = now - kRepairStartDelay;  // no opening delay this time
					g_state.directRequested = false;
					g_state.directFailed = false;
					g_state.directRetries = 0;
					g_state.directTaken = false;
				}
			}

			// Which side of the line between you the conversation is staged from (the 180-degree
			// rule): the side with more room, measured once with the game's collision check from
			// the midpoint between your heads; near-equal room is a coin toss (CCC's ChooseSide).
			if (!g_state.sideChosen) {
				g_state.sideChosen = true;
				g_state.side = 1.0f;
				const float ax = npcHead->x - playerHead->x, ay = npcHead->y - playerHead->y;
				const float al = std::sqrt(ax * ax + ay * ay);
				if (al > 0.05f) {
					// +1 = to the right of the line from you to them (the camera over your right shoulder).
					const RE::NiPoint3 right{ ay / al, -ax / al, 0.0f };
					const RE::NiPoint3 mid{ (npcHead->x + playerHead->x) * 0.5f, (npcHead->y + playerHead->y) * 0.5f, (npcHead->z + playerHead->z) * 0.5f };
					constexpr float    kProbe = 3.7f;  // CCC: 260 units
					float              fr = 1.0f, fl = 1.0f;
					const bool         measured = s.obstacleCheck && Cast(mid, { mid.x + right.x * kProbe, mid.y + right.y * kProbe, mid.z }, fr) &&
					                      Cast(mid, { mid.x - right.x * kProbe, mid.y - right.y * kProbe, mid.z }, fl);
					const float        roomRight = fr * kProbe, roomLeft = fl * kProbe;
					const char*        how = "coin toss";
					if (measured && roomRight > roomLeft + 0.5f) {
						how = "more room";
					} else if (measured && roomLeft > roomRight + 0.5f) {
						g_state.side = -1.0f;
						how = "more room";
					} else {
						g_state.side = (std::chrono::steady_clock::now().time_since_epoch().count() & 1) ? 1.0f : -1.0f;
					}
					if (measured) {
						REX::INFO("Side: {} of the line from you to them ({}; room left {:.1f} m, right {:.1f} m)", g_state.side > 0.0f ? "right" : "left", how, roomLeft, roomRight);
					} else {
						REX::INFO("Side: {} of the line from you to them (coin toss; room not measured)", g_state.side > 0.0f ? "right" : "left");
					}
				}
			}
			// Where each stands, steadied: the camera's angles are measured off the line between
			// these, and at 10 m a centimetre of the character controller settling on the
			// ground turned into visible horizontal jitter on wide shots (0.6.2, Dirk). Moves
			// under 3 cm are ignored and the rest eased over about a third of a second; a step of
			// a metre or more (a teleport) snaps.
			RE::NiPoint3 npcFeet, playerFeet;
			{
				const float kFeet = 1.0f - std::exp(-(std::clamp(delta, 0.0f, 0.1f)) / 0.3f);
				auto        steady = [kFeet](std::optional<RE::NiPoint3>& a_held, const RE::NiPoint3& a_raw) {
                    if (!a_held) {
                        a_held = a_raw;
                        return a_raw;
                    }
                    const float dx = a_raw.x - a_held->x, dy = a_raw.y - a_held->y, dz = a_raw.z - a_held->z;
                    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (dist > 1.0f) {
                        a_held = a_raw;
                    } else if (dist > 0.03f) {
                        const float f = (dist - 0.03f) / dist * kFeet;
                        a_held->x += dx * f;
                        a_held->y += dy * f;
                        a_held->z += dz * f;
                    }
                    return *a_held;
				};
				npcFeet = steady(g_state.smoothNpcFeet, speaker->GetPosition());
				playerFeet = steady(g_state.smoothPlayerFeet, player->GetPosition());
			}
			// Which way each face points, for close-ups that follow the face.
			const char* speakerName = speaker->GetDisplayFullName();
			const bool  npcFaceValid = s.followFace && Camera::TrackFacing(speaker, *playerHead, g_state.npcFace, delta, speakerName ? speakerName : "speaker");
			const bool  playerFaceValid = s.followFace && Camera::TrackFacing(player, *npcHead, g_state.playerFace, delta, "you");
			// Over the near character's shoulder, unless the near character is clearly lower
			// (sitting): a camera behind a seated head ends up inside the chair back, so step
			// in front of and beside them instead and shoot a clean single of the other person.
			const auto& nearHeadRef = subject == Subject::kNpc ? *playerHead : *npcHead;
			const auto& farHeadRef = subject == Subject::kNpc ? *npcHead : *playerHead;
			const bool  nearSeated = farHeadRef.z - nearHeadRef.z > 0.2f;
			// The other way round: the person in shot is sitting and the near one standing. The
			// plain over-the-shoulder shot looked down past your shoulder onto them, and your
			// body hid most of them (0.8.16 test, a seated recruit): wider and lower, at their
			// level, so the line to them passes clear of you (0.8.17).
			const bool  farSeated = nearHeadRef.z - farHeadRef.z > 0.2f;
			// First-person conversations open on the NPC from just in front of the player's
			// eyes: while the body is being rebuilt (the game passes through first and third
			// person), nothing of the player (arms, half-built body) is in front of the camera.
			const bool  pov = subject == Subject::kNpc && g_state.povNpcShot;
			const auto& gameplayView = g_state.startedFirstPerson ? g_firstPersonView : g_thirdPersonView;
			// Conversation start: for a frame or few the game draws from its dialogue camera
			// while still reporting the gameplay camera's position to us (0.3.33/0.3.34 logs and
			// clips: 1-3 frames of the game's own close-up). Detect that and place the shot
			// against where the dialogue camera is about to be reported instead.
			std::optional<Camera::Pose> startRoot;
			// (0.9.30: the other start modes, your own view first, are gone; docs/MEMORY.md.)
			if (!predictedRoot && !g_state.startRootCaughtUp && gameplayView && g_state.framesThisConversation <= 20) {
				const auto reported = Camera::PoseOf(camera->cameraRoot.get());
				bool       stale = false;
				if (reported) {
					const auto& g = *gameplayView;
					const float dx = reported->position.x - g.position.x, dy = reported->position.y - g.position.y, dz = reported->position.z - g.position.z;
					stale = dx * dx + dy * dy + dz * dz < 0.03f * 0.03f;
				}
				// Where the game puts its dialogue camera (0.9.5 test, ten starts at 0.75-3.6 m, in
				// first and third person, a seated, a tall and a raised NPC): on the line from the
				// NPC's head through your feet, a fixed distance from the NPC's head (2.02 m, or
				// less when something is in the way), 0.07 m above it, whatever the distance
				// between you. It isn't tied to your eyes: the old offset from them was up to 1.9 m
				// off when you stood close or far.
				const auto  feet = player->GetPosition();
				float       hx = feet.x - npcHead->x, hy = feet.y - npcHead->y;
				const float hl = std::sqrt(hx * hx + hy * hy);
				if (hl > 1e-3f) {
					hx /= hl;
					hy /= hl;
				}
				if (stale) {
					Camera::Pose p;
					p.position = { npcHead->x + hx * g_learnedDistance, npcHead->y + hy * g_learnedDistance, npcHead->z + g_learnedUp };
					p.lookAt = PredictedAim(p.position, *npcHead);
					startRoot = p;
				} else {
					g_state.startRootCaughtUp = true;
					if (reported && g_state.framesThisConversation > 1) {
						const float ox = reported->position.x - npcHead->x, oy = reported->position.y - npcHead->y, oz = reported->position.z - npcHead->z;
						const float along = ox * hx + oy * hy;
						// Only learn from starts close to the usual spot: a camera pulled in by
						// something in the way says nothing about the next one.
						if (std::abs(along - g_learnedDistance) < 0.12f && std::abs(oz - g_learnedUp) < 0.08f) {
							g_learnedDistance = 0.75f * g_learnedDistance + 0.25f * along;
							g_learnedUp = 0.75f * g_learnedUp + 0.25f * oz;
						}
						// Where it looks, compared with straight at the NPC's head from that spot.
						const auto& r = *reported;
						const float ax = r.lookAt.x - r.position.x, ay = r.lookAt.y - r.position.y, az = r.lookAt.z - r.position.z;
						const float bx = npcHead->x - r.position.x, by = npcHead->y - r.position.y, bz = npcHead->z - r.position.z;
						const float ah = std::sqrt(ax * ax + ay * ay), bh = std::sqrt(bx * bx + by * by);
						if (ah > 1e-3f && bh > 1e-3f) {
							const float pitchOff = std::atan2(az, ah) - std::atan2(bz, bh);
							float       yawOff = std::atan2(ay, ax) - std::atan2(by, bx);
							yawOff = std::remainder(yawOff, 2.0f * std::numbers::pi_v<float>);
							if (std::abs(pitchOff) < 0.35f && std::abs(yawOff) < 0.35f) {
								g_learnedPitch = 0.5f * g_learnedPitch + 0.5f * pitchOff;
								g_learnedYaw = 0.5f * g_learnedYaw + 0.5f * yawOff;
							}
						}
					}
				}
			}
			// 0.9.72: a speaker change. The game moves its own conversation camera to the new speaker
			// (the 0.9.69 clips: a frame of a close-up of the new speaker, not ours, as one took
			// the line), and, as at a conversation's start, perhaps draws from there a frame before
			// it reports it. Logged with the detailed log for the next test (where the reported
			// camera is on each of the six frames after the change); bSpeakerChangeRoot (hidden,
			// [Advanced]) places the shot against where the game's camera is about to be, as the
			// start does. 0.9.73: on by default (the 0.9.72 runs A and B: the log showed the game's
			// camera moving 0.6-5 m to the new speaker, within 2-8 cm of the predicted spot, a frame
			// late in 9 of 16 changes; the flash of a wrong shot gone from all 9 with it on).
			std::optional<Camera::Pose> speakerRoot;
			{
				const auto reported = Camera::PoseOf(camera->cameraRoot.get());
				if (g_state.rootBeforeChange && reported && g_state.rootWatch < 6) {
					const auto& b = *g_state.rootBeforeChange;
					const float dx = reported->position.x - b.position.x, dy = reported->position.y - b.position.y, dz = reported->position.z - b.position.z;
					const float moved = std::sqrt(dx * dx + dy * dy + dz * dz);
					const auto  feet = player->GetPosition();
					float       hx = feet.x - npcHead->x, hy = feet.y - npcHead->y;
					const float hl = std::sqrt(hx * hx + hy * hy);
					if (hl > 1e-3f) {
						hx /= hl;
						hy /= hl;
					}
					Camera::Pose p;
					p.position = { npcHead->x + hx * g_learnedDistance, npcHead->y + hy * g_learnedDistance, npcHead->z + g_learnedUp };
					p.lookAt = PredictedAim(p.position, *npcHead);
					const float px = reported->position.x - p.position.x, py = reported->position.y - p.position.y, pz = reported->position.z - p.position.z;
					const float off = std::sqrt(px * px + py * py + pz * pz);
					if (s.debugLog) {
						REX::INFO("Speaker change, frame +{}: the game's camera reported {:.2f} m from where it was before the change; {:.2f} m from the spot predicted for the new speaker",
							g_state.rootWatch, moved, off);
					}
					// 0.9.77 (the pre-1.0 review): the change's own frame only. In every late report
					// in the tests (29) the game's camera was reported moved on the next frame; over
					// three frames, a change where the game's camera didn't move at all would have had
					// the shot placed against a spot it never went to for three frames, not one.
					if (s.speakerChangeRoot && g_state.rootWatch == 0 && moved < 0.03f && !predictedRoot && !startRoot) {
						speakerRoot = p;
					}
					// 0.9.74: where the game's camera landed for the new speaker, learned as at a
					// conversation's start, so the prediction above (2-8 cm off in 0.9.73's test)
					// closes in over a scene. Only spots close to the usual one.
					if (moved >= 0.03f && !g_state.rootLearned) {
						g_state.rootLearned = true;
						const float ox = reported->position.x - npcHead->x, oy = reported->position.y - npcHead->y, oz = reported->position.z - npcHead->z;
						const float along = ox * hx + oy * hy;
						if (std::abs(along - g_learnedDistance) < 0.12f && std::abs(oz - g_learnedUp) < 0.08f) {
							g_learnedDistance = 0.75f * g_learnedDistance + 0.25f * along;
							g_learnedUp = 0.75f * g_learnedUp + 0.25f * oz;
						}
						const auto& r = *reported;
						const float ax = r.lookAt.x - r.position.x, ay = r.lookAt.y - r.position.y, az = r.lookAt.z - r.position.z;
						const float bx = npcHead->x - r.position.x, by = npcHead->y - r.position.y, bz = npcHead->z - r.position.z;
						const float ah = std::sqrt(ax * ax + ay * ay), bh = std::sqrt(bx * bx + by * by);
						if (ah > 1e-3f && bh > 1e-3f) {
							const float pitchOff = std::atan2(az, ah) - std::atan2(bz, bh);
							const float yawOff = std::remainder(std::atan2(ay, ax) - std::atan2(by, bx), 2.0f * std::numbers::pi_v<float>);
							if (std::abs(pitchOff) < 0.35f && std::abs(yawOff) < 0.35f) {
								g_learnedPitch = 0.5f * g_learnedPitch + 0.5f * pitchOff;
								g_learnedYaw = 0.5f * g_learnedYaw + 0.5f * yawOff;
							}
						}
						if (s.debugLog) {
							REX::INFO("Speaker change: the game's camera spot learned ({:.2f} m from their head, {:.2f} m up; aim {:+.1f} / {:+.1f} degrees)", g_learnedDistance, g_learnedUp,
								g_learnedPitch * 57.29578f, g_learnedYaw * 57.29578f);
						}
					}
					++g_state.rootWatch;
				}
				g_state.lastReportedRoot = reported;
			}
			g_waitingLens.store(0.0f, std::memory_order_relaxed);
			std::optional<Camera::Pose> directed;
			if (s.director && !pov && g_state.plainShots) {
				// Plain shots (seated people, merchants): only the emotion close-ups, from in
				// front of them, so the chair or the counter behind them stays out of the way.
				Director::Frame frame;
				frame.npcTurn = subject == Subject::kNpc;
				frame.npcTalking = speaker->IsTalking();
				frame.playerTalking = player->IsTalking();
				frame.nearSeated = nearSeated;
				frame.intenseLine = g_state.lineIntense;
				frame.intenseExtreme = g_state.lineExtreme;
				frame.npcLineSerial = g_lineSerial.load(std::memory_order_acquire);
				frame.reaction = g_state.reactionActive && !frame.npcTurn;
				frame.lineDecided = !g_state.reactionPending;
				frame.persuasionBeat = g_state.lineBeat || g_state.replyBeat;
				frame.playerCloseUp = (g_state.reactionActive && g_state.reactionCloseUp) || g_state.choiceCloseUp;
				frame.playerChoice = g_state.choiceCloseUp;
				frame.playerExtreme = g_state.choiceCloseUp && g_state.choiceExtreme;
				frame.openingSingle = g_state.startedFirstPerson && !g_state.bodyReady;
				frame.roomAngle = g_state.roomAngle;
				frame.roomDistance = g_state.roomDistance;
				frame.roomRise = g_state.roomRise;
				frame.npcHead = *npcHead;
				frame.playerHead = *playerHead;
				frame.side = g_state.side;
				frame.npcFaceValid = npcFaceValid;
				frame.playerFaceValid = playerFaceValid;
				frame.npcFacing = g_state.npcFace.facing;
				frame.playerFacing = g_state.playerFace.facing;
				frame.npcGround = npcFeet.z;
				frame.playerGround = playerFeet.z;
				frame.feetValid = true;
				frame.npcFeet = npcFeet;
				frame.playerFeet = playerFeet;
				frame.npcSwayHead = npcSwayHead;
				frame.playerSwayHead = playerSwayHead;
				directed = Director::UpdatePlain(frame, now);
				LensNow();
			}
			if (s.director && !pov && !g_state.plainShots) {
				Director::Frame frame;
				frame.npcTurn = subject == Subject::kNpc;
				frame.npcTalking = speaker->IsTalking();
				frame.playerTalking = player->IsTalking();
				frame.nearSeated = nearSeated;
				frame.intenseLine = g_state.lineIntense;
				frame.intenseExtreme = g_state.lineExtreme;
				frame.npcLineSerial = g_lineSerial.load(std::memory_order_acquire);
				frame.reaction = g_state.reactionActive && !frame.npcTurn;
				frame.lineDecided = !g_state.reactionPending;
				frame.persuasionBeat = g_state.lineBeat || g_state.replyBeat;
				frame.playerCloseUp = (g_state.reactionActive && g_state.reactionCloseUp) || g_state.choiceCloseUp;
				frame.playerChoice = g_state.choiceCloseUp;
				frame.playerExtreme = g_state.choiceCloseUp && g_state.choiceExtreme;
				frame.openingSingle = g_state.startedFirstPerson && !g_state.bodyReady;
				frame.roomAngle = g_state.roomAngle;
				frame.roomDistance = g_state.roomDistance;
				frame.roomRise = g_state.roomRise;
				frame.npcHead = *npcHead;
				frame.playerHead = *playerHead;
				frame.side = g_state.side;
				frame.npcFaceValid = npcFaceValid;
				frame.playerFaceValid = playerFaceValid;
				frame.npcFacing = g_state.npcFace.facing;
				frame.playerFacing = g_state.playerFace.facing;
				frame.npcGround = npcFeet.z;
				frame.playerGround = playerFeet.z;
				frame.feetValid = true;
				frame.npcFeet = npcFeet;
				frame.playerFeet = playerFeet;
				frame.npcSwayHead = npcSwayHead;
				frame.playerSwayHead = playerSwayHead;
				directed = Director::Update(frame, now);
				LensNow();  // a cut's lens on the cut's own frame (0.8.12: each angle has its own)
			}
			// The plain shots stage on the same side of the line as the shot library: over your
			// right shoulder on the right side; your own shots over their matching shoulder, or
			// with bTrue180 over the opposite one.
			const float plainSign = subject == Subject::kNpc ? g_state.side : (s.true180 ? -g_state.side : g_state.side);
			auto        pose = pov ? Camera::Shot(nearHeadRef, farHeadRef, -0.30f, 0.0f, 0.0f) :
			                   directed ? directed :
			                   nearSeated ?
			                   Camera::Shot(nearHeadRef, farHeadRef, -s.seatedForward, s.seatedSide * plainSign, s.seatedHeight) :
			                   g_state.plainShots && g_state.merchant && subject == Subject::kPlayer ?
			                   Camera::Shot(nearHeadRef, farHeadRef, -s.seatedForward, s.vendorSide * plainSign, s.vendorHeight) :
			                   farSeated ?
			                   Camera::Shot(nearHeadRef, farHeadRef, s.overSeatedBehind, s.overSeatedSide * (plainSign < 0.0f ? -1.0f : 1.0f), s.overSeatedHeight) :
			                   subject == Subject::kPlayer && g_state.largeSpeaker ?
			                   Camera::OverShoulderAt(nearHeadRef, farHeadRef, plainSign, s.largeSpeakerPlainAngle) :
			                   Camera::OverShoulder(nearHeadRef, farHeadRef, plainSign);
			// Obstacles on the plain shot (seated people, merchants, or nothing in the preset
			// fits): checked when the camera turns to the other person. A wall behind the
			// camera pulls it in; anything closer to the person in shot (a ladder in front of
			// their face) swaps to the eye-line shot from just in front of the other one's eyes.
			const bool plainPath = pose && !pov && !directed;
			// Their lens: the preset's angle each is most like (0.9.1).
			if (pov || plainPath) {
				using enum Shots::ShotType;
				const bool beside = nearSeated || (g_state.plainShots && g_state.merchant && subject == Subject::kPlayer);
				Director::UsePlainShotLens(pov ? kCloseUp : subject == Subject::kNpc ? (beside ? kThreeQuarterNpc : kOverPlayerShoulder) :
				                                                                     (beside ? kThreeQuarterPlayer : kOverNpcShoulder));
				LensNow();
			}
			if (plainPath && s.obstacleCheck) {
				const auto& subjectHead = subject == Subject::kNpc ? *npcHead : *playerHead;
				const bool  plainOverShoulder = !(nearSeated || (g_state.plainShots && g_state.merchant && subject == Subject::kPlayer));
				const int   key = static_cast<int>(subject);
				if (key != g_state.plainCheckSubject) {
					g_state.plainCheckSubject = key;
					const auto c = TestShot(subjectHead, pose->position, nearHeadRef, plainOverShoulder);
					g_state.plainLimit = c.usable || c.fallbackOk ? c.limit : std::numeric_limits<float>::infinity();
					g_state.plainEyeLine = !c.usable && !c.fallbackOk;
					if (c.blockedAt >= 0.0f) {
						REX::INFO("Obstacles: plain shot of {} blocked {:.1f} m from them{}; {}", subject == Subject::kNpc ? "them" : "you", c.blockedAt,
							c.pastNear ? " (beyond the near person)" : "",
							c.usable || c.fallbackOk ? std::format("camera pulled in to {:.1f} m", c.limit) : std::string{ "shooting from the other person's eyes instead" });
					}
				}
				if (g_state.plainEyeLine) {
					pose = Camera::Shot(nearHeadRef, farHeadRef, -0.30f, 0.0f, 0.0f);
				} else {
					Camera::PullIn(*pose, subjectHead, g_state.plainLimit);
				}
			} else if (!plainPath) {
				g_state.plainCheckSubject = -1;
			}
			if (!pose) {
				LogFailure("characters overlap; leaving vanilla camera");
				return;
			}
			// 0.9.67 (quest scenes, the user: some shots too short): another NPC takes the line
			// while you're on screen. Your shot is framed against the speaker, so it turned towards
			// the new one as their subtitle came up, and the cut to them followed a third of a
			// second later, as their voice started (the 0.9.60 log: four such 0.3 s shots in one
			// scene). Your shot stays as it was until that cut (a second at most), unless this line
			// is a reaction of yours, which stays on you and takes the new framing at once.
			// 0.9.69: and with them on screen, the shot stays on the last speaker until the new one's
			// line is decided (half a second at most): a reaction then comes straight from it, not
			// after a frame or a third of a second of the shot turned to the new speaker.
			bool heldShot = false;  // the last shot held at a speaker change: its focus too (0.9.71)
			{
				const bool  changed = g_state.speakerChangedAt != std::chrono::steady_clock::time_point{} && g_state.lastCut < g_state.speakerChangedAt;
				const float since = std::chrono::duration<float>(now - g_state.speakerChangedAt).count();
				const bool  noCutSince = !directed || Director::SinceCut(now) > since;
				const bool  holdYou = subject == Subject::kPlayer && !g_state.reactionActive && !g_state.choiceCloseUp && since < 1.0f;
				const bool  holdThem = subject == Subject::kNpc && g_state.reaimAt == g_state.speakerChangedAt && since < 0.5f &&
				                      (g_state.lineStart < g_state.speakerChangedAt || g_state.reactionPending);
				if (changed && noCutSince && g_state.lastPose && !pov && (holdYou || holdThem)) {
					pose = *g_state.lastPose;
					heldShot = true;
					if (g_state.cutLens >= 10.0f) {
						g_lensWanted.store(g_state.cutLens, std::memory_order_relaxed);  // the game's own lens update too
					}
					if (s.debugLog && !g_state.speakerHoldLogged) {
						g_state.speakerHoldLogged = true;
						REX::INFO("Speaker change: the last shot held ({}) until the cut", holdYou ? "you on screen" : "their line not decided yet");
					}
				} else {
					g_state.speakerHoldLogged = false;
				}
			}

			// Safety net while we confirm Starfield's distance units: never put the camera
			// further from the near character than a few times the gap between the two heads.
			{
				const auto& nearHead = subject == Subject::kNpc ? *playerHead : *npcHead;
				const float hx = npcHead->x - playerHead->x, hy = npcHead->y - playerHead->y, hz = npcHead->z - playerHead->z;
				const float headGap = std::sqrt(hx * hx + hy * hy + hz * hz);
				const float cx = pose->position.x - nearHead.x, cy = pose->position.y - nearHead.y, cz = pose->position.z - nearHead.z;
				const float camGap = std::sqrt(cx * cx + cy * cy + cz * cz);
				if (!directed && camGap > 3.0f * headGap) {
					LogFailure(std::format("camera would be {:.2f} units from the near head but the heads are only {:.2f} apart; not moving it", camGap, headGap));
					return;
				}
			}

			auto* root = camera->cameraRoot.get();

			// The game's dialogue camera has just run and is aimed at the speaker. Check its axis
			// convention against our built-in one before we overwrite it (diagnostic only).
			if (g_state.framesThisConversation == 1) {
				Camera::Calibrate(root, *npcHead);
			}
			if (!Camera::IsCalibrated()) {
				LogFailure("camera axis convention not learned yet; leaving vanilla camera");
				return;
			}

			// Reveal right here so the player is visible on this very frame (doing it only from
			// the main-thread task left them hidden for the first frame of the shot, a visible
			// pop in third-person conversations). The main thread keeps it up afterwards.
			// 0.8.17 (shown at once): two frames from inside your head. 0.8.18 (after three):
			// one frame of the first shot without you, then you popped in. Two it is.
			// 0.9.4: from first person you're shown only from the first cut after your body is
			// built. The opening single can still have the edge of you in it (seated people, 0.9.3
			// clip: you popped in at its right edge a few frames in); a cut hides the moment.
			if (g_state.startedFirstPerson && g_state.bodyReady && !g_state.readySeen) {
				g_state.readySeen = true;
				g_state.cutsAtReady = Director::Cuts();
				g_state.readySeenAt = now;
			}
			// (1.2.0: the opening single now leaves you out of the picture, Director's LeavesYouOut,
			// so waiting for the first cut no longer leaves an empty spot at its edge.)
			const bool shownYet = !g_state.startedFirstPerson ||
			                      (g_state.readySeen && (Director::Cuts() > g_state.cutsAtReady || g_state.lastCut > g_state.readySeenAt));
			g_wantRevealPlayer = s.revealPlayer && g_state.bodyReady && shownYet;
			// While the first-person body is being rebuilt, keep the player hidden: the new
			// head appears around the camera (0.3.31 showed one frame of the eyes from inside).
			g_wantHidePlayer = g_state.hidePlayer || (g_state.startedFirstPerson && (!g_state.bodyReady || !shownYet));
			if (g_wantRevealPlayer) {
				Visibility::RevealPlayer();
			} else if (g_wantHidePlayer) {
				Visibility::HidePlayer();
			}

			if (g_state.framesThisConversation == 1) {
				REX::INFO("frame 1: applying pose to the render camera");
			}
			{
				const auto& subjectHead = subject == Subject::kNpc ? *npcHead : *playerHead;
				const float dx = pose->position.x - subjectHead.x, dy = pose->position.y - subjectHead.y, dz = pose->position.z - subjectHead.z;
				const float distance = pov ? 0.0f : std::sqrt(dx * dx + dy * dy + dz * dz);
				// The focus at a cut: on the cut's own frame, with the camera (0.8.10; back in 0.9.54,
				// the user's pick). Now and then the old shot's last frame shows with the new focus
				// (0.9.50 clips). Tried and dropped (docs/MEMORY.md): a frame later (0.9.51), no blur
				// on the cut's frame (0.9.52), that eased back (0.9.53), and the sharp zone stretched
				// over both people on the cut's frame (0.9.54's test: blurrier, not sharper).
				// 0.9.71: not while the last shot is held at a speaker change. The distance was taken
				// to the new speaker, so the held shot's focus jumped for a frame or two (the 0.9.69
				// clip: the old shot sharpened three frames before the cut).
				if (!heldShot) {
					g_shotDistance.store(distance, std::memory_order_relaxed);
					FocusOnShot(distance);
				}
			}
			// Prefer moving only the rendered view; if the render camera can't be found,
			// fall back to the game camera so shots still work (NPCs may turn, as in 0.1.x).
			// The handheld wander (0.8.15, the sway key's third mode): not on your own view.
			if (!pov) {
				ApplyHandheld(*pose, Director::Handheld(), now);
			}
			bool applied = Camera::ApplyRender(root, *pose, delta, false, predictedRoot ? predictedRoot : startRoot ? &*startRoot : speakerRoot ? &*speakerRoot : nullptr);
			// The first frame or two of a conversation, the game still draws through the gameplay
			// lens (94 degrees) before its own is set: the 0.9.3 clips showed the first shot wide,
			// then at its lens, a zoom. Those frames are drawn through the shot's lens too (0.9.4).
			if (applied && wideFrame) {
				Camera::SetRenderLens(Director::WantedLens(), g_lensScale > 0.0f ? g_lensScale : 1.0f);
				g_state.cutLens = Director::WantedLens();
				g_state.lensSteady = 0;
			} else if (applied && g_lensActive.load(std::memory_order_relaxed)) {
				// A cut's lens with the camera (0.9.51-0.9.52). Left to the game's lens update, it came
				// a frame after the camera now and then: the new shot's first frame drawn through the
				// last one's lens, a zoom about the centre ("teleport"; the 0.9.51 clips, 1.6 and 1.1
				// times). 0.9.51 called the game's set-FOV here, which didn't stop it; the lens it
				// writes reaches the drawing on its own time. Now the lens is also written on the
				// render camera itself, beside the camera's position, scaled to the game's own maths
				// for a lens (learned from a steady shot: what the game's lens left on the camera).
				// 0.9.71: a shot held at a speaker change keeps its lens too (the shot behind it can
				// change, e.g. to a merchant's plain shot, with a lens of its own).
				const float lens = heldShot ? g_state.cutLens : Director::WantedLens();
				if (lens >= 10.0f && std::abs(lens - g_state.cutLens) > 0.05f && !FilmingActive()) {
					g_state.cutLens = lens;
					g_state.lensSteady = 0;
					SetGameLens(lens);
					if (g_lensScale > 0.0f) {
						Camera::SetRenderLens(lens, g_lensScale);
					}
				} else if (++g_state.lensSteady == 12 && g_state.cutLens >= 10.0f) {
					if (const float scale = Camera::RenderLensScale(g_state.cutLens); scale > 0.2f && scale < 5.0f) {
						const bool changed = std::abs(scale - g_lensScale) > 0.01f * scale;
						g_lensScale = scale;
						if (s.debugLog && (changed || !g_state.lensScaleLogged)) {
							g_state.lensScaleLogged = true;
							REX::INFO("Lens: the game draws {:.1f} degrees {:.3f} times the plain maths (the lens written at a cut)", g_state.cutLens, scale);
						}
					}
				}
			}
			if (!applied) {
				applied = Camera::Apply(root, *pose, delta);
			}
			if (!applied) {
				LogFailure("could not apply pose");
				return;
			}
			// On-screen message for each shot as it's used (bShowMessages, a testing aid): the
			// setup's name as written in [Shots], and why. Paired with the line it cut for.
			if (s.showMessages && !pov) {
				const char*         name = directed ? Director::Current() : g_state.plainEyeLine ? "eye-line shot" : "plain over-the-shoulder shot";
				const int           who = static_cast<int>(subject);
				const std::uint32_t cuts = directed ? Director::Cuts() : 0;
				if (name != g_state.msgShot || who != g_state.msgSubject || cuts != g_state.msgCuts) {
					g_state.msgShot = name;
					g_state.msgSubject = who;
					g_state.msgCuts = cuts;
					std::string why;
					if (g_state.reactionActive && subject == Subject::kPlayer) {
						// With your face's expression, so a blank one is plain to see (0.7.12 test).
						const auto face = Face::Shown();
						why = std::format("{}, {}", g_state.reactionCloseUp ? "reaction: your expression" : "reaction: you listening",
							face.empty() ? std::string{ "no expression" } : face);
					} else if (directed) {
						why = Director::Why();
					} else if (g_state.plainEyeLine) {
						why = "plain shot blocked";
					} else {
						why = nearSeated ? "seated" : g_state.plainShots && g_state.merchant ? "merchant" : g_state.plainShots ? "plain shots" : "nothing in the preset fits";
					}
					if (directed && Director::PulledIn()) {
						why += ", pulled in";
					}
					QueueHudMessage(std::format("Camera: {} ({})", name, why));
				}
			}
			// Measure the room around the two (0.8: where the room shots can stand): once, and
			// again when they've moved more than 1.5 m (at most every 2 s) or the conversation's
			// side of the line changes.
			if (s.obstacleCheck && s.director && !pov) {
				const RE::NiPoint3 mid{ (npcHead->x + playerHead->x) * 0.5f, (npcHead->y + playerHead->y) * 0.5f, (npcHead->z + playerHead->z) * 0.5f };
				const auto         roomNow = std::chrono::steady_clock::now();
				const bool again = g_remeasureRoom.exchange(false);  // the preset changed: its room shot limits too
				if (again || !g_state.roomMeasured || g_state.roomSide != g_state.side || (Distance(mid, g_state.roomAt) > 1.5f && roomNow - g_state.roomTime > 2s)) {
					g_state.roomSide = g_state.side;
					g_state.roomMeasured = true;
					g_state.roomAt = mid;
					g_state.roomTime = roomNow;
					float ground = mid.z - 1.6f;
					if (g_state.smoothNpcFeet && g_state.smoothPlayerFeet) {
						ground = (std::min)(g_state.smoothNpcFeet->z, g_state.smoothPlayerFeet->z);
					}
					MeasureRoom(*npcHead, *playerHead, ground, g_state.side, s.debugLog || s.showMessages);
				}
			}
			// Obstacle check of the shot on screen, for the log: once per shot.
			if (s.debugLog && !pov) {
				const char* shotName = directed ? Director::Current() : g_state.plainEyeLine ? "eye-line shot" : "plain shot";
				const int   who = static_cast<int>(subject);
				if (shotName != g_state.castShot || who != g_state.castSubject) {
					g_state.castShot = shotName;
					g_state.castSubject = who;
					const auto& subjectHead = subject == Subject::kNpc ? *npcHead : *playerHead;
					const auto  type = directed ? Shots::FromKey(shotName) : std::optional<Shots::ShotType>{};
					const bool  overShoulder = type ? Shots::OverShoulder(*type) : !g_state.plainEyeLine && !nearSeated;
					LogShotObstacles(shotName, subjectHead, pose->position, nearHeadRef, overShoulder, subject == Subject::kNpc ? "them" : "you", &pose->lookAt);
				}
			}
			g_state.lastPose = *pose;
			g_state.holdingExit = false;
			g_state.lastDirected = directed.has_value();
			g_state.closingDone = false;
			g_state.exitCut = false;
			g_state.exitCutFrames = 0;
			g_cutOwnsLens.store(false, std::memory_order_relaxed);

			if (g_state.framesThisConversation == 1) {
				REX::INFO("frame 1: pose applied");
			}
			if (s.debugLog && g_state.framesThisConversation == 1) {
				REX::INFO("First frame: camera root {:p}, npc head ({:.1f}, {:.1f}, {:.1f}), player head ({:.1f}, {:.1f}, {:.1f}), camera ({:.1f}, {:.1f}, {:.1f})",
					static_cast<void*>(root),
					npcHead->x, npcHead->y, npcHead->z,
					playerHead->x, playerHead->y, playerHead->z,
					pose->position.x, pose->position.y, pose->position.z);
			}
		}

		// Runs every frame the game's dialogue camera is active. We let the game do its
		// normal update first, then overwrite where the camera is and what it looks at.
		struct DialogueCameraUpdateHook
		{
			static void Thunk(void* a_dialogueState)
			{
				Hook(a_dialogueState);
				g_dialogueStateObject = a_dialogueState;
				if (g_hooksSafe) {
					auto lock = HookLock();
					if (!lock.owns_lock()) {
						return;  // main thread is busy with our state; never stall the engine
					}
					g_lastHookTime = std::chrono::steady_clock::now();
					DirectFrame();
				}
			}

			// (see Watchdog below)
			// Step None: not installed automatically. We enable it ourselves only after
			// confirming the game version, because the address is version-specific.
			static inline REL::THookVFT<void(void*)> Hook{
				"CCC_DialogueCameraUpdate",
				REL::EHookStep::None,
				REL::Offset(kDialogueStateVtableRva),
				kDialogueUpdateVtableIndex,
				Thunk
			};
		};

		// Runs once per frame on the main thread. If a conversation is active but the game
		// has stopped running its dialogue camera (load screen, scripted scene, menu that
		// closes dialogue abruptly...), give everything back instead of leaving the view stuck.
		// Also applies player visibility changes requested by the hook, on the main thread.
		// During the body repair the game is briefly in its real first- and third-person
		// cameras. These run right after each of those cameras updates (the same kind of hook
		// as the dialogue camera one) and re-apply our last shot so the cycle isn't visible.
		// What to show while the game is out of its dialogue camera for the body rebuild.
		// The gameplay cameras use a much wider field of view than the dialogue camera, and we
		// can't control that yet, so holding a dialogue shot through the rebuild visibly zooms
		// out and back. An early rebuild (on the conversation's first frames) holds the player's
		// own first-person view instead: same position, same field of view as the moment before,
		// so it reads as the first-person view lingering a beat before the cut to the NPC.
		const Camera::Pose* HeldPose()
		{
			if (g_repair.early && g_repair.earlyHeld) {
				return &*g_repair.earlyHeld;
			}
			return g_state.lastPose ? &*g_state.lastPose : nullptr;
		}

		struct ViewBasis
		{
			RE::NiPoint3 f, r, u;
			bool         ok{ false };
		};

		ViewBasis BasisOf(const Camera::Pose& a_view)
		{
			ViewBasis    b;
			RE::NiPoint3 f{ a_view.lookAt.x - a_view.position.x, a_view.lookAt.y - a_view.position.y, a_view.lookAt.z - a_view.position.z };
			const float  fl = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
			if (fl < 1e-4f) {
				return b;
			}
			f = { f.x / fl, f.y / fl, f.z / fl };
			RE::NiPoint3 r{ f.y, -f.x, 0.0f };  // f x up
			const float  rl = std::sqrt(r.x * r.x + r.y * r.y);
			if (rl < 1e-4f) {
				return b;
			}
			r = { r.x / rl, r.y / rl, 0.0f };
			b.f = f;
			b.r = r;
			b.u = { r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x };  // r x f
			b.ok = true;
			return b;
		}

		void LearnThirdFromFirst(const Camera::Pose& a_third)
		{
			if (!g_firstPersonView) {
				return;
			}
			const auto b = BasisOf(*g_firstPersonView);
			const auto t = BasisOf(a_third);
			if (!b.ok || !t.ok) {
				return;
			}
			const RE::NiPoint3 d{ a_third.position.x - g_firstPersonView->position.x, a_third.position.y - g_firstPersonView->position.y,
				a_third.position.z - g_firstPersonView->position.z };
			auto dot = [](const RE::NiPoint3& a, const RE::NiPoint3& c) { return a.x * c.x + a.y * c.y + a.z * c.z; };
			RelativeView rel;
			rel.offset[0] = dot(d, b.f);
			rel.offset[1] = dot(d, b.r);
			rel.offset[2] = dot(d, b.u);
			rel.aim[0] = dot(t.f, b.f);
			rel.aim[1] = dot(t.f, b.r);
			rel.aim[2] = dot(t.f, b.u);
			if (!g_thirdFromFirst) {
				REX::INFO("Learned the third-person camera position relative to first person: {:.2f} m forward, {:.2f} m right, {:.2f} m up",
					rel.offset[0], rel.offset[1], rel.offset[2]);
			}
			g_thirdFromFirst = rel;
		}

		std::optional<Camera::Pose> PredictThirdPersonRoot()
		{
			if (!g_thirdFromFirst || !g_firstPersonView) {
				return std::nullopt;
			}
			const auto b = BasisOf(*g_firstPersonView);
			if (!b.ok) {
				return std::nullopt;
			}
			const auto& rel = *g_thirdFromFirst;
			auto        mix = [&](const float* c) {
                return RE::NiPoint3{ b.f.x * c[0] + b.r.x * c[1] + b.u.x * c[2], b.f.y * c[0] + b.r.y * c[1] + b.u.y * c[2],
	                b.f.z * c[0] + b.r.z * c[1] + b.u.z * c[2] };
			};
			const auto   off = mix(rel.offset);
			const auto   aim = mix(rel.aim);
			Camera::Pose pose;
			pose.position = { g_firstPersonView->position.x + off.x, g_firstPersonView->position.y + off.y, g_firstPersonView->position.z + off.z };
			pose.lookAt = { pose.position.x + aim.x * 5.0f, pose.position.y + aim.y * 5.0f, pose.position.z + aim.z * 5.0f };
			return pose;
		}

		void MaskRepairFrame(const char* a_which)
		{
			if (!g_hooksSafe) {
				return;
			}
			auto lock = HookLock();
			if (!lock.owns_lock()) {
				return;
			}
			const auto* held = HeldPose();
			if (!g_state.active || g_repair.stage == RepairStage::kIdle || !held) {
				return;
			}
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!camera) {
				return;
			}
			// This mode's own update has now run, so the root is where it will be drawn.
			const bool third = camera->QCameraEquals(RE::CameraState::kThirdPerson);
			if (g_repair.pendingMode == (third ? 20 : 0)) {
				g_repair.pendingMode = -1;
			}
			if (third) {
				if (const auto pose = Camera::PoseOf(camera->cameraRoot.get())) {
					LearnThirdFromFirst(*pose);
				}
			}
			// Once the dialogue camera has been asked for, a late update of the mode being left
			// must not put the held view back: it would be drawn against the dialogue camera.
			if (g_repair.pendingMode == 17 || camera->QCameraEquals(RE::CameraState::kDialogue)) {
				return;
			}
			if (Camera::ApplyRender(camera->cameraRoot.get(), *held, 0.0f, true)) {
				if (g_repairMaskedFrames++ == 0) {
					REX::INFO("Body repair: holding the shot from the {} camera hook", a_which);
				}
			}
		}

		void RememberGameplayView(std::optional<Camera::Pose>& a_view)
		{
			if (!g_hooksSafe) {
				return;
			}
			auto lock = HookLock();
			if (!lock.owns_lock() || g_state.active) {
				return;
			}
			if (auto* camera = RE::PlayerCamera::GetSingleton()) {
				a_view = Camera::PoseOf(camera->cameraRoot.get());
			}
		}

		// The exit's first first-person update, before the game runs it (0.9.2). Its first frame
		// has looked at the floor in every exit since 0.8.17's log, and covering it afterwards
		// never reached the screen (0.8.18, 0.9.0): the picture is taken during the game's own
		// update. If your pitch changed during the conversation, put it back first, so that
		// update starts from where you were looking; log what it was either way.
		// The third-person exit's switch frame is over: the render camera goes back to the game
		// before a gameplay camera's own update (0.9.4).
		void ReleaseThirdPersonExit()
		{
			if (!g_tpExitPending || !g_hooksSafe) {
				return;
			}
			auto lock = HookLock();
			if (!lock.owns_lock() || !g_tpExitPending || g_state.active) {
				return;
			}
			g_tpExitPending = false;
			Camera::RestoreRender();
		}

		float g_exitPitchBefore[2]{ 0.0f, 0.0f };  // +C8, +CC before the exit's first first-person update (0.9.5)
		constexpr int kExitSkipFrames = 1;  // first-person updates held back at an exit (was iExitSkipFrames, 0.9.8)
		bool  g_exitPitchKnown = false;

		// 0.9.8, iExitMode 5: the 0.9.7 tests found the cause of the exit's steep-up frame: the
		// first-person camera's first update after the conversation sets its pitch to -68.13
		// only when your full body was rebuilt for the conversation (every exit with the direct
		// rebuild, none with it off or with the older camera cycle); vanilla exits are clean. So
		// that update runs while your third-person body is still loaded. Hold the game's first
		// first-person update(s) back and keep the last shot on screen meanwhile, so the update
		// that's drawn comes once the game has put your first-person body back.
		float PlayerHeadAboveFeet();
		bool  HoldExitUpdate()
		{
			if (!g_hooksSafe) {
				return false;
			}
			auto lock = HookLock();
			if (!lock.owns_lock() || !g_state.active || !g_state.startedFirstPerson || !g_state.holdingExit ||
				!g_state.bodyReady || !g_state.lastPose || g_exitSkipped >= kExitSkipFrames) {
				return false;
			}
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!camera) {
				return false;
			}
			++g_exitSkipped;
			// The conversation lens off before drawing (0.9.10: the game's lens update later in
			// this frame would otherwise put it back on your view).
			g_lensActive.store(false, std::memory_order_relaxed);
			g_waitingLens.store(0.0f, std::memory_order_relaxed);
			// 0.9.9: your own view, through your own lens, on the held-back frame. 0.9.8 kept the
			// last shot, and the clips showed it a frame or two with you gone from it (your body
			// is already the first-person one by then: that's why the frame is clean now).
			const bool own = g_firstPersonView && Camera::ShowGameplayView(camera->cameraRoot.get(), *g_firstPersonView);
			if (own) {
				PutGameplayLensBack(true);
			} else {
				Camera::ApplyRender(camera->cameraRoot.get(), *g_state.lastPose, 0.0f);
			}
			REX::INFO("Exit: the first-person camera's update {} of {} held back; {} (the exit hold; your head {:.2f} m above your feet)",
				g_exitSkipped, kExitSkipFrames, own ? "your view drawn" : "the last shot stays", PlayerHeadAboveFeet());
			return true;
		}

		void BeforeExitUpdate(void* a_state)
		{
			if (!g_hooksSafe) {
				return;
			}
			auto lock = HookLock();
			if (!lock.owns_lock() || !g_state.active || !g_state.startedFirstPerson || !g_state.holdingExit || !g_state.startAngleKnown) {
				return;
			}
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				return;
			}
			const auto now = player->GetAngle();
			const bool restore = std::abs(now.x - g_state.startAngle.x) > 0.05f && std::isfinite(g_state.startAngle.x);
			if (restore) {
				player->data.angle.x = g_state.startAngle.x;
			}
			// 0.9.3 log (every exit, dumped before and after the game's first two first-person
			// updates): the first-person camera comes back with a "just entered" flag (+E0 = 1,
			// +E2 = 0, +68 = 1.0). On that update it sets its pitch to -68.13 degrees (+C8/+CC)
			// whatever you were looking at, clears the flag (+E2 = 1, +68 = 30), and the frame
			// drawn looks at the floor; the next update puts your pitch back (-13 to -20 there).
			// Mark it as already entered, so its first update is a normal one (0.9.4's iExitMode 3,
			// kept under iExitMode 5's hold; the modes are gone since 0.9.30, docs/MEMORY.md).
			if (a_state) {
				auto* bytes = static_cast<std::uint8_t*>(a_state);
				g_exitPitchKnown = SafeCopy(g_exitPitchBefore, bytes + 0xC8, sizeof(g_exitPitchBefore)) && std::isfinite(g_exitPitchBefore[0]) &&
				                   g_exitPitchBefore[0] > -90.0f && g_exitPitchBefore[0] < 90.0f;
				std::uint8_t entered = 0, done = 0;
				float        blend = 0.0f;
				if (SafeCopy(&entered, bytes + 0xE0, 1) && SafeCopy(&done, bytes + 0xE2, 1) && SafeCopy(&blend, bytes + 0x68, 4) && entered == 1 && done == 0) {
					bytes[0xE0] = 0;
					bytes[0xE2] = 1;
					*reinterpret_cast<float*>(bytes + 0x68) = 30.0f;
					if (Settings::Get().debugLog) {
						REX::INFO("Exit: the first-person camera's entry step skipped (it had +68 {:.1f})", blend);
					}
				}
			}
		}

		bool ExitToFirstPerson(void* a_state)
		{
			if (!g_hooksSafe) {
				return false;
			}
			auto lock = HookLock();
			if (!lock.owns_lock() || !g_state.active || !g_state.startedFirstPerson || !g_state.holdingExit || !g_firstPersonView) {
				return false;
			}
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!camera) {
				return false;
			}
			REX::INFO("Exit: cutting from the last shot straight to first person");
			const auto view = *g_firstPersonView;
			PutGameplayLensBack(true);  // 0.9.17: this path too (0.9.16, after the drink menu: it didn't)
			End();
			g_needVisibilityRestore = false;
			Visibility::Restore(false);
			// 0.9.4 log: skipping the entry step didn't help on its own; that update still sets
			// +C8/+CC to -68.13 (a constant, in every exit) and points the root at the floor, then
			// the next update puts them back. So they're put back, and the root on your view, right
			// after that update, in case the frame is taken from them afterwards.
			if (a_state && g_exitPitchKnown) {
				auto* bytes = static_cast<std::uint8_t*>(a_state);
				float now[2]{};
				if (SafeCopy(now, bytes + 0xC8, sizeof(now)) && now[0] < g_exitPitchBefore[0] - 20.0f) {
					std::memcpy(bytes + 0xC8, g_exitPitchBefore, sizeof(g_exitPitchBefore));
					REX::INFO("Exit: first-person +C8/+CC were {:.2f}, put back to {:.2f}", now[0], g_exitPitchBefore[0]);
				}
			}
			if (Camera::SetRootPose(camera->cameraRoot.get(), view)) {
				REX::INFO("Exit: camera root put on your view after that update");
			}
			g_exitPitchKnown = false;
			return true;
		}

		struct FirstPersonUpdateHook
		{
			static void Thunk(void* a_state, void* a_arg)
			{
				ReleaseThirdPersonExit();
				if (HoldExitUpdate()) {
					return;  // the game's update held back this frame (the exit hold, 0.9.8)
				}
				BeforeExitUpdate(a_state);
				Hook(a_state, a_arg);
				if (FilmingActive()) {
					FilmFrame();  // people talking near you, filmed (0.8)
					return;
				}
				if (ExitToFirstPerson(a_state)) {
					return;  // this frame is drawn from the saved view; don't learn from it
				}
				MaskRepairFrame("first-person");
				RememberGameplayView(g_firstPersonView);
			}
			static inline REL::THookVFT<void(void*, void*)> Hook{
				"CCC_FirstPersonUpdate", REL::EHookStep::None, RE::VTABLE::FirstPersonState[0], kDialogueUpdateVtableIndex, Thunk
			};
		};

		// ---- The conversation lens (0.8) ------------------------------------------------------
		// Starfield draws conversations through a 30 degree lens (fDialogueCameraFailsafeFPFOV),
		// put in place every frame by the camera's field-of-view update (Starfield.exe 1.16.244
		// +BCB990, Address Library 64682), which hands it to the player camera's set-FOV
		// function (+1E92650, ID 113443; writes PlayerCamera +280 and the render frustum). 0.3.x
		// wrote that value and the frustum directly, and the next frame's update put 30 back.
		// Here the value is changed on its way into the set-FOV call, at all three of its
		// callers, while this mod films a conversation (fConversationLens; 0 = the game's).

		// The lens wanted, set from the camera thread right after the director's choice (the
		// main thread keeps it current too).
		void LensNow()
		{
			const float lens = Director::WantedLens();
			if (lens >= 10.0f) {
				g_lensWanted.store(lens, std::memory_order_relaxed);
			}
		}

		float LensFor(float a_fov)
		{
			const float waiting = g_waitingLens.load(std::memory_order_relaxed);
			const float wanted = waiting >= 10.0f ? waiting : g_lensWanted.load(std::memory_order_relaxed);
			if (!g_lensActive.load(std::memory_order_relaxed) || wanted < 10.0f) {
				return a_fov;
			}
			if (g_lensCalls.fetch_add(1, std::memory_order_relaxed) == 0) {
				REX::INFO("Conversation lens: the game asked for {:.1f} degrees; {:.1f} instead", a_fov, wanted);
			}
			return wanted;
		}

		// The lens the game sets in gameplay, remembered for the exits (0.9.13).
		void RememberGameplayLens(void* a_camera, float a_fov)
		{
			if (g_lensActive.load(std::memory_order_relaxed) || g_exitLensFrames.load(std::memory_order_relaxed) > 0 || a_fov < 40.0f || a_fov > 170.0f) {
				return;
			}
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!camera) {
				return;
			}
			const int which = camera->QCameraEquals(static_cast<RE::CameraState>(0)) ? 0 : camera->QCameraEquals(static_cast<RE::CameraState>(20)) ? 1 : -1;
			if (which >= 0) {
				g_gameplayLens[which].store(a_fov, std::memory_order_relaxed);
				g_lensCamera.store(a_camera, std::memory_order_relaxed);
			}
		}

		struct LensHookMain
		{
			static void Thunk(void* a_camera, float a_fov)
			{
				g_lensCamera.store(a_camera, std::memory_order_relaxed);  // 0.9.15: in conversations too (it isn't called outside them)
				if (g_cutOwnsLens.load(std::memory_order_relaxed)) {
					return;  // 0.9.16: exit style 2's cut sets the frustum itself, with the camera
				}
				RememberGameplayLens(a_camera, a_fov);
				Hook(a_camera, ExitLens(LensFor(a_fov), true));
			}
			static inline REL::THook<void(void*, float)> Hook{ "CCC_LensMain", REL::EHookStep::None, REL::ID(64682), 0xF43, Thunk };
		};

		// 0.9.13: the first frame of your view after an exit came out zoomed in (the 0.9.12 clip:
		// every first-person exit, the view magnified about 1.85 times about the centre, a lens of
		// about 60 degrees whatever the last shot's). That's about halfway from the conversation's
		// 30 degrees to your 94: the game eases its lens back over a few frames, and the first of
		// them comes right after the held-back frame drawn through your own lens. So at an exit,
		// your gameplay lens goes on the camera at once (set-FOV writes PlayerCamera +280, which
		// the ease may start from), and for the next few lens updates the game's in-between
		// values are replaced by it, until the game asks for it itself.
		void PutGameplayLensBack(bool a_firstPerson)
		{
			const int which = a_firstPerson ? 0 : 1;
			// 0.9.15: the lens update isn't called outside conversations (0.9.14 log: nothing was
			// ever remembered, so this never ran); the game's lens on the conversation's first
			// frame is your gameplay lens.
			g_cutOwnsLens.store(false, std::memory_order_relaxed);
			float fov = g_gameplayLens[which].load(std::memory_order_relaxed);
			if (fov < 40.0f) {
				fov = g_state.startFov;
			}
			if (fov < 40.0f) {
				fov = g_lastStartFov[which];  // 0.9.16: a conversation picked up again (after the bar's drink menu) never saw it
			}
			void* camera = g_lensCamera.load(std::memory_order_relaxed);
			if (fov < 40.0f || !camera) {
				static int missed = 0;
				if (missed++ < 5) {
					REX::INFO("Exit lens: not put back (lens {:.1f}, camera {})", fov, camera ? "known" : "unknown");
				}
				return;
			}
			g_lensActive.store(false, std::memory_order_relaxed);
			g_waitingLens.store(0.0f, std::memory_order_relaxed);
			g_exitLensValue.store(fov, std::memory_order_relaxed);
			g_exitLensUntil.store((std::chrono::steady_clock::now() + std::chrono::milliseconds(250)).time_since_epoch().count(), std::memory_order_relaxed);
			// 0.9.16: every time (0.9.15 only when the counter was at 0, and outside conversations
			// nothing counts it down, so only the first exit of a session got it).
			LensHookMain::Hook(camera, fov);
			if (g_exitLensFrames.exchange(6, std::memory_order_relaxed) == 0) {
				REX::INFO("Exit: your {} lens ({:.1f} degrees) put on the camera", a_firstPerson ? "first-person" : "third-person", fov);
			}
		}

		// The game's own set-FOV, now (0.9.17): it writes PlayerCamera +280 and the render frustum.
		void SetGameLens(float a_degrees)
		{
			if (void* camera = g_lensCamera.load(std::memory_order_relaxed)) {
				LensHookMain::Hook(camera, a_degrees);
			} else {
				Camera::SetRenderLens(a_degrees);
			}
		}

		float ExitLens(float a_fov, bool a_main)
		{
			const int left = g_exitLensFrames.load(std::memory_order_relaxed);
			if (left <= 0) {
				return a_fov;
			}
			if (std::chrono::steady_clock::now().time_since_epoch().count() > g_exitLensUntil.load(std::memory_order_relaxed)) {
				g_exitLensFrames.store(0, std::memory_order_relaxed);
				return a_fov;
			}
			if (g_lensActive.load(std::memory_order_relaxed)) {
				return a_fov;
			}
			const float fov = g_exitLensValue.load(std::memory_order_relaxed);
			if (!a_main) {
				REX::INFO("Exit lens (other caller): the game asked for {:.1f} degrees; {:.1f} instead", a_fov, fov);
				return fov;
			}
			if (std::abs(a_fov - fov) < 0.5f) {
				g_exitLensFrames.store(0, std::memory_order_relaxed);
				REX::INFO("Exit lens: the game is back on {:.1f} degrees itself", a_fov);
				return a_fov;
			}
			g_exitLensFrames.store(left - 1, std::memory_order_relaxed);
			REX::INFO("Exit lens: the game asked for {:.1f} degrees; {:.1f} instead", a_fov, fov);
			return fov;
		}

		struct LensHook2
		{
			static void Thunk(void* a_camera, float a_fov)
			{
				if (!g_cutOwnsLens.load(std::memory_order_relaxed)) {
					Hook(a_camera, ExitLens(LensFor(a_fov), false));
				}
			}
			static inline REL::THook<void(void*, float)> Hook{ "CCC_Lens2", REL::EHookStep::None, REL::ID(113316), 0x1FD, Thunk };
		};
		struct LensHook3
		{
			static void Thunk(void* a_camera, float a_fov)
			{
				if (!g_cutOwnsLens.load(std::memory_order_relaxed)) {
					Hook(a_camera, ExitLens(LensFor(a_fov), false));
				}
			}
			static inline REL::THook<void(void*, float)> Hook{ "CCC_Lens3", REL::EHookStep::None, REL::ID(113488), 0x498, Thunk };
		};

		struct ThirdPersonUpdateHook
		{
			static void Thunk(void* a_state, void* a_arg)
			{
				ReleaseThirdPersonExit();
				Hook(a_state, a_arg);
				// The game's own third-person camera, its first frame after an exit (0.9.46): which way
				// it looks against your body's heading, for the next exit's cut.
				if (g_thirdPersonAimPending.exchange(false, std::memory_order_relaxed)) {
					auto* camera = RE::PlayerCamera::GetSingleton();
					auto* you = RE::PlayerCharacter::GetSingleton();
					if (const auto game = camera && you ? Camera::PoseOf(camera->cameraRoot.get()) : std::nullopt) {
						const float aim = std::remainder(std::atan2(game->lookAt.x - game->position.x, game->lookAt.y - game->position.y) - you->GetAngle().z,
							2.0f * std::numbers::pi_v<float>);
						if (std::isfinite(aim) && std::abs(aim) < 0.1f) {  // (within about 6 degrees: anything else is you turning it)
							g_thirdPersonAim.store(aim, std::memory_order_relaxed);
							REX::INFO("Exit: the game's third-person camera looks {:+.2f} degrees off your body's heading; the next exit cuts to that", aim * 57.29578f);
						}
					}
				}
				if (FilmingActive()) {
					FilmFrame();  // people talking near you, filmed (0.8)
					return;
				}
				MaskRepairFrame("third-person");
				RememberGameplayView(g_thirdPersonView);
			}
			static inline REL::THookVFT<void(void*, void*)> Hook{
				"CCC_ThirdPersonUpdate", REL::EHookStep::None, RE::VTABLE::ThirdPersonState[0], kDialogueUpdateVtableIndex, Thunk
			};
		};

		// 1.1.3: the 3D update flags you're waiting on, not yet taken by the game. Your Set3DUpdateFlag
		// (PlayerCharacter's, Address Library 100721) ORs them into a word of the middle-high process
		// data ([[player+0x228]+8]+0x582), which the game clears when it takes them. Read from the
		// executable; nullopt if anything on the way can't be read.
		std::optional<std::uint16_t> PendingBodyUpdate()
		{
			auto*          player = RE::PlayerCharacter::GetSingleton();
			std::uintptr_t process = 0, middle = 0;
			std::uint16_t  flags = 0;
			if (!player || !SafeCopy(&process, reinterpret_cast<const std::uint8_t*>(player) + 0x228, sizeof(process)) || process < 0x10000 ||
				process > 0x7FFFFFFFFFFF || !SafeCopy(&middle, reinterpret_cast<const void*>(process + 8), sizeof(middle)) || middle < 0x10000 ||
				middle > 0x7FFFFFFFFFFF || !SafeCopy(&flags, reinterpret_cast<const void*>(middle + 0x582), sizeof(flags))) {
				return std::nullopt;
			}
			return flags;
		}

		float PlayerHeadAboveFeet()
		{
			auto* player = RE::PlayerCharacter::GetSingleton();
			const auto head = player ? Camera::HeadPosition(player) : std::nullopt;
			return head ? head->z - player->GetPosition().z : 0.0f;
		}

		// Right after we ask the game to change camera mode, it can render a frame before the
		// new mode's own update (and our hook on it) has run; the recording showed one wildly
		// aimed frame at that point. Re-apply the held shot immediately.
		void HoldShotNow(RE::PlayerCamera* a_camera)
		{
			auto* root = a_camera->cameraRoot.get();
			if (g_repair.pendingMode >= 0 && std::chrono::steady_clock::now() - g_repair.pendingSince > (g_repair.pendingMode == 17 ? 400ms : 120ms)) {
				g_repair.pendingMode = -1;
			}
			if (g_repair.pendingMode >= 0 && g_repair.pendingRoot && g_repair.pendingShot) {
				// A mode change is in flight: place the shot against where the root is going.
				Camera::ApplyRender(root, *g_repair.pendingShot, 0.0f, g_repair.pendingMode != 17, &*g_repair.pendingRoot);
				return;
			}
			if (a_camera->QCameraEquals(RE::CameraState::kDialogue)) {
				return;  // dialogue frames are placed by the dialogue camera hook
			}
			if (const auto* held = HeldPose()) {
				Camera::ApplyRender(root, *held, 0.0f, true);
			}
		}

		void ExpectMode(int a_mode, std::optional<Camera::Pose> a_root, std::optional<Camera::Pose> a_shot)
		{
			g_repair.pendingMode = a_root && a_shot ? a_mode : -1;
			g_repair.pendingRoot = a_root;
			g_repair.pendingShot = a_shot;
			g_repair.pendingSince = std::chrono::steady_clock::now();
		}

		// Asking the game for its dialogue camera when no conversation is live crashes it.
		bool ReturnToDialogueCamera(RE::PlayerCamera* a_camera)
		{
			static const RE::BSFixedString dialogueMenu{ "DialogueMenu" };
			auto*                          ui = RE::UI::GetSingleton();
			auto*                          speaker = Speaker();
			if (!ui || !ui->IsMenuOpen(dialogueMenu) || !speaker || !Camera::HeadPosition(speaker)) {
				REX::WARN("Conversation is no longer live; not returning to the dialogue camera");
				End();
				return false;
			}
			a_camera->SetCameraState(RE::CameraState::kDialogue);
			if (g_firstPersonView && g_state.smoothNpcHead && g_repair.stage != RepairStage::kIdle) {
				// The dialogue camera's root sits at the player's eyes looking at the speaker.
				Camera::Pose root{ g_firstPersonView->position, *g_state.smoothNpcHead };
				auto         playerHead = RE::PlayerCharacter::GetSingleton()->GetPosition();
				playerHead.z += g_standingHeadHeight;
				const auto shot = g_state.povNpcShot ? Camera::Shot(playerHead, *g_state.smoothNpcHead, -0.30f, 0.0f, 0.0f) :
				                                       Camera::OverShoulder(playerHead, *g_state.smoothNpcHead);
				ExpectMode(17, root, shot);
			}
			HoldShotNow(a_camera);
			return true;
		}

		// An attempt didn't work. Make sure the game is back in its dialogue camera, then try
		// again later (not immediately: 0.3.12 kept re-requesting first person every 16 ms for
		// 1.8 s, which left the body stuck in a T-pose). After the last attempt, give up and
		// keep the player out of frame for this conversation.
		void AbortAttempt(RE::PlayerCamera* a_camera, std::chrono::steady_clock::time_point a_now, const char* a_why, bool a_refused = false)
		{
			if (!a_camera->QCameraEquals(RE::CameraState::kDialogue) && !ReturnToDialogueCamera(a_camera)) {
				return;  // conversation is over; End() already ran
			}
			const auto attempts = g_repair.attempts + 1;
			g_repair = Repair{};
			g_repair.attempts = attempts;
			g_state.bodyReady = false;  // whatever we assumed mid-attempt, the body isn't confirmed
			g_lastHookTime = a_now;
			// When the game refuses to leave its dialogue camera (seated NPCs, in every log so
			// far), it refuses every time; further attempts only make the picture flicker.
			// Test: when refused on the opening frames, ask once more a few seconds in, to
			// learn whether the game only refuses while it is setting the conversation up.
			if (a_refused && !g_state.lateRetryDone) {
				g_state.lateRetryDone = true;
				g_state.hidePlayer = true;
				g_repair.attempts = 0;
				g_repair.nextAttemptAt = a_now + 2500ms;
				REX::WARN("Body repair: refused ({}); the player stays out of frame for now, one more attempt in 2.5 s", a_why);
				return;
			}
			if (attempts >= kRepairMaxAttempts || a_refused) {
				REX::WARN("Body repair: attempt {} failed ({}); giving up. The player will be kept out of frame this conversation", attempts, a_why);
				g_state.needsBodyRepair = false;
				g_state.bodyReady = false;
				g_state.hidePlayer = true;
				g_state.reRepairs = 99;
				return;
			}
			REX::INFO("Body repair: attempt {} failed ({}); will try again shortly", attempts, a_why);
			g_repair.nextAttemptAt = a_now + kRepairBackoff;
		}

		// One step of the body repair. Caller holds g_lock; main thread only.
		// 1.2.0: after the switch to third person, your body as the game builds it: ready once no
		// 3D update is pending for you ([[player+0x228]+8]+0x582) and your head has held still at
		// standing height (or, seated, wherever it rests) for a few samples, after 100 ms at least.
		// 2 s at most: then shown anyway (the log says so), as the game's own third person would.
		void StepSwitchWait(std::chrono::steady_clock::time_point a_now)
		{
			static std::chrono::steady_clock::time_point lastSample{};
			static std::optional<RE::NiPoint3>           lastHead{};
			auto*      player = RE::PlayerCharacter::GetSingleton();
			const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(a_now - g_state.switchAt).count();
			if (!player) {
				return;
			}
			if (a_now - lastSample < 12ms) {
				return;
			}
			lastSample = a_now;
			const auto pending = PendingBodyUpdate();
			const auto head = Camera::HeadPosition(player);
			bool       still = false;
			if (head && lastHead) {
				const float dx = head->x - lastHead->x, dy = head->y - lastHead->y, dz = head->z - lastHead->z;
				still = dx * dx + dy * dy + dz * dz < 0.0025f;
			}
			lastHead = head;
			const float height = head ? head->z - player->GetPosition().z : 0.0f;
			const bool  seated = g_state.seatedAtStart || PlayerOnFurniture();
			const bool  placed = seated ? height > 0.5f : height >= kStandingHeadHeight - 0.05f && height < 2.2f;
			const bool  quiet = !pending || *pending == 0;
			g_state.switchStable = still && placed && quiet ? g_state.switchStable + 1 : 0;
			if ((waited >= 40 && g_state.switchStable >= 3) || waited >= 2000) {
				g_state.switchWait = false;
				g_state.bodyReady = true;
				g_state.bodyReadyAt = a_now;
				g_lastBuiltHead = height;
				g_lastBuiltAt = std::chrono::steady_clock::now();
				lastHead.reset();
				REX::INFO("Third-person switch: your body {} after {} ms (head {:.2f} m above feet; pending 3D update {:#x}){}", waited >= 2000 ? "taken as ready" : "ready",
					waited, height, pending ? *pending : 0xFFFF, waited >= 2000 ? "; 2 s without it settling" : "");
				if (Settings::Get().debugLog) {
					REX::INFO("Body: your 3D: {}", Visibility::Describe());
				}
			}
		}

		void StepRepair(RE::PlayerCamera* a_camera, std::chrono::steady_clock::time_point a_now)
		{
			const bool first = a_camera->QCameraEquals(RE::CameraState::kFirstPerson) || a_camera->QCameraEquals(RE::CameraState::kIronSights);
			const bool third = a_camera->QCameraEquals(RE::CameraState::kThirdPerson);
			const bool dialogue = a_camera->QCameraEquals(RE::CameraState::kDialogue);

			if (g_repair.stage == RepairStage::kIdle) {
				// Wait for a quiet moment: after the game's own opening has settled and the NPC's
				// first line is under way. Asking for first person while the game is still setting
				// up the conversation gets overridden straight away.
				const auto elapsed = a_now - g_state.started;
				const bool npcSpeaking = g_state.npcEverTalked && a_now - g_state.npcTalkStart >= 200ms;
				// First attempt: straight away, on the conversation's first frames (see HeldPose).
				const bool early = g_repair.attempts == 0 && g_state.reRepairs == 0 &&
				                   g_firstPersonView && elapsed < kRepairStartDelay;
				if (!dialogue) {
					return;
				}
				// Direct method: ask the game to refresh the player's 3D model. With the dialogue
				// camera active it builds the full body, with no camera switching at all.
				if (!g_state.directFailed) {
					auto* player = RE::PlayerCharacter::GetSingleton();
					if (!player) {
						return;
					}
					if (!g_state.directRequested) {
						g_state.directRequested = true;
						g_state.directAt = a_now;
						g_state.directStable = 0;
						g_state.directLastHead.reset();
						g_state.directStartHead = PlayerHeadAboveFeet();
						g_state.directBuildingLogged = false;
						g_state.directLastSample = a_now;
						g_state.directTaken = false;
						REX::INFO("Body rebuild (direct): 3D update requested with flags {} (head {:.2f} m above feet, {} ms into the conversation)",
							BodyUpdateFlags(), PlayerHeadAboveFeet(), std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
						player->Set3DUpdateFlag(BodyUpdateFlags());
						return;
					}
					if (!g_state.directTaken) {
						if (const auto pending = PendingBodyUpdate(); !pending || (*pending & BodyUpdateFlags()) == 0) {
							g_state.directTaken = true;
							g_state.directTakenAt = a_now;
							if (pending && (Settings::Get().debugLog || g_state.directRetries > 0)) {
								REX::INFO("Body rebuild (direct): the game took the request after {} ms",
									std::chrono::duration_cast<std::chrono::milliseconds>(a_now - g_state.directAt).count());
							}
						}
					}
					if (a_now - g_state.directLastSample >= 12ms) {
						g_state.directLastSample = a_now;
						const auto head = Camera::HeadPosition(player);
						if (head && g_state.directLastHead) {
							const float dx = head->x - g_state.directLastHead->x, dy = head->y - g_state.directLastHead->y, dz = head->z - g_state.directLastHead->z;
							const bool  still = dx * dx + dy * dy + dz * dz < 0.0025f;
							const float height = head->z - player->GetPosition().z;
							// Seated (a bar stool, 0.9.2 test at the Viewport): the first-person body's
							// head was at 1.09 m and the full body's at 1.55, short of standing height,
							// so the body was never taken as built and you stayed hidden. Sitting, the
							// first-person head starts well below standing height; built, it rises.
							const bool  seated = g_state.directStartHead > 0.3f && g_state.directStartHead < kStandingHeadHeight - 0.25f;
							// 0.9.9: a conversation that picks up again a moment after the last (0.9.8
							// test, the Viewport bar: buying a drink paused the game's conversation
							// camera for a second, so the mod ended it and started a new one) starts
							// with the full body already built, seated at 1.55 m: never taken as built,
							// so you were hidden and the game asked twice more. Your last built
							// height, within the last minute, counts as built (0.9.17: 5 s until then;
							// the 0.9.16 test spent 6 s in the drink menu and you stayed hidden, and
							// the exit took the older path). Sitting, the first-person body's head is
							// far below the full body's, so the height alone tells them apart.
							const bool  rebuiltJustNow = g_lastBuiltHead > 0.3f && std::chrono::steady_clock::now() - g_lastBuiltAt < 60s &&
							                             std::abs(height - g_lastBuiltHead) < 0.08f;
							const bool  standing = height >= kStandingHeadHeight || (seated && height > g_state.directStartHead + 0.2f && height < 2.2f) || rebuiltJustNow;
							g_state.directStable = still && standing ? g_state.directStable + 1 : 0;
						}
						g_state.directLastHead = head;
					}
					const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(a_now - g_state.directAt).count();
					if (g_state.directStable >= 3) {
						REX::INFO("Body rebuild (direct): full body ready after {} ms (head {:.2f} m above feet)", waited, PlayerHeadAboveFeet());
						if (Settings::Get().debugLog || g_state.directRetries > 0) {
							REX::INFO("Body: your 3D: {}", Visibility::Describe());
						}
						g_lastBuiltHead = PlayerHeadAboveFeet();
						g_lastBuiltAt = std::chrono::steady_clock::now();
						g_state.needsBodyRepair = false;
						g_state.bodyReady = true;
						g_state.bodyReadyAt = a_now;
						g_state.hidePlayer = false;
						// Keep the opening shot (from the player's eyes) until the conversation's
						// first real cut; cutting to over the shoulder as soon as the body was
						// ready made a 0.1 s shot that read as a flicker.
						g_state.restoreFirstPerson = false;
						return;
					}
					// 0.8.4 test: asking again at 0.7 s, with the first answer arriving at 0.83 s,
					// left your head missing in a conversation with Vasco; the game usually answers
					// within about a second.
					if (waited < 1200) {
						return;
					}
					// 1.2.0 (the user's test, Akila, Ethan Nash at Aggies, from first person: headless, the
					// third time with the same pattern): the game took the request at once, then 1.2 s in
					// your head was at 1.17 m, the body coming apart for the rebuild, and asking again
					// then, and the camera cycle at 2 s, landed on a rebuild under way (that session's
					// rebuilds took up to 1.2 s; the 1.1.2 case was ready at 1.33 s, Akila's 1.1.2 one at
					// 3.6 s). Standing, your head well below where it started is the game building
					// your body: no new request and no camera cycle then, up to 6 s, only waiting.
					{
						const float nowHead = PlayerHeadAboveFeet();
						const bool  startStanding = g_state.directStartHead >= kStandingHeadHeight - 0.1f;
						const bool  building = g_state.directTaken && startStanding && nowHead > 0.3f && nowHead < g_state.directStartHead - 0.3f;
						if (building && waited < 6000) {
							if (!g_state.directBuildingLogged) {
								g_state.directBuildingLogged = true;
								g_state.povNpcShot = true;
								REX::INFO("Body rebuild (direct): the game is building your body ({} ms in; head {:.2f} m above feet, {:.2f} at the start): waiting, not asking again",
									waited, nowHead, g_state.directStartHead);
							}
							return;
						}
					}
					// 0.6.2 logs: the game sometimes takes 1.5-3 s to act on the request (the new
					// model arrived after we had given up, so a conversation with Violet showed no
					// player, and Dirk's and a merchant's fell back to the camera cycle, which
					// flickers). Ask again, keep the camera off the player meanwhile (their shots
					// of the NPC from the player's eyes), and wait longer before the fallback.
					const int dueRetries = waited < 1500 ? 1 : waited < 2500 ? 2 : 3;
					// 1.1.3 (the Akila test: three more requests while a slow rebuild, 3.6 s, was under
					// way, then your head missing): ask again only once the game has taken the last
					// request and had a second with it. While it's still waiting, asking again changes
					// nothing; once it's building, asking again starts another rebuild over it.
					const bool takenAWhile = g_state.directTaken && a_now - g_state.directTakenAt >= 1000ms;
					if (g_state.directRetries < dueRetries && waited < 4000 && takenAWhile) {
						++g_state.directRetries;
						g_state.everRetried = true;
						g_state.directTaken = false;
						g_state.povNpcShot = true;
						REX::INFO("Body rebuild (direct): no full body yet after {} ms (head {:.2f} m above feet); asking again ({})", waited, PlayerHeadAboveFeet(),
							g_state.directRetries);
						player->Set3DUpdateFlag(BodyUpdateFlags());
						return;
					}
					if (waited < (g_state.backgroundScene ? 4000 : 2000)) {
						return;
					}
					if (g_state.backgroundScene) {
						// The fallback switches the game's camera to first person and back while
						// the conversation runs. With the speaker in a background scene (0.4.10:
						// Jupiter, whose lines then played on top of each other) don't risk it.
						REX::WARN("Body rebuild (direct): no full body after {} ms (head {:.2f} m above feet); the speaker is in a background scene, so no camera switching: you stay out of frame this conversation", waited, PlayerHeadAboveFeet());
						g_state.needsBodyRepair = false;
						g_state.bodyReady = false;
						g_state.hidePlayer = true;
						g_state.reRepairs = 99;
						return;
					}
					if (g_state.seatedAtStart || PlayerOnFurniture()) {
						// 1.0 (the user: a conversation with Sarah aboard the Cryoknox, the camera
						// "bounced around like crazy"): you sitting. The camera cycle takes the body as
						// built only at standing height, which a seated body never reaches, so it
						// switched the game's camera to first and third person and back four times,
						// failed each time, and gave up. Sitting, you stay out of frame instead.
						REX::WARN("Body rebuild (direct): no full body after {} ms (head {:.2f} m above feet); you're sitting, where the camera cycle can't tell a built body, so no camera switching: you stay out of frame this conversation", waited, PlayerHeadAboveFeet());
						g_state.needsBodyRepair = false;
						g_state.bodyReady = false;
						g_state.hidePlayer = true;
						g_state.reRepairs = 99;
						return;
					}
					REX::WARN("Body rebuild (direct): no full body after {} ms (head {:.2f} m above feet); falling back to the camera cycle", waited, PlayerHeadAboveFeet());
					g_state.directFailed = true;
					g_state.povNpcShot = true;  // the camera cycle needs its opening shot
				}
				if (!early && (a_now < g_repair.nextAttemptAt || elapsed < kRepairStartDelay ||
								  (!npcSpeaking && elapsed < kRepairFallbackStart))) {
					return;
				}
				REX::INFO("Body repair: attempt {} (head {:.2f} m above feet, {} ms into the conversation)", g_repair.attempts + 1, PlayerHeadAboveFeet(),
					std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
				g_repairMaskedFrames = 0;
				g_repair.early = early;
				if (early) {
					// The player's first-person view, moved a little forward along its own line
					// of sight: during the rebuild the full body appears at the player's position,
					// and a camera exactly at the eyes ends up inside the head.
					auto        held = *g_firstPersonView;
					const float dx = held.lookAt.x - held.position.x, dy = held.lookAt.y - held.position.y, dz = held.lookAt.z - held.position.z;
					const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
					if (len > 1e-3f) {
						const float k = 0.25f / len;
						held.position.x += dx * k;
						held.position.y += dy * k;
						held.position.z += dz * k;
						held.lookAt.x += dx * k;
						held.lookAt.y += dy * k;
						held.lookAt.z += dz * k;
					}
					g_repair.earlyHeld = held;
				}
				g_repair.stageStart = a_now;
				g_repair.deadline = a_now + kRepairTimeout;
				g_state.restoreFirstPerson = true;
				// With some NPCs (seated or busy ones, in the 0.3.13 log) the game refuses to
				// leave its dialogue camera for first person. On every second attempt, ask for
				// third person directly instead of going through first person.
				if (g_repair.attempts % 2 == 1) {
					REX::INFO("Body repair: this attempt asks for third person directly");
					g_repair.stage = RepairStage::kAcquireThird;
					a_camera->ForceThirdPerson();
				} else {
					g_repair.stage = RepairStage::kAcquireFirst;
					a_camera->ForceFirstPerson();  // once; never repeated within an attempt
				}
				HoldShotNow(a_camera);
				return;
			}
			if (!Speaker()) {
				REX::INFO("Body repair: conversation ended mid-repair");
				End();
				return;
			}
			if (a_now >= g_repair.deadline) {
				return AbortAttempt(a_camera, a_now, "timed out");
			}

			switch (g_repair.stage) {
			case RepairStage::kAcquireFirst:
				if (first) {
					g_repair.stage = RepairStage::kHoldFirst;
					g_repair.stageStart = a_now;
				} else if (a_now - g_repair.stageStart > kRepairAcquire) {
					return AbortAttempt(a_camera, a_now, "the game did not switch to first person", true);
				}
				return;
			case RepairStage::kHoldFirst:
				if (a_now - g_repair.stageStart < kRepairHoldFirst) {
					return;
				}
				g_repair.stage = RepairStage::kAcquireThird;
				g_repair.stageStart = a_now;
				a_camera->ForceThirdPerson();
				if (const auto* held = HeldPose()) {
					ExpectMode(20, PredictThirdPersonRoot(), *held);
				}
				HoldShotNow(a_camera);
				return;
			case RepairStage::kAcquireThird:
				if (third) {
					g_repair.stage = RepairStage::kHoldThird;
					g_repair.stageStart = a_now;
				} else if (a_now - g_repair.stageStart > kRepairAcquire) {
					return AbortAttempt(a_camera, a_now, "the game did not switch to third person", true);
				}
				return;
			case RepairStage::kHoldThird:
			{
				// The third-person skeleton exists a few frames before the animation system has
				// posed it. Stay in third person until the head has stopped moving and is at
				// standing height, not just for a fixed time.
				if (a_now - g_repair.lastHeadSample >= 16ms) {
					g_repair.lastHeadSample = a_now;
					auto*      player = RE::PlayerCharacter::GetSingleton();
					const auto head = player ? Camera::HeadPosition(player) : std::nullopt;
					if (head && g_repair.lastHead) {
						const float dx = head->x - g_repair.lastHead->x, dy = head->y - g_repair.lastHead->y, dz = head->z - g_repair.lastHead->z;
						const bool  still = dx * dx + dy * dy + dz * dz < 0.0025f;
						const bool  standing = head->z - player->GetPosition().z > kStandingHeadHeight;
						g_repair.stableSamples = still && standing ? g_repair.stableSamples + 1 : 0;
					}
					g_repair.lastHead = head;
				}
				const auto held = a_now - g_repair.stageStart;
				if (held < kRepairHoldThird || (g_repair.stableSamples < 3 && held < kRepairHoldThirdMax)) {
					return;
				}
				// An early rebuild whose body was seen standing and still: the conversation's
				// first real shot can be the over-the-shoulder one, with the player in it.
				if (g_repair.early && g_repair.stableSamples >= 3) {
					g_state.povNpcShot = false;
					g_state.bodyReady = true;
					g_state.bodyReadyAt = a_now + 300ms;
				}
				g_repair.stage = RepairStage::kRestoreDialogue;
				g_repair.nextRetry = a_now + 32ms;
				ReturnToDialogueCamera(a_camera);
				return;
			}
			case RepairStage::kRestoreDialogue:
				if (dialogue) {
					g_repair.stage = RepairStage::kSettle;
					g_repair.stageStart = a_now;
					g_repair.settleFrames = 0;
				} else if (a_now >= g_repair.nextRetry) {
					if (!ReturnToDialogueCamera(a_camera)) {
						return;
					}
					g_repair.nextRetry = a_now + 32ms;
				}
				return;
			case RepairStage::kSettle:
				if (!dialogue) {
					g_repair.stage = RepairStage::kRestoreDialogue;
					g_repair.nextRetry = a_now;
					return;
				}
				if (a_now - g_repair.stageStart < kRepairSettle || g_repair.settleFrames < kRepairSettleFrames) {
					return;
				}
			{
				const float height = PlayerHeadAboveFeet();
				const auto  cycle = g_repair.cycle + 1;
				(void)cycle;
				if (height < kStandingHeadHeight) {
					return AbortAttempt(a_camera, a_now, "the full body was not built");
				}
				REX::INFO("Body repair: done on attempt {}; head {:.2f} m above feet; shot held for {} frames during the cycle; {} camera updates missed so far this session", g_repair.attempts + 1, height, g_repairMaskedFrames, g_hookLockMisses.load());
				if (g_repair.early || g_state.directFailed) {
					// Nothing of the conversation has been shown yet, so the first shot of the NPC
					// can be the normal over-the-shoulder one. After a late fallback (the direct
					// rebuild failed), the conversation was already on the director's shot: go
					// back to it rather than staying at your eyes until the next cut (0.4.9 log,
					// 5 s of the NPC from your eyes).
					g_state.povNpcShot = false;
				}
				g_repair = Repair{};
				g_state.needsBodyRepair = false;
				g_state.bodyReady = true;
				g_state.bodyReadyAt = a_now + 300ms;  // a few more frames for the pose to settle
				return;
			}
			default:
				return;
			}
		}

		// After a conversation that began in first person, put first person back once the
		// game has left its dialogue camera. Caller holds g_lock; main thread only.
		void StepFirstPersonRestore(RE::PlayerCamera* a_camera, std::chrono::steady_clock::time_point a_now)
		{
			if (g_state.active) {
				g_restoreFirstPersonPending = false;  // a new conversation started; it will handle it
				return;
			}
			if (a_camera->QCameraEquals(RE::CameraState::kDialogue)) {
				g_restoreFirstPersonDeadline = a_now + 1500ms;  // dialogue still closing; keep waiting
				return;
			}
			if (a_camera->QCameraEquals(RE::CameraState::kFirstPerson)) {
				REX::INFO("First person restored");
				g_restoreFirstPersonPending = false;
				return;
			}
			if (g_pilotingShip.load(std::memory_order_acquire)) {
				g_restoreFirstPersonPending = false;
				return;
			}
			if (a_now >= g_restoreFirstPersonDeadline) {
				REX::WARN("First person restore timed out; forcing camera state");
				a_camera->SetCameraState(RE::CameraState::kFirstPerson);
				g_restoreFirstPersonPending = false;
				return;
			}
			if (a_now >= g_restoreFirstPersonNext) {
				a_camera->ForceFirstPerson();
				g_restoreFirstPersonNext = a_now + 32ms;
			}
		}

		// Diagnostic for using the lines' emotions: the subtitle of the line the speaker has
		// just started, the dialogue record it comes from, and what the record's response
		// holds around where Cassiopeia reads its facial "archetype" keyword.
		// SEH can't live in a function with C++ objects to unwind, so the raw reads are here.
		// Only the type and ID are read straight from memory (guarded). The editor ID needs a
		// virtual call, which on something that isn't really a form would run an unrelated
		// function of that object (0.4.9 crash). So the pointer must first be confirmed as a
		// real form: the game's form table has to return this exact object for its ID.
		bool ReadFormFields(std::uintptr_t a_ptr, std::uint32_t& a_type, std::uint32_t& a_id)
		{
			__try {
				a_type = *reinterpret_cast<const std::uint8_t*>(a_ptr + 0x2E);
				a_id = *reinterpret_cast<const std::uint32_t*>(a_ptr + 0x28);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		const char* EditorIdUnsafe(const RE::TESForm* a_form)
		{
			__try {
				const char* editorId = a_form->GetFormEditorID();
				if (editorId) {
					volatile char probe = editorId[0];
					(void)probe;
				}
				return editorId;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		bool ReadFormInfo(std::uintptr_t a_ptr, std::uint32_t& a_type, std::uint32_t& a_id, const char*& a_editorId)
		{
			a_editorId = nullptr;
			if (a_ptr < 0x10000 || a_ptr > 0x7FFFFFFFFFFF || (a_ptr & 7) != 0 || !ReadFormFields(a_ptr, a_type, a_id)) {
				return false;
			}
			if (a_id == 0 || a_type >= 0xB0) {
				return false;
			}
			auto* form = RE::TESForm::LookupByID(a_id);
			if (reinterpret_cast<std::uintptr_t>(form) != a_ptr) {
				return false;  // not a registered form: never call into it
			}
			a_editorId = EditorIdUnsafe(form);
			return true;
		}

		// ---- Focus on the person in shot (0.5.0) --------------------------------------------
		// The game's conversation blur is one of its Dialogue_Close/Medium/Long_DOF image-space
		// modifiers, and it reads their settings live while it runs (0.4.22 tests). In 1.16.244:
		// +0x38C blur strength (2 / 2 / 0.7), +0x398 focus distance (1.5 / 3 / 8 m), +0x3A4
		// sharp-zone depth (6 / 12 / 20). The game focuses as if the camera were at your eyes;
		// setting the focus distance to the distance from our camera to the person in shot puts
		// the focus on them.
		struct BlurRecord
		{
			std::uintptr_t form{ 0 };
			float          strength{ 0.0f }, distance{ 0.0f }, range{ 0.0f };
		};
		std::array<BlurRecord, 3> g_blurRecords{};
		bool                      g_blurRecordsRead = false;
		std::atomic<bool>         g_blurRecordsChanged{ false };
		std::atomic<bool>         g_blurReady{ false };  // read and usable (main thread sets it)
		std::atomic<float>        g_blurWritten{ -1.0f };  // the shot distance last written (-1: the game's own)
		constexpr std::size_t     kBlurStrength = 0x38C, kBlurDistance = 0x398, kBlurRange = 0x3A4;

		bool ReadBlurRecords()
		{
			if (g_blurRecordsRead) {
				return g_blurRecords[0].form != 0;
			}
			g_blurRecordsRead = true;
			const std::array<std::uint32_t, 3> ids{ 0x10A27, 0x10A4C, 0x10E34 };
			for (std::size_t i = 0; i < ids.size(); ++i) {
				const auto    form = reinterpret_cast<std::uintptr_t>(RE::TESForm::LookupByID(ids[i]));
				std::uint32_t type = 0, id = 0;
				const char*   editorId = nullptr;
				BlurRecord    r{};
				if (!form || !ReadFormInfo(form, type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kIMAD)) ||
					!SafeCopy(&r.strength, reinterpret_cast<const void*>(form + kBlurStrength), 4) ||
					!SafeCopy(&r.distance, reinterpret_cast<const void*>(form + kBlurDistance), 4) ||
					!SafeCopy(&r.range, reinterpret_cast<const void*>(form + kBlurRange), 4)) {
					REX::WARN("Focus: conversation blur record {:08X} not readable; focus on the person in shot is off", ids[i]);
					g_blurRecords = {};
					return false;
				}
				// Only if the values look like blur settings (another game version, or a mod that
				// changes these records' layout, would put them elsewhere).
				if (!(r.strength >= 0.0f && r.strength < 20.0f && r.distance > 0.1f && r.distance < 100.0f && r.range > 0.1f && r.range < 1000.0f)) {
					REX::WARN("Focus: {} holds ({}, {}, {}), which don't look like blur settings; focus on the person in shot is off", editorId ? editorId : "",
						r.strength, r.distance, r.range);
					g_blurRecords = {};
					return false;
				}
				r.form = form;
				g_blurRecords[i] = r;
				REX::INFO("Focus: conversation blur {:08X} '{}': strength {:.2f}, focus {:.2f} m, sharp zone {:.2f}", id, editorId ? editorId : "", r.strength,
					r.distance, r.range);
			}
			return true;
		}

		void WriteBlurRecords(float a_shotDistance, bool a_deepLong, float a_beyond)
		{
			for (const auto& r : g_blurRecords) {
				if (!r.form) {
					continue;
				}
				const float distance = a_shotDistance > 0.3f ? a_shotDistance : r.distance;
				const float range = a_deepLong && a_shotDistance > a_beyond ? (std::max)(r.range * 4.0f, 50.0f) : r.range;
				// No blur at all on the far (room) shots: past about 8 m the game's blur kept
				// things near the camera sharp and the people soft (0.8.0 test, the Lodge).
				// 0.8.10: none either before the first shot (no distance yet): the game's own
				// focus, 1.5 m, blurred the opening frame of a shot 4 m away.
				const float strength = a_shotDistance > kNoBlurBeyond || a_shotDistance <= 0.3f ? 0.0f : r.strength;
				SafeWrite(reinterpret_cast<void*>(r.form + kBlurStrength), &strength, 4);
				SafeWrite(reinterpret_cast<void*>(r.form + kBlurDistance), &distance, 4);
				SafeWrite(reinterpret_cast<void*>(r.form + kBlurRange), &range, 4);
			}
			g_blurRecordsChanged = true;
		}

		void PutBackBlurRecords()
		{
			for (const auto& r : g_blurRecords) {
				if (r.form) {
					SafeWrite(reinterpret_cast<void*>(r.form + kBlurStrength), &r.strength, 4);
					SafeWrite(reinterpret_cast<void*>(r.form + kBlurDistance), &r.distance, 4);
					SafeWrite(reinterpret_cast<void*>(r.form + kBlurRange), &r.range, 4);
				}
			}
			g_blurRecordsChanged = false;
			g_blurWritten.store(-1.0f, std::memory_order_relaxed);
		}

		// 0.8.10: the focus follows a cut on the same frame. It was set from the main thread, a
		// frame or two after the camera moved, so the first frame of a shot could be focused for
		// the last one (a blurred flash, most visible at the start of a conversation).
		void FocusOnShot(float a_distance)
		{
			const auto& st = Settings::Get();
			if (!st.focusOnSubject || !g_blurReady.load(std::memory_order_acquire) || g_state.handedBack || g_state.smallSpeaker) {
				return;
			}
			if (std::abs(a_distance - g_blurWritten.load(std::memory_order_relaxed)) < 0.05f) {
				return;
			}
			g_blurWritten.store(a_distance, std::memory_order_relaxed);
			WriteBlurRecords(a_distance, st.deepFocusLongShots, st.deepFocusBeyond);
		}

		// The line's facial expression ("emotion"), as the game's animators tagged it:
		// speaker's voice data +0x440 -> +0x10 = the dialogue record (INFO); its responses
		// list at +0x70; the first response holds the expression keyword at +0x18, e.g.
		// AnimFaceArchetypeFriendly. Found in 0.4.8-0.4.11. Every read is guarded and every
		// pointer confirmed as a real game record before it's used.
		// The dialogue record (INFO) the actor's voice data points at, or 0.
		std::uintptr_t LineInfo(RE::Actor* a_speaker)
		{
			if (!a_speaker || !a_speaker->currentProcess || !a_speaker->currentProcess->high) {
				return 0;
			}
			const auto     base = reinterpret_cast<std::uintptr_t>(a_speaker->currentProcess->high);
			std::uintptr_t holder = 0, info = 0;
			if (!SafeCopy(&holder, reinterpret_cast<const void*>(base + 0x440), sizeof(holder)) || holder < 0x10000 || holder > 0x7FFFFFFFFFFF ||
				!SafeCopy(&info, reinterpret_cast<const void*>(holder + 0x10), sizeof(info))) {
				return 0;
			}
			std::uint32_t type = 0, id = 0;
			const char*   editorId = nullptr;
			return ReadFormInfo(info, type, id, editorId) && type == static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kINFO)) ? info : 0;
		}

		// The expression tag on a dialogue record's first response ("none" if it has none).
		std::string InfoEmotion(std::uintptr_t a_info)
		{
			std::uintptr_t response = 0, keyword = 0;
			auto           ok = [](std::uintptr_t a_p) { return a_p > 0x10000 && a_p < 0x7FFFFFFFFFFF; };
			if (!SafeCopy(&response, reinterpret_cast<const void*>(a_info + 0x70), sizeof(response)) || !ok(response) ||
				!SafeCopy(&keyword, reinterpret_cast<const void*>(response + 0x18), sizeof(keyword)) || !ok(keyword)) {
				return "none";
			}
			std::uint32_t type = 0, id = 0;
			const char*   editorId = nullptr;
			if (!ReadFormInfo(keyword, type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kKYWD)) || !editorId) {
				return "none";
			}
			std::string_view name{ editorId };
			constexpr std::string_view prefix{ "AnimFaceArchetype" };
			if (name.starts_with(prefix)) {
				name.remove_prefix(prefix.size());
			}
			return std::string{ name };
		}

		// Diagnostic (0.7.3): where the game keeps the line you just chose. Your own voice data
		// never shows it (0.7.2), so look through the dialogue menu's topic manager for
		// dialogue records, directly or one pointer away, and log each with its tag.
		void OnOptionChosen(const std::string& a_text, bool a_persuasion)
		{
			// A close-up of you for a tagged option (0.8.16; CCC SF's presets): every tag but a
			// payment ([Pay 500 Credits] is a transaction). The confrontational skills always an
			// extreme close-up; the others by iExtremeCloseUpChancePlayer, as the NPCs' are.
			// Every option in a persuasion too, tagged or not: each is a skill check (0.8.17).
			if (g_state.active && !g_state.handedBack && Director::ChoiceCloseUps()) {
				const auto open = a_text.find('[');
				const auto close = a_text.find(']');
				const bool tagged = open != std::string::npos && close != std::string::npos && close > open + 1 && open <= 3;
				if (tagged || a_persuasion) {
					std::string tag = tagged ? a_text.substr(open + 1, close - open - 1) : std::string{ "persuasion" };
					std::ranges::transform(tag, tag.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
					if (!tag.starts_with("pay")) {
						bool extreme = false;
						for (const std::string_view key : { "intimidat", "threat", "manipulat", "deceiv", "lie", "attack" }) {
							extreme = extreme || tag.find(key) != std::string::npos;
						}
						g_state.choiceCloseUp = true;
						g_state.choiceExtreme = extreme;
						// 0.9.67: never shorter than the preset's shortest hold (the 0.9.60 quest-scene
						// log: five 2.0 s close-ups in one persuasion, each cut to and from in 2 s).
						const float choiceSeconds = (std::max)(Settings::Get().choiceCloseUpSeconds, Settings::Get().director ? Director::ShortestHold() : 0.0f);
						g_state.choiceInsertUntil = std::chrono::steady_clock::now() +
						                            std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(choiceSeconds));
						REX::INFO("Your choice '{}'{}: a close-up of you{}", tagged ? a_text.substr(0, close + 1) : a_text.substr(0, 40), a_persuasion ? " in a persuasion" : "",
							extreme ? " (extreme: a confrontational skill)" : "");
					}
				}
			}
			// Your face for an option with a skill tag (0.8).
			if (Settings::Get().playerFace && g_state.active && !g_state.handedBack) {
				auto        expression = Face::ForChoice(a_text);
				std::string reason;
				if (!expression.empty()) {
					const auto close = a_text.find(']');
					reason = close != std::string::npos ? a_text.substr(0, close + 1) : std::string{ "a question" };
				} else if (expression = Face::MaybeSignature(); !expression.empty()) {
					// An option without a skill tag: now and then you say it in character.
					std::string background;
					(void)Face::Signature(&background);
					reason = background;
				}
				if (!expression.empty()) {
					Face::Choose(expression, std::format("you chose '{}'", a_text.substr(0, 40)));
					if (Settings::Get().showMessages && Face::Current() == expression) {
						ShowHudMessage(std::format("You: {} ({})", expression, reason));
					}
				}
			}
			if (!Settings::Get().debugLog) {
				return;
			}
			static int calls = 0;
			if (++calls > 12) {
				return;
			}
			constexpr std::uint64_t kTopicManagerSingleton = 938421;
			if (!Hud::AddressKnown(kTopicManagerSingleton)) {
				REX::INFO("Your choice: topic manager not in the Address Library");
				return;
			}
			std::uintptr_t manager = 0;
			const auto     where = REL::ID(kTopicManagerSingleton).address();
			if (!SafeCopy(&manager, reinterpret_cast<const void*>(where), sizeof(manager)) || manager < 0x10000 || manager > 0x7FFFFFFFFFFF) {
				REX::INFO("Your choice: topic manager not there");
				return;
			}
			auto infoAt = [](std::uintptr_t a_p, std::uint32_t& a_id) {
				std::uint32_t type = 0;
				const char*   editorId = nullptr;
				return a_p > 0x10000 && a_p < 0x7FFFFFFFFFFF && ReadFormInfo(a_p, type, a_id, editorId) && type == static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kINFO));
			};
			std::array<std::uintptr_t, 128> words{};
			if (!SafeCopy(words.data(), reinterpret_cast<const void*>(manager), sizeof(words))) {
				return;
			}
			std::string found;
			for (std::size_t i = 0; i < words.size(); ++i) {
				std::uint32_t id = 0;
				if (infoAt(words[i], id)) {
					found += std::format("; +{:X} INFO {:08X} {}", i * 8, id, InfoEmotion(words[i]));
					continue;
				}
				if (words[i] > 0x10000 && words[i] < 0x7FFFFFFFFFFF) {
					std::array<std::uintptr_t, 8> inner{};
					if (SafeCopy(inner.data(), reinterpret_cast<const void*>(words[i]), sizeof(inner))) {
						for (std::size_t k = 0; k < inner.size(); ++k) {
							if (infoAt(inner[k], id)) {
								found += std::format("; +{:X}->+{:X} INFO {:08X} {}", i * 8, k * 8, id, InfoEmotion(inner[k]));
							}
						}
					}
				}
			}
			REX::INFO("Your choice '{}': {}", a_text.substr(0, 60), found.empty() ? std::string{ "no dialogue records in the topic manager" } : found.substr(2));
		}

		std::string LineEmotion(RE::Actor* a_speaker)
		{
			if (!a_speaker || !a_speaker->currentProcess || !a_speaker->currentProcess->high) {
				return {};
			}
			const auto     base = reinterpret_cast<std::uintptr_t>(a_speaker->currentProcess->high);
			std::uintptr_t holder = 0, info = 0, response = 0, keyword = 0;
			auto           ok = [](std::uintptr_t a_p) { return a_p > 0x10000 && a_p < 0x7FFFFFFFFFFF; };
			if (!SafeCopy(&holder, reinterpret_cast<const void*>(base + 0x440), sizeof(holder)) || !ok(holder) ||
				!SafeCopy(&info, reinterpret_cast<const void*>(holder + 0x10), sizeof(info))) {
				return {};
			}
			std::uint32_t type = 0, id = 0;
			const char*   editorId = nullptr;
			if (!ReadFormInfo(info, type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kINFO))) {
				return {};
			}
			if (!SafeCopy(&response, reinterpret_cast<const void*>(info + 0x70), sizeof(response)) || !ok(response) ||
				!SafeCopy(&keyword, reinterpret_cast<const void*>(response + 0x18), sizeof(keyword)) || !ok(keyword)) {
				return "none";
			}
			if (!ReadFormInfo(keyword, type, id, editorId) || type != static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kKYWD)) || !editorId) {
				return "none";
			}
			std::string_view name{ editorId };
			constexpr std::string_view prefix{ "AnimFaceArchetype" };
			if (name.starts_with(prefix)) {
				name.remove_prefix(prefix.size());
			}
			return std::string{ name };
		}

		// On-screen messages (bShowMessages, a testing aid): each line's expression tag and each
		// shot the camera uses, as one message when a line and the cut it brings come together,
		// e.g. "Sarah Morgan: Surprised (#3) | Camera: CloseUp (emotion close-up)".
		using MsgClock = std::chrono::steady_clock;

		struct HeldShot
		{
			std::string         text;
			MsgClock::time_point at{};
		};

		struct HeldLine
		{
			std::string         text;
			bool                 closeUp = false;
			bool                 waiting = false;
			MsgClock::time_point at{};
		};

		// How long a shot waits for a line to pair with (the camera may cut a frame or two
		// before the line is noticed), and how long a line waits for its cut.
		constexpr auto kShotWait = 350ms;
		constexpr auto kLineWait = 500ms;
		constexpr auto kCutBeforeLine = 300ms;

		std::mutex           g_hudQueueLock;  // worker threads -> main thread
		std::deque<HeldShot> g_hudQueue;
		std::deque<HeldShot> g_heldShots;  // main thread only
		HeldLine             g_heldLine;   // main thread only

		void ShowHudMessage(const std::string& a_text)
		{
			// During a filmed conversation, in the top bar (0.7.6: the game's notifications go
			// by too fast); otherwise the game's own notification.
			if (Hud::ShowMessage(a_text)) {
				return;
			}
			if (auto* source = RE::ShowHUDMessageEvent::GetEventSource()) {
				RE::ShowHUDMessageEvent event{ RE::BSFixedString{ a_text.c_str() }, RE::BSFixedString{ "" }, false, false };
				source->Notify(event);
			}
		}

		// A shot message from the camera's worker threads, shown from the main thread.
		void QueueHudMessage(std::string a_text)
		{
			std::scoped_lock lock{ g_hudQueueLock };
			if (g_hudQueue.size() < 6) {
				g_hudQueue.push_back({ std::move(a_text), MsgClock::now() });
			}
		}

		// The line's own part: a close-up emotion the camera didn't cut for says so.
		std::string LineText(const HeldLine& a_line)
		{
			if (!a_line.closeUp) {
				return a_line.text;
			}
			MsgClock::time_point cutAt{};
			const int            kind = Director::LastEmotionCut(cutAt);
			return kind != 0 && cutAt >= a_line.at - kCutBeforeLine ? a_line.text : a_line.text + " - no close-up";
		}

		// Main thread, every tick.
		void FlushHudMessages(MsgClock::time_point a_now)
		{
			{
				std::scoped_lock lock{ g_hudQueueLock };
				while (!g_hudQueue.empty()) {
					g_heldShots.push_back(std::move(g_hudQueue.front()));
					g_hudQueue.pop_front();
				}
			}
			auto& line = g_heldLine;
			if (line.waiting) {
				// Shots from just before the line can be its cut; take the latest of them, once
				// one arrives after the line starts or the wait is over.
				const bool cutSince = std::ranges::any_of(g_heldShots, [&](const HeldShot& a_shot) { return a_shot.at >= line.at; });
				if (cutSince || a_now >= line.at + kLineWait) {
					auto paired = g_heldShots.end();
					for (auto it = g_heldShots.begin(); it != g_heldShots.end(); ++it) {
						if (it->at >= line.at - kCutBeforeLine) {
							paired = it;
						}
					}
					while (!g_heldShots.empty() && g_heldShots.begin() != paired) {
						ShowHudMessage(g_heldShots.front().text);
						g_heldShots.pop_front();
					}
					if (paired != g_heldShots.end()) {
						ShowHudMessage(std::format("{} | {}", LineText(line), g_heldShots.front().text));
						g_heldShots.pop_front();
					} else {
						ShowHudMessage(std::format("{} | same shot", LineText(line)));
					}
					line.waiting = false;
				}
			}
			// Shots with no line to pair with.
			while (!g_heldShots.empty() && a_now >= g_heldShots.front().at + kShotWait &&
				   !(line.waiting && g_heldShots.front().at >= line.at - kCutBeforeLine)) {
				ShowHudMessage(g_heldShots.front().text);
				g_heldShots.pop_front();
			}
		}

		// A line the speaker has just started (named LogLineRecord until 0.9.50: it began as a
		// diagnostic): your face answers it, the testing message, the line's emotion in the log.
		void OnSpeakerLine(RE::Actor* a_speaker)
		{
			if (!a_speaker || !a_speaker->currentProcess || !a_speaker->currentProcess->high) {
				return;
			}
			const char* raw = a_speaker->currentProcess->high->strVoiceSubtitle.c_str();
			const auto  emotion = LineEmotion(a_speaker);
			const int   mode = Director::EmotionCloseUps();
			const int   tier = mode != 0 ? CloseUpTier(emotion) : 0;
			const bool  closeUp = tier > 0 && (mode != 3 || tier == 3);
			if (Settings::Get().debugLog) {
				REX::INFO("Line emotion: {} for '{}'{}", emotion.empty() ? "unknown" : emotion, std::string{ raw ? raw : "" }.substr(0, 60), closeUp ? " (close-up emotion)" : "");
			}
			// Your face answers the line (0.8): mirrored or a listener's response; untagged
			// lines give your face back to the game.
			std::string fromBackground;  // 0.9.28: shown in the testing message, so it's clear where the face came from
			if (Settings::Get().playerFace && g_state.active && !g_state.handedBack) {
				const char* who = a_speaker->GetDisplayFullName();
				auto expression = Face::ListeningTo(emotion);
				auto why = std::format("listening to {}: {}", who ? who : "the speaker", emotion.empty() ? "no expression" : emotion);
				if (expression.empty()) {
					// A neutral moment: now and then your background shows (0.7.11).
					std::string background;
					if (expression = Face::MaybeSignature(); !expression.empty()) {
						(void)Face::Signature(&background);
						why += std::format("; your {} side", background);
						fromBackground = background;
					}
				}
				Face::Listen(expression, why);
			}
			g_playerFaceShown.store(Settings::Get().playerFace && !Face::Current().empty(), std::memory_order_release);
			g_faceLineAt.store(std::chrono::steady_clock::now().time_since_epoch().count(), std::memory_order_release);
			if (Settings::Get().showMessages) {
				static std::unordered_map<std::string, int> seen;
				const auto  key = emotion.empty() ? std::string{ "unknown" } : emotion;
				const int   count = ++seen[key];
				const char* name = a_speaker->GetDisplayFullName();
				if (g_heldLine.waiting) {  // a line cut short before its message went out
					ShowHudMessage(LineText(g_heldLine));
				}
				// Your face's answer to the line, when it has one (0.7.11).
				const auto& you = Face::Current();
				const auto  yours = Settings::Get().playerFace && !you.empty() ?
				                        std::format(" | You: {}{}", you, fromBackground.empty() ? std::string{} : std::format(" ({})", fromBackground)) :
				                        std::string{};
				g_heldLine = { std::format("{}: {} (#{}){}", name ? name : "Speaker", key, count, yours), closeUp, true, MsgClock::now() };
			}
		}

		// NPC-to-NPC conversations (planned for 0.8, groundwork): who near you is talking to
		// whom, for the log (and on screen with bShowMessages). Nothing is filmed yet. Each
		// line an NPC starts within 20 m is noted with its words, expression, who the speaker
		// faces (the person they're addressing, if anyone within 5 m) and the group around
		// them: people within 5 m of one another who've spoken in the last 20 s, plus whoever
		// they addressed. Lines in your own conversation aren't counted.
		struct Talker
		{
			std::string                           name;
			RE::NiPoint3                          feet{};
			RE::NiPoint3                          head{};
			float                                 heading = 0.0f;
			bool                                  talking = false;
			bool                                  pending = false;  // a line started; waiting for its subtitle
			std::chrono::steady_clock::time_point lineStart{};
			std::chrono::steady_clock::time_point lastLine{};
			std::chrono::steady_clock::time_point lastHeard{};  // last seen talking (0.8.1)
			std::chrono::steady_clock::time_point prevLine{};   // the line before the last (0.8.6)
			std::chrono::steady_clock::time_point seen{};
			std::uint32_t                         addressed = 0;   // formID; 0x14 = you
			std::uint32_t                         lines = 0;
			std::uintptr_t                        lastInfo = 0;    // the dialogue record last seen on them
			std::string                           lastSubtitle;
			bool                                  primed = false;  // seen once (what they said before isn't a new line)
			const void*                           scene = nullptr;  // the scene they play a part in, if any
			const void*                           lineScene = nullptr;  // the scene their last line was part of (0.8.10)
			std::uintptr_t                        lineSaid = 0;  // their last reported line, by its words and record (0.8.10)
		};

		std::unordered_map<std::uint32_t, Talker> g_talkers;

		constexpr float kOverhearRange = 20.0f;  // from you
		constexpr float kGroupReach = 5.0f;      // between people in one conversation
		constexpr auto  kGroupMemory = 20s;      // how long a speaker stays part of a group

		float FlatDistance(const RE::NiPoint3& a_a, const RE::NiPoint3& a_b)
		{
			const float dx = a_a.x - a_b.x, dy = a_a.y - a_b.y;
			return std::sqrt(dx * dx + dy * dy);
		}

		// Of the people within kGroupReach, the one the speaker is facing most directly
		// (within 60 degrees of their heading); 0 if none.
		std::uint32_t AddressedBy(std::uint32_t a_speaker, const Talker& a_t, const RE::NiPoint3& a_playerFeet, const RE::NiPoint3& a_playerHead)
		{
			// In a scene, they're answering whoever in the same scene spoke last (0.7.11 test:
			// Andreja answering Matteo faced away from him, so came out "to no one").
			if (a_t.scene) {
				std::uint32_t partner = 0;
				auto          latest = std::chrono::steady_clock::time_point{};
				for (const auto& [id, other] : g_talkers) {
					if (id != a_speaker && other.scene == a_t.scene && other.lines > 0 && other.lastLine > latest && FlatDistance(other.feet, a_t.feet) < 15.0f) {
						latest = other.lastLine;
						partner = id;
					}
				}
				if (partner != 0) {
					return partner;
				}
				// 0.8.7 test: a scene's opening line (Nyssa to Sarah) came out "to you", Nyssa
				// facing you, and filming waited 6 s for Sarah's answer. Nobody in the scene has
				// spoken yet: the nearest other person in the same scene. (Not when you're part of
				// the scene yourself: then a line facing you is yours.)
				auto*       player = RE::PlayerCharacter::GetSingleton();
				const bool  youInScene = player && CurrentSceneUnsafe(player) == a_t.scene;
				float       nearest = 15.0f;
				for (const auto& [id, other] : g_talkers) {
					if (!youInScene && id != a_speaker && other.scene == a_t.scene) {
						if (const float d = FlatDistance(other.feet, a_t.feet); d < nearest) {
							nearest = d;
							partner = id;
						}
					}
				}
				if (partner != 0) {
					return partner;
				}
			}
			const float   fx = std::sin(a_t.heading), fy = std::cos(a_t.heading);
			std::uint32_t best = 0;
			float         bestCos = 0.5f;
			auto          consider = [&](std::uint32_t a_id, const RE::NiPoint3& a_feet, const RE::NiPoint3& a_head) {
                const float d = FlatDistance(a_t.feet, a_feet);
                if (d < 0.2f || d > kGroupReach) {
                    return;
                }
                const float dx = a_head.x - a_t.head.x, dy = a_head.y - a_t.head.y;
                const float len = std::sqrt(dx * dx + dy * dy);
                const float c = len > 0.01f ? (dx * fx + dy * fy) / len : 0.0f;
                if (c > bestCos) {
                    bestCos = c;
                    best = a_id;
                }
			};
			for (const auto& [id, other] : g_talkers) {
				if (id != a_speaker) {
					consider(id, other.feet, other.head);
				}
			}
			consider(0x14, a_playerFeet, a_playerHead);
			return best;
		}

		std::string TalkerName(std::uint32_t a_id)
		{
			if (a_id == 0x14) {
				return "you";
			}
			const auto it = g_talkers.find(a_id);
			return it != g_talkers.end() && !it->second.name.empty() ? it->second.name : std::format("{:08X}", a_id);
		}

		// The speaker's group: people within kGroupReach of a member who've spoken lately,
		// and whoever a member addressed.
		std::vector<std::uint32_t> GroupOf(std::uint32_t a_speaker, std::chrono::steady_clock::time_point a_now)
		{
			std::vector<std::uint32_t> group{ a_speaker };
			for (std::size_t i = 0; i < group.size(); ++i) {
				const auto it = g_talkers.find(group[i]);
				if (it == g_talkers.end()) {
					continue;
				}
				const auto& member = it->second;
				if (member.addressed != 0 && member.addressed != 0x14 && std::ranges::find(group, member.addressed) == group.end()) {
					group.push_back(member.addressed);
				}
				for (const auto& [id, other] : g_talkers) {
					if (std::ranges::find(group, id) != group.end() || other.lines == 0 || a_now - other.lastLine > kGroupMemory) {
						continue;
					}
					if (FlatDistance(member.feet, other.feet) <= kGroupReach) {
						group.push_back(id);
					}
				}
			}
			return group;
		}

		void ReportOverheardLine(RE::Actor* a_actor, Talker& a_t, std::chrono::steady_clock::time_point a_now, const RE::NiPoint3& a_playerFeet)
		{
			const auto& s = Settings::Get();
			const char* raw = a_actor->currentProcess && a_actor->currentProcess->high ? a_actor->currentProcess->high->strVoiceSubtitle.c_str() : nullptr;
			const std::string text{ raw ? raw : "" };
			const auto        info = LineInfo(a_actor);
			std::uint32_t     infoType = 0, infoId = 0;
			const char*       infoEditorId = nullptr;
			if (info) {
				ReadFormInfo(info, infoType, infoId, infoEditorId);
			}
			const auto  emotion = info ? InfoEmotion(info) : std::string{ "unknown" };
			const auto  group = GroupOf(a_actor->formID, a_now);
			bool        inScene = false;
			const auto  scene = SceneLabel(a_actor, inScene);
			const bool  randomScene = a_actor->boolFlags.any(RE::Actor::BOOL_FLAGS::kInRandomScene);
			const float distance = FlatDistance(a_t.feet, a_playerFeet);
			std::string members;
			for (const auto id : group) {
				members += (members.empty() ? "" : ", ") + TalkerName(id);
			}
			const std::string to = a_t.addressed ? TalkerName(a_t.addressed) : std::string{ "no one in particular" };
			if (s.debugLog) {
				REX::INFO("Overheard: '{}' ({:08X}) to {}, {:.1f} m from you: {} '{}' (INFO {:08X}); group of {}: {}; {}{}", a_t.name, a_actor->formID, to, distance, emotion,
					text.substr(0, 80), infoId, group.size(), members, scene, randomScene ? ", random scene" : "");
			}
			if (s.showMessages && a_t.addressed != 0 && a_t.addressed != 0x14) {  // NPC to NPC only
				// 0.7.7 test: Andreja's answers to Matteo didn't seem to appear; note each one sent.
				if (s.debugLog) {
					REX::INFO("Overheard: message shown for '{}' to {}", a_t.name, to);
				}
				ShowHudMessage(std::format("Overheard: {} -> {}: {} (group of {}, {:.0f} m)", a_t.name, to, emotion, group.size(), distance));
			}
		}

		// ---- Nearby actors ----------------------------------------------------------------------
		// The game's list of actors in high process. CommonLibSF puts it at ProcessLists +58,
		// where 1.16.244 has nothing (0.7.6 test: always empty, so neither bystanders nor
		// overheard lines ever saw anyone). Starfield.exe 1.16.244 itself reads it 8 bytes
		// further on: count at +60, the handles' pointer at +68 (25 loops over it, e.g. at
		// +BBF454 measuring each actor's distance; the other three lists follow at +70, +80
		// and +90). If it ever comes back empty, the actors in your cell are used instead.
		constexpr std::size_t kHighActors = 0x60;

		__declspec(noinline) RE::Actor* ResolveActorHandle(std::uint32_t a_handle)
		{
			RE::BSPointerHandle<RE::Actor> handle;
			static_assert(sizeof(handle) == sizeof(a_handle));
			std::memcpy(&handle, &a_handle, sizeof(a_handle));
			return handle.get().get();  // the list keeps it alive
		}

		bool SafeResolveActor(std::uint32_t a_handle, RE::Actor*& a_out)
		{
			__try {
				a_out = ResolveActorHandle(a_handle);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				a_out = nullptr;
				return false;
			}
		}

		// The actors behind an array of handles at a_base + a_offset (at most a_max of them).
		int ReadActorArray(std::uintptr_t a_base, std::size_t a_offset, std::size_t a_max, std::vector<RE::Actor*>* a_out)
		{
			std::uint32_t  header[2]{};
			std::uintptr_t data = 0;
			if (!SafeCopy(header, reinterpret_cast<const void*>(a_base + a_offset), sizeof(header)) ||
				!SafeCopy(&data, reinterpret_cast<const void*>(a_base + a_offset + 8), sizeof(data))) {
				return -1;
			}
			const std::uint32_t size = header[0], capacity = header[1];
			if (size == 0 || size > 4000 || capacity < size || capacity > 8000 || data < 0x10000 || data > 0x7FFFFFFFFFFF) {
				return -1;
			}
			std::vector<std::uint32_t> handles((std::min<std::size_t>)(size, a_max));
			if (!SafeCopy(handles.data(), reinterpret_cast<const void*>(data), handles.size() * sizeof(std::uint32_t))) {
				return -1;
			}
			int actors = 0;
			for (const auto h : handles) {
				RE::Actor* actor = nullptr;
				if (h == 0 || !SafeResolveActor(h, actor) || !actor) {
					continue;
				}
				std::uint32_t type = 0, id = 0;
				const char*   editorId = nullptr;
				if (ReadFormInfo(reinterpret_cast<std::uintptr_t>(actor), type, id, editorId) && type == static_cast<std::uint32_t>(std::to_underlying(RE::FormType::kACHR))) {
					++actors;
					if (a_out) {
						a_out->push_back(actor);
					}
				}
			}
			return actors;
		}

		// Who's around: the game's actor list, or else the actors in your cell.
		// Who's around: the game's high-process actor list (confirmed in 1.16.244). 0.7.9 also
		// read the other three lists and fell back to your cell's references: that crashed
		// while a save loaded (the cell's layout isn't confirmed for this version, and the
		// lists change under it). Now only the high list, never while the game is loading.
		// a_sizes: how many entries each of the four lists holds (sizes only, nothing read).
		bool GameLoading()
		{
			auto* ui = RE::UI::GetSingleton();
			static const RE::BSFixedString loading{ "LoadingMenu" };
			return !ui || ui->IsMenuOpen(loading);
		}

		std::vector<RE::NiPointer<RE::Actor>> NearbyActors(RE::PlayerCharacter* a_player, const char*& a_source, std::array<int, 4>* a_sizes = nullptr)
		{
			(void)a_player;
			std::vector<RE::NiPointer<RE::Actor>> out;
			a_source = "nothing";
			constexpr std::uint64_t kProcessListsSingleton = 937584;
			constexpr std::uint64_t kGetSmartPointer = 35638;  // turns a handle into the actor
			if (GameLoading() || !Hud::AddressKnown(kProcessListsSingleton) || !Hud::AddressKnown(kGetSmartPointer)) {
				a_source = "nothing (loading)";
				if (GameLoading() && g_beforeCharGen.exchange(false, std::memory_order_relaxed)) {
					REX::INFO("Opening: a loading screen; the check for the game's opening starts over");
				}
				return out;
			}
			auto* lists = RE::ProcessLists::GetSingleton();
			if (!lists) {
				return out;
			}
			const auto base = reinterpret_cast<std::uintptr_t>(lists);
			if (a_sizes) {
				for (std::size_t i = 0; i < 4; ++i) {
					std::uint32_t size = 0;
					SafeCopy(&size, reinterpret_cast<const void*>(base + kHighActors + i * 0x10), sizeof(size));
					(*a_sizes)[i] = static_cast<int>(size);
				}
			}
			std::vector<RE::Actor*> actors;
			if (ReadActorArray(base, kHighActors, 2000, &actors) > 0) {
				for (auto* actor : actors) {
					out.emplace_back(actor);
				}
				a_source = "the game's actor list";
			}
			return out;
		}

		// An actor's name and whether it's talking, guarded: 0.7.8 crashed in the game's
		// display-name function on an actor from the lower-process lists, not fully set up yet.
		bool SafeActorBasics(RE::Actor* a_actor, const char*& a_name, bool& a_talking)
		{
			__try {
				a_name = a_actor->GetDisplayFullName();
				a_talking = a_actor->IsTalking();
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				a_name = nullptr;
				a_talking = false;
				return false;
			}
		}

		void UpdateOverheard(std::chrono::steady_clock::time_point a_now)
		{
			const auto&             s = Settings::Get();
			auto*                   player = RE::PlayerCharacter::GetSingleton();
			if (!(s.debugLog || s.showMessages || s.filmConversations) || !player) {
				return;
			}
			// 0.7.5 test: no line was ever noticed. Say why, now and then.
			static auto nextSummary = a_now + 10s;
			const bool  summary = s.debugLog && a_now >= nextSummary;
			if (summary) {
				nextSummary = a_now + 10s;
			}
			const char*        source = nullptr;
			std::array<int, 4> counts{ -1, -1, -1, -1 };
			const auto         nearby = NearbyActors(player, source, &counts);
			std::string        around;  // who's within 20 m (for the summary)
			int         listed = 0, inRange = 0, talkingNow = 0, withLine = 0;
			std::string talkers;
			const auto playerFeet = player->GetPosition();
			const auto playerHeadAt = Camera::HeadPosition(player);
			const auto playerHead = playerHeadAt ? *playerHeadAt : RE::NiPoint3{ playerFeet.x, playerFeet.y, playerFeet.z + 1.6f };
			for (const auto& actor : nearby) {
				++listed;
				if (!actor || actor.get() == player || actor->IsDead()) {
					continue;
				}
				const auto feet = actor->GetPosition();
				if (FlatDistance(feet, playerFeet) > kOverhearRange || std::abs(feet.z - playerFeet.z) > 6.0f) {
					continue;
				}
				// Only actors with their full (high) process are asked anything beyond where they
				// stand: the others may not be fully set up (0.7.8 crash). They're still counted.
				const bool highProcess = actor->currentProcess && actor->currentProcess->high;
				const char* name = nullptr;
				bool        talkingNowFlag = false;
				if (!highProcess || !SafeActorBasics(actor.get(), name, talkingNowFlag)) {
					++inRange;
					if (summary && inRange <= 15) {
						around += std::format("{}{:08X} (not high process)", around.empty() ? "" : ", ", actor->formID);
					}
					continue;
				}
				++inRange;
				auto& t = g_talkers[actor->formID];
				if (t.name.empty()) {
					t.name = name && *name ? name : std::format("{:08X}", actor->formID);
				}
				if (summary && inRange <= 15) {
					around += std::format("{}{}", around.empty() ? "" : ", ", t.name);
				}
				const auto head = Camera::HeadPosition(actor.get());
				t.feet = feet;
				t.head = head ? *head : RE::NiPoint3{ feet.x, feet.y, feet.z + 1.6f };
				t.heading = actor->GetAngleZ();
				t.seen = a_now;
				// Everyone's scene, not only a speaker's (0.8.8): the first line of a scene can
				// then be put to the partner who hasn't spoken yet.
				t.scene = CurrentSceneUnsafe(actor.get());
				const bool talking = talkingNowFlag;
				const bool ours = g_state.active && actor->formID == g_state.speakerId;
				// A new line: they start talking, or a new dialogue record or subtitle turns up
				// on them (in case "talking" isn't set for lines not spoken to you).
				const auto  info = LineInfo(actor.get());
				const char* sub = actor->currentProcess && actor->currentProcess->high ? actor->currentProcess->high->strVoiceSubtitle.c_str() : nullptr;
				const std::string subtitle{ sub ? sub : "" };
				const bool        newInfo = t.primed && info != 0 && info != t.lastInfo;
				const bool        newSubtitle = t.primed && !subtitle.empty() && subtitle != t.lastSubtitle;
				if (talking) {
					t.lastHeard = a_now;
					++talkingNow;
					talkers += (talkers.empty() ? "" : ", ") + t.name + (ours ? " (yours)" : "");
				}
				if (info) {
					++withLine;
				}
				if (!ours && !t.pending && ((talking && !t.talking) || newInfo || newSubtitle)) {
					t.pending = true;
					t.lineStart = a_now;
					t.prevLine = t.lastLine;
					t.lastLine = a_now;
					++t.lines;
					if (s.debugLog) {
						REX::INFO("Overheard: '{}' starts a line ({}{}{})", t.name, talking && !t.talking ? "talking" : "", newInfo ? " new record" : "", newSubtitle ? " new subtitle" : "");
					}
				}
				t.talking = talking;
				t.lastInfo = info ? info : t.lastInfo;
				t.lastSubtitle = subtitle.empty() ? t.lastSubtitle : subtitle;
				t.primed = true;
				// Report once the subtitle is there (it often isn't when the line starts), or
				// after 0.6 s without one.
				if (t.pending) {
					const char* raw = actor->currentProcess && actor->currentProcess->high ? actor->currentProcess->high->strVoiceSubtitle.c_str() : nullptr;
					if ((raw && *raw) || a_now - t.lineStart > 600ms) {
						t.pending = false;
						t.scene = CurrentSceneUnsafe(actor.get());
						t.lineScene = t.scene;
						NoteCharGenScene(t.scene);
						t.lineSaid = raw && *raw ? static_cast<std::uintptr_t>(std::hash<std::string_view>{}(std::string_view{ raw })) ^ t.lastInfo : 0;
						t.addressed = AddressedBy(actor->formID, t, playerFeet, playerHead);
						ReportOverheardLine(actor.get(), t, a_now, playerFeet);
					}
				}
			}
			std::erase_if(g_talkers, [&](const auto& a_entry) { return a_now - a_entry.second.seen > 30s; });
			if (summary) {
				REX::INFO("Overheard: {} actors in {} (the game's lists hold: high {}, low {}, middle-high {}, middle-low {}), {} within 20 m, {} with a dialogue record, {} talking now{}{}", listed, source,
					counts[0], counts[1], counts[2], counts[3], inRange, withLine, talkingNow, talkers.empty() ? "" : ": ", talkers);
				if (!around.empty()) {
					REX::INFO("Overheard: within 20 m: {}{}", around, inRange > 15 ? ", ..." : "");
				}
			}
		}

		// ---- Filming NPC-to-NPC conversations (0.8, first step) ------------------------------
		// When people near you talk to each other (the overheard lines), a prompt offers to
		// film them; the listen key (iListenKey) starts and stops it. The camera then films
		// whoever is speaking against whoever they're addressing, through the gameplay
		// camera's own update (no conversation menu), one shot per line, picked from a few of
		// the shot library's singles and the two-shot. Moving, the listen key, a conversation
		// of your own or 10 s of silence hand the camera back.
		struct Filming
		{
			std::mutex                            lock;
			bool                                  active{ false };
			std::uint32_t                         speaker{ 0 };
			std::uint32_t                         listener{ 0 };
			Shots::ShotType                       shot{ Shots::ShotType::kOverPlayerShoulder };
			std::uint32_t                         line{ 0 };   // counts lines, to pick a new shot per line
			std::optional<RE::NiPoint3>           smoothSpeaker, smoothListener;
			bool                                  applied{ false };
			std::optional<Camera::Pose>           pose;        // this line's camera, set up once (0.8.3)
			std::uint32_t                         poseLine{ 0 };
			RE::NiPoint3                          anchor{};    // the person in shot (two-shot: between them), eased
			RE::NiPoint3                          lookOffset{};  // the aim, relative to the anchor
			float                                 liftBase{ 0.0f };  // the subject's height when the shot was set up (1.0.2)
			float                                 lift{ 0.0f };      // how far the camera has risen or sunk with them since
			std::vector<std::uint32_t>            group;     // the scene's people lately, for group shots (0.8.10)
			bool                                  groupShot{ false };  // this line's shot is the group shot
			std::uint32_t                         lastGroupLine{ 0 };
		} g_film;

		struct FilmMain  // main thread only
		{
			bool                                  wasKeyDown{ false };
			std::chrono::steady_clock::time_point buttonSince{};  // the controller button, held since
			bool                                  buttonFired{ false };
			RE::NiPoint3                          playerAt{};
			RE::NiPoint3                          startFeet{};   // where you were when it started
			bool                                  settled{ false };  // you've come to a stop since it started (0.8.17)
			bool                                  holdingYou{ false };  // started on its own: you're held still until you let go of moving (0.9.31)
			std::chrono::steady_clock::time_point stopSince{};
			std::chrono::steady_clock::time_point lastLine{};
			std::uint32_t                         lastSpeaker{ 0 };
			RE::NiPoint3                          speedFeet{};     // your speed over the last quarter second (0.8.18)
			std::chrono::steady_clock::time_point speedAt{};
			float                                 speed{ 0.0f };
			std::chrono::steady_clock::time_point stillSince{};   // standing still since (1.0.2)
			std::chrono::steady_clock::time_point autoBlockedUntil{};  // you stopped it: no auto start before
			bool                                  autoStarted{ false };
			std::chrono::steady_clock::time_point startedAt{};
			const void*                           scene{ nullptr };          // the scene being filmed
			const void*                           declinedScene{ nullptr };  // you ended it: not again on its own for 2 minutes (0.8.6)
			std::chrono::steady_clock::time_point declinedAt{};
			bool                                  declinedByMoving{ false };  // you walked away (not the key, not a repeat): standing still forgives it (1.0.2)
			std::chrono::steady_clock::time_point stoppedAt{};   // when filming last stopped (0.8.15)
			std::chrono::steady_clock::time_point ownUntil{};    // last seen in a conversation of your own (0.9.39)
			std::vector<std::uint32_t>            people;    // who has spoken or been spoken to in what's filmed (0.8.10)
			std::vector<std::uintptr_t>           infos;     // the lines filmed (by words and record), to notice repeats
			std::uintptr_t                        lastSaid{ 0 };
			int                                   repeats{ 0 };  // lines in a row heard before
		} g_filmMain;

		std::atomic<std::uint64_t> g_padUsedAt{ 0 };  // GetTickCount64 of the last controller input

		// The controller's listen button (0.8.1): read straight from XInput (Xbox controllers,
		// and most others through Steam Input), loaded when first needed. Held for fListenHold
		// seconds, so a tap still does what the game uses the button for.
		bool ControllerButtonHeld(int a_mask)
		{
			struct Pad
			{
				std::uint32_t packet;
				std::uint16_t buttons;
				std::uint8_t  leftTrigger, rightTrigger;
				std::int16_t  lx, ly, rx, ry;
			};
			using GetState_t = DWORD(WINAPI*)(DWORD, Pad*);
			static GetState_t getState = [] {
				for (const auto* dll : { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" }) {
					if (const HMODULE module = ::LoadLibraryW(dll)) {
						if (const auto fn = reinterpret_cast<GetState_t>(::GetProcAddress(module, "XInputGetState"))) {
							return fn;
						}
					}
				}
				REX::WARN("Filming people talking: no XInput; the controller's listen button is off");
				return static_cast<GetState_t>(nullptr);
			}();
			if (!getState || a_mask == 0) {
				return false;
			}
			bool held = false;
			for (DWORD pad = 0; pad < 4; ++pad) {
				Pad state{};
				if (getState(pad, &state) != ERROR_SUCCESS) {
					continue;
				}
				// Any real input (not stick noise) marks the controller as in use, for the prompt.
				if (state.buttons != 0 || state.leftTrigger > 30 || state.rightTrigger > 30 || std::abs(state.lx) > 9000 || std::abs(state.ly) > 9000 ||
					std::abs(state.rx) > 9000 || std::abs(state.ry) > 9000) {
					g_padUsedAt.store(::GetTickCount64(), std::memory_order_relaxed);
				}
				if ((state.buttons & a_mask) == a_mask) {
					held = true;
				}
			}
			return held;
		}

		// Movement input right now (0.9.31): the default movement keys (W, A, S, D and the arrow
		// keys) and the controller's left stick past its usual dead zone. Read straight from the
		// keyboard and XInput, since the game's own movement events are switched off while you're
		// held (below). Remapped movement keys aren't seen; moving then ends filming by distance.
		bool GameHasFocus();
		bool MovementInputHeld()
		{
			if (!GameHasFocus()) {
				return false;
			}
			static constexpr std::array<int, 8> kMoveKeys{ 'W', 'A', 'S', 'D', VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT };
			for (const int key : kMoveKeys) {
				if ((::GetAsyncKeyState(key) & 0x8000) != 0) {
					return true;
				}
			}
			struct Pad
			{
				std::uint32_t packet;
				std::uint16_t buttons;
				std::uint8_t  leftTrigger, rightTrigger;
				std::int16_t  lx, ly, rx, ry;
			};
			using GetState_t = DWORD(WINAPI*)(DWORD, Pad*);
			static GetState_t getState = [] {
				for (const auto* dll : { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" }) {
					if (const HMODULE module = ::LoadLibraryW(dll)) {
						if (const auto fn = reinterpret_cast<GetState_t>(::GetProcAddress(module, "XInputGetState"))) {
							return fn;
						}
					}
				}
				return static_cast<GetState_t>(nullptr);
			}();
			if (!getState) {
				return false;
			}
			constexpr int kDeadZone = 7849;  // XInput's left-stick dead zone
			for (DWORD pad = 0; pad < 4; ++pad) {
				Pad state{};
				if (getState(pad, &state) == ERROR_SUCCESS && (std::abs(static_cast<int>(state.lx)) > kDeadZone || std::abs(static_cast<int>(state.ly)) > kDeadZone)) {
					return true;
				}
			}
			return false;
		}

		// Holding you still while filming starts (0.9.31, the user's rule): your movement is
		// switched off through an input layer of this mod's own (as SFSE Menu Framework does on
		// 1.16.244), until you let go of every movement input. Looking around is switched off for
		// as long as it films (0.9.33: the 0.9.32 test, the mouse turned the camera's angles while
		// filming; the right stick would too). Main thread.
		struct MoveHold
		{
			RE::BSInputEnableManager* manager{ nullptr };
			RE::BSInputEnableLayer*   layer{ nullptr };
			bool                      held{ false };     // movement off
			bool                      looking{ false };  // looking off
			bool                      failed{ false };
		} g_moveHold;

		void SetInputOff(bool& a_state, RE::USER_EVENT_FLAG a_flag, bool a_off)
		{
			if (a_state == a_off) {
				return;
			}
			auto* manager = RE::BSInputEnableManager::GetSingleton();
			if (!manager) {
				a_state = false;
				return;
			}
			if (!g_moveHold.layer || manager != g_moveHold.manager) {
				if (!a_off || g_moveHold.failed) {
					a_state = false;
					return;
				}
				RE::BSInputEnableLayer* layer = nullptr;
				if (!manager->AllocateNewLayer(&layer, "Cinematic Conversation Camera SF") || !layer) {
					g_moveHold.failed = true;
					REX::WARN("Filming people talking: couldn't get an input layer; you won't be held still, or kept from looking around, while it films");
					return;
				}
				g_moveHold.manager = manager;
				g_moveHold.layer = layer;
				g_moveHold.held = false;
				g_moveHold.looking = false;
				REX::INFO("Filming people talking: input layer {} for holding you still and looking around", layer->GetLayerID());
			}
			g_moveHold.layer->EnableUserEvent(a_flag, !a_off);
			a_state = a_off;
		}

		void SetMovementHeld(bool a_held)
		{
			SetInputOff(g_moveHold.held, RE::USER_EVENT_FLAG::Movement, a_held);
		}

		void SetLookingHeld(bool a_held)
		{
			SetInputOff(g_moveHold.looking, RE::USER_EVENT_FLAG::Looking, a_held);
		}

		// Whether the actor is in combat. Actor's virtual IsInCombat is slot 0x16B (+0xB58) in
		// 1.16.244, not CommonLibSF's 0x16C: the Papyrus natives Actor.IsInCombat (RVA
		// 0x1F1F690) and Actor.GetCombatState (0x1FC6DE0) both call [vtable+0xB58] (0.8.2).
		bool InCombat(RE::Actor* a_actor)
		{
			if (!a_actor) {
				return false;
			}
			using IsInCombat_t = bool (*)(RE::Actor*);
			const auto* vtable = *reinterpret_cast<const std::uintptr_t* const*>(a_actor);
			return reinterpret_cast<IsInCombat_t>(vtable[0xB58 / sizeof(std::uintptr_t)])(a_actor);
		}

		// The controller was used more recently than the keyboard and mouse.
		bool UsingController()
		{
			LASTINPUTINFO info{ sizeof(LASTINPUTINFO), 0 };
			const auto    pad = g_padUsedAt.load(std::memory_order_relaxed);
			if (pad == 0 || !::GetLastInputInfo(&info)) {
				return false;
			}
			// GetLastInputInfo's tick is 32-bit: compare within the last 49 days' wrap.
			return static_cast<std::uint32_t>(pad) - info.dwTime < 0x80000000u && static_cast<std::uint32_t>(pad) != info.dwTime;
		}

		bool GameHasFocus()
		{
			const HWND window = ::GetForegroundWindow();
			DWORD      pid = 0;
			::GetWindowThreadProcessId(window, &pid);
			return window && pid == ::GetCurrentProcessId();
		}

		bool FilmingActive();

		// ---- The preset key (0.8.3) ------------------------------------------------------
		// 0.9.66 (the pre-1.0 review, the user): only while a conversation or people talking are
		// filmed, where it's used; elsewhere a U typed into a name (a ship, an outpost) switched
		// the preset unseen.
		void UpdatePresetKey()
		{
			const auto& s = Settings::Get();
			// 1.2.0 (the user): one binding each for the next shot and the next preset, a key or a
			// controller button (Settings::kButtonBinding + the XInput mask; the settings page
			// records either). A key acts as it goes down; a button held half a second, in a
			// conversation this mod films only: in the dialogue menu the D-pad's left and right are
			// free, while out in the world they open the favorites, and a tap still does what the
			// game does. One action per press or hold.
			struct Binding
			{
				bool                                  wasDown{ false };
				std::chrono::steady_clock::time_point since{};
				bool                                  fired{ false };
			};
			const bool focus = GameHasFocus();
			const bool inConversation = g_state.active && !g_state.handedBack && focus;
			const auto fired = [&](Binding& a_state, int a_binding, bool a_keyAllowed) {
				if (a_binding >= Settings::kButtonBinding) {
					a_state.wasDown = false;
					const int mask = a_binding & 0xFFFF;
					if (!inConversation || !ControllerButtonHeld(mask)) {
						a_state.since = {};
						a_state.fired = false;
						return false;
					}
					const auto now = std::chrono::steady_clock::now();
					if (a_state.since == std::chrono::steady_clock::time_point{}) {
						a_state.since = now;
					} else if (!a_state.fired && now - a_state.since >= 500ms) {
						a_state.fired = true;
						return true;
					}
					return false;
				}
				bool down = false;
				if (a_binding > 0 && a_keyAllowed && focus && (::GetAsyncKeyState(a_binding) & 0x8000) != 0) {
					// Not while typing in the console.
					static const RE::BSFixedString console{ "Console" };
					auto*                          ui = RE::UI::GetSingleton();
					down = !(ui && ui->IsMenuOpen(console));
				}
				const bool pressed = down && !a_state.wasDown;
				a_state.wasDown = down;
				return pressed;
			};
			// 1.2.0 (Chronicles5 on Nexus: switch shots on the fly with the D-pad): another angle now.
			static Binding shotState, presetState;
			if (fired(shotState, s.shotKey, inConversation)) {
				// 1.2.0 (code review): the plain shots (seated people, merchants) aren't the
				// Director's; a press there would wait and cut at some later moment.
				if (g_state.plainShots || !s.director) {
					REX::INFO("Next-shot key: this conversation has the plain shots (seated or a merchant); no other angles");
				} else {
					Director::NextShot();
					REX::INFO("Next-shot key: another angle");
				}
			}
			// The preset: while a conversation or people talking are filmed (0.9.66).
			const bool down = fired(presetState, s.presetKey, g_state.active || FilmingActive());
			static bool wasDown = false;
			if (down && !wasDown) {
				constexpr std::array<const char*, 7> kOrder{ "Standard", "Close", "Room", "Frontier", "Starborn", "Constellation", "Nebula" };
				// 1.2.1: with presets by place on, from the one this conversation uses, and for it only.
				const bool  byPlace = s.PresetsByPlace();
				std::string current{ byPlace ? Director::PresetInUse() : s.preset };
				std::ranges::transform(current, current.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
				std::size_t next = 0;
				for (std::size_t i = 0; i < kOrder.size(); ++i) {
					std::string name{ kOrder[i] };
					std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
					if (name == current) {
						next = (i + 1) % kOrder.size();
						break;
					}
				}
				if (byPlace) {
					Director::SetConversationPreset(static_cast<int>(next));
				} else {
					Settings::SetPresetOverride(kOrder[next]);
				}
				Director::SwitchPreset();
				g_remeasureRoom.store(true);
				REX::INFO("Preset key: now {} ({})", kOrder[next], byPlace ? "this conversation; the next picks by place again" :
				                                                         "until the game is restarted; sPreset in the INI sets the one it starts with");
				// 1.2.0: say which, on screen (before, only with the testing messages on).
				if (!s.showMessages) {
					ShowHudMessage(std::format("Preset: {}", kOrder[next]));
				}
			}
			wasDown = down;
			if (s.showMessages) {
				std::string label = std::format("PRESET: {}", Director::PresetInUse());
				std::ranges::transform(label, label.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
				Hud::SetPresetLabel(label);
			}
		}


		const char* KeyName(int a_key)
		{
			static std::string name;
			const UINT         scan = ::MapVirtualKeyA(static_cast<UINT>(a_key), MAPVK_VK_TO_VSC);
			char               buffer[64]{};
			name = ::GetKeyNameTextA(static_cast<LONG>(scan << 16), buffer, sizeof(buffer)) > 0 ? buffer : std::format("key {}", a_key);
			return name.c_str();
		}

		const char* ButtonName(int a_mask)
		{
			switch (a_mask) {
			case 0x0001: return "D-pad up";
			case 0x0002: return "D-pad down";
			case 0x0004: return "D-pad left";
			case 0x0008: return "D-pad right";
			case 0x0010: return "Menu";
			case 0x0020: return "View";
			case 0x0040: return "L3";
			case 0x0080: return "R3";
			case 0x0100: return "LB";
			case 0x0200: return "RB";
			case 0x1000: return "A";
			case 0x2000: return "B";
			case 0x4000: return "X";
			case 0x8000: return "Y";
			default: return "the listen button";
			}
		}

		void StopFilming(const char* a_why)
		{
			{
				std::scoped_lock lock{ g_film.lock };
				if (!g_film.active) {
					return;
				}
				g_film.active = false;
				g_film.smoothSpeaker.reset();
				g_film.smoothListener.reset();
				g_film.pose.reset();
			}
			g_lensActive.store(false, std::memory_order_relaxed);
			Camera::RestoreRender();
			g_filmMain.holdingYou = false;
			SetMovementHeld(false);
			SetLookingHeld(false);
			g_filmMain.stoppedAt = std::chrono::steady_clock::now();
			REX::INFO("Filming people talking: stopped ({})", a_why);
		}

		bool FilmingActive()
		{
			std::scoped_lock lock{ g_film.lock };
			return g_film.active;
		}

		// Main thread, every tick (after UpdateOverheard).
		void UpdateFilming(std::chrono::steady_clock::time_point a_now)
		{
			const auto& s = Settings::Get();
			auto*       player = RE::PlayerCharacter::GetSingleton();
			// Never leave you held once filming is over, however it ended (a load, a menu).
			if ((g_moveHold.held || g_moveHold.looking) && !FilmingActive()) {
				g_filmMain.holdingYou = false;
				SetMovementHeld(false);
				SetLookingHeld(false);
			}
			std::string prompt;  // the on-screen prompt this tick ("" = none)
			struct PromptOut
			{
				std::string& text;
				~PromptOut()
				{
					Hud::SetPrompt(text);
					const bool filming = FilmingActive();
					Hud::SetHideRollover(filming);
					Hud::SetFilmingOthers(filming && !g_state.active);
					// 0.8.4 test: filming from first person showed your character in a T-pose (the
					// game doesn't animate your full body in first person); 0.8.6: with your body
					// hidden, your first-person armour still showed, T-posed. The first-person body
					// isn't a node that can be found and hidden (0.8.7: "Player1stPersonBody" is a
					// label the game passes around, not a name in the scene), so the game goes to
					// third person while it films (both camera hooks film), you're hidden, and
					// first person comes back when it stops (unless your own conversation took
					// over: it puts visibility and the view back itself).
					static bool hid = false;
					auto*       camera = RE::PlayerCamera::GetSingleton();
					const bool  firstPerson = camera && CurrentCameraStateIndex(camera) == 0;
					if (filming && !g_state.active) {
						if (firstPerson && !g_filmThirdPerson && camera) {
							camera->ForceThirdPerson();
							g_filmThirdPerson = true;
							REX::INFO("Filming people talking: from first person; the game's view is third person while it films, you hidden");
						}
						if (g_filmThirdPerson) {
							Visibility::HidePlayer();
							hid = true;
						}
					} else {
						if (hid) {
							if (!g_state.active) {
								Visibility::Restore(true);
							}
							hid = false;
						}
						if (g_filmThirdPerson) {
							g_filmThirdPerson = false;
							if (!g_state.active) {
								g_restoreFirstPersonPending = true;  // back to first person (StepFirstPersonRestore)
								g_restoreFirstPersonDeadline = std::chrono::steady_clock::now() + 1500ms;
								g_restoreFirstPersonNext = {};
							} else {
								// Your own conversation took over (0.9.38): first person once it ends,
								// whoever's camera it was on (a quest scene's ended in third person).
								g_filmLeftThirdPerson.store(true);
								REX::INFO("Filming people talking: your own conversation started while it had you in third person; first person comes back when it ends");
							}
						}
					}
				}
			} promptOut{ prompt };
			if (g_state.active) {
				g_filmMain.ownUntil = a_now;
			}
			if (!s.filmConversations || !player || g_state.active) {
				StopFilming(g_state.active ? "your own conversation" : "off");
				return;
			}
			// Never in combat: no prompt, no starting, and filming stops.
			if (InCombat(player)) {
				StopFilming("combat");
				return;
			}
			// A loading screen (fast travel, a door, a save loaded) ends it (0.9.35): you're not
			// left held still, unable to look around and without your HUD on the other side.
			if (GameLoading()) {
				StopFilming("a loading screen");
				return;
			}
			// The conversations going on near you: NPC-to-NPC lines within reach.
			// 0.8.10 test: two scenes side by side at TerraBrew were filmed as one, cutting
			// between them. One at a time now: while filming a scene, only its lines; otherwise
			// the nearest conversation; when the one filmed is over, on to the next if there is one.
			struct Candidate
			{
				std::uint32_t                         id;
				std::uint32_t                         addressed;
				std::chrono::steady_clock::time_point lastLine;
				const void*                           scene;
				float                                 distance;
				std::uintptr_t                        info;
			};
			std::vector<Candidate> candidates;
			const auto             playerFeet = player->GetPosition();
			if (g_filmMain.speedAt == std::chrono::steady_clock::time_point{} || a_now - g_filmMain.speedAt > 2s) {
				g_filmMain.speedFeet = playerFeet;
				g_filmMain.speedAt = a_now;
				g_filmMain.speed = 0.0f;
			} else if (const float dt = std::chrono::duration<float>(a_now - g_filmMain.speedAt).count(); dt >= 0.25f) {
				g_filmMain.speed = FlatDistance(playerFeet, g_filmMain.speedFeet) / dt;
				g_filmMain.speedFeet = playerFeet;
				g_filmMain.speedAt = a_now;
			}
			if (g_filmMain.speed > 0.3f || g_filmMain.stillSince == std::chrono::steady_clock::time_point{}) {
				g_filmMain.stillSince = g_filmMain.speed > 0.3f ? std::chrono::steady_clock::time_point{} : a_now;
			}
			// Not your own conversation (0.9.39 test: the prompt showed as every conversation of
			// yours ended). Its people kept "talking" through it and the scene stayed theirs for a
			// few seconds after, so they looked like a conversation nearby: lines from before or
			// during one of yours don't count.
			for (const auto& [id, t] : g_talkers) {
				if (t.lines == 0 || t.addressed == 0 || t.addressed == 0x14 || FlatDistance(t.feet, playerFeet) > s.listenRange) {
					continue;
				}
				if (t.lastLine <= g_filmMain.ownUntil) {
					continue;
				}
				// Still part of it a while after they last spoke, counted from the end of the line
				// (0.8.0 test: filming stopped during long lines and the pauses in Keeper Aquilus's
				// group). 0.8.4: 10 s while they're still playing their part in a scene (the
				// game's own pauses), 3 s once they aren't (0.8.3 test: the camera lingered long
				// after the conversation was over).
				// 0.8.4 test: still too long; now fFilmEndSecondsNpc (0.5 s) once they're not in
				// a scene, fFilmEndSecondsSceneNpc (4 s) while they are.
				const float quiet = std::chrono::duration<float>(a_now - (std::max)(t.lastLine, t.lastHeard)).count();
				if (quiet > s.filmEndSecondsScene) {
					continue;
				}
				if (quiet > s.filmEndSeconds) {
					auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
					if (!actor || !CurrentSceneUnsafe(actor)) {
						continue;
					}
				}
				candidates.push_back({ id, t.addressed, t.lastLine, t.lineScene, FlatDistance(t.feet, playerFeet), t.lineSaid });
			}
			bool filming;
			{
				std::scoped_lock lock{ g_film.lock };
				filming = g_film.active;
			}
			// The latest line among those that pass a_keep.
			const auto latestOf = [&](auto a_keep) {
				const Candidate* best = nullptr;
				for (const auto& c : candidates) {
					if (a_keep(c) && (!best || c.lastLine > best->lastLine)) {
						best = &c;
					}
				}
				return best;
			};
			// The nearest conversation (its latest line), among those that pass a_keep.
			const auto nearestOf = [&](auto a_keep) {
				const Candidate* closest = nullptr;  // (not "near": a Windows macro)
				for (const auto& c : candidates) {
					if (a_keep(c) && (!closest || c.distance < closest->distance)) {
						closest = &c;
					}
				}
				if (!closest || !closest->scene) {
					return closest;
				}
				const void* scene = closest->scene;
				return latestOf([scene](const Candidate& a_c) { return a_c.scene == scene; });
			};
			// 1.0.2 (the user: in the mine, Lin's talks with Bening and Troy weren't filmed, being
			// the same scene as hers with Heller, walked away from a moment before): a scene you
			// walked away from can start again once you've stood still for 2 s since, as you do to
			// listen; walking on, nothing restarts. Not one stopped with the listen key (that also
			// blocks starting on its own for a minute) or left for repeating itself.
			const bool forgiven = g_filmMain.declinedByMoving && g_filmMain.stillSince != std::chrono::steady_clock::time_point{} &&
			                      g_filmMain.stillSince > g_filmMain.declinedAt && a_now - g_filmMain.stillSince >= 2s;
			const auto declinedNow = [&](const void* a_scene) {
				return a_scene && a_scene == g_filmMain.declinedScene && a_now - g_filmMain.declinedAt < 120s && !forgiven;
			};
			const auto filmedPerson = [&](std::uint32_t a_id) { return std::ranges::find(g_filmMain.people, a_id) != g_filmMain.people.end(); };
			const Candidate* pick = nullptr;
			if (filming && g_filmMain.scene) {
				const void* filmed = g_filmMain.scene;
				pick = latestOf([filmed](const Candidate& a_c) { return a_c.scene == filmed; });
				// The same people going on into the game's next scene (0.8.10, as CCC follows a
				// scene into the next): theirs is followed, without leaving the camera.
				const auto* onward = latestOf([&](const Candidate& a_c) {
					return a_c.scene && a_c.scene != filmed && !declinedNow(a_c.scene) && filmedPerson(a_c.id);
				});
				if (onward && (!pick || onward->lastLine > pick->lastLine)) {
					REX::INFO("Filming people talking: {} goes on into the next scene; following it", TalkerName(onward->id));
					g_filmMain.scene = onward->scene;
					pick = onward;
				}
			} else if (filming) {
				pick = latestOf([](const Candidate&) { return true; });  // (the listen key, not a scene: as before)
			} else {
				// The nearest conversation scene you haven't walked away from; else the nearest
				// anything (for the listen key). 0.8.10 test: a customer's "Excuse me." (no scene)
				// was nearer than Helena's scene starting, which waited 1.5 s for the bark to end.
				pick = nearestOf([&](const Candidate& a_c) { return a_c.scene && !declinedNow(a_c.scene); });
				if (!pick) {
					pick = nearestOf([](const Candidate&) { return true; });
				}
			}
			std::uint32_t speaker = pick ? pick->id : 0;
			std::uint32_t listener = pick ? pick->addressed : 0;
			auto          latest = pick ? pick->lastLine : std::chrono::steady_clock::time_point{};
			// A menu over the game (pause, inventory, map, scanner...): no prompt, and the time
			// standing still starts again when it closes.
			bool inMenu = false;
			if (auto* ui = RE::UI::GetSingleton()) {
				static const std::array<RE::BSFixedString, 14> kMenus{ RE::BSFixedString{ "PauseMenu" }, RE::BSFixedString{ "DataMenu" },
					RE::BSFixedString{ "InventoryMenu" }, RE::BSFixedString{ "ContainerMenu" }, RE::BSFixedString{ "BarterMenu" },
					RE::BSFixedString{ "GalaxyStarMapMenu" }, RE::BSFixedString{ "PhotoModeMenu" }, RE::BSFixedString{ "Console" },
					RE::BSFixedString{ "LoadingMenu" }, RE::BSFixedString{ "WorkshopMenu" }, RE::BSFixedString{ "SkillsMenu" },
					RE::BSFixedString{ "StatusMenu" }, RE::BSFixedString{ "ScopeMenu" }, RE::BSFixedString{ "MonocleMenu" } };
				for (const auto& menu : kMenus) {
					if (ui->IsMenuOpen(menu)) {
						inMenu = true;
						break;
					}
				}
			}
			// The listen key, or the controller's listen button held for fListenHold seconds.
			const bool focus = GameHasFocus();
			const bool keyDown = s.listenKey > 0 && focus && (::GetAsyncKeyState(s.listenKey) & 0x8000) != 0;
			bool       pressed = keyDown && !g_filmMain.wasKeyDown;
			g_filmMain.wasKeyDown = keyDown;
			const bool buttonDown = s.listenButton > 0 && focus && ControllerButtonHeld(s.listenButton);
			if (!buttonDown) {
				g_filmMain.buttonSince = {};
				g_filmMain.buttonFired = false;
			} else if (g_filmMain.buttonSince == std::chrono::steady_clock::time_point{}) {
				g_filmMain.buttonSince = a_now;
			} else if (!g_filmMain.buttonFired && std::chrono::duration<float>(a_now - g_filmMain.buttonSince).count() >= s.listenHold) {
				g_filmMain.buttonFired = true;
				pressed = true;
			}
			if (filming) {
				const auto feet = player->GetPosition();
				// It can start while you're walking (0.8.6). Moving ends it only once you've come to
				// a stop (0.8.17: the 0.8.16 test ran on into a TerraBrew conversation and ended it
				// 1.3 s in, on momentum): until you've stood still fFilmStopSeconds, where you stand
				// follows you. Walking on fFilmWalkOnDistance without stopping ends it too. 0.9.18:
				// from the INI, and more eager once you've stopped (0.4 s and 0.5 m until then; the
				// user: only after the stop, the walking-up leeway unchanged).
				const auto stopFor = std::chrono::duration<float>(s.filmStopSeconds);
				if (!g_filmMain.settled) {
					if (FlatDistance(feet, g_filmMain.playerAt) > 0.05f) {
						g_filmMain.playerAt = feet;
						g_filmMain.stopSince = a_now;
					} else if (a_now - g_filmMain.startedAt >= 1s && a_now - g_filmMain.stopSince >= stopFor) {
						g_filmMain.settled = true;
					}
				}
				// 0.9.31 (the user's rule): filming that started on its own stops you where you are.
				// Your movement input is ignored (switched off) until you let go of every movement
				// input; moving again then gives you your controls back and ends it. Started with
				// the listen key, walking on fFilmWalkOnDistance still ends it, as before.
				bool inputMoved = false;
				if (g_filmMain.autoStarted) {
					const bool input = MovementInputHeld();
					if (g_filmMain.holdingYou && !input) {
						g_filmMain.holdingYou = false;
						SetMovementHeld(false);
						g_filmMain.playerAt = feet;  // where you came to rest
						g_filmMain.stopSince = a_now;
						REX::INFO("Filming people talking: you've let go of moving after {:.2f} s; your controls are back, and moving now ends it",
							std::chrono::duration<float>(a_now - g_filmMain.startedAt).count());
					} else if (!g_filmMain.holdingYou && input) {
						inputMoved = true;
					}
				}
				const float moved = inputMoved ? 1.0f :
				                    g_filmMain.settled ? (FlatDistance(feet, g_filmMain.playerAt) > s.filmStopDistance ? 1.0f : 0.0f) :
				                    !g_filmMain.autoStarted && FlatDistance(feet, g_filmMain.startFeet) > s.filmWalkOnDistance ? 1.0f : 0.0f;
				if (pressed) {
					StopFilming("listen key");
					g_filmMain.autoBlockedUntil = a_now + 60s;  // you stopped it: don't start it again on its own for a while
					g_filmMain.declinedScene = g_filmMain.scene;
					g_filmMain.declinedAt = a_now;
					g_filmMain.declinedByMoving = false;
				} else if (moved > 0.5f) {
					StopFilming("you moved");
					g_filmMain.declinedScene = g_filmMain.scene;  // not this scene again on its own (until you stand still, 1.0.2)
					g_filmMain.declinedAt = a_now;
					g_filmMain.declinedByMoving = true;
				} else if (speaker == 0) {
					// Over: on to the next conversation scene nearby, if there's one (and it starts
					// on its own), without leaving the filming camera.
					const void* filmed = g_filmMain.scene;
					const auto* next = s.autoListen && filmed ? nearestOf([&](const Candidate& a_c) {
						return a_c.scene && a_c.scene != filmed && !declinedNow(a_c.scene);
					}) :
					                                            nullptr;
					if (next) {
						std::scoped_lock lock{ g_film.lock };
						g_filmMain.scene = next->scene;
						g_filmMain.lastLine = next->lastLine;
						g_filmMain.lastSpeaker = next->id;
						g_film.speaker = next->id;
						g_film.listener = next->addressed;
						++g_film.line;
						g_filmMain.people = { next->id };
						if (next->addressed != 0 && next->addressed != 0x14) {
							g_filmMain.people.push_back(next->addressed);
						}
						g_filmMain.infos.clear();
						if (next->info != 0) {
							g_filmMain.infos.push_back(next->info);
						}
						g_filmMain.lastSaid = next->info;
						g_filmMain.repeats = 0;
						g_film.group.clear();
						REX::INFO("Filming people talking: that one's over; on to {} and {}, nearby", TalkerName(next->id), TalkerName(next->addressed));
					} else {
						StopFilming("they've stopped talking");
					}
				} else {
					bool repeating = false;
					{
						std::scoped_lock lock{ g_film.lock };
						if (latest != g_filmMain.lastLine || speaker != g_filmMain.lastSpeaker) {
							g_filmMain.lastLine = latest;
							g_filmMain.lastSpeaker = speaker;
							g_film.speaker = speaker;
							g_film.listener = listener;
							++g_film.line;
							for (const auto id : { speaker, listener }) {
								if (id != 0 && id != 0x14 && std::ranges::find(g_filmMain.people, id) == g_filmMain.people.end()) {
									g_filmMain.people.push_back(id);
								}
							}
						}
						// A scene only repeating itself (0.8.10, as CCC hands back): two lines in a row
						// already filmed. A line is known by its words once it's reported (one record
						// can hold several lines).
						if (pick->info != 0 && pick->info != g_filmMain.lastSaid) {
							g_filmMain.lastSaid = pick->info;
							if (std::ranges::find(g_filmMain.infos, pick->info) != g_filmMain.infos.end()) {
								repeating = ++g_filmMain.repeats >= 2;
							} else {
								g_filmMain.infos.push_back(pick->info);
								g_filmMain.repeats = 0;
							}
						}
						// Who's in it lately, for the group shot: the scene's people who've spoken
						// in the last 30 s, and whoever they spoke to.
						g_film.group.clear();
						for (const auto& [id, t] : g_talkers) {
							if (t.lineScene && t.lineScene == g_filmMain.scene && t.lines > 0 && a_now - t.lastLine < 30s) {
								for (const auto who : { id, t.addressed }) {
									if (who != 0 && who != 0x14 && std::ranges::find(g_film.group, who) == g_film.group.end()) {
										g_film.group.push_back(who);
									}
								}
							}
						}
					}
					if (repeating) {
						StopFilming("the scene is only repeating itself");
						g_filmMain.declinedScene = g_filmMain.scene;
						g_filmMain.declinedAt = a_now;
						g_filmMain.declinedByMoving = false;
					}
				}
				return;
			}
			if (speaker == 0 || inMenu) {
				return;
			}
			// Starting on its own (bAutoListen): as a conversation scene starts near you (0.8.6), even
			// while you walk or jog past (0.9.31); not for a minute after you stopped one with the
			// listen key.
			// 0.8.6: barks and one-liners ("Need something?", "Hey! You wanna dance?") aren't
			// offered or started on their own: in the 0.8.5 log every real conversation between
			// NPCs was one of the game's scenes (FC_AC_RandConv..., ...CityLife_Encounter...),
			// and every one-liner wasn't. (The listen key still films any.)
			const void* scene = pick->scene;
			const bool  conversation = scene != nullptr;
			// 0.8.6: a scene starts it on its own even while you're moving (scenes are few, and
			// moving ends it), but not one you've already walked away from or stopped.
			const bool declined = declinedNow(scene);
			// Only on a line that started after filming last stopped (0.8.14 test: a talking
			// flag flickering after Amoli and Gerhard's scene ended started it again for a
			// second, a flip to third person and back).
			const bool freshLine = pick->lastLine > g_filmMain.stoppedAt;
			// Not while you're sprinting past (0.8.18: the 0.8.17 test started one as you ran by,
			// flipped to third person and back 0.4 s later). 0.9.31: the limit was 3 m/s, under
			// Starfield's usual jog, so it only started once you slowed down (the 0.9.30 test);
			// now only sprinting holds it back. Your speed is logged either way, to set the limit
			// from real numbers.
			constexpr float kSprintSpeed = 6.5f;  // m/s
			const bool running = !s.autoListenSprinting && g_filmMain.speed > kSprintSpeed;  // bAutoListenSprinting (0.9.39): sprinting too
			const bool wouldStart = s.autoListen && conversation && !declined && freshLine && a_now >= g_filmMain.autoBlockedUntil;
			const bool autoStart = wouldStart && !running;
			// The listen key starts filming only with one of the two ways to start it on (0.9.31,
			// the user's call): with bListenPrompt (the prompt shows), or with bAutoListen (no
			// prompt; the key still films anyone, barks too). With both off, nothing starts.
			const bool keyStarts = pressed && (s.listenPrompt || s.autoListen);
			// 1.0.1: not while the game keeps you in first person (before you've made your
			// character, the CF01 brig): filming switches the view to third person and hides you,
			// and where the game has you lying or sitting somewhere (the stretcher before the
			// character editor, which the Watchtower creation reuses) its shots would show the
			// place empty (the user). Conversations keep this mod's camera (the user's choice).
			// 1.0.2 (the user's second new-game test): nor while you sit or lie on something in
			// first person. Filming hides you there, so its shots showed the place empty: the
			// stretcher you lie on in the mine before the character editor (the game's furniture
			// camera, mode 6, where the view lock above isn't read), a bench, a bar stool.
			const bool locked = g_viewLocked.load(std::memory_order_relaxed);
			const bool onFurniture = PlayerOnFurniture();
			// 1.0.3: nor before you've made your character, whatever the view (the 1.0.2 test: the
			// game passed through third person for 164 ms as it laid you on the stretcher, so the
			// view was taken as third person and the stretcher was filmed).
			NoteCharGenScene(scene);
			const bool beforeCharGen = g_beforeCharGen.load(std::memory_order_relaxed);
			if ((keyStarts || (wouldStart && !running)) && (beforeCharGen || (g_lastGameplayFirstPerson && (locked || onFurniture)))) {
				static std::uint64_t heldLine = 0;
				if (static_cast<std::uint64_t>(pick->lastLine.time_since_epoch().count()) != heldLine) {
					heldLine = static_cast<std::uint64_t>(pick->lastLine.time_since_epoch().count());
					REX::INFO("Filming people talking: {} and {} not filmed, {}", TalkerName(speaker), TalkerName(listener),
						beforeCharGen ? "you haven't made your character yet (the game's opening: no body of you to film)" :
						onFurniture   ? "you're sitting or lying on something in first person (filming would show the place empty)" :
										"the game keeps you in first person");
				}
				return;
			}
			if (wouldStart && running && s.debugLog) {
				static std::uint64_t heldLine = 0;
				if (static_cast<std::uint64_t>(pick->lastLine.time_since_epoch().count()) != heldLine) {
					heldLine = static_cast<std::uint64_t>(pick->lastLine.time_since_epoch().count());
					REX::INFO("Filming people talking: {} and {} not started, you're moving at {:.1f} m/s (over {:.1f}, sprinting)", TalkerName(speaker), TalkerName(listener),
						g_filmMain.speed, kSprintSpeed);
				}
			}
			if (keyStarts || autoStart) {
				std::scoped_lock lock{ g_film.lock };
				g_film.active = true;
				g_film.speaker = speaker;
				g_film.listener = listener;
				g_film.line = 1;
				g_film.applied = false;
				g_filmMain.playerAt = player->GetPosition();
				g_filmMain.startFeet = g_filmMain.playerAt;
				g_filmMain.settled = false;
				g_filmMain.stopSince = a_now;
				g_filmMain.startedAt = a_now;
				g_filmMain.scene = scene;
				g_filmMain.lastLine = latest;
				g_filmMain.lastSpeaker = speaker;
				g_filmMain.autoStarted = !keyStarts;
				g_filmMain.holdingYou = !keyStarts;
				if (!keyStarts) {
					SetMovementHeld(true);
				}
				SetLookingHeld(true);
				g_filmMain.people.clear();
				g_filmMain.infos.clear();
				g_filmMain.repeats = 0;
				for (const auto id : { speaker, listener }) {
					if (id != 0 && id != 0x14) {
						g_filmMain.people.push_back(id);
					}
				}
				if (pick->info != 0) {
					g_filmMain.infos.push_back(pick->info);
				}
				g_filmMain.lastSaid = pick->info;
				g_film.group.clear();
				g_film.groupShot = false;
				g_lensWanted.store(g_filmLens.load(std::memory_order_relaxed), std::memory_order_relaxed);
				g_lensActive.store(true, std::memory_order_relaxed);
				REX::INFO("Filming people talking: {} and {}{}", TalkerName(speaker), TalkerName(listener),
					keyStarts ? "" : std::format(" (on its own: a conversation scene nearby; you moving at {:.1f} m/s)", g_filmMain.speed));
				return;
			}
			// The prompt (bListenPrompt), while there's a conversation to listen in on; not with
			// bAutoListen on (0.8.10: it starts on its own anyway).
			if (s.listenPrompt && !s.autoListen && conversation && (s.listenKey > 0 || s.listenButton > 0)) {
				const bool pad = s.listenButton > 0 && (s.listenKey <= 0 || UsingController());
				// A face button shows as its icon ("{B}", 0.8.4); other buttons and keys by name.
				std::string key = pad ? ButtonName(s.listenButton) : KeyName(s.listenKey);
				if (pad && key.size() == 1) {
					key = "{" + key + "}";
				}
				// 1.1.1: in the player's language (CinematicConversationCameraSFStrings.json).
				prompt = Strings::Fmt("Listen in on nearby conversation. {} {}", pad ? Strings::T("Hold") : Strings::T("Press"), key);
			}
		}

		// Camera thread (the gameplay camera's update): the shot of the current speaker.
		// 0.8.3: each line's shot is chosen once, from shots the obstacle check finds clear
		// (walls, things, people standing still), and its camera position stays put for the
		// line; the aim follows the person in shot through a dead band, slowly, so the picture
		// doesn't jitter with their head (0.8.2 test: horizontal jitter; wide shots blocked by
		// things and people at TerraBrew).
		void FilmFrame()
		{
			std::uint32_t              speakerId = 0, listenerId = 0, line = 0;
			std::vector<std::uint32_t> groupIds;
			{
				std::scoped_lock lock{ g_film.lock };
				if (!g_film.active) {
					return;
				}
				speakerId = g_film.speaker;
				listenerId = g_film.listener;
				line = g_film.line;
				groupIds = g_film.group;
			}
			auto* speaker = RE::TESForm::LookupByID<RE::Actor>(speakerId);
			auto* listener = RE::TESForm::LookupByID<RE::Actor>(listenerId);
			auto* camera = RE::PlayerCamera::GetSingleton();
			if (!speaker || !listener || !camera || !camera->cameraRoot) {
				return;
			}
			const auto speakerHead = Camera::HeadPosition(speaker);
			const auto listenerHead = Camera::HeadPosition(listener);
			if (!speakerHead || !listenerHead) {
				return;
			}
			const RE::NiPoint3 sh = *speakerHead, lh = *listenerHead;
			// 1.2.0 (the user: filming from first person showed the empty space where you should be):
			// someone in the scene turns to talk to you. From first person you're hidden while it
			// films (no full body of you is built), so a shot over your shoulder, or of you both, shows
			// nobody there. Then only shots of them alone: close, three-quarter and medium, from your
			// side of the line.
			const bool youHidden = g_filmThirdPerson && listener == RE::PlayerCharacter::GetSingleton();
			static std::uint32_t youHiddenLogged = 0;
			if (youHidden && youHiddenLogged != line) {
				youHiddenLogged = line;
				REX::INFO("Filming people talking: {} speaks to you; you're hidden (filming from first person), so only shots of them alone",
					speaker->GetDisplayFullName() ? speaker->GetDisplayFullName() : "the speaker");
			}
			// Three or more people in the scene lately (0.8.10): their heads, for the group shot.
			std::vector<RE::NiPoint3> groupHeads;
			if (groupIds.size() >= 3) {
				for (const auto id : groupIds) {
					if (auto* who = RE::TESForm::LookupByID<RE::Actor>(id)) {
						if (const auto head = Camera::HeadPosition(who)) {
							groupHeads.push_back(*head);
						}
					}
				}
			}
			RE::NiPoint3 groupCenter = sh;
			if (!groupHeads.empty()) {
				groupCenter = {};
				const float n = static_cast<float>(groupHeads.size());
				for (const auto& h : groupHeads) {
					groupCenter.x += h.x / n;
					groupCenter.y += h.y / n;
					groupCenter.z += h.z / n;
				}
			}

			std::scoped_lock lock{ g_film.lock };
			const auto subjectOf = [&](Shots::ShotType a_type) {
				if (g_film.groupShot && groupHeads.size() >= 3) {
					return groupCenter;
				}
				return a_type == Shots::ShotType::kTwoShot ? RE::NiPoint3{ (sh.x + lh.x) * 0.5f, (sh.y + lh.y) * 0.5f, (sh.z + lh.z) * 0.5f } : sh;
			};
			const bool newLine = g_film.poseLine != line || !g_film.pose;
			// The speaker walked off from where the shot was set up: set it up again.
			const bool drifted = g_film.pose && Distance(subjectOf(g_film.shot), g_film.anchor) > 1.5f;
			if (newLine || drifted) {
				g_film.groupShot = false;  // (set again below if this one is a group shot)
				static std::mt19937 rng{ std::random_device{}() };
				// 0.8.15: closer for two people (close-ups, three-quarters and shoulders most, a
				// medium now and then); the two-shot only with three or more, who also get the
				// group shot.
				const bool groupScene = groupHeads.size() >= 3;
				constexpr std::array kPair{ Shots::ShotType::kCloseUp, Shots::ShotType::kCloseUp, Shots::ShotType::kThreeQuarterNpc,
					Shots::ShotType::kThreeQuarterNpc, Shots::ShotType::kOverPlayerShoulder, Shots::ShotType::kOverPlayerShoulder, Shots::ShotType::kMediumNpc };
				constexpr std::array kGroup{ Shots::ShotType::kOverPlayerShoulder, Shots::ShotType::kOverPlayerShoulder, Shots::ShotType::kThreeQuarterNpc,
					Shots::ShotType::kMediumNpc, Shots::ShotType::kCloseUp, Shots::ShotType::kTwoShot };
				std::vector<Shots::ShotType> order;
				auto first = groupScene ? kGroup[std::uniform_int_distribution<std::size_t>{ 0, kGroup.size() - 1 }(rng)] :
				                          kPair[std::uniform_int_distribution<std::size_t>{ 0, kPair.size() - 1 }(rng)];
				if (newLine && first == g_film.shot && first != Shots::ShotType::kOverPlayerShoulder) {
					first = Shots::ShotType::kOverPlayerShoulder;
				}
				if (drifted && !newLine) {
					first = g_film.shot;
				}
				const auto withYou = [](Shots::ShotType a_type) {
					return a_type == Shots::ShotType::kOverPlayerShoulder || a_type == Shots::ShotType::kTwoShot;
				};
				if (youHidden && withYou(first)) {
					first = g_film.shot != Shots::ShotType::kThreeQuarterNpc ? Shots::ShotType::kThreeQuarterNpc : Shots::ShotType::kCloseUp;
				}
				order.push_back(first);
				std::vector<Shots::ShotType> rest{ Shots::ShotType::kOverPlayerShoulder, Shots::ShotType::kThreeQuarterNpc, Shots::ShotType::kMediumNpc,
					Shots::ShotType::kCloseUp };
				if (groupScene) {
					rest.push_back(Shots::ShotType::kTwoShot);
				}
				std::ranges::shuffle(rest, rng);
				for (const auto type : rest) {
					if (std::ranges::find(order, type) == order.end() && !(youHidden && withYou(type))) {
						order.push_back(type);
					}
				}
				Shots::Input in;
				in.npcHead = sh;
				in.playerHead = lh;
				in.lensDegrees = Director::LensDegrees();
				in.maxDistance = 7.0f;
				in.enforceLine = true;
				in.minShoulderGap = 1.4f;  // 0.9.29: out of the game's fade around its camera
				std::optional<Shots::Result> chosen, fallback;
				Shots::ShotType              chosenType = first, fallbackType = first;
				float                        fallbackRoom = -1.0f;  // how far from the speaker the camera can stand clear
				std::string                  skipped;
				for (const auto type : order) {
					in.lensDegrees = FilmLens(type, false);
					auto solved = Shots::Solve(type, in);
					if (!solved.ok) {
						continue;
					}
					const bool overShoulder = type == Shots::ShotType::kOverPlayerShoulder;
					const auto toSpeaker = TestShot(sh, solved.pose.position, lh, overShoulder);
					bool       clear = toSpeaker.usable && toSpeaker.blockedAt < 0.0f;
					if (clear && type == Shots::ShotType::kTwoShot) {
						const auto toListener = TestShot(lh, solved.pose.position, sh, false);
						clear = toListener.usable && toListener.blockedAt < 0.0f;
					}
					if (clear) {
						chosen = solved;
						chosenType = type;
						break;
					}
					// 0.8.6 test (Neon Security's headquarters): with nothing clear the first shot
					// was used as it was, the camera beyond the room's walls. Now the one with the
					// most room, pulled in short of the wall.
					const float room = toSpeaker.blockedAt >= 0.0f ? toSpeaker.blockedAt : toSpeaker.length;
					if (room > fallbackRoom) {
						fallbackRoom = room;
						fallback = solved;
						fallbackType = type;
					}
					skipped += std::format("{}{}", skipped.empty() ? "" : ", ", Shots::Key(type));
				}
				// A group shot now and then (0.8.10): with three or more people in the scene, about
				// one new line in four (never two in a row), from outside the group across from the
				// speaker, wide enough for everyone; only when clear.
				bool group = false;
				if (newLine && groupHeads.size() >= 3 && line > g_film.lastGroupLine + 1 && std::uniform_int_distribution<int>{ 0, 3 }(rng) == 0) {
					float radius = 0.0f;
					for (const auto& h : groupHeads) {
						radius = (std::max)(radius, std::hypot(h.x - groupCenter.x, h.y - groupCenter.y));
					}
					float dx = groupCenter.x - sh.x, dy = groupCenter.y - sh.y;
					float len = std::hypot(dx, dy);
					if (len < 0.2f) {  // the speaker in the middle: across from whoever they're addressing
						dx = sh.x - lh.x;
						dy = sh.y - lh.y;
						len = std::hypot(dx, dy);
					}
					const float half = FilmLens(Shots::ShotType::kTwoShot, true) * 0.5f * 0.017453292f;
					const float back = (radius + 0.5f) / std::tan(half) + radius;
					if (len > 0.01f && back <= 9.0f) {
						Camera::Pose groupPose{};
						groupPose.position = { groupCenter.x + dx / len * back, groupCenter.y + dy / len * back, groupCenter.z + 0.35f };
						groupPose.lookAt = { groupCenter.x, groupCenter.y, groupCenter.z - 0.15f };
						const auto toSpeaker = TestShot(sh, groupPose.position, lh, false);
						if (toSpeaker.usable && toSpeaker.blockedAt < 0.0f) {
							chosen = Shots::Result{};
							chosen->ok = true;
							chosen->pose = groupPose;
							chosenType = Shots::ShotType::kMaster;
							group = true;
							g_film.lastGroupLine = line;
						} else {
							skipped += std::format("{}group", skipped.empty() ? "" : ", ");
						}
					}
				}
				if (!chosen && !fallback) {
					return;
				}
				if (!chosen) {
					chosenType = fallbackType;
					if (fallbackRoom >= 0.0f) {
						Camera::PullIn(fallback->pose, subjectOf(fallbackType), (std::max)(0.6f, fallbackRoom - 0.3f));
					}
				}
				const auto& use = chosen ? *chosen : *fallback;
				g_film.groupShot = group;
				g_film.shot = chosenType;
				g_filmLens.store(FilmLens(chosenType, group), std::memory_order_relaxed);
				g_film.pose = use.pose;
				g_film.anchor = subjectOf(chosenType);
				g_film.lookOffset = { use.pose.lookAt.x - g_film.anchor.x, use.pose.lookAt.y - g_film.anchor.y, use.pose.lookAt.z - g_film.anchor.z };
				g_film.liftBase = g_film.anchor.z;
				g_film.lift = 0.0f;
				g_film.poseLine = line;
				g_film.applied = false;
				if (Settings::Get().debugLog && (!skipped.empty() || !chosen)) {
					REX::INFO("Filming people talking: {} blocked from there{}", skipped,
						chosen ? std::string{} : std::format("; nothing clear: {} pulled in to {:.1f} m", Shots::Key(fallbackType), (std::max)(0.6f, fallbackRoom - 0.3f)));
				}
			} else {
				// The aim follows the person in shot through a dead band (4 cm), easing slowly.
				const auto  subject = subjectOf(g_film.shot);
				const float off = Distance(subject, g_film.anchor);
				if (off > 0.04f) {
					const float k = 0.06f * (off - 0.04f) / off;
					g_film.anchor.x += (subject.x - g_film.anchor.x) * k;
					g_film.anchor.y += (subject.y - g_film.anchor.y) * k;
					g_film.anchor.z += (subject.z - g_film.anchor.z) * k;
				}
				// 1.0.2 (the user: in an elevator the shot stayed behind, the people rising out of it,
				// until the next line's shot caught up): the camera rises and sinks with them, quickly
				// and through the same dead band, so a lift or a stair carries the shot; around a
				// standing conversation it stays put as before.
				const float rise = subject.z - g_film.liftBase - g_film.lift;
				if (std::abs(rise) > 0.04f) {
					g_film.lift += (rise - std::copysign(0.04f, rise)) * 0.25f;
				}
			}
			g_lensWanted.store(g_filmLens.load(std::memory_order_relaxed), std::memory_order_relaxed);
			Camera::Pose pose = *g_film.pose;
			pose.position.z += g_film.lift;
			pose.lookAt = { g_film.anchor.x + g_film.lookOffset.x, g_film.anchor.y + g_film.lookOffset.y, g_film.pose->lookAt.z + g_film.lift };
			// The game camera's root is left where the game puts it (0.9.43). 0.9.18-0.9.42 held it
			// where filming started, against a shake while you walked on; holding it set off the
			// lip-sync bug (lines overlapping, mouths out of step, in conversations after filming,
			// until a save was loaded): the 0.9.41-0.9.42 switches found it, docs/MEMORY.md.
			if (Camera::ApplyRender(camera->cameraRoot.get(), pose, 0.0f) && !g_film.applied) {
				g_film.applied = true;
				// 0.9.29: how far the camera stands from the near person, to read the game's fade
				// distance off the log if someone still vanishes.
				std::string gap;
				if (!g_film.groupShot && Shots::OverShoulder(g_film.shot)) {
					const float gx = pose.position.x - lh.x, gy = pose.position.y - lh.y;
					gap = std::format(" ({:.2f} m from {})", std::sqrt(gx * gx + gy * gy), listener->GetDisplayFullName() ? listener->GetDisplayFullName() : "the listener");
				}
				REX::INFO("Filming people talking: {} on {}{}", g_film.groupShot ? std::format("group shot ({} people)", groupHeads.size()) : std::string{ Shots::Key(g_film.shot) },
					speaker->GetDisplayFullName() ? speaker->GetDisplayFullName() : "the speaker", gap);
			}
		}

		void UpdateBystanders(std::chrono::steady_clock::time_point a_now)
		{
			struct Track
			{
				RE::NiPoint3                          at{};
				std::chrono::steady_clock::time_point since{};
				std::chrono::steady_clock::time_point seen{};
			};
			static std::unordered_map<std::uint32_t, Track> tracks;
			std::vector<Bystander>                          still;
			const auto&                                     s = Settings::Get();
			auto*                                           player = RE::PlayerCharacter::GetSingleton();
			// While filming people talking (0.8.3) too, leaving out the two of them.
			std::uint32_t              filmSpeaker = 0, filmListener = 0;
			std::vector<std::uint32_t> filmGroup;  // (0.8.10: the scene's people aren't in the way of its group shot)
			bool                       filming = false;
			{
				std::scoped_lock lock{ g_film.lock };
				filming = g_film.active;
				filmSpeaker = g_film.speaker;
				filmListener = g_film.listener;
				filmGroup = g_film.group;
			}
			if (s.avoidBystanders && ((g_state.active && !g_state.handedBack) || filming) && player) {
				const char* source = nullptr;
				const auto  nearby = NearbyActors(player, source);
				{
					const auto center = player->GetPosition();
					for (const auto& actor : nearby) {
						if (!actor || actor.get() == player || (g_state.active && actor->formID == g_state.speakerId) ||
							(filming && (actor->formID == filmSpeaker || actor->formID == filmListener || std::ranges::find(filmGroup, actor->formID) != filmGroup.end()))) {
							continue;
						}
						const auto  feet = actor->GetPosition();
						const float dx = feet.x - center.x, dy = feet.y - center.y;
						if (dx * dx + dy * dy > 15.0f * 15.0f) {
							continue;
						}
						auto& t = tracks[actor->formID];
						const float mx = feet.x - t.at.x, my = feet.y - t.at.y, mz = feet.z - t.at.z;
						if (t.seen == std::chrono::steady_clock::time_point{} || mx * mx + my * my + mz * mz > 0.25f * 0.25f) {
							t.at = feet;
							t.since = a_now;
						}
						t.seen = a_now;
						if (std::chrono::duration<float>(a_now - t.since).count() >= s.bystanderStill) {
							const auto head = Camera::HeadPosition(actor.get());
							still.push_back({ feet, head ? *head : RE::NiPoint3{ feet.x, feet.y, feet.z + 1.6f } });
						}
					}
				}
			}
			std::erase_if(tracks, [&](const auto& a_entry) { return a_now - a_entry.second.seen > std::chrono::seconds(5); });
			std::scoped_lock lock{ g_bystanderLock };
			if (still.size() != g_bystanders.size() && s.debugLog && g_state.active) {
				REX::INFO("Bystanders: {} standing still near the conversation", still.size());
			}
			g_bystanders = std::move(still);
		}

		// 1.2.0: the switch back to first person is owed by the game's end of its dialogue camera
		// (DialogueCameraEnd). Should a conversation end by a path that doesn't pass there, you'd
		// be left in third person, and the next conversation, started from third person, would
		// end in first. Half a second back in gameplay with the switch still owed: done here.
		void SwitchBackIfMissed()
		{
			static std::chrono::steady_clock::time_point since{};
			auto* camera = RE::PlayerCamera::GetSingleton();
			const bool owed = g_switchedForConversation.load(std::memory_order_acquire);
			const bool gameplay = camera && (camera->QCameraEquals(RE::CameraState::kThirdPerson) || camera->QCameraEquals(RE::CameraState::kFirstPerson));
			if (!owed || g_state.active || g_filmThirdPerson || !gameplay || Menu::IsOpen()) {
				since = {};
				return;
			}
			const auto now = std::chrono::steady_clock::now();
			if (since == std::chrono::steady_clock::time_point{}) {
				since = now;
				return;
			}
			if (now - since < 500ms || !g_switchedForConversation.exchange(false, std::memory_order_acq_rel)) {
				return;
			}
			since = {};
			if (camera->IsInFirstPerson()) {
				REX::WARN("Third-person switch: the conversation ended without the game's usual end; already back in first person");
			} else {
				camera->ForceFirstPerson();
				REX::WARN("Third-person switch: the conversation ended without the game's usual end; switched back to first person now");
			}
		}

		// 1.1.3: after a conversation this mod filmed from first person (g_afterFirstPersonUntil).
		// Main thread only; takes g_lock briefly.
		// (1.1.4's settings-page "Fix my character's body" was taken out in 1.2.0, the third-person
		// switch needing no rebuild; MEMORY.md.)
		void AfterFirstPerson()
		{
			const auto now = std::chrono::steady_clock::now();
			bool window = false, clean = false, logged = false;
			{
				std::unique_lock lock{ g_lock, std::try_to_lock };
				if (!lock.owns_lock() || g_state.active || g_filmThirdPerson) {
					return;
				}
				window = now < g_afterFirstPersonUntil;
				clean = g_cleanRebuildPending && now >= g_cleanRebuildAt;
				logged = g_afterFirstPersonLogged;
			}
			auto* camera = RE::PlayerCamera::GetSingleton();
			auto* player = RE::PlayerCharacter::GetSingleton();
			if (!camera || !player || Menu::IsOpen() || g_pilotingShip.load(std::memory_order_acquire)) {
				return;
			}
			const bool third = camera->QCameraEquals(RE::CameraState::kThirdPerson);
			const bool first = camera->QCameraEquals(RE::CameraState::kFirstPerson);
			// After a rebuild this file asked for: the head's size a couple of seconds on, for the log.
			static std::chrono::steady_clock::time_point checkAfterFixAt{};
			static const char*                           lastFix = nullptr;
			const auto rebuild = [&](const char* a_which) {
				player->Set3DUpdateFlag(BodyUpdateFlags());
				lastFix = a_which;
				checkAfterFixAt = now + 2s;
			};
			if (checkAfterFixAt != std::chrono::steady_clock::time_point{} && now >= checkAfterFixAt) {
				checkAfterFixAt = {};
				REX::INFO("Body: after the rebuild ({}), your 3D: {}", lastFix ? lastFix : "?", Visibility::Describe());
			}
			if (!window && !clean) {
				return;
			}
			if (clean && (first || third)) {
				{
					std::scoped_lock lock{ g_lock };
					g_cleanRebuildPending = false;
				}
				REX::INFO("Body: one clean rebuild in your {} view, after a conversation whose rebuild needed asking again", third ? "third-person" : "first-person");
				rebuild("the clean rebuild after a retried one");
				return;
			}
			// Third person for half a second first: the game shows your head and body again on its
			// own as it switches.
			static std::chrono::steady_clock::time_point thirdSince{};
			static bool                                  wasThird = false;
			if (!third || PlayerOnFurniture()) {
				wasThird = false;
				return;
			}
			if (!wasThird) {
				wasThird = true;
				thirdSince = now;
			}
			static std::chrono::steady_clock::time_point lastCheck{};
			if (!window || now - thirdSince < 500ms || now - lastCheck < 250ms) {
				return;
			}
			lastCheck = now;
			if (!logged) {
				{
					std::scoped_lock lock{ g_lock };
					g_afterFirstPersonLogged = true;
				}
				REX::INFO("Body: in third person after a conversation from first person; your 3D: {}", Visibility::Describe());
			}
			if (Visibility::ShowStuckParts()) {
				REX::WARN("Body: in third person after a conversation from first person, your character's root or head was still hidden; shown again");
			}
		}

		void Watchdog()
		{
			if (::GetCurrentThreadId() != g_mainThreadId) {
				return;
			}

			// With the detailed log: every camera mode change, with how long the last lasted (which
			// modes the game passes through as a conversation opens and closes).
			if (Settings::Get().debugLog) {
				static int  lastState = -2;
				static auto lastChange = std::chrono::steady_clock::now();
				if (auto* cam = RE::PlayerCamera::GetSingleton()) {
					const int state = CurrentCameraStateIndex(cam);
					if (state != lastState) {
						const auto t = std::chrono::steady_clock::now();
						REX::INFO("Camera mode {} -> {} (previous mode lasted {} ms)", lastState, state,
							std::chrono::duration_cast<std::chrono::milliseconds>(t - lastChange).count());
						lastState = state;
						lastChange = t;
					}
				}
			}

			bool reveal = false;
			bool hide = false;
			bool restore = false;

			if (auto* ui = RE::UI::GetSingleton()) {
				static const RE::BSFixedString shipHud{ "SpaceshipHudMenu" };
				g_pilotingShip.store(ui->IsMenuOpen(shipHud), std::memory_order_release);
			}

			{
				std::scoped_lock lock{ g_lock };
			struct Holder
			{
				Holder() { g_lockHolder = ::GetCurrentThreadId(); }
				~Holder() { g_lockHolder = 0; }
			} holder;
				const auto       now = std::chrono::steady_clock::now();
				auto*            camera = RE::PlayerCamera::GetSingleton();
				const bool       repairing = g_repair.stage != RepairStage::kIdle;

				// bEnabled=0 (0.9.10): the whole mod stands down, not only the conversation camera.
				// Until now it only stopped the conversation shots; filming people talking, the
				// nearby-people scans, the dialogue options, your face and the lens hook stayed on.
				// The camera hooks stay installed (they can't be taken out while the game runs)
				// but pass straight through: nothing in them acts without a conversation of ours.
				// The INI is still read every couple of seconds, so bEnabled=1 brings it back.
				if (!Settings::Get().enabled && !g_state.active && !g_needVisibilityRestore) {
					static std::chrono::steady_clock::time_point nextReload{};
					static bool loggedOff = false;
					if (now >= nextReload) {
						nextReload = now + 500ms;
						Settings::Get().LoadIfChanged();
					}
					g_lensActive.store(false, std::memory_order_relaxed);
					g_waitingLens.store(0.0f, std::memory_order_relaxed);
					if (FilmingActive()) {
						StopFilming("the mod is off (bEnabled=0)");
					}
					if (g_blurRecordsChanged) {
						PutBackBlurRecords();
					}
					Hud::Update(false, false, 0.05f);
					if (!loggedOff) {
						loggedOff = true;
						REX::INFO("Off (bEnabled=0): the mod stands down until bEnabled=1");
					}
					return;
				}

				// Who's standing still near the conversation (bystanders the camera avoids).
				{
					static auto nextScan = now;
					if (now >= nextScan) {
						nextScan = now + 250ms;
						UpdateBystanders(now);
					}
				}
				// NPCs talking to each other near you (groundwork for filming them, 0.8).
				{
					static auto nextScan = now;
					if (now >= nextScan) {
						nextScan = now + 100ms;
						UpdateOverheard(now);
					}
					UpdateFilming(now);  // every tick, for the listen key
				}
				// The preset key (0.8.3): the next preset, on the fly; and the preset on screen
				// with the testing messages.
				UpdatePresetKey();

				// Letterbox, subtitles and dialogue options (0.6.3).
				{
					static auto last = now;
					const float dt = std::clamp(std::chrono::duration<float>(now - last).count(), 0.0f, 0.1f);
					last = now;
					Hud::SetFirstLine(g_state.active && g_state.npcLinesStarted <= 1);
					Hud::Update(g_state.active && !g_state.handedBack && !g_state.smallSpeaker, g_state.speakerWasTalking, dt);
				}

				// INI edits picked up outside conversations, so they're in place before the next
				// one starts (game settings in particular). 0.9.41: only once the file has changed
				// (its write time, checked twice a second). The 0.9.37-0.9.40 logs had main-thread
				// stalls of 16-24 ms in every minute, even with the HUD and the scans cheap: the full
				// read every 2 s (and one at every conversation's start, on the camera thread).
				{
					static std::chrono::steady_clock::time_point nextReload{};
					static bool appliedOnce = false;
					if (!g_state.active && now >= nextReload) {
						nextReload = now + 500ms;
						const bool reread = Settings::Get().LoadIfChanged();
						if (reread) {
							REX::INFO("Settings: the INI changed on disk; read again");
						}
						if (reread || !appliedOnce) {
							ApplyGameSettings();
							appliedOnce = true;
						}
					} else if (!appliedOnce) {
						ApplyGameSettings();
						appliedOnce = true;
					}
				}

				// Each line the speaker starts: your face's answer, the testing message, the log.
				{
					static bool wasTalking = false;
					auto*       speaker = g_state.active && (Settings::Get().debugLog || Settings::Get().showMessages || Settings::Get().playerFace) ? Speaker() : nullptr;
					const bool  talking = speaker && speaker->IsTalking();
					// A new part of their line while they keep talking (0.8.3): its record too.
					// Not within half a second of the last, where the counter merely caught up with
					// the line's start.
					static int  lastSerial = 0;
					static auto lastLogged = std::chrono::steady_clock::time_point{};
					const int   serial = g_lineSerial.load(std::memory_order_acquire);
					const auto  tick = std::chrono::steady_clock::now();
					if (talking && speaker->IsActor() && (!wasTalking || (serial != lastSerial && tick - lastLogged > 500ms))) {
						OnSpeakerLine(static_cast<RE::Actor*>(speaker));
						lastLogged = tick;
					}
					lastSerial = serial;
					FlushHudMessages(now);
					Face::Update(g_state.active && !g_state.handedBack);
					if (g_reactionStarted.exchange(false, std::memory_order_acq_rel) && g_state.active && !g_state.handedBack) {
						Face::OnReaction();
					}
					// The conversation lens while this mod films (0.8).
					// (Filming people talking near you uses the lens too, at least the game's 30.)
					const bool filmingOthers = FilmingActive();
					const float lens = Director::WantedLens();
					// 0.9.51: while this mod films your conversation, the camera thread sets the lens at
					// each cut (LensNow); a value read here before a cut and stored after it put the
					// old lens back for a frame (the two-step cuts in the 0.9.50 clips).
					if (filmingOthers || !g_state.active || g_state.handedBack) {
						g_lensWanted.store(filmingOthers ? g_filmLens.load(std::memory_order_relaxed) : lens, std::memory_order_relaxed);  // (0.8.15: filming kept the last conversation's lens)
					}
					g_lensActive.store(filmingOthers || (g_state.active && !g_state.handedBack && !g_state.smallSpeaker && lens >= 10.0f), std::memory_order_relaxed);
					if (!g_state.active) {
						g_lensCalls.store(0, std::memory_order_relaxed);
					}
					wasTalking = talking;
				}
				// Focus on the person in shot (0.5.0). The conversation blur reads its settings live
				// from the game's Dialogue_Close/Medium/Long_DOF records; set their focus distance
				// to the distance from the camera to the person in shot, every shot, and put them
				// back afterwards (and in quest scenes, where the game's own camera is used).
				{
					const auto&  st = Settings::Get();
					const bool   live = g_state.active && !g_state.handedBack && !g_state.smallSpeaker;
					NpcsLookAtYou(live && st.enabled);  // 1.1.2: NPCs' eyes on you while this mod films
					ListenFromYou(live && st.enabled);  // 1.1.3: and you hear from your head, not the camera
					KeepActorsOpaque(live && st.enabled);  // 1.2.0: no one fades for being near the game's own camera
					LookAtSpeaker(live && st.enabled);     // 1.2.0: your character looks at whoever is speaking
					static float lastDistance = -1.0f;
					if (live && st.focusOnSubject && ReadBlurRecords()) {
						g_blurReady.store(true, std::memory_order_release);
						const float d = g_shotDistance.load(std::memory_order_relaxed);
						// Only until the camera thread writes the focus itself (0.9.52): a write from here
						// lands at its own time and could put an old shot's focus back across a cut.
						if (g_blurWritten.load(std::memory_order_relaxed) < 0.0f) {
							WriteBlurRecords(d, st.deepFocusLongShots, st.deepFocusBeyond);
						}
						if (st.debugLog && std::abs(d - lastDistance) > 0.25f) {
							lastDistance = d;
							static int logged = 0;
							if (logged++ < 200) {
								REX::INFO("Focus: {:.2f} m (the person in shot){}", d, d > kNoBlurBeyond ? ", no blur" : st.deepFocusLongShots && d > st.deepFocusBeyond ? ", deep sharp zone" : "");
							}
						}
					} else if (g_blurRecordsChanged) {
						PutBackBlurRecords();
						lastDistance = -1.0f;
						if (st.debugLog) {
							REX::INFO("Focus: the game's conversation blur settings put back");
						}
					}
				}

				// The open menus, once, a second into the first conversation (testing aid).
				{
					const bool live = g_state.active && camera && camera->QCameraEquals(RE::CameraState::kDialogue) && !repairing &&
					                  g_state.framesThisConversation > 60;
					if (live && !g_menusLogged) {
						g_menusLogged = true;
						LogOpenMenus();
					}
				}

				// Presets by place (1.2.1): where you are, a few times a second outside conversations
				// (the one in progress keeps the preset it started with). Aboard a ship is the game's
				// own IsInSpaceship condition (its function, 119881, on you; your ship or another).
				if (!g_state.active) {
					static std::chrono::steady_clock::time_point placeAt{};
					static int                                   placeLogged = -1;
					if (now - placeAt >= 250ms) {
						placeAt = now;
						if (auto* player = RE::PlayerCharacter::GetSingleton(); player && player->parentCell) {  // not while loading
							const bool ship = player->GetSpaceship(true) != nullptr;
							const bool interior = player->parentCell->IsInterior();
							const auto place = ship ? Director::Place::kShip : interior ? Director::Place::kInterior : Director::Place::kExterior;
							Director::SetPlace(place);
							if (Settings::Get().debugLog && static_cast<int>(place) != placeLogged) {
								placeLogged = static_cast<int>(place);
								REX::INFO("Place: {} (for the presets by place)", ship ? (interior ? "aboard a ship (an interior cell)" : "aboard a ship (not an interior cell)") :
								                                                  interior ? "indoors" : "outdoors");
							}
						}
					}
				}

				if (camera && !g_state.active && !g_restoreFirstPersonPending && !g_filmThirdPerson) {
					// Remember which view the player uses outside conversations (not the third
					// person filming puts you in, 0.8.8).
					// Starfield can pass through third person for a moment while opening a
					// conversation from first person, so only accept a change once it has
					// lasted long enough to be real gameplay.
					const bool first = camera->QCameraEquals(RE::CameraState::kFirstPerson) || camera->QCameraEquals(RE::CameraState::kIronSights);
					const bool third = camera->QCameraEquals(RE::CameraState::kThirdPerson);
					if (first || third) {
						// Changing view switched off by the game (USER_EVENT_FLAG::POVSwitch out of the
						// input manager's enabled flags), for at least a second of gameplay.
						if (auto* input = RE::BSInputEnableManager::GetSingleton()) {
							static bool                                  lockedSeen = false;
							static std::chrono::steady_clock::time_point lockedSince{};
							const auto flags = static_cast<std::uint32_t>(std::to_underlying(input->m_cachedUserEventFlags));
							const bool locked = (flags & static_cast<std::uint32_t>(std::to_underlying(RE::USER_EVENT_FLAG::POVSwitch))) == 0;
							if (locked != lockedSeen) {
								lockedSeen = locked;
								lockedSince = now;
							}
							const bool held = lockedSeen && now - lockedSince >= 1s;
							if (held != g_viewLocked.load(std::memory_order_relaxed) && (held || !lockedSeen)) {
								g_viewLocked.store(held, std::memory_order_relaxed);
								REX::INFO("View: the game {} changing view (enabled input flags {:08X}){}", held ? "has switched off" : "allows", flags,
									held ? "; this mod doesn't film people talking while you're in first person" : "");
							}
						}
						if (!g_viewCandidateKnown || g_viewCandidateFirst != first) {
							g_viewCandidateKnown = true;
							g_viewCandidateFirst = first;
							g_viewCandidateSince = now;
						} else if (now - g_viewCandidateSince >= 120ms) {
							g_lastGameplayFirstPerson = first;
						}
					}
				}

				// While repairing, the game is briefly out of its dialogue camera on purpose.
				static std::chrono::steady_clock::time_point leftDialogueAt{};
				// 1.0 (the release-candidate test): not in the first second and a half of a conversation
				// that started outside the dialogue camera (talking to someone while this mod films
				// people talking). It was ended on its first frame (Noel at the Lodge; Inevitable at
				// the Trackers Alliance), and the rest of it played through the game's first-person view.
				static bool seenDialogue = false;
				if (!g_state.active) {
					seenDialogue = false;
				} else if (camera && camera->QCameraEquals(RE::CameraState::kDialogue)) {
					seenDialogue = true;
				}
				const bool startGrace = g_state.active && !seenDialogue && g_startedOutsideDialogueAt != std::chrono::steady_clock::time_point{} &&
				                        now - g_startedOutsideDialogueAt < 1500ms;
				if (g_state.active && startGrace) {
					static std::chrono::steady_clock::time_point loggedFor{};
					if (loggedFor != g_startedOutsideDialogueAt) {
						loggedFor = g_startedOutsideDialogueAt;
						REX::INFO("Conversation started outside the dialogue camera; waiting up to 1.5 s for the game to switch to it");
					}
				}
				const bool leftDialogue = g_state.active && !repairing && camera && !camera->QCameraEquals(RE::CameraState::kDialogue) && !startGrace;
				if (!leftDialogue) {
					leftDialogueAt = {};
				} else if (leftDialogueAt == std::chrono::steady_clock::time_point{}) {
					leftDialogueAt = now;
				}
				// A first-person exit is finished by the first-person camera hook on the game's
				// first first-person frame; only step in if that hasn't happened shortly.
				const bool hookFinishes = g_state.startedFirstPerson && g_state.holdingExit && now - leftDialogueAt < 150ms;
				if (leftDialogue && !hookFinishes) {
					REX::INFO("Game left its dialogue camera; restoring camera");
					End();
				}
				// 0.9.15: not while the SFSE Menu Framework menu is open (or just after): the game's
				// camera stops then, and the 0.9.14 test ended the conversation and started a new one
				// on the same dialogue when it closed.
				static std::chrono::steady_clock::time_point menuPauseUntil{};
				// 0.9.36: the same for the menus a conversation opens over itself (the 0.9.35 test:
				// "Let's see what you have for sale" opened the trade menu, the game's camera stopped,
				// the conversation ended, and when the trade closed the game's conversation camera
				// came back for a moment: 0.8 s of a new opening shot, then the exit cut).
				const char* waitingFor = nullptr;
				if (g_state.active) {
					if (Menu::IsOpen()) {
						waitingFor = "Settings menu";
					} else if (auto* ui = RE::UI::GetSingleton()) {
						static const std::array<std::pair<RE::BSFixedString, const char*>, 5> kOverConversation{ {
							{ RE::BSFixedString{ "BarterMenu" }, "Trade menu" },
							{ RE::BSFixedString{ "ContainerMenu" }, "Container menu" },
							{ RE::BSFixedString{ "SpaceshipEditorMenu" }, "Ship builder" },
							{ RE::BSFixedString{ "ShipCrewAssignMenu" }, "Crew menu" },
							{ RE::BSFixedString{ "ShipCrewMenu" }, "Crew menu" },
						} };
						for (const auto& [menu, name] : kOverConversation) {
							if (ui->IsMenuOpen(menu)) {
								waitingFor = name;
								break;
							}
						}
					}
				}
				if (waitingFor) {
					if (now >= menuPauseUntil) {
						REX::INFO("{} open mid-conversation; the conversation waits", waitingFor);
					}
					menuPauseUntil = now + 500ms;
				}
				if (g_state.active && !repairing && now - g_lastHookTime > 250ms && now >= menuPauseUntil) {
					REX::INFO("Dialogue camera stopped updating; restoring camera");
					End();
				}
				if (camera && g_state.active && g_state.switchWait) {
					StepSwitchWait(now);
				}
				if (camera && g_state.active && g_state.needsBodyRepair) {
					StepRepair(camera, now);
				}
				// During the rebuild, also re-apply the held shot on every main-thread tick. The
				// recordings show a frame slipping through right after each camera-mode change,
				// before that mode's own update (and our hook on it) has run.
				if (camera && g_state.active && g_repair.stage != RepairStage::kIdle) {
					HoldShotNow(camera);
				}
				if (camera && g_restoreFirstPersonPending) {
					StepFirstPersonRestore(camera, now);
				}

				reveal = g_wantRevealPlayer;
				hide = g_wantHidePlayer;
				restore = g_needVisibilityRestore;
				g_needVisibilityRestore = false;
			}

			// Scene-graph work happens outside the lock, so the hook is never kept waiting
			// (it would skip frames instead) while the engine does its own locking.
			if (restore) {
				Visibility::Restore(g_restoreVisible);
			} else if (reveal) {
				Visibility::RevealPlayer();
			} else if (hide) {
				Visibility::HidePlayer();
			}
			AfterFirstPerson();
			SwitchBackIfMissed();
		}
	}

	// 1.1.2 (players' reports on Nexus, the most reported issue): NPCs looked into the camera
	// instead of at your character. The actors' look routine (Address Library 100797, Starfield
	// 1.16.244 +190E8A0) takes the point to look at from the one looked at (for you, your head),
	// then, when that's you and the player camera is in its dialogue state, swaps in the position
	// of the scene's camera, unless the dialogue camera state's byte +0x37E is set (a shot a scene
	// imposed). With the game's own camera, at your eyes, that's much the same point; with this
	// mod's shots it's the camera across the room, so their eyes went to the lens. Read from the
	// executable (2026-11-29):
	//   +0xC23  80 B8 7E 03 00 00 00  cmp byte ptr [rax+0x37E], 0
	//   +0xC2A  0F 85 65 FA FF FF     jne -0x59B (the path that keeps the looked-at point)
	//   +0xC30  ... the swap: the camera node's world position into the look point
	// The test now jumps to a few bytes of our own (next to the game, in the plugin's trampoline)
	// that also take the keep-the-point path while this mod films the conversation, a switch it
	// sets (NpcsLookAtYou below) and the game never sees. Everywhere else (quest scenes left to the
	// game's camera, intercoms, ship hails, the mod off) the game decides as it always has. Written
	// once, at the game's start, before any actor updates; the bytes are checked first, and nothing
	// is written unless they're exactly these.
	namespace  // with the declaration near the top (both in this file's unnamed namespace)
	{
	std::atomic<std::uint8_t*> g_npcsLookAtYouSwitch{ nullptr };
	std::atomic<float*>        g_npcsLookAtYouHead{ nullptr };  // your head, for the eyes' targets (x, y, z)

	void PatchNpcsLookAtYou()
	{
		const auto& s = Settings::Get();
		if (!s.npcsLookAtYou) {
			REX::INFO("NPCs' eyes: left as the game has them (bNpcsLookAtYou=0)");
			return;
		}
		constexpr std::uint64_t  kActorLookUpdate = 100797;
		constexpr std::uintptr_t kCameraTest = 0xC23;
		constexpr std::array<std::uint8_t, 13> kExpected{ 0x80, 0xB8, 0x7E, 0x03, 0x00, 0x00, 0x00, 0x0F, 0x85, 0x65, 0xFA, 0xFF, 0xFF };
		const auto at = REL::ID(kActorLookUpdate).address() + kCameraTest;
		std::array<std::uint8_t, 13> found{};
		if (!SafeCopy(found.data(), reinterpret_cast<const void*>(at), found.size()) || found != kExpected) {
			REX::WARN("NPCs' eyes: the look routine isn't as expected (another mod changed it, or another game version); NPCs keep looking into the camera");
			return;
		}
		std::int32_t keep = 0;  // the jne's own displacement (-0x59B)
		std::memcpy(&keep, &found[9], sizeof(keep));
		const auto keepPath = static_cast<std::uintptr_t>(static_cast<std::intptr_t>(at + kExpected.size()) + keep);
		const auto swapPath = at + kExpected.size();

		// Our few bytes: within 2 GB of the game (the trampoline), so every jump is a rel32.
		//   +0   cmp byte ptr [rip+switch], 0      80 3D <rel32> 00
		//   +7   jne keepPath                       0F 85 <rel32>
		//   +13  cmp byte ptr [rax+0x37E], 0       the game's own test, as it was
		//   +20  jne keepPath                       0F 85 <rel32>
		//   +26  jmp swapPath                       E9 <rel32>
		//   +31  the switch (0 = as the game does, 1 = keep the point: you)
		constexpr std::size_t kSize = 32;
		auto* cave = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(kSize));
		if (!cave) {
			REX::WARN("NPCs' eyes: no room next to the game for the switch; NPCs keep looking into the camera");
			return;
		}
		const auto base = reinterpret_cast<std::uintptr_t>(cave);
		const auto rel = [](std::uintptr_t a_from, std::uintptr_t a_to) {
			const auto d = static_cast<std::intptr_t>(a_to) - static_cast<std::intptr_t>(a_from);
			return static_cast<std::int32_t>(d);
		};
		const auto fits = [](std::uintptr_t a_from, std::uintptr_t a_to) {
			const auto d = static_cast<std::intptr_t>(a_to) - static_cast<std::intptr_t>(a_from);
			return d >= INT32_MIN && d <= INT32_MAX;
		};
		if (!fits(at + 5, base) || !fits(base + 13, keepPath) || !fits(base + 31, swapPath)) {
			REX::WARN("NPCs' eyes: the switch landed too far from the game; NPCs keep looking into the camera");
			return;
		}
		std::array<std::uint8_t, kSize> code{};
		std::size_t                    i = 0;
		const auto put = [&](std::initializer_list<std::uint8_t> a_bytes) {
			for (const auto b : a_bytes) {
				code[i++] = b;
			}
		};
		const auto put32 = [&](std::int32_t a_value) {
			std::memcpy(&code[i], &a_value, sizeof(a_value));
			i += sizeof(a_value);
		};
		put({ 0x80, 0x3D });
		put32(rel(base + 7, base + 31));
		put({ 0x00 });
		put({ 0x0F, 0x85 });
		put32(rel(base + 13, keepPath));
		put({ 0x80, 0xB8, 0x7E, 0x03, 0x00, 0x00, 0x00 });
		put({ 0x0F, 0x85 });
		put32(rel(base + 26, keepPath));
		put({ 0xE9 });
		put32(rel(base + 31, swapPath));
		put({ 0x00 });  // the switch, off
		std::memcpy(cave, code.data(), code.size());

		std::array<std::uint8_t, 13> patch{};
		patch.fill(0x90);  // nop (never reached: the jump leaves first)
		patch[0] = 0xE9;   // jmp rel32 to our bytes
		const auto jump = rel(at + 5, base);
		std::memcpy(&patch[1], &jump, sizeof(jump));
		if (!REL::WriteSafe(at, patch.data(), patch.size())) {
			REX::WARN("NPCs' eyes: couldn't write to the look routine; NPCs keep looking into the camera");
			return;
		}
		g_npcsLookAtYouSwitch.store(cave + 31, std::memory_order_release);
		REX::INFO("NPCs' eyes: NPCs look at your character while this mod films a conversation (the look routine at +{:X})",
			at - REX::FModule::GetExecutingModule().GetBaseAddress());

		// 1.1.2 (the user's test: Ikande, in a conversation started from first person, still looked
		// into the lens): the point the look routine keeps is your own "looking at" location
		// (PlayerCharacter::GetLookingAtLocation, Address Library 102782, +1A52340), and that one
		// is itself the camera's position whenever a camera test says so (ID 113408, which the
		// dialogue camera state's flags and the view decide): from first person, your eyes are the
		// camera. Read from the executable:
		//   +0x3B  84 C0         test al, al          (the camera test's answer)
		//   +0x3D  74 2A         je +0x2A             (no: your head, from your character's 3D)
		//   +0x3F  48 8B D6      mov rdx, rsi         (yes: the camera's position follows)
		// The same switch makes it take the "no" path, so it's your head (the full body is built
		// for the conversation); with the switch off, the game decides as always.
		constexpr std::uint64_t  kPlayerLookingAt = 102782;
		constexpr std::uintptr_t kCameraAnswer = 0x3B;
		constexpr std::array<std::uint8_t, 7> kExpected2{ 0x84, 0xC0, 0x74, 0x2A, 0x48, 0x8B, 0xD6 };
		const auto at2 = REL::ID(kPlayerLookingAt).address() + kCameraAnswer;
		std::array<std::uint8_t, 7> found2{};
		if (!SafeCopy(found2.data(), reinterpret_cast<const void*>(at2), found2.size()) || found2 != kExpected2) {
			REX::WARN("NPCs' eyes: your own look-at point isn't as expected; from first person, NPCs may still look into the camera");
			return;
		}
		const auto headPath = at2 + 4 + static_cast<std::int8_t>(found2[3]);  // the je's target
		const auto cameraPath = at2 + kExpected2.size();                         // after the mov
		//   +0   cmp byte ptr [rip+switch], 0   80 3D <rel32> 00
		//   +7   jne headPath                    0F 85 <rel32>
		//   +13  test al, al                     84 C0
		//   +15  je headPath                     0F 84 <rel32>
		//   +21  mov rdx, rsi                    48 8B D6
		//   +24  jmp cameraPath                  E9 <rel32>
		constexpr std::size_t kSize2 = 32;
		auto* cave2 = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(kSize2));
		const auto base2 = reinterpret_cast<std::uintptr_t>(cave2);
		if (!cave2 || !fits(at2 + 5, base2) || !fits(base2 + 7, base + 31) || !fits(base2 + 13, headPath) || !fits(base2 + 29, cameraPath)) {
			REX::WARN("NPCs' eyes: no room next to the game for your own look-at point; from first person, NPCs may still look into the camera");
			return;
		}
		std::array<std::uint8_t, kSize2> code2{};
		code2.fill(0xCC);  // int3 past the end
		std::size_t j = 0;
		const auto put2 = [&](std::initializer_list<std::uint8_t> a_bytes) {
			for (const auto b : a_bytes) {
				code2[j++] = b;
			}
		};
		const auto put2_32 = [&](std::int32_t a_value) {
			std::memcpy(&code2[j], &a_value, sizeof(a_value));
			j += sizeof(a_value);
		};
		put2({ 0x80, 0x3D });
		put2_32(rel(base2 + 7, base + 31));  // the same switch as above
		put2({ 0x00 });
		put2({ 0x0F, 0x85 });
		put2_32(rel(base2 + 13, headPath));
		put2({ 0x84, 0xC0 });
		put2({ 0x0F, 0x84 });
		put2_32(rel(base2 + 21, headPath));
		put2({ 0x48, 0x8B, 0xD6 });
		put2({ 0xE9 });
		put2_32(rel(base2 + 29, cameraPath));
		std::memcpy(cave2, code2.data(), code2.size());
		std::array<std::uint8_t, 7> patch2{ 0xE9, 0, 0, 0, 0, 0x90, 0x90 };
		const auto jump2 = rel(at2 + 5, base2);
		std::memcpy(&patch2[1], &jump2, sizeof(jump2));
		if (!REL::WriteSafe(at2, patch2.data(), patch2.size())) {
			REX::WARN("NPCs' eyes: couldn't write to your own look-at point; from first person, NPCs may still look into the camera");
			return;
		}
		REX::INFO("NPCs' eyes: from first person too (your look-at point at +{:X})", at2 - REX::FModule::GetExecutingModule().GetBaseAddress());

		// 1.1.2 (the user's test: with both of the above, Ikande's eyes still went to the lens): the
		// eyes have a system of their own. Each actor's eye target (Address Library 81954,
		// +129C7D0) is an object; when it's the scene camera's node ([[+5FB08E8]+0x78], or its
		// first child), the eyes take the camera's position (raised by fEyeTrackCameraZDeltaMeters)
		// instead of the object's: in dialogue, NPCs' eyes are set on the camera, which with the
		// game's own camera is at your eyes. Read from the executable:
		//   +0x123  49 3B C5  cmp rax, r13     (the camera node's child)
		//   +0x126  74 65     je  +0x65        (the camera's position, +0x18D)
		//   +0x128  49 3B C6  cmp rax, r14     (the camera node)
		//   +0x12B  74 60     je  +0x60
		//   +0x12D  ...       the other objects' positions
		//   +0x1BD  C4 C1 7A 10 44 10 FC  where every path goes on with the point written
		// While the switch is on, a camera target gets your head's position instead (written by
		// NpcsLookAtYou each frame), then the game's own code goes on from there.
		constexpr std::uint64_t  kEyeTargets = 81954;
		constexpr std::uintptr_t kCameraTarget = 0x123;
		constexpr std::array<std::uint8_t, 10> kExpected3{ 0x49, 0x3B, 0xC5, 0x74, 0x65, 0x49, 0x3B, 0xC6, 0x74, 0x60 };
		const auto at3 = REL::ID(kEyeTargets).address() + kCameraTarget;
		std::array<std::uint8_t, 10> found3{};
		if (!SafeCopy(found3.data(), reinterpret_cast<const void*>(at3), found3.size()) || found3 != kExpected3) {
			REX::WARN("NPCs' eyes: the eyes' targets aren't as expected; NPCs' eyes may still go to the camera");
			return;
		}
		const auto cameraPoint = at3 + 5 + static_cast<std::int8_t>(found3[4]);  // +0x18D
		const auto otherPath = at3 + kExpected3.size();                          // +0x12D
		const auto afterPoint = cameraPoint + 0x30;                              // +0x1BD
		{
			constexpr std::array<std::uint8_t, 7> kAfter{ 0xC4, 0xC1, 0x7A, 0x10, 0x44, 0x10, 0xFC };  // vmovss xmm0, [r8+rdx-4]
			std::array<std::uint8_t, 7>           after{};
			if (!SafeCopy(after.data(), reinterpret_cast<const void*>(afterPoint), after.size()) || after != kAfter) {
				REX::WARN("NPCs' eyes: the eyes' targets aren't as expected (after the point); NPCs' eyes may still go to the camera");
				return;
			}
		}
		//   +0   cmp rax, r13                          49 3B C5
		//   +3   je  +15                               74 0A
		//   +5   cmp rax, r14                          49 3B C6
		//   +8   je  +15                               74 05
		//   +10  jmp otherPath                         E9 <rel32>
		//   +15  cmp byte ptr [rip+switch], 0          80 3D <rel32> 00
		//   +22  je  +61 (the game's camera point)     74 25
		//   +24  mov eax, [rip+x]; mov [r8+rdx-4], eax 8B 05 <rel32>; 41 89 44 10 FC
		//   +35  mov eax, [rip+y]; mov [r8+rdx], eax   8B 05 <rel32>; 41 89 04 10
		//   +45  mov eax, [rip+z]; mov [r8+rdx+4], eax 8B 05 <rel32>; 41 89 44 10 04
		//   +56  jmp afterPoint                        E9 <rel32>
		//   +61  jmp cameraPoint                       E9 <rel32>
		//   +68  your head: x, y, z (floats)
		constexpr std::size_t kSize3 = 80;
		auto* cave3 = static_cast<std::uint8_t*>(REL::GetTrampoline().allocate(kSize3));
		const auto base3 = reinterpret_cast<std::uintptr_t>(cave3);
		if (!cave3 || !fits(at3 + 5, base3) || !fits(base3 + 15, otherPath) || !fits(base3 + 22, base + 31) || !fits(base3 + 61, afterPoint) ||
			!fits(base3 + 66, cameraPoint)) {
			REX::WARN("NPCs' eyes: no room next to the game for the eyes' targets; NPCs' eyes may still go to the camera");
			return;
		}
		std::array<std::uint8_t, kSize3> code3{};
		code3.fill(0xCC);
		std::size_t k = 0;
		const auto put3 = [&](std::initializer_list<std::uint8_t> a_bytes) {
			for (const auto b : a_bytes) {
				code3[k++] = b;
			}
		};
		const auto put3_32 = [&](std::int32_t a_value) {
			std::memcpy(&code3[k], &a_value, sizeof(a_value));
			k += sizeof(a_value);
		};
		put3({ 0x49, 0x3B, 0xC5, 0x74, 0x0A, 0x49, 0x3B, 0xC6, 0x74, 0x05 });
		put3({ 0xE9 });
		put3_32(rel(base3 + 15, otherPath));
		put3({ 0x80, 0x3D });
		put3_32(rel(base3 + 22, base + 31));  // the same switch
		put3({ 0x00, 0x74, 0x25 });
		put3({ 0x8B, 0x05 });
		put3_32(rel(base3 + 30, base3 + 68));
		put3({ 0x41, 0x89, 0x44, 0x10, 0xFC });
		put3({ 0x8B, 0x05 });
		put3_32(rel(base3 + 41, base3 + 72));
		put3({ 0x41, 0x89, 0x04, 0x10 });
		put3({ 0x8B, 0x05 });
		put3_32(rel(base3 + 51, base3 + 76));
		put3({ 0x41, 0x89, 0x44, 0x10, 0x04 });
		put3({ 0xE9 });
		put3_32(rel(base3 + 61, afterPoint));
		put3({ 0xE9 });
		put3_32(rel(base3 + 66, cameraPoint));
		std::memset(&code3[68], 0, 12);  // your head, until the first write
		std::memcpy(cave3, code3.data(), code3.size());
		std::array<std::uint8_t, 10> patch3{ 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90 };
		const auto jump3 = rel(at3 + 5, base3);
		std::memcpy(&patch3[1], &jump3, sizeof(jump3));
		g_npcsLookAtYouHead.store(reinterpret_cast<float*>(cave3 + 68), std::memory_order_release);
		if (!REL::WriteSafe(at3, patch3.data(), patch3.size())) {
			g_npcsLookAtYouHead.store(nullptr, std::memory_order_release);
			REX::WARN("NPCs' eyes: couldn't write to the eyes' targets; NPCs' eyes may still go to the camera");
			return;
		}
		REX::INFO("NPCs' eyes: their eyes too (the eyes' targets at +{:X})", at3 - REX::FModule::GetExecutingModule().GetBaseAddress());
	}

	// On while this mod films the conversation you're in (not one left to the game's camera).
	void NpcsLookAtYou(bool a_on)
	{
		auto* sw = g_npcsLookAtYouSwitch.load(std::memory_order_acquire);
		if (!sw) {
			return;
		}
		// Your head first, so the eyes never get an old or empty point when the switch comes on.
		if (auto* head = g_npcsLookAtYouHead.load(std::memory_order_acquire); head && a_on) {
			if (const auto at = Camera::HeadPosition(RE::PlayerCharacter::GetSingleton())) {
				std::atomic_ref<float>{ head[0] }.store(at->x, std::memory_order_relaxed);
				std::atomic_ref<float>{ head[1] }.store(at->y, std::memory_order_relaxed);
				std::atomic_ref<float>{ head[2] }.store(at->z, std::memory_order_release);
			} else {
				a_on = false;  // no head to look at: as the game has it
			}
		}
		const std::uint8_t value = a_on ? 1 : 0;
		if (std::atomic_ref<std::uint8_t>{ *sw }.load(std::memory_order_relaxed) != value) {
			std::atomic_ref<std::uint8_t>{ *sw }.store(value, std::memory_order_release);
			if (Settings::Get().debugLog) {
				REX::INFO("NPCs' eyes: {}", a_on ? "on you (this mod films the conversation)" : "as the game has them");
			}
		}
	}

	// 1.1.3 (mach1991 on Nexus: with a player voice mod, your character's lines got quieter when
	// the camera was far away, Ikande's interrogation in particular). The game hears from its
	// camera: each frame, the audio listener's update (Address Library 82754) hands the camera's
	// node to the routine that places Wwise's listener (82753), which takes its world rotation
	// (+0x80) and position (+0xB0). With the game's own dialogue camera, that's at your
	// character's eyes; with this mod's shots, across the room, so your voice (and theirs, on
	// shots of you) came from a distance. While this mod films a conversation, that routine gets
	// a copy of the node with your head's position in it: you hear as your character does, as in
	// the game's own conversations, the camera's direction kept. Read from the executable:
	//   82754 +0x178  E8 <rel32>  call 82753 (rcx = the camera's node, rdx = the space listener)
	// Our call goes there instead; everywhere else (quest scenes left to the game's camera,
	// intercoms, the mod off) the game's listener is untouched. bListenFromYou ([Director], hidden).
	std::atomic<bool> g_listenFromYou{ false };
	std::atomic<float> g_listenX{ 0.0f }, g_listenY{ 0.0f }, g_listenZ{ 0.0f };
	// 1.1.3 (the user's test, a home theater: voices sometimes from behind): your head's position
	// with the camera's direction put the person talking behind you whenever the camera faced you.
	// The listener faces the person talking instead, from your head, as the game's own
	// conversation camera does (front +0x80, up +0x90, side +0xA0: the render camera's rows,
	// x the view direction, y up, z right, which is all the listener reads).
	std::atomic<bool>  g_listenFacing{ false };
	std::array<std::atomic<float>, 9> g_listenRows{};  // front, up, side
	using PlaceListener_t = void (*)(const void*, const void*);
	PlaceListener_t g_placeListener = nullptr;

	void PlaceListenerAtYou(const void* a_node, const void* a_space)
	{
		if (a_node && g_listenFromYou.load(std::memory_order_acquire)) {
			alignas(16) std::array<std::uint8_t, 0xC0> node{};
			if (SafeCopy(node.data(), a_node, node.size()) == node.size()) {
				const float head[3]{ g_listenX.load(std::memory_order_relaxed), g_listenY.load(std::memory_order_relaxed), g_listenZ.load(std::memory_order_relaxed) };
				std::memcpy(node.data() + 0xB0, head, sizeof(head));
				if (g_listenFacing.load(std::memory_order_acquire)) {
					for (std::size_t row = 0; row < 3; ++row) {
						const float v[3]{ g_listenRows[row * 3].load(std::memory_order_relaxed), g_listenRows[row * 3 + 1].load(std::memory_order_relaxed),
							g_listenRows[row * 3 + 2].load(std::memory_order_relaxed) };
						std::memcpy(node.data() + 0x80 + row * 0x10, v, sizeof(v));
					}
				}
				g_placeListener(node.data(), a_space);
				return;
			}
		}
		g_placeListener(a_node, a_space);
	}

	// ---- 1.2.0: your full body from first person by a switch to third person --------------
	// As CCC does in Skyrim: a conversation started from first person runs in third person, and
	// you're back in first person as it ends. Starfield builds your full body itself when the view
	// switches, so no rebuild is asked for (the rebuild could leave you headless when a second
	// request landed on a slow one, set off Darkstar Astrodynamics' notes, and lost the Starborn
	// power's shortcut). Both switches happen inside the game's own calls, before a frame is drawn:
	//   102807 +0xCB4  E8 <rel32>  call 113405, PlayerCamera's start of the dialogue camera
	//                              (it sets state 0x11, kDialogue, through SetCameraState 113375)
	//   102808 +0xA5   E8 <rel32>  call 113406, PlayerCamera's end of it (102808 is what
	//                              SetCameraState 113375 calls when leaving the dialogue state)
	// Found with our own tools from SetCameraState's callers (1.2.0). bThirdPersonSwitch [Advanced].
	using DialogueCameraStart_t = void (*)(RE::PlayerCamera*, void*);
	using DialogueCameraEnd_t = void (*)(RE::PlayerCamera*, bool);
	DialogueCameraStart_t g_dialogueCameraStart = nullptr;
	DialogueCameraEnd_t   g_dialogueCameraEnd = nullptr;
	bool                  g_switchInstalled = false;  // both calls ours

	void DialogueCameraStart(RE::PlayerCamera* a_camera, void* a_arg)
	{
		const auto& s = Settings::Get();
		// Not cleared here: a start while a switched conversation's camera is still on (picked up
		// again after a menu) keeps it owed its switch back; only the end clears it.
		if (g_switchInstalled && s.enabled && s.thirdPersonSwitch && a_camera && a_camera->IsInFirstPerson()) {
			if (g_viewLocked.load(std::memory_order_relaxed)) {
				REX::INFO("Third-person switch: the game has switched off changing view; this conversation keeps first person (the body rebuild instead)");
			} else {
				a_camera->ForceThirdPerson();
				const bool switched = !a_camera->IsInFirstPerson();
				if (switched) {
					g_switchedForConversation.store(true, std::memory_order_release);
				}
				REX::INFO("Third-person switch: conversation from first person; {}", switched ? "switched to third person for it" :
				                                                                               "the game didn't switch (the body rebuild instead)");
			}
		}
		g_dialogueCameraStart(a_camera, a_arg);
	}

	void DialogueCameraEnd(RE::PlayerCamera* a_camera, bool a_flag)
	{
		g_dialogueCameraEnd(a_camera, a_flag);
		if (g_switchedForConversation.exchange(false, std::memory_order_acq_rel) && a_camera) {
			const bool wasFirst = a_camera->IsInFirstPerson();
			if (!wasFirst) {
				a_camera->ForceFirstPerson();
			}
			REX::INFO("Third-person switch: conversation over; {}", wasFirst ? "already back in first person" :
			                                                       a_camera->IsInFirstPerson() ? "back to first person" : "the game didn't switch back to first person");
		}
	}

	bool PatchCall(std::uint64_t a_function, std::uintptr_t a_offset, std::uint64_t a_target, const char* a_what, std::uintptr_t a_ours, std::uintptr_t& a_original)
	{
		const auto at = REL::ID(a_function).address() + a_offset;
		const auto target = REL::ID(a_target).address();
		std::array<std::uint8_t, 5> found{};
		std::int32_t                rel = 0;
		if (!SafeCopy(found.data(), reinterpret_cast<const void*>(at), found.size()) || found[0] != 0xE8) {
			REX::WARN("Third-person switch: {} isn't as expected; switch off", a_what);
			return false;
		}
		std::memcpy(&rel, &found[1], sizeof(rel));
		if (at + 5 + static_cast<std::intptr_t>(rel) != target) {
			REX::WARN("Third-person switch: {} calls something else (another mod?); switch off", a_what);
			return false;
		}
		a_original = target;
		REL::GetTrampoline().write_call<5>(at, a_ours);
		return true;
	}

	void PatchThirdPersonSwitch()
	{
		// Installed whatever the setting, so the settings page can turn it on and off between
		// conversations (DialogueCameraStart reads it each time). Both or neither: a switch to third person with no switch back would leave you there.
		const auto startAt = REL::ID(102807).address() + 0xCB4;
		const auto endAt = REL::ID(102808).address() + 0xA5;
		std::array<std::uint8_t, 5> a{}, b{};
		if (!SafeCopy(a.data(), reinterpret_cast<const void*>(startAt), 5) || !SafeCopy(b.data(), reinterpret_cast<const void*>(endAt), 5) || a[0] != 0xE8 || b[0] != 0xE8) {
			REX::WARN("Third-person switch: the dialogue camera's start or end isn't as expected; switch off");
			return;
		}
		std::uintptr_t start = 0, end = 0;
		if (!PatchCall(102807, 0xCB4, 113405, "the dialogue camera's start", reinterpret_cast<std::uintptr_t>(&DialogueCameraStart), start)) {
			return;
		}
		if (!PatchCall(102808, 0xA5, 113406, "the dialogue camera's end", reinterpret_cast<std::uintptr_t>(&DialogueCameraEnd), end)) {
			// The start is already ours: it passes through untouched (g_switchInstalled stays off).
			g_dialogueCameraStart = reinterpret_cast<DialogueCameraStart_t>(start);
			return;
		}
		g_dialogueCameraStart = reinterpret_cast<DialogueCameraStart_t>(start);
		g_dialogueCameraEnd = reinterpret_cast<DialogueCameraEnd_t>(end);
		g_switchInstalled = true;
		REX::INFO("Third-person switch: installed, {} (the dialogue camera's start +{:X}, end +{:X})",
			Settings::Get().thirdPersonSwitch ? "on: conversations from first person run in third person" : "off for now (bThirdPersonSwitch=0): your body is rebuilt",
			startAt - REX::FModule::GetExecutingModule().GetBaseAddress(), endAt - REX::FModule::GetExecutingModule().GetBaseAddress());
	}

	void PatchListenFromYou()
	{
		if (!Settings::Get().listenFromYou) {
			REX::INFO("Listener: the game's, at the camera (bListenFromYou=0)");
			return;
		}
		constexpr std::uint64_t  kListenerUpdate = 82754;
		constexpr std::uint64_t  kPlaceListener = 82753;
		constexpr std::uintptr_t kCall = 0x178;
		const auto               at = REL::ID(kListenerUpdate).address() + kCall;
		const auto               place = REL::ID(kPlaceListener).address();
		std::array<std::uint8_t, 5> found{};
		std::int32_t                rel = 0;
		if (!SafeCopy(found.data(), reinterpret_cast<const void*>(at), found.size()) || found[0] != 0xE8) {
			REX::WARN("Listener: the audio listener's update isn't as expected; you hear from the camera");
			return;
		}
		std::memcpy(&rel, &found[1], sizeof(rel));
		if (at + 5 + static_cast<std::intptr_t>(rel) != place) {
			REX::WARN("Listener: the audio listener's update calls something else (another mod?); you hear from the camera");
			return;
		}
		g_placeListener = reinterpret_cast<PlaceListener_t>(place);
		REL::GetTrampoline().write_call<5>(at, reinterpret_cast<std::uintptr_t>(&PlaceListenerAtYou));
		REX::INFO("Listener: you hear from your character's head while this mod films a conversation (the listener's update at +{:X})",
			at - REX::FModule::GetExecutingModule().GetBaseAddress());
	}

	// On while this mod films the conversation you're in; your head's position, refreshed from the
	// main thread each frame. No head (your body not built yet): the camera's, as the game has it.
	void ListenFromYou(bool a_on)
	{
		if (!g_placeListener) {
			return;
		}
		if (a_on) {
			const auto head = Camera::HeadPosition(RE::PlayerCharacter::GetSingleton());
			if (head) {
				g_listenX.store(head->x, std::memory_order_relaxed);
				g_listenY.store(head->y, std::memory_order_relaxed);
				g_listenZ.store(head->z, std::memory_order_relaxed);
			}
			a_on = head.has_value();
			// Facing the person talking (the conversation's speaker), level.
			bool facing = false;
			if (auto* speaker = head ? Speaker() : nullptr) {
				if (const auto them = Camera::HeadPosition(speaker)) {
					float       fx = them->x - head->x, fy = them->y - head->y, fz = them->z - head->z;
					const float len = std::sqrt(fx * fx + fy * fy + fz * fz);
					if (len > 0.1f) {
						fx /= len, fy /= len, fz /= len;
						// up: the world's, less its part along the front
						float       ux = -fz * fx, uy = -fz * fy, uz = 1.0f - fz * fz;
						const float ulen = std::sqrt(ux * ux + uy * uy + uz * uz);
						if (ulen > 1e-3f) {
							ux /= ulen, uy /= ulen, uz /= ulen;
							const float rows[9]{ fx, fy, fz, ux, uy, uz, fy * uz - fz * uy, fz * ux - fx * uz, fx * uy - fy * ux };
							for (std::size_t i = 0; i < 9; ++i) {
								g_listenRows[i].store(rows[i], std::memory_order_relaxed);
							}
							facing = true;
						}
					}
				}
			}
			g_listenFacing.store(facing, std::memory_order_release);
		}
		if (g_listenFromYou.exchange(a_on, std::memory_order_acq_rel) != a_on && Settings::Get().debugLog) {
			REX::INFO("Listener: {}", a_on ? "at your head (this mod films the conversation)" : "the game's, at the camera");
		}
	}
	}
}

namespace
{
	// The last session's log is kept as CinematicConversationCameraSF.prev.log before the new
	// one starts (0.9.1: a long test's log was lost to the next game start). Before the log
	// is opened, so nothing is logged here; any failure just skips it.
	void KeepPreviousLog() noexcept
	{
		const auto logs = SFSE::log::log_directory();
		if (!logs) {
			return;
		}
		std::error_code ec;
		const auto      log = *logs / L"CinematicConversationCameraSF.log";
		if (std::filesystem::exists(log, ec) && std::filesystem::file_size(log, ec) > 0) {
			std::filesystem::copy_file(log, *logs / L"CinematicConversationCameraSF.prev.log", std::filesystem::copy_options::overwrite_existing, ec);
		}
	}
}

SFSE_PLUGIN_PRELOAD(const SFSE::PreLoadInterface* a_sfse)
{
	KeepPreviousLog();
	SFSE::Init(a_sfse, { .trampoline = true, .trampolineSize = 512 });  // 1.1.2: +144 for the NPCs' eyes (3 patches); 1.1.3: +64 for where you hear from; 1.2.0: +64 for the third-person switch
	return true;
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);
	// 0.9.39: the log was written to disk on every line (CommonLibSF flushes at Info), from
	// whichever thread logged it, into Documents (often a synced folder): the cost meters showed
	// the main thread stalling up to 20-29 ms now and then. Warnings and errors still go to
	// disk at once; the rest every 3 s.
	if (auto logger = spdlog::default_logger()) {
		logger->flush_on(spdlog::level::warn);
	}
	spdlog::flush_every(std::chrono::seconds(3));

	auto& settings = CCC::Settings::Get();
	settings.Load();

	// The in-game settings page, once every plugin is loaded (SFSE Menu Framework is optional).
	if (const auto* messaging = SFSE::GetMessagingInterface()) {
		messaging->RegisterListener([](SFSE::MessagingInterface::Message* a_msg) {
			if (a_msg && a_msg->type == SFSE::MessagingInterface::kPostLoad) {
				CCC::Menu::Register();
			}
		});
	}

	const auto runtime = a_sfse->RuntimeVersion();
	if (runtime != CCC::kSupportedRuntime) {
		REX::CRITICAL("Starfield {} is not supported (this build targets 1.16.244). Camera hooks disabled.", runtime.string());
		CCC::g_hooksSafe = false;
		return true;
	}

	if (!CCC::DialogueCameraUpdateHook::Hook.Enable()) {
		REX::CRITICAL("Could not install the dialogue camera hook. Camera features disabled.");
		return true;
	}
	if (!CCC::FirstPersonUpdateHook::Hook.Enable() || !CCC::ThirdPersonUpdateHook::Hook.Enable()) {
		REX::WARN("Could not install the first/third-person camera hooks; the body cycle will be visible");
	}
	{
		const bool lens = CCC::LensHookMain::Hook.Enable();
		const bool lens2 = CCC::LensHook2::Hook.Enable();
		const bool lens3 = CCC::LensHook3::Hook.Enable();
		if (lens) {
			REX::INFO("Conversation lens hook installed ({} of 2 other callers too)", (lens2 ? 1 : 0) + (lens3 ? 1 : 0));
		} else {
			REX::WARN("Could not install the conversation lens hook; conversations keep the game's 30 degree lens");
		}
	}

	CCC::PatchNpcsLookAtYou();
	CCC::PatchListenFromYou();
	CCC::PatchThirdPersonSwitch();

	CCC::g_mainThreadId = ::GetCurrentThreadId();
	if (const auto* tasks = SFSE::GetTaskInterface()) {
		tasks->AddPermanentTask([]() { CCC::Watchdog(); });
	} else {
		REX::WARN("SFSE task interface unavailable; camera watchdog disabled");
	}

	CCC::g_hooksSafe = true;
	const auto version = SFSE::GetPluginVersion();
	REX::INFO("Cinematic Conversation Camera SF {}.{}.{} loaded (enabled={}, shotMode={}, revealPlayer={})", version.major(),
		version.minor(), version.patch(), settings.enabled, static_cast<int>(settings.shotMode), settings.revealPlayer);
	return true;
}
