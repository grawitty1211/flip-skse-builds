// FLIP Dec 11 - the hand-held HUD. User: a near-empty, immersive HUD. Nothing about you on screen until you look:
// - Hold Tab (longer than HoldSeconds, 0.2 = TK Dodge's sprint-tap time): your left hand raises the Vital Sigil
//   (FLIP - Vitals.esp 0x800, a red light held like the compass - same open-palm pose - with the vanilla Absorb Health
//   hand glow). Around it, pinned to the hand every frame, three glowing rings: health (outer, red), stamina (middle),
//   magicka (inner); each is a full circle at 100% and shrinks along its arc toward 0. Your level sits in a plain round
//   badge in the middle, the durability of what you wear / wield hangs along the right edge (icons + %), resistances along
//   the left, good timed effects over the rings and harmful ones under them, with their time left. Let go: the sigil goes
//   away and whatever you held there comes back. A quick tap is handed to the game as a normal Tab press.
// - The Compass (PlainCompass.esp 0x801) in hand: the time hovers straight above the dial, "Morndas, 17th of Last Seed"
//   curves under it letter by letter, both sized to the compass as it moves; what it has left (FlipTorch) is a thin black
//   ring on the dial. A torch, an enchanted weapon or a staff: the near half of a ring around the grip / hand, full from
//   the left end to the right end, emptying from the right toward the left (no fill behind it, no outline).
// - Replaced, so always hidden: the vanilla health / stamina / magicka meters, enemy health bar and charge meters, STB's
//   equip / level / resistance / game-time widgets, the Durability icon row, SkyUI's Active Effects icons (Biggie Traits'
//   potion bottles) and the Witcher toxicity meter. STB's shout, gold, weight and play-time widgets show only with the sigil.
// - A new timed effect on you: harmful -> a quick red blink at the screen's edges (a Scaleform overlay like the eyelids,
//   so it shows over Improved Camera's view and over the low-health pulse), a short blur pulse and a fizzle; good -> a warm
//   gold glow at the edges and the shrine blessing chime.
// - Low health (under LowAt 35%): the vanilla (unused) heartbeat loop, faster under 15%, louder as you sink; the vanilla
//   LowHealthImod (red, blurred edges) pulses with it; FLIP_CameraLife shakes the view (FLIP_CL_Hurt); all sound is
//   low-passed (FlipAudio) - a mild muffle that deepens toward death, and a deep, brief deafness after a heavy blow while
//   hurt or when you drop under a quarter, fading back over ~4.5 s.
// Dec 11b (user, first test): fixed small size on screen (was near full screen in combat), magic-looking rings with motes,
// a spark stream from the hand, gold + carry weight under the level, bars as 3D bands on the compass rim / torch grip, no
// flicker from widgets re-showing, blinks only for effects the game lists.
// Dec 11e (user): every word on the sigil white (the three bars keep their colours); the rings ~22% smaller with a thicker
// core; the durability icons replaced by a standing figure split by armor slot - each part bare, armored or clothing as you
// wear it, outlined, filled with the durability HUD's colours and draining from the bottom; shield / weapon by the hands.
// Dec 11f (user): no figure after all - the durability HUD's own icons in a row right of the rings (fill + colour live,
// no numbers or letters); the resistances as the resistances widget's own icons next to the rings, numbers left of them.
// Dec 12 (user crash log: holding Tab while the eyes opened after a load -> GetGoldAmount in Slow walked the inventory on
// the HUD's UI job thread while the main thread was adding / equipping the sigil): everything that walks the inventory or
// the active-effect list now runs on the main thread (an SKSE task every 0.25 s) into a snapshot the HUD only reads.
// Dec 12b (user photos: rings and bands smaller / off the compass, swimming while walking, flicker on camera moves; torch
// band should sit on the dark plate at the top of the handle; a magic effect from the hand): projection from the camera
// (Improved Camera moves camera and arms together, the HUD may read either side of that), the compass's real case radius,
// the torch plate from the model, the absorb-health hand art on the left hand while the sigil is up.
// Native.ini [StatsHud]: Enabled (1), EnemyHealth (0), TabKey (15, 0 = no hold), HoldSeconds (0.2), ClockSize (1.0),
// RingScreen (0.09 = outer ring radius / screen height), DialRing (1.2: the compass band's outer edge x the compass's size;
// inner edge 1.05), TorchRing (6 world units), TorchDrop (0 units below the fire's base), FovFix (1); [LowHealth] Enabled (1), LowAt (0.35), Muffle (1).
#include "SimpleIni.h"
#include "Settings.h"  // EDS: FoundEquipData, break zone, colours
#include "ItemData/ItemStack.h"  // EDS: the item's SkyUI icon label
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <fstream>
#include <mutex>
#include <cctype>
#include <initializer_list>
#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>
#include <numbers>
#include <string>
#include <map>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

float FlipTorchFuel();                                                    // FlipTorch.cpp: what's left of the held torch / compass, -1 none
std::vector<std::pair<std::string, double>> FlipDurabilityIcons();       // DurabilityMenu.cpp: icon label + health (0-100+) per worn piece
void FlipAudioMuffle(float a_cutoffHz, float a_gain);
void FlipAudioRing(float a_level);  // FlipAudio.cpp (Dec 13: ear ringing)
std::vector<std::tuple<std::string, float, float, float>> FlipDiseaseBuild();  // FlipNative.cpp (Dec 13): disease build-ups - name, points, threshold, fade a game hour

// Dec 15: FlipNative's weapon lock lets the hotkeys through while this is set (our arm player is swapping a hand item)
namespace FlipArmShared {
	std::atomic<bool> g_busy{ false };
}
namespace FlipStatsHud {
	namespace {
		using GV = RE::GFxValue;
		constexpr double kPi = std::numbers::pi;

		RE::TESForm* g_compass = nullptr;
		RE::TESBoundObject* g_sigil = nullptr;
		RE::TESGlobal* g_away = nullptr;  // Dec 12r: FLIP - Vitals.esp 0x802 FLIP_SigilAway - 1 = OAR plays the healing put-away
		void Away(bool a_on) {
			if (g_away) g_away->value = a_on ? 1.0f : 0.0f;
		}
		bool g_enemy = false, g_fovFix = true, g_low = true, g_draw2D = false;
		float g_hold = 0.2f, g_size = 1.0f, g_ringScreen = 0.09f, g_dial = 1.2f, g_torchRing = 6.0f, g_torchDrop = 0.0f, g_plateY = 25.0f, g_plateR = 4.45f, g_lowAt = 0.35f;
		std::uint32_t g_key = 15;

		double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		RE::TESForm* RingItem() { return g_sigil ? static_cast<RE::TESForm*>(g_sigil) : g_compass; }

		float Pct(RE::ActorValue a_av) {
			auto* pc = PC();
			if (!pc) return 0.0f;
			auto* o = pc->AsActorValueOwner();
			const float mx = o->GetPermanentActorValue(a_av) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, a_av);
			return mx > 0.0f ? std::clamp(o->GetActorValue(a_av) / mx, 0.0f, 1.0f) : 0.0f;
		}

		void Call(GV& a_obj, const char* a_fn, std::initializer_list<GV> a_args = {}) {
			std::vector<GV> v(a_args);
			a_obj.Invoke(a_fn, nullptr, v.empty() ? nullptr : v.data(), v.size());
		}
		void Set(RE::GFxMovieView* mv, const std::string& a_path, const GV& a_v) { mv->SetVariable(a_path.c_str(), a_v); }
		bool Get(RE::GFxMovieView* mv, const std::string& a_path, GV& a_out) { return mv->GetVariable(&a_out, a_path.c_str()) && a_out.IsDisplayObject(); }

		bool Clip(RE::GFxMovieView* mv, const std::string& a_parent, const std::string& a_name, int a_depth) {
			GV p;
			if (!Get(mv, a_parent, p)) return false;
			Call(p, "createEmptyMovieClip", { GV(a_name.c_str()), GV(static_cast<double>(a_depth)) });
			GV c;
			return Get(mv, a_parent + "." + a_name, c);
		}

		// ---- the 3D -> screen mapping, every frame -----------------------------------------------------------------
		struct Proj {
			RE::GFxMovieView* mv = nullptr;
			RE::GRectF rect{};
			float k = 1.0f;
			bool fp = false;
			float dx = 0.0f, dy = 0.0f;               // first person: the smoothing shift (Fp), added to every point

			float m[4][4]{};                          // world -> screen (first person: the frozen one, see Fp)
			RE::NiRect<float> port{};                 // the viewport, copied with m (Dec 12d: was read live on every call)
			bool hasPort = false;
			RE::NiPoint3 cam{};                       // the camera's spot, matching m
			bool To(const RE::NiPoint3& a_p, float& a_x, float& a_y) const {
				float z = 0.0f;
				if (!hasPort || (m[3][0] * a_p.x + m[3][1] * a_p.y + m[3][2] * a_p.z + m[3][3]) < 1e-5f) return false;
				if (!RE::NiCamera::WorldPtToScreenPt3(m, port, a_p, a_x, a_y, z, 1e-5f)) return false;
				a_x = 0.5f + (a_x - 0.5f) * k;
				a_y = 0.5f + (a_y - 0.5f) * k;
				a_x = rect.left + (rect.right - rect.left) * a_x;
				a_y = rect.top + (rect.bottom - rect.top) * (1.0f - a_y);
				a_x += dx;
				a_y += dy;
				return true;
			}
			// how many movie units a world distance r spans at c (the largest of the three axes)
			float Px(const RE::NiPoint3& a_c, float a_r, float a_x, float a_y) const {
				float best = 0.0f;
				for (const auto& d : { RE::NiPoint3(a_r, 0, 0), RE::NiPoint3(0, a_r, 0), RE::NiPoint3(0, 0, a_r) }) {
					float ex, ey;
					if (To(a_c + d, ex, ey)) best = std::max(best, std::hypot(ex - a_x, ey - a_y));
				}
				return best;
			}
		};

		// Dec 12c (user: perfect in third person; in Improved Camera's first person it swims, flickers when turning while
		// moving and sits off the hand): Improved Camera moves the first-person arms (TranslateFirstPersonModel, after the
		// arms' update - so they lag a frame) and the camera at other moments than this HUD reads them. The arms sit still in
		// front of the camera, so here first person works in a frozen copy of the world: the camera matrix, the camera spot
		// and the first-person root's world are taken together only on frames where the camera has held still (then any
		// read order gives the same), and every node is placed by its local transforms up from that root (XW). The hand's
		// own animation still moves the HUD; walking, turning and Improved Camera's timing no longer do.
		namespace Fp {
			RE::NiAVObject* g_root = nullptr;   // this frame's first-person root (null: third person, plain worlds)
			RE::NiTransform g_w0{};
			float g_m0[4][4]{}, g_mPrev[4][4]{};
			RE::NiPoint3 g_cam0{}, g_camPrev{};
			const void* g_rootSeen = nullptr;
			bool g_have = false;
			int g_still = 0;
			RE::NiRect<float> g_port0{};
			float g_k0 = 1.0f;
			std::uint32_t g_snaps = 0;
			float g_sx = 0.0f, g_sy = 0.0f;   // the smoothed hand spot on screen
			double g_st = 0.0;
			bool g_sm = false;
		}
		// Dec 12d diagnostics (first person, rings up): every 3 s one log line - how often the ring centre jumped on screen,
		// how much the SHIELD node moved against the first-person root, how often the frozen camera was retaken
		namespace Diag {
			double g_t0 = 0.0;
			int g_frames = 0, g_hidden = 0, g_jumps = 0;
			float g_lx = 0, g_ly = 0, g_maxJump = 0, g_maxRel = 0;
			RE::NiPoint3 g_lrel{};
			bool g_have = false;
			std::uint32_t g_snaps0 = 0;
			void Frame(bool a_shown, float a_x, float a_y, const RE::NiPoint3& a_rel, double a_now) {
				if (g_t0 == 0.0) g_t0 = a_now;
				++g_frames;
				if (!a_shown) ++g_hidden;
				if (a_shown && g_have) {
					const float j = std::hypot(a_x - g_lx, a_y - g_ly);
					g_maxJump = std::max(g_maxJump, j);
					if (j > 12.0f) ++g_jumps;
					g_maxRel = std::max(g_maxRel, a_rel.GetDistance(g_lrel));
				}
				if (a_shown) { g_lx = a_x; g_ly = a_y; g_lrel = a_rel; g_have = true; }
				if (a_now - g_t0 < 3.0) return;
				static int lines = 0;
				if (++lines > 300) return;
				logger::info("FlipStatsHud fp: {} frames, {} hidden, {} jumps over 12 px (largest {:.1f} px), SHIELD moved up to {:.2f} vs the root, camera retaken {} times",
					g_frames, g_hidden, g_jumps, g_maxJump, g_maxRel, Fp::g_snaps - g_snaps0);
				g_t0 = a_now; g_frames = g_hidden = g_jumps = 0; g_maxJump = g_maxRel = 0.0f; g_snaps0 = Fp::g_snaps;
			}
		}
		bool RootRel(const RE::NiAVObject* a_o, RE::NiTransform& a_rel) {  // the node against the first-person root (locals)
			a_rel = a_o->local;
			const RE::NiAVObject* p = a_o->parent;
			for (int d = 0; p && p != Fp::g_root; ++d) {
				if (d > 64) return false;
				a_rel = p->local * a_rel;
				p = p->parent;
			}
			return p != nullptr;
		}
		RE::NiTransform XW(const RE::NiAVObject* a_o) {  // the node's world: real (third person) or in the frozen copy
			if (!Fp::g_root || !a_o) return a_o ? a_o->world : RE::NiTransform{};
			RE::NiTransform rel;
			return RootRel(a_o, rel) ? Fp::g_w0 * rel : a_o->world;
		}

		Proj MakeProj(RE::GFxMovieView* mv) {
			Proj p;
			p.mv = mv;
			p.rect = mv->GetVisibleFrameRect();
			Fp::g_root = nullptr;
			auto* cam = RE::PlayerCamera::GetSingleton();
			if (!cam) return p;
			static auto* gm = reinterpret_cast<float(*)[4]>(RELOCATION_ID(519579, 406126).address());
			static auto* gport = reinterpret_cast<RE::NiRect<float>*>(RELOCATION_ID(519618, 406160).address());
			for (int i = 0; i < 4; ++i) {  // the main thread may be writing them: take a copy two reads agree on
				std::memcpy(p.m, gm, sizeof p.m);
				std::memcpy(&p.port, gport, sizeof p.port);
				if (std::memcmp(p.m, gm, sizeof p.m) == 0 && std::memcmp(&p.port, gport, sizeof p.port) == 0) break;
			}
			p.hasPort = true;
			if (cam->cameraRoot) p.cam = cam->cameraRoot->world.translate;
			p.fp = cam->IsInFirstPerson();
			if (const auto& rt = cam->GetRuntimeData2(); p.fp && g_fovFix && rt.firstPersonFOV > 1.0f && rt.worldFOV > 1.0f) {
				constexpr float half = std::numbers::pi_v<float> / 360.0f;  // first-person arms are drawn with their own field of view
				p.k = std::tan(rt.worldFOV * half) / std::tan(rt.firstPersonFOV * half);
			}
			auto* pc = PC();
			auto* root = p.fp && pc ? pc->Get3D(true) : nullptr;
			if (!root) {
				Fp::g_still = 0;
				return p;
			}
			float dm = 0.0f;  // how far the matrix's turn part moved since the last frame
			for (int r = 0; r < 4; ++r)
				for (int c = 0; c < 3; ++c) dm = std::max(dm, std::abs(p.m[r][c] - Fp::g_mPrev[r][c]));
			const bool still = dm < 0.004f && p.cam.GetDistance(Fp::g_camPrev) < 0.4f;
			std::memcpy(Fp::g_mPrev, p.m, sizeof p.m);
			Fp::g_camPrev = p.cam;
			Fp::g_still = still ? Fp::g_still + 1 : 0;
			if (!Fp::g_have || Fp::g_rootSeen != root || Fp::g_still >= 3) {
				std::memcpy(Fp::g_m0, p.m, sizeof p.m);
				Fp::g_cam0 = p.cam;
				Fp::g_w0 = root->world;
				Fp::g_port0 = p.port;
				Fp::g_k0 = p.k;
				Fp::g_have = true;
				Fp::g_rootSeen = root;
				++Fp::g_snaps;
			}
			std::memcpy(p.m, Fp::g_m0, sizeof p.m);
			p.cam = Fp::g_cam0;
			p.port = Fp::g_port0;
			p.k = Fp::g_k0;
			Fp::g_root = root;
			// a soft follow on top (time constant 70 ms): the hand spot on screen eases instead of jumping, and every point of
			// this frame moves with it, so a stray frame can no longer flicker the rings, bands or clock
			if (auto* sh = root->GetObjectByName(RE::BSFixedString("SHIELD"))) {
				RE::NiTransform rel;
				if (RootRel(sh, rel)) {
					const auto sw = Fp::g_w0 * rel;
					const auto& R = sw.rotate.entry;
					const RE::NiPoint3 o(-0.48f, 0.72f, 4.01f);
					const RE::NiPoint3 c = sw.translate + RE::NiPoint3(R[0][0] * o.x + R[0][1] * o.y + R[0][2] * o.z, R[1][0] * o.x + R[1][1] * o.y + R[1][2] * o.z,
						R[2][0] * o.x + R[2][1] * o.y + R[2][2] * o.z) * sw.scale;
					float x = 0.0f, y = 0.0f;
					const bool ok = p.To(c, x, y);
					const double now = Now();
					Diag::Frame(ok, x, y, rel.translate, now);
					if (ok) {
						const float dt = static_cast<float>(std::clamp(now - Fp::g_st, 0.0, 0.1));
						const bool jump = std::hypot(x - Fp::g_sx, y - Fp::g_sy) > 0.25f * (p.rect.bottom - p.rect.top);
						if (!Fp::g_sm || now - Fp::g_st > 0.3 || jump) {
							Fp::g_sx = x;
							Fp::g_sy = y;
						} else {
							const float a = 1.0f - std::exp(-dt / 0.07f);
							Fp::g_sx += (x - Fp::g_sx) * a;
							Fp::g_sy += (y - Fp::g_sy) * a;
						}
						Fp::g_sm = true;
						Fp::g_st = now;
						p.dx = Fp::g_sx - x;
						p.dy = Fp::g_sy - y;
					}
				}
			}
			return p;
		}

		RE::NiAVObject* Node(bool a_fp, const char* a_name) {
			auto* pc = PC();
			auto* root = pc ? pc->Get3D(a_fp) : nullptr;
			return root ? root->GetObjectByName(RE::BSFixedString(a_name)) : nullptr;
		}

		// the held light's own model: the node hung on the left hand's SHIELD attach node
		RE::NiAVObject* Held3D(bool a_fp) {
			auto* sh = Node(a_fp, "SHIELD");
			auto* n = sh ? sh->AsNode() : nullptr;
			if (!n) return nullptr;
			for (auto& c : n->GetChildren())
				if (c && c->worldBound.radius > 0.0f) return c.get();
			return nullptr;
		}

		// ---- text: a small clip with a dark copy ("s") under the real text ("f") ------------------------------------
		std::string Font(const std::string& a_text, int a_size, const char* a_color, const char* a_align) {
			return std::format("<p align='{}'><font face='$EverywhereMediumFont' size='{}' color='{}'>{}</font></p>", a_align, a_size, a_color, a_text);
		}

		void Holder(RE::GFxMovieView* mv, const std::string& a_parent, const std::string& a_name, int a_depth, double x, double y, double w, double h) {
			if (!Clip(mv, a_parent, a_name, a_depth)) return;
			const std::string path = a_parent + "." + a_name;
			GV c;
			Get(mv, path, c);
			for (int i = 0; i < 2; ++i) {
				const char* n = i ? "f" : "s";
				const double o = i ? 0.0 : 1.5;
				Call(c, "createTextField", { GV(n), GV(static_cast<double>(i + 1)), GV(x + o), GV(y + o), GV(w), GV(h) });
				const std::string f = path + "." + n;
				Set(mv, f + ".embedFonts", GV(true));
				Set(mv, f + ".html", GV(true));
				Set(mv, f + ".selectable", GV(false));
			}
			Set(mv, path + ".s._alpha", GV(70.0));
		}

		void Text(RE::GFxMovieView* mv, const std::string& a_path, const std::string& a_text, int a_size, const char* a_color = "#EBE3D0",
			const char* a_align = "center") {
			Set(mv, a_path + ".s.htmlText", GV(Font(a_text, a_size, "#000000", a_align).c_str()));
			Set(mv, a_path + ".f.htmlText", GV(Font(a_text, a_size, a_color, a_align).c_str()));
		}

		// ---- vanilla meters and the other HUD mods' menus ------------------------------------------------------------
		// Dec 11b (user: a lot of flicker): SkyUI widgets re-show themselves (HUD mode changes) between scans, so the ones we
		// hide are found every 2 s and kept hidden EVERY frame; STB menus are only touched when they differ.
		double g_scan = 0.0;
		std::vector<std::string> g_hideWidgets;

		// Dec 12q (user: "revert all the damn changes ... for UI removal ... so that all my bars come back exactly how they
		// were ... holding down tab ... we can see all the UI as normal ... it should have an ease in and ease out ... it
		// shouldn't be possible to see this anywhere else"): the vanilla meters and compass bar, the STB widgets (gold,
		// weight, level, resistances, time and date, play time, shout, equipped items, durability) and every SkyUI widget but
		// ours fade in over 0.25 s while the sigil is up and out over 0.35 s after. Crosshair, prompts, notifications and
		// subtitles stay as they are; the hand charge meters are the capsules (Capsule below).
		double g_fade = 0.0, g_fadeT = 0.0;
		std::vector<std::string> g_widgets;  // SkyUI widget paths, all but ours, rescanned every 2 s
		void Hide(RE::GFxMovieView* mv, bool a_rings, double a_now) {
			const double dt = std::clamp(a_now - g_fadeT, 0.0, 0.1);
			g_fadeT = a_now;
			g_fade = std::clamp(g_fade + (a_rings ? dt / 0.25 : -dt / 0.35), 0.0, 1.0);
			const double a = 100.0 * g_fade * g_fade * (3.0 - 2.0 * g_fade);
			const bool vis = a > 0.5;
			const std::string base = "_root.HUDMovieBaseInstance.";
			// Dec 12r: health / magicka / stamina are TrueHUD's player bars again (as before Dec 11; TrueHUD hides the
			// vanilla meters itself and its menu draws under the eyelids) - those fade, the vanilla meters are left alone
			Set(mv, base + "CompassShoutMeterHolder._visible", GV(vis));
			Set(mv, base + "CompassShoutMeterHolder._alpha", GV(a));
			// Dec 13 (user: "if we are using this HUD, why do we need the TrueHUD bars and the durability bars... disable
			// them again"): the hand HUD shows health / stamina / magicka and the gear, so TrueHUD's player bars and the
			// durability menu stay hidden, Tab or not
			if (auto th = RE::UI::GetSingleton()->GetMenu("TrueHUD"); th && th->uiMovie)
				th->uiMovie->SetVariable("_root.TrueHUD.playerWidget._visible", GV(false));
			for (const char* n : { "LeftChargeMeterAnim", "RightChargeMeterAnim", "ChargeMeterBaseAlt", "ChargeMeterBase" })
				Set(mv, base + n + "._visible", GV(false));
			if (!g_enemy) Set(mv, base + "EnemyHealth_mc._visible", GV(false));
			Set(mv, "_root.shoutWidget._visible", GV(vis));  // STB's shout meter lives inside the HUD
			Set(mv, "_root.shoutWidget._alpha", GV(a));
			auto* ui = RE::UI::GetSingleton();
			if (auto m = ui->GetMenu("DurabilityMenu"); m && m->uiMovie && m->uiMovie->GetVisible()) m->uiMovie->SetVisible(false);
			// Dec 13 (user: with Tab held, the bottom row - resistances, game time, level, weight, gold - is back; remove it):
			// the hand HUD's card shows all of that, so STB's widgets stay hidden, Tab or not; only its shout meter fades in
			for (const char* w : { "shoutWidget", "playtimeWidget", "goldWidget", "weightWidget", "equipWidget_STB", "lvlWidget", "resistWidget", "gametimeWidget" }) {
				auto m = ui->GetMenu(w);
				if (!m || !m->uiMovie) continue;
				const bool show = vis && std::string_view(w) == "shoutWidget";
				if (m->uiMovie->GetVisible() != show) m->uiMovie->SetVisible(show);
				if (show) m->uiMovie->SetVariable("_root._alpha", GV(a));
			}
			for (const auto& p : g_widgets) {
				Set(mv, p + "._visible", GV(vis));
				Set(mv, p + "._alpha", GV(a));
			}
			if (a_now < g_scan) return;
			g_scan = a_now + 2.0;
			g_widgets.clear();
			static bool logged = false;
			std::string all;
			for (int i = 0; i < 128; ++i) {
				const std::string p = std::format("_root.WidgetContainer.{}", i);
				GV w, url;
				if (!Get(mv, p, w)) continue;
				if (!mv->GetVariable(&url, (p + ".widget._url").c_str()) || !url.IsString()) continue;
				std::string u = url.GetString();
				std::ranges::transform(u, u.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
				if (!logged) all += " " + u.substr(u.find_last_of("/\\") == std::string::npos ? 0 : u.find_last_of("/\\") + 1);
				if (u.find("flip") == std::string::npos) g_widgets.push_back(p);  // our own (eyelids) stay as they are
			}
			if (!logged && !all.empty()) {
				logged = true;
				logger::info("FlipStatsHud: SkyUI widgets in the HUD:{}", all);
			}
		}

		// ---- the clock on the compass ------------------------------------------------------------------------------
		constexpr double kR = 100.0;  // a compass / the outer ring in the overlays' own units
		constexpr int kChars = 40, kTimeSize = 26, kDateSize = 15;
		std::string g_time, g_date;

		bool MakeClock(RE::GFxMovieView* mv) {
			if (!Clip(mv, "_root", "FLIP_Clock", 31002)) return false;
			Holder(mv, "_root.FLIP_Clock", "t", 1, -200.0, -40.0, 400.0, 40.0);  // bottom edge on its clip's origin
			Set(mv, "_root.FLIP_Clock.t._y", GV(-(kR * 1.3)));  // Dec 11c: clear of the white band (to 1.2)
			for (int i = 0; i < kChars; ++i) Holder(mv, "_root.FLIP_Clock", std::format("d{}", i), 10 + i, -20.0, 0.0, 40.0, 30.0);
			g_time.clear();
			g_date.clear();
			return true;
		}

		// the date letter by letter along the bottom of the dial: tops toward the centre, read left to right
		void LayDate(RE::GFxMovieView* mv) {
			const int n = std::min(static_cast<int>(g_date.size()), kChars);
			std::vector<double> w(n);
			double total = 0.0;
			for (int i = 0; i < kChars; ++i) {
				const std::string p = std::format("_root.FLIP_Clock.d{}", i);
				Set(mv, p + "._visible", GV(i < n));
				if (i >= n) continue;
				const char ch = g_date[i];
				GV tw;
				if (ch == ' ') {
					Text(mv, p, "", kDateSize);
					w[i] = kDateSize * 0.3;
				} else {
					Text(mv, p, std::string(1, ch), kDateSize);
					w[i] = mv->GetVariable(&tw, (p + ".f.textWidth").c_str()) && tw.IsNumber() ? tw.GetNumber() : kDateSize * 0.55;
				}
				total += w[i] + (i ? 1.0 : 0.0);
			}
			const double R = kR * 1.3;  // Dec 11c: outside the white band
			double at = -total / 2.0;
			for (int i = 0; i < n; ++i) {
				const double a = (at + w[i] / 2.0) / R;  // 0 = straight down, negative = left
				at += w[i] + 1.0;
				const std::string p = std::format("_root.FLIP_Clock.d{}", i);
				Set(mv, p + "._x", GV(R * std::sin(a)));
				Set(mv, p + "._y", GV(R * std::cos(a)));
				Set(mv, p + "._rotation", GV(-a * 180.0 / kPi));
			}
		}

		// the compass case's radius in its dial's own units (Plain Compass Compass.nif: Compass_Base_Cylinder through PC_Body
		// reaches 2.84 from the needle; the dial node's world scale carries its 1.45) - Dec 12b, its bound was not reliable
		constexpr float kCompassCase = 2.84f;
		float CaseRadius(const RE::NiAVObject* a_needle) {
			const auto* dial = a_needle->parent ? static_cast<const RE::NiAVObject*>(a_needle->parent) : a_needle;
			return kCompassCase * XW(dial).scale;
		}

		// the dial: its centre (the needle's pivot) and the compass model around it
		bool Dial(bool a_fp, RE::NiAVObject*& a_needle, RE::NiAVObject*& a_body) {
			a_needle = Node(a_fp, "PC_Needle");
			if (!a_needle) return false;
			a_body = Held3D(a_fp);
			if (!a_body) a_body = a_needle->parent ? static_cast<RE::NiAVObject*>(a_needle->parent) : a_needle;
			return true;
		}

		void Clock(const Proj& pj, bool a_held) {
			auto* mv = pj.mv;
			GV c;
			const bool have = Get(mv, "_root.FLIP_Clock", c);
			float x = 0, y = 0, px = 0;
			bool show = false;
			RE::NiAVObject *needle = nullptr, *body = nullptr;
			if (a_held && Dial(pj.fp, needle, body)) {
				const auto ctr = XW(needle).translate;
				show = pj.To(ctr, x, y);
				if (show) px = pj.Px(ctr, CaseRadius(needle) * g_size, x, y);
				show = show && px > 1.0f;
			}
			if (!have && (!show || !MakeClock(mv))) return;
			Set(mv, "_root.FLIP_Clock._visible", GV(show));
			if (!show) return;
			auto* cal = RE::Calendar::GetSingleton();
			if (!cal) return;
			const float hr = cal->GetHour();
			const int h = static_cast<int>(hr), mi = std::clamp(static_cast<int>((hr - h) * 60.0f), 0, 59);
			const auto time = std::format("{}:{:02} {}", h % 12 == 0 ? 12 : h % 12, mi, h < 12 ? "AM" : "PM");
			if (time != g_time) {
				g_time = time;
				Text(mv, "_root.FLIP_Clock.t", time, kTimeSize);
			}
			const auto date = std::format("{}, {}{} of {}", cal->GetDayName(), static_cast<int>(cal->GetDay()), cal->GetOrdinalSuffix(), cal->GetMonthName());
			if (date != g_date) {
				g_date = date;
				LayDate(mv);
			}
			const double s = std::clamp(px / kR * 100.0, 10.0, 600.0);
			Set(mv, "_root.FLIP_Clock._x", GV(static_cast<double>(x)));
			Set(mv, "_root.FLIP_Clock._y", GV(static_cast<double>(y)));
			Set(mv, "_root.FLIP_Clock._xscale", GV(s));
			Set(mv, "_root.FLIP_Clock._yscale", GV(s));
		}

		// ---- bars on the things themselves: flat bands in 3D, projected (pure white, no outline) ---------------------
		// Dec 11c (user, from the picture): all pure white; the compass band just outside the compass (1.05 -> DialRing 1.2 x
		// its size); the torch band up at the base of the fire (the model's TorchFire node, TorchDrop below it).
		// Dec 11b (user: a 3D plane, not a flat circle; the torch arc bigger, a short segment toward us at the lower grip):
		// compass: a band on the dial's rim (DialRing x the compass's size), from its top round, emptying back; torch: the
		// near 150 degrees of a band square to the shaft, TorchDrop below the grip, TorchRing wide; an enchanted weapon or a
		// staff: the same flat around the hand. Arcs are full from their left end to the right and empty from the right.
		using V3 = RE::NiPoint3;
		V3 Col(const RE::NiAVObject* a_o, int a_c) {
			const auto R = XW(a_o).rotate;
			return V3(R.entry[0][a_c], R.entry[1][a_c], R.entry[2][a_c]);
		}

		constexpr double kBand = static_cast<double>(0xFFFFFF);
		void Band(GV& c, const Proj& pj, const V3& a_c, const V3& a_u, const V3& a_v, float a_r, float a_w, double a_a0, double a_a1, double a_alpha) {
			const int n = std::max(3, static_cast<int>(std::abs(a_a1 - a_a0) / (kPi / 36.0)));
			std::vector<std::pair<float, float>> pts;
			pts.reserve(2 * n + 2);
			for (int k = 0; k <= 2 * n + 1; ++k) {
				const bool outer = k <= n;
				const int i = outer ? k : 2 * n + 1 - k;
				const double a = a_a0 + (a_a1 - a_a0) * i / n;
				const float r = outer ? a_r : a_r - a_w;
				float x, y;
				if (!pj.To(a_c + a_u * (r * static_cast<float>(std::cos(a))) + a_v * (r * static_cast<float>(std::sin(a))), x, y)) return;
				pts.emplace_back(x, y);
			}
			Call(c, "lineStyle");  // no outline
			Call(c, "beginFill", { GV(kBand), GV(a_alpha) });
			Call(c, "moveTo", { GV(static_cast<double>(pts[0].first)), GV(static_cast<double>(pts[0].second)) });
			for (std::size_t i = 1; i < pts.size(); ++i) Call(c, "lineTo", { GV(static_cast<double>(pts[i].first)), GV(static_cast<double>(pts[i].second)) });
			Call(c, "endFill");
		}

		void FrontBand(GV& c, const Proj& pj, const V3& a_c, const V3& a_u, const V3& a_v, float a_r, float a_frac, float a_width = 0.24f) {
			if (a_frac <= 0.0f) return;
			const V3 d = pj.cam - a_c;
			const double mid = std::atan2(d.Dot(a_v), d.Dot(a_u));  // the side facing us
			constexpr double half = 75.0 * kPi / 180.0;
			double a0 = mid - half, a1 = mid + half;
			auto at = [&](double a) { return a_c + a_u * (a_r * static_cast<float>(std::cos(a))) + a_v * (a_r * static_cast<float>(std::sin(a))); };
			float x0, y0, x1, y1;
			if (pj.To(at(a0), x0, y0) && pj.To(at(a1), x1, y1) && x1 < x0) std::swap(a0, a1);  // start on the left
			Band(c, pj, a_c, a_u, a_v, a_r, a_r * a_width, a0, a0 + (a1 - a0) * a_frac, 90.0);
		}

		void Charge(GV& c, const Proj& pj, bool a_left) {
			auto* pc = PC();
			auto* w = pc->GetEquippedObject(a_left);
			if (!w || !w->IsWeapon()) return;
			const auto av = a_left ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge;
			auto* o = pc->AsActorValueOwner();
			const float mx = o->GetPermanentActorValue(av) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, av);
			if (mx <= 0.0f) return;  // not enchanted
			auto* hand = Node(pj.fp, a_left ? "NPC L Hand [LHnd]" : "NPC R Hand [RHnd]");
			if (hand) FrontBand(c, pj, XW(hand).translate, V3(1, 0, 0), V3(0, 1, 0), g_torchRing * 0.8f, std::clamp(o->GetActorValue(av) / mx, 0.0f, 1.0f));
		}

		void Fuel(const Proj& pj, RE::TESForm* a_left) {
			auto* mv = pj.mv;
			GV c;
			if (!Get(mv, "_root.FLIP_Fuel", c)) {
				if (!Clip(mv, "_root", "FLIP_Fuel", 31003) || !Get(mv, "_root.FLIP_Fuel", c)) return;
			}
			Call(c, "clear");
			if (g_draw2D) {  // Dec 12m: a weapon's charge is a 3D ring round the fist now (H3)
				Charge(c, pj, false);
				Charge(c, pj, true);
			}
			const float f = FlipTorchFuel();
			if (f <= 0.0f || !a_left || !a_left->Is(RE::FormType::Light) || a_left == g_sigil) return;
			RE::NiAVObject *needle = nullptr, *body = nullptr;
			if (!g_draw2D) return;  // Dec 12g: the compass and torch rings are 3D (Compass.nif R_F, Torch.nif R_T)
			if (a_left == g_compass && Dial(pj.fp, needle, body)) {
				const auto* dial = needle->parent ? static_cast<RE::NiAVObject*>(needle->parent) : needle;
				const V3 ctr = XW(needle).translate, u = Col(dial, 0), v = Col(dial, 1);
				const float cr = CaseRadius(needle), r = cr * g_dial;
				auto at = [&](double a) { return ctr + u * (r * static_cast<float>(std::cos(a))) + v * (r * static_cast<float>(std::sin(a))); };
				double top = 0.0;  // start at the point highest on screen, run clockwise as you see it
				float best = 1e9f, x0, y0, x1, y1;
				for (int k = 0; k < 16; ++k) {
					float x, y;
					if (pj.To(at(k * kPi / 8.0), x, y) && y < best) {
						best = y;
						top = k * kPi / 8.0;
					}
				}
				const double dir = pj.To(at(top), x0, y0) && pj.To(at(top + 0.3), x1, y1) && x1 < x0 ? -1.0 : 1.0;
				Band(c, pj, ctr, u, v, r, std::max(0.0f, r - cr * 1.05f), top, top + dir * 2.0 * kPi * f, 90.0);
			} else if (auto* t = Held3D(pj.fp)) {
				// Dec 12b (user, photo: "the dark surface right at the end of the handle... that is where it can line up"):
				// the band lies on the torch's dark plate - Embers XD torch.nif: the shaft runs along the model's +Y, the plate
				// is a disc of radius 4.45 at y 25 (centred x 0, z 0.98) - from just outside its rim, the near 150 degrees.
				const auto tw = XW(t);
				const float sc = tw.scale;
				const V3 ctr = tw.translate + (Col(t, 1) * g_plateY + Col(t, 2) * 0.98f) * sc;
				FrontBand(c, pj, ctr, Col(t, 0), Col(t, 2), g_plateR * 1.22f * sc, f, 0.18f);
			}
		}

		// ---- the sigil's rings -------------------------------------------------------------------------------------
		// Dec 11b (user: too big - near full screen in combat; flat solid lines; no magic coming out of the hand; gold and
		// weight too): a fixed size on screen (RingScreen x the screen height for the outer radius), floating just above
		// the hand; each ring is a soft halo down to a hot core with rune ticks and a broken hairline, three motes running
		// along it and a spark at its end; a stream of sparks flows from the hand up into the rings.
		struct Ring { const char* name; double r; double color; double light; RE::ActorValue av; double last = -1.0; };
		Ring g_rings[3] = { { "h", 78.0, static_cast<double>(0xD8342C), static_cast<double>(0xFFA08A), RE::ActorValue::kHealth },  // Dec 11e: 100/86/72 -> 78/66/54
			{ "s", 66.0, static_cast<double>(0x7FB03A), static_cast<double>(0xD2F09A), RE::ActorValue::kStamina },
			{ "m", 54.0, static_cast<double>(0x4F86F7), static_cast<double>(0xB2CCFF), RE::ActorValue::kMagicka } };
		constexpr double kOut = 78.0;  // the outer ring's radius: the text sits around it
		constexpr const char* kWhite = "#FFFFFF";
		std::string g_lv, g_gw;
		double g_slow = 0.0;
		constexpr int kRes = 7, kFx = 3, kBuffs = 4, kMotes = 3, kSparks = 10;

		// the sigil swaps out what the left hand held (Raise / Lower below); the figure shows that piece meanwhile
		bool g_mine = false;
		RE::TESForm* g_prev = nullptr;
		RE::ExtraDataList* g_prevXL = nullptr;

		bool Shown(const RE::ActiveEffect* a_ae) {
			auto* base = a_ae ? a_ae->GetBaseObject() : nullptr;
			if (!base || a_ae->duration <= 0.0f) return false;
			if (a_ae->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled)) return false;
			return !base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI);  // background effects stay out
		}

		// timed effects on you: harmful (a_bad) or good, "Name  12s" / "Name  2:30", the same line only once
		std::vector<std::string> Effects(bool a_bad, std::size_t a_max) {
			std::vector<std::string> out;
			auto* list = PC()->AsMagicTarget()->GetActiveEffectList();
			if (!list) return out;
			for (auto* ae : *list) {
				if (out.size() >= a_max) break;
				if (!Shown(ae) || ae->GetBaseObject()->IsDetrimental() != a_bad) continue;
				auto* base = ae->GetBaseObject();
				const char* nm = ae->spell && ae->spell->GetName() && *ae->spell->GetName() ? ae->spell->GetName() : base->GetName();
				if (!nm || !*nm) continue;
				const int left = static_cast<int>(std::max(0.0f, ae->duration - ae->elapsedSeconds));
				auto line = left >= 60 ? std::format("{}  {}:{:02}", nm, left / 60, left % 60) : std::format("{}  {}s", nm, left);
				if (std::find(out.begin(), out.end(), line) == out.end()) out.push_back(std::move(line));
			}
			return out;
		}

		void Circle(GV& c, double r) {
			Call(c, "moveTo", { GV(0.0), GV(-r) });
			for (int k = 1; k <= 8; ++k) {
				const double a1 = k * kPi / 4.0, am = a1 - kPi / 8.0, rc = r / std::cos(kPi / 8.0);
				Call(c, "curveTo", { GV(rc * std::sin(am)), GV(-rc * std::cos(am)), GV(r * std::sin(a1)), GV(-r * std::cos(a1)) });
			}
		}

		void Dot(GV& c, double a_color, double a_light, double a_r) {
			Call(c, "lineStyle");
			Call(c, "beginFill", { GV(a_color), GV(22.0) });
			Circle(c, a_r * 2.6);
			Call(c, "endFill");
			Call(c, "beginFill", { GV(a_light), GV(95.0) });
			Circle(c, a_r);
			Call(c, "endFill");
		}

		// ---- durability icons (Dec 11f) --------------------------------------------------------------------------------
		// user: "forget the human HUD... keep the same sort of thing which we had earlier, and instead of the percentage or
		// the letters, we just show the actual icons... the icons which are right now used for the item degradation...
		// live updating". So: worn pieces in a row along the right of the rings, each drawn as DurabilityMenu.swf v6 draws
		// it - the item's own icon (Inventory Injector's pick, else SkyUI's), a faint white copy under a copy tinted with the
		// durability HUD's colour (its temper tier; bright red in EDS's break zone) and masked from the bottom by the health
		// left (once per temper level, then the real durability). While the sigil is up: the piece it took the place of.
		constexpr int kIcons = 6;
		constexpr double kIconSize = 18.0;
		struct IconState { std::string src, key, id, isrc, ilabel; bool fit = false; };
		IconState g_icons[kIcons];

		bool TwoHanded(RE::TESForm* a_f) {
			auto* w = a_f ? a_f->As<RE::TESObjectWEAP>() : nullptr;
			return w && (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || w->IsBow() || w->IsCrossbow());
		}

		// a_slots (Dec 12m): each piece's fixed slot - 0 head, 1 body, 2 hands, 3 feet, 4 left hand, 5 right hand
		std::vector<FoundEquipData> Worn(std::vector<int>* a_slots = nullptr) {
			std::vector<FoundEquipData> out;
			std::vector<int> slots;
			auto add = [&](FoundEquipData e, int s) {
				if (!e.baseForm || e.IsUnarmed()) return;
				out.push_back(e);
				slots.push_back(s);
			};
			auto* pc = PC();
			auto* ch = pc ? pc->GetInventoryChanges() : nullptr;
			if (!ch) return out;
			using S = RE::BGSBipedObjectForm::BipedObjectSlot;
			FoundEquipData head = FindEquippedArmor(ch, S::kHead);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kHair);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kCirclet);
			add(head, 0);
			int s = 1;
			for (auto sl : { S::kBody, S::kHands, S::kFeet }) add(FindEquippedArmor(ch, sl), s++);
			auto* l = pc->GetEquippedObject(true);
			if (g_prev) {  // the sigil is up (or on its way): the piece it took the place of
				if (g_prev->IsWeapon() || g_prev->IsArmor()) add(FoundEquipData(g_prev, g_prevXL), 4);
			} else if (auto sh = FindEquippedArmor(ch, S::kShield); sh.baseForm)
				add(sh, 4);
			else if (l && l->IsWeapon() && !TwoHanded(l))
				add(FindEquippedWeapon(ch, l, true), 4);
			if (auto* r = pc->GetEquippedObject(false); r && r->IsWeapon()) add(FindEquippedWeapon(ch, r, false), 5);
			if (a_slots) *a_slots = std::move(slots);
			return out;
		}

		double Num(GV& a_obj, const char* a_name) {
			GV v;
			return a_obj.GetMember(a_name, &v) && v.IsNumber() ? v.GetNumber() : 0.0;
		}

		// scale a loaded icon to kIconSize square (aspect kept) and centre it in its slot, as the swf's Fit does
		bool Fit(RE::GFxMovieView* mv, const std::string& a_path, GV& a_slot) {
			GV c, b;
			if (!Get(mv, a_path, c)) return false;
			for (const char* k : { "_xscale", "_yscale" }) Set(mv, a_path + "." + k, GV(100.0));
			Set(mv, a_path + "._x", GV(0.0));
			Set(mv, a_path + "._y", GV(0.0));
			if (!c.Invoke("getBounds", &b, &a_slot, 1) || !b.IsObject()) return false;
			const double k = std::max(Num(b, "xMax") - Num(b, "xMin"), Num(b, "yMax") - Num(b, "yMin"));
			if (k <= 1.0) return false;  // not loaded yet
			Set(mv, a_path + "._xscale", GV(kIconSize * 100.0 / k));
			Set(mv, a_path + "._yscale", GV(kIconSize * 100.0 / k));
			if (!c.Invoke("getBounds", &b, &a_slot, 1) || !b.IsObject()) return false;
			Set(mv, a_path + "._x", GV((kIconSize - (Num(b, "xMax") - Num(b, "xMin"))) / 2.0 - Num(b, "xMin")));
			Set(mv, a_path + "._y", GV((kIconSize - (Num(b, "yMax") - Num(b, "yMin"))) / 2.0 - Num(b, "yMin")));
			return true;
		}

		void Tint(RE::GFxMovieView* mv, GV& a_clip, double a_rgb) {
			GV col, arg(a_rgb);
			mv->CreateObject(&col, "Color", &a_clip, 1);
			if (col.IsObject()) col.Invoke("setRGB", nullptr, &arg, 1);
		}

		// one worn piece, read on the main thread (Gather below)
		struct Piece { RE::TESForm* form = nullptr; double val = 100.0; bool brk = false; std::string label; int slot = 0, icon = 16; };

		// Dec 12m (user: "only should show the gear specific slots"): the slot's own icon (SkyUI cell numbers in hud_icons.dds),
		// for hands the weapon kind
		int SlotIcon(int a_slot, RE::TESForm* a_form) {
			static constexpr int kArmor[4] = { 26, 25, 27, 29 };  // armor_head, armor_body, armor_hands, armor_feet
			if (a_slot < 4) return kArmor[a_slot];
			auto* w = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			if (!w) return 31;  // armor_shield
			using T = RE::WEAPON_TYPE;
			switch (w->GetWeaponType()) {
			case T::kOneHandDagger: return 4;
			case T::kOneHandAxe: return 5;
			case T::kOneHandMace: return 7;
			case T::kTwoHandSword: return 2;
			case T::kTwoHandAxe: return w->HasKeywordString("WeapTypeWarhammer") ? 8 : 6;
			case T::kStaff: return 9;
			case T::kBow: return 10;
			case T::kCrossbow: return 14;
			default: return 1;  // weapon_sword
			}
		}

		void Icons(RE::GFxMovieView* mv, const std::vector<Piece>& a_pieces) {
			static constexpr std::uint32_t kTiers[7] = { 0x9E3B36, 0xE0782E, 0xE8CF3A, 0x5DBB45, 0x3D7BE0, 0xF2F2F2, 0xB262E6 };  // durability HUD v6
			const int n = std::min(static_cast<int>(a_pieces.size()), kIcons);
			GV inj;
			const bool haveInj = mv->GetVariable(&inj, "_global.skse.plugins.InventoryInjector") && inj.IsObject();
			for (int i = 0; i < kIcons; ++i) {
				const std::string p = std::format("_root.FLIP_Rings.i{}", i);
				auto& st = g_icons[i];
				if (i >= n) {
					Set(mv, p + "._visible", GV(false));
					continue;
				}
				const Piece& pc = a_pieces[i];
				const double a = (90.0 + (i - (n - 1) / 2.0) * 22.0) * kPi / 180.0, r = kOut + 22.0;  // centred on 3 o'clock
				Set(mv, p + "._x", GV(r * std::sin(a) - kIconSize / 2.0));
				Set(mv, p + "._y", GV(-r * std::cos(a) - kIconSize / 2.0));
				// the colour and the fill, as the durability HUD gets them
				const int tier = std::clamp(static_cast<int>(std::floor((pc.val - 100.0) / (2000.0 / 7.0))), 0, 6);
				const double col = static_cast<double>(pc.brk ? Settings::GetSingleton()->ED_Color_Broken : kTiers[tier]);
				double v = pc.val;
				while (v > 100.0) v -= 100.0;  // tempered: drains once per temper level
				const double frac = std::clamp(v / 100.0, 0.0, 1.0);
				// the icon: SkyUI's label, then whatever Inventory Injector sets for this item - asked only when the piece
				// changes, from the form alone (no inventory data touched here)
				const auto id = std::format("{}|{}", static_cast<const void*>(pc.form), pc.label);
				if (id != st.id) {
					st.id = id;
					st.isrc = "skyui/icons_item_psychosteve.swf";
					st.ilabel = pc.label;
					if (haveInj) {
						FoundEquipData fe(pc.form, nullptr);
						I4Data::Items::ItemStack stack{ &fe };
						GV data = stack.BuildDataObject(mv), m;
						inj.Invoke("ProcessEntry", nullptr, &data, 1);
						if (data.GetMember("iconSource", &m) && m.IsString() && *m.GetString()) st.isrc = m.GetString();
						if (data.GetMember("iconLabel", &m) && m.IsString() && *m.GetString()) st.ilabel = m.GetString();
					}
				}
				const std::string src = st.isrc, label = st.ilabel;
				GV slot, b, f, mk;
				if (!Get(mv, p, slot) || !Get(mv, p + ".b", b) || !Get(mv, p + ".f", f) || !Get(mv, p + ".m", mk)) continue;
				if (src != st.src) {  // (re)load both copies; they are measured on the next pass, once they are in
					st.src = src;
					st.key.clear();
					st.fit = false;
					Call(b, "loadMovie", { GV(src.c_str()) });
					Call(f, "loadMovie", { GV(src.c_str()) });
					Set(mv, p + "._visible", GV(false));
					continue;
				}
				const auto key = std::format("{}|{:.3f}|{}", label, frac, col);
				if (!st.fit || key != st.key) {
					Call(b, "gotoAndStop", { GV(label.c_str()) });
					Call(f, "gotoAndStop", { GV(label.c_str()) });
					st.fit = Fit(mv, p + ".b", slot) && Fit(mv, p + ".f", slot);
					Tint(mv, b, static_cast<double>(0xFFFFFF));
					Tint(mv, f, col);
					Set(mv, p + ".b._alpha", GV(30.0));
					Set(mv, p + ".f._alpha", GV(85.0));
					const double h = kIconSize * frac;
					Set(mv, p + ".m._x", GV(0.0));
					Set(mv, p + ".m._y", GV(kIconSize - h));
					Set(mv, p + ".m._xscale", GV(kIconSize * 100.0));
					Set(mv, p + ".m._yscale", GV(h * 100.0));
					Call(f, "setMask", { mk });
					st.key = key;
				}
				Set(mv, p + "._visible", GV(st.fit));
			}
		}

		// ---- resistance icons (Dec 11f): the very ones of the resistances widget bottom left (Norden UI's
		// resistWidget.swf, preset 1 = frame 1 of each icon), loaded once into the sigil; its own numbers and the speed
		// icon stay hidden, its icons are laid out along the left of the rings with our numbers left of them.
		struct Res { const char* icon; RE::ActorValue av; bool pct; };
		constexpr Res kResist[kRes] = { { "armorIcon", RE::ActorValue::kDamageResist, false }, { "magicIcon", RE::ActorValue::kResistMagic, true },
			{ "fireIcon", RE::ActorValue::kResistFire, true }, { "frostIcon", RE::ActorValue::kResistFrost, true },
			{ "electricIcon", RE::ActorValue::kResistShock, true }, { "poisonIcon", RE::ActorValue::kPoisonResist, true },
			{ "deseaseIcon", RE::ActorValue::kResistDisease, true } };
		constexpr double kResR = kOut + 17.0, kResStep = 15.0, kResScale = 6.2;

		void ResPos(int i, double& x, double& y) {
			const double a = (270.0 + (3 - i) * kResStep) * kPi / 180.0;  // armor at the top, disease at the bottom
			x = kResR * std::sin(a);
			y = -kResR * std::cos(a);
		}

		// one icon out of another widget's swf loaded into the sigil (clip a_clip): its own text hidden, the icon placed
		void WidgetIcon(RE::GFxMovieView* mv, const char* a_clip, const char* a_icon, const char* a_text, double x, double y, double a_scale) {
			const std::string W = std::string("_root.FLIP_Rings.") + a_clip + ".widget";
			GV w;
			if (!Get(mv, W, w)) return;  // still loading
			Call(w, "stop");
			Set(mv, W + "._x", GV(0.0));
			Set(mv, W + "._y", GV(0.0));
			Set(mv, W + "._xscale", GV(100.0));
			Set(mv, W + "._yscale", GV(100.0));
			Set(mv, W + "._visible", GV(true));
			Set(mv, W + "._alpha", GV(100.0));
			Set(mv, W + "." + a_text + "._visible", GV(false));
			const std::string p = W + "." + a_icon;
			Set(mv, p + "._x", GV(x));
			Set(mv, p + "._y", GV(y));
			Set(mv, p + "._xscale", GV(a_scale));
			Set(mv, p + "._yscale", GV(a_scale));
			Set(mv, p + "._visible", GV(true));
		}

		void ResistIcons(RE::GFxMovieView* mv) {
			WidgetIcon(mv, "gg", "gold_Icon", "goldText", -56.0, kOut + 18.0, 25.0);  // Norden's gold coins, 67 x 52 px
			WidgetIcon(mv, "wg", "weightIcon", "weight_Text", 6.0, kOut + 18.0, 52.0);  // Norden's weight, 20 x 25 px
			const std::string W = "_root.FLIP_Rings.rw.widget";
			GV w;
			if (!Get(mv, W, w)) return;  // still loading
			Call(w, "stop");
			Set(mv, W + "._visible", GV(true));
			Set(mv, W + "._alpha", GV(100.0));
			Set(mv, W + "._x", GV(0.0));
			Set(mv, W + "._y", GV(0.0));
			Set(mv, W + "._xscale", GV(100.0));
			Set(mv, W + "._yscale", GV(100.0));
			for (const char* t : { "fireText", "frostText", "electricText", "magicText", "poisonText", "deseaseText", "armorText", "speedText", "speedIcon" })
				Set(mv, W + "." + t + "._visible", GV(false));
			for (int i = 0; i < kRes; ++i) {
				const std::string p = W + "." + kResist[i].icon;
				GV ic;
				if (!Get(mv, p, ic)) continue;
				Call(ic, "gotoAndStop", { GV(1.0) });
				double x, y;
				ResPos(i, x, y);
				Set(mv, p + "._visible", GV(true));
				Set(mv, p + "._alpha", GV(100.0));
				Set(mv, p + "._x", GV(x));
				Set(mv, p + "._y", GV(y));
				Set(mv, p + "._xscale", GV(kResScale));
				Set(mv, p + "._yscale", GV(kResScale));
			}
		}

		// ---- the snapshot (Dec 12): filled on the main thread, read by the HUD -------------------------------------------
		struct Snap {
			std::vector<Piece> pieces;
			std::vector<std::string> bad, good;
			float res[kRes]{};
			std::int32_t gold = 0;
			float weight = 0.0f, carry = 0.0f;
			bool ready = false;
		};
		std::mutex g_snapLock;
		Snap g_snap;
		std::atomic<bool> g_taskQueued{ false };

		void Gather() {
			auto* pc = PC();
			if (!pc) return;
			Snap s;
			std::vector<int> slots;
			auto worn = Worn(&slots);
			for (std::size_t i = 0; i < worn.size(); ++i) {
				auto& e = worn[i];
				Piece p{ e.baseForm };
				p.slot = slots[i];
				p.icon = SlotIcon(p.slot, e.baseForm);
				if (e.objectData) {
					p.val = std::max(std::round((e.GetItemHealthForWidget() - Degredation::kMinHealth) * 1000.0), 0.0);
					auto* set = Settings::GetSingleton();
					p.brk = set->GetBreakChance(e.baseForm) != 0.0 && p.val <= set->ED_BreakThreshold && e.CanBreak();
				}
				I4Data::Items::ItemStack stack{ &e };
				const char* lab = stack.GetData().iconLabel.value;
				p.label = lab && *lab ? lab : "default_armor";
				s.pieces.push_back(std::move(p));
			}
			auto* av = pc->AsActorValueOwner();
			for (int i = 0; i < kRes; ++i) s.res[i] = av->GetActorValue(kResist[i].av);
			// Dec 12: not GetGoldAmount - its default-object lookup reads a bad slot on this game version (crashed twice, 0x160000)
			static auto* goldForm = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);  // Gold001
			s.gold = goldForm ? pc->GetItemCount(goldForm) : 0;
			s.weight = av->GetActorValue(RE::ActorValue::kInventoryWeight);
			s.carry = av->GetActorValue(RE::ActorValue::kCarryWeight);
			s.bad = Effects(true, kFx);
			s.good = Effects(false, kBuffs);
			s.ready = true;
			std::scoped_lock l(g_snapLock);
			g_snap = std::move(s);
		}

		// Dec 12c (user: same width all the way, no taper - only the edges and the two ends inked): one filled stroke of
		// constant width with ragged ink edges (fixed noise along the angle, so a redraw doesn't shimmer) and a round ink
		// blot at each end. No tail, no streaks.
		double Noise(double a_x, double a_seed) {  // smooth value noise, -1..1
			const double x = a_x + a_seed * 31.7;
			const double fl = std::floor(x), f = x - fl, u = f * f * (3.0 - 2.0 * f);
			auto h = [](double n) {
				std::uint32_t k = static_cast<std::uint32_t>(static_cast<std::int64_t>(n) & 0xFFFFFFFF) * 2654435761u;
				k ^= k >> 13;
				k *= 0x5BD1E995u;
				k ^= k >> 15;
				return (k & 0xFFFF) / 32767.5 - 1.0;
			};
			return h(fl) * (1.0 - u) + h(fl + 1.0) * u;
		}

		void DrawRing(GV& g, const Ring& a_r, double a_v) {
			Call(g, "clear");
			if (a_v <= 0.002) return;
			const double end = a_v * 2.0 * kPi, R = a_r.r, w = 7.0, sd = a_r.r * 0.37;
			auto pt = [&](double a, double rr, bool line) {
				Call(g, line ? "lineTo" : "moveTo", { GV(rr * std::sin(a)), GV(-rr * std::cos(a)) });
			};
			auto half = [&](double a, double edge) {  // half the width at angle a on one edge: constant, ragged
				return w * 0.5 * (1.0 + 0.13 * Noise(a * 9.0, sd + edge) + 0.06 * Noise(a * 29.0, sd + edge + 4.0));
			};
			const int n = std::max(10, static_cast<int>(end / 0.035));
			Call(g, "lineStyle");
			Call(g, "beginFill", { GV(a_r.color), GV(100.0) });
			for (int i = 0; i <= n; ++i) pt(end * i / n, R + half(end * i / n, 0.3), i > 0);
			for (int i = n; i >= 0; --i) pt(end * i / n, R - half(end * i / n, 0.7), true);
			Call(g, "endFill");
			for (int e = 0; e < 2; ++e) {  // the ink blots: a round cap a touch wider than the line, its rim ragged
				const double a = e ? end : 0.0, cx = R * std::sin(a), cy = -R * std::cos(a);
				const double br = w * 0.5 * (1.1 + 0.08 * Noise(e * 5.0, sd + 11.0));
				Call(g, "beginFill", { GV(a_r.color), GV(100.0) });
				for (int i = 0; i <= 24; ++i) {
					const double t = (i % 24) / 24.0 * 2.0 * kPi, rr = br * (1.0 + 0.14 * Noise((i % 24) * 0.7 + e * 13.0, sd + 12.0));
					Call(g, i ? "lineTo" : "moveTo", { GV(cx + rr * std::cos(t)), GV(cy + rr * std::sin(t)) });
				}
				Call(g, "endFill");
			}
		}

		bool MakeRings(RE::GFxMovieView* mv) {
			const std::string R = "_root.FLIP_Rings";
			if (!Clip(mv, "_root", "FLIP_Cast", 31005) || !Clip(mv, "_root", "FLIP_Rings", 31004)) return false;
			Clip(mv, "_root.FLIP_Cast", "b", 1);
			Set(mv, "_root.FLIP_Cast.blendMode", GV("add"));
			for (int i = 0; i < kSparks; ++i) {
				const std::string n = std::format("p{}", i);
				GV p;
				if (Clip(mv, "_root.FLIP_Cast", n, 10 + i) && Get(mv, "_root.FLIP_Cast." + n, p)) Dot(p, i % 2 ? g_rings[0].color : 0xF2C060, i % 2 ? g_rings[0].light : 0xFFF0C0, 1.6);
			}
			int d = 1;
			for (auto& ring : g_rings) {
				ring.last = -1.0;
				const std::string p = R + "." + ring.name;
				Clip(mv, R, ring.name, d++);
				Set(mv, p + ".blendMode", GV("normal"));  // Dec 12b: solid ink (was additive glow)
				for (int k = 0; k < kMotes + 1; ++k) {  // three motes + the spark at the end ("o3")
					const std::string n = std::format("o{}", k);
					GV o;
					if (Clip(mv, p, n, 10 + k) && Get(mv, p + "." + n, o)) Dot(o, ring.color, ring.light, k == kMotes ? 2.4 : 1.6);
				}
			}
			// the level badge: a plain dark disc with a thin rim
			Clip(mv, R, "lv", 5);
			GV lv;
			if (Get(mv, R + ".lv", lv)) {
				Call(lv, "beginFill", { GV(0.0), GV(60.0) });
				Call(lv, "lineStyle", { GV(1.5), GV(static_cast<double>(0xFFFFFF)), GV(80.0) });
				Circle(lv, 20.0);
				Call(lv, "endFill");
			}
			Holder(mv, R, "lt", 6, -40.0, -15.0, 80.0, 32.0);
			// gold and carry weight under the rings: the gold / weight widgets' own icons (Dec 11f), our numbers right of them
			Holder(mv, R, "gt", 7, -46.0, kOut + 8.0, 60.0, 20.0);
			Holder(mv, R, "wt", 8, 16.0, kOut + 8.0, 90.0, 20.0);
			auto load = [&](const char* a_name, const char* a_swf, int a_depth) {
				Clip(mv, R, a_name, a_depth);
				GV c;
				if (Get(mv, R + "." + a_name, c)) Call(c, "loadMovie", { GV(a_swf) });
			};
			load("gg", "goldWidget.swf", 60);
			load("wg", "weightWidget.swf", 61);
			// durability icons: a faint copy (b) under a tinted copy (f) masked from the bottom (m)
			for (int i = 0; i < kIcons; ++i) {
				const std::string n = std::format("i{}", i), p = R + "." + n;
				Clip(mv, R, n, 10 + i);
				Clip(mv, p, "b", 1);
				Clip(mv, p, "f", 2);
				Clip(mv, p, "m", 3);
				GV m;
				if (Get(mv, p + ".m", m)) {
					Call(m, "beginFill", { GV(static_cast<double>(0xFFFFFF)), GV(100.0) });
					Call(m, "moveTo", { GV(0.0), GV(0.0) });
					for (const auto& [x, y] : { std::pair{ 1.0, 0.0 }, std::pair{ 1.0, 1.0 }, std::pair{ 0.0, 1.0 }, std::pair{ 0.0, 0.0 } }) Call(m, "lineTo", { GV(x), GV(y) });
					Call(m, "endFill");
				}
				Set(mv, p + "._visible", GV(false));
				g_icons[i] = {};
			}
			// the resistances widget's own icons
			Clip(mv, R, "rw", 9);
			GV rw;
			if (Get(mv, R + ".rw", rw)) Call(rw, "loadMovie", { GV("resistWidget.swf") });
			for (int i = 0; i < kRes; ++i) Holder(mv, R, std::format("r{}", i), 30 + i, -120.0, -11.0, 120.0, 22.0);
			for (int i = 0; i < kFx; ++i) Holder(mv, R, std::format("e{}", i), 40 + i, -200.0, 0.0, 400.0, 22.0);
			for (int i = 0; i < kBuffs; ++i) Holder(mv, R, std::format("b{}", i), 50 + i, -200.0, -22.0, 400.0, 22.0);
			g_lv.clear();
			g_gw.clear();
			g_slow = 0.0;
			return true;
		}

		void Slow(RE::GFxMovieView* mv) {
			const std::string R = "_root.FLIP_Rings";
			Snap sn;
			{
				std::scoped_lock l(g_snapLock);
				if (!g_snap.ready) return;
				sn = g_snap;
			}
			Icons(mv, sn.pieces);
			// resistances: the number right-aligned just left of its icon
			for (int i = 0; i < kRes; ++i) {
				const std::string p = std::format("{}.r{}", R, i);
				double x, y;
				ResPos(i, x, y);
				Set(mv, p + "._x", GV(x - 12.0));
				Set(mv, p + "._y", GV(y));
				Text(mv, p, std::format("{:.0f}{}", sn.res[i], kResist[i].pct ? "%" : ""), 12, kWhite, "right");
			}
			// gold and what you carry, next to their icons under the rings
			const auto gold = std::format("{}", sn.gold);
			const auto wt = std::format("{:.0f} / {:.0f}", sn.weight, sn.carry);
			if (gold + "|" + wt != g_gw) {
				g_gw = gold + "|" + wt;
				Text(mv, R + ".gt", gold, 11, kWhite, "left");
				Text(mv, R + ".wt", wt, 11, kWhite, "left");
			}
			// harmful effects with their time left under the rings, good ones over them
			const auto& bad = sn.bad;
			const auto& good = sn.good;
			for (int i = 0; i < kFx; ++i) {
				const std::string p = std::format("{}.e{}", R, i);
				Set(mv, p + "._visible", GV(i < static_cast<int>(bad.size())));
				if (i >= static_cast<int>(bad.size())) continue;
				Set(mv, p + "._y", GV(kOut + 28.0 + i * 16.0));
				Text(mv, p, bad[i], 12, kWhite);
			}
			for (int i = 0; i < kBuffs; ++i) {
				const std::string p = std::format("{}.b{}", R, i);
				Set(mv, p + "._visible", GV(i < static_cast<int>(good.size())));
				if (i >= static_cast<int>(good.size())) continue;
				Set(mv, p + "._y", GV(-(kOut + 10.0 + i * 16.0)));
				Text(mv, p, good[i], 12, kWhite);
			}
		}

		// sparks from the hand (hx, hy) up into the rings' centre (cx, cy), on a slight curve, and a faint thread along it
		void Cast(RE::GFxMovieView* mv, bool a_show, float hx, float hy, float cx, float cy, double t, double s) {
			Set(mv, "_root.FLIP_Cast._visible", GV(a_show));
			if (!a_show) return;
			const double mx = (hx + cx) / 2.0 + (cy - hy) * 0.18, my = (hy + cy) / 2.0 - (cx - hx) * 0.18;
			auto at = [&](double u, double& x, double& y) {
				x = (1 - u) * (1 - u) * hx + 2 * u * (1 - u) * mx + u * u * cx;
				y = (1 - u) * (1 - u) * hy + 2 * u * (1 - u) * my + u * u * cy;
			};
			GV b;
			if (Get(mv, "_root.FLIP_Cast.b", b)) {
				Call(b, "clear");
				Call(b, "lineStyle", { GV(2.0 * s), GV(g_rings[0].color), GV(22.0 + 10.0 * std::sin(t * 9.0)) });
				double x, y;
				at(0.0, x, y);
				Call(b, "moveTo", { GV(x), GV(y) });
				for (int k = 1; k <= 10; ++k) {
					at(k / 10.0 * 0.85, x, y);  // stops short of the badge
					Call(b, "lineTo", { GV(x), GV(y) });
				}
			}
			for (int i = 0; i < kSparks; ++i) {
				const double u = std::fmod(t * 0.85 + i / static_cast<double>(kSparks) + 0.37 * std::sin(i * 2.1), 1.0) * 0.85;
				double x, y;
				at(u, x, y);
				const std::string p = std::format("_root.FLIP_Cast.p{}", i);
				Set(mv, p + "._x", GV(x + 3.0 * s * std::sin(t * 7.0 + i)));
				Set(mv, p + "._y", GV(y));
				Set(mv, p + "._alpha", GV(100.0 * std::sin(kPi * u / 0.85)));
				Set(mv, p + "._xscale", GV(100.0 * s * (0.7 + 0.5 * u)));
				Set(mv, p + "._yscale", GV(100.0 * s * (0.7 + 0.5 * u)));
			}
		}

		void Rings(const Proj& pj, bool a_held) {
			auto* mv = pj.mv;
			const std::string R = "_root.FLIP_Rings";
			GV c;
			const bool have = Get(mv, R, c);
			float hx = 0, hy = 0;
			bool show = false;
			if (a_held) {
				// Dec 12 (user): "parented to the hand bone... centered on the hand exactly where the compass is normally" -
				// the compass model's dial centre (Plain Compass Compass.nif: PC_Dial at (-0.48, 0.72, 4.01) from its root),
				// taken from the SHIELD node both held items hang on; never lifted, moved or clamped to the screen.
				if (auto* sh = Node(pj.fp, "SHIELD")) {
					const auto sw = XW(sh);
					const V3 ctr = sw.translate + (Col(sh, 0) * -0.48f + Col(sh, 1) * 0.72f + Col(sh, 2) * 4.01f) * sw.scale;
					show = pj.To(ctr, hx, hy);
				}
			}
			if (!have && (!show || !MakeRings(mv))) return;
			Set(mv, R + "._visible", GV(show));
			const double H = pj.rect.bottom - pj.rect.top;
			const double rp = std::max(20.0, g_ringScreen * H);  // the outer ring's radius on screen
			const double s = rp / kR;
			const double x = hx, y = hy;
			const double t = Now();
			Cast(mv, false, hx, hy, static_cast<float>(x), static_cast<float>(y), t, s);  // the rings sit on the hand: no spark stream
			if (!show) return;
			Set(mv, R + "._x", GV(x));
			Set(mv, R + "._y", GV(y));
			Set(mv, R + "._xscale", GV(s * 100.0));
			Set(mv, R + "._yscale", GV(s * 100.0));
			ResistIcons(mv);  // every frame: the widget's icons are 2-frame clips that would flicker if left running
			for (auto& ring : g_rings) {
				const double v = Pct(ring.av);
				const std::string p = R + "." + ring.name;
				Set(mv, p + "._alpha", GV(100.0));  // Dec 12b: solid ink, no shimmer and no motes
				for (int k = 0; k <= kMotes; ++k) {
					Set(mv, std::format("{}.o{}._visible", p, k), GV(false));
					if (k <= kMotes) continue;
					const std::string o = std::format("{}.o{}", p, k);
					Set(mv, o + "._visible", GV(v > 0.002));
					if (v <= 0.002) continue;
					const double u = k == kMotes ? 1.0 : std::fmod(t * (0.16 + 0.05 * k) + k / static_cast<double>(kMotes), 1.0);
					const double a = u * v * 2.0 * kPi;
					Set(mv, o + "._x", GV(ring.r * std::sin(a)));
					Set(mv, o + "._y", GV(-ring.r * std::cos(a)));
					const double sc = k == kMotes ? 100.0 + 30.0 * std::sin(t * 8.0 + ring.r) : 100.0;
					Set(mv, o + "._xscale", GV(sc));
					Set(mv, o + "._yscale", GV(sc));
					Set(mv, o + "._alpha", GV(k == kMotes ? 100.0 : 100.0 * std::sin(kPi * u)));
				}
				if (std::abs(v - ring.last) < 0.003) continue;
				ring.last = v;
				GV g;
				if (Get(mv, p, g)) DrawRing(g, ring, v);
			}
			const auto lv = std::format("{}", PC()->GetLevel());
			if (lv != g_lv) {
				g_lv = lv;
				Text(mv, R + ".lt", lv, 20, kWhite);
			}
			if (t >= g_slow) {
				g_slow = t + 0.5;
				Slow(mv);
			}
		}

		// ---- hold Tab: the Vital Sigil (Dec 12q: back to a left-hand item) -------------------------------------------
		// User: "holding down tab will basically cast that healing animation... by the left hand automatically, and this
		// should not unequip right hand items... only left hand items should be unequipped". The sigil (FLIP - Vitals.esp
		// LIGH 0x800) is a torch-type item, so it takes the left hand only - the right hand and the drawn / sheathed state
		// stay as they are - and its arm pose is the healing self-cast loop (OAR, FLIP - Steadfast "FLIP Vital Sigil"). The
		// healing spell's own hand art (Skyrim ARTO 0x1C859, Restore Health's casting art) and cast loop (SNDR 0x3E958) come
		// with it. Equips go through the game's queue; the hand stays up at least kMinUpMs; the old piece comes back once
		// the sigil is really in hand. Pausing while held keeps it up; another hotkey meanwhile ends it and leaves that item.
		bool g_down = false, g_up = false, g_upPaused = false;
		std::atomic<bool> g_swapBusy{ false };  // Dec 13: a one-hand swap is playing - Tab waits
		// Dec 14f (user: a right swap right after a left one - "the weapon disappears without my hand starting to animate ...";
		// zz14 dump of 5307 0.08 s after a put-away: the arm played something else for 1.4 s, then jumped 29 units): the
		// layer's stop is a 0.5 s blend. A new OffsetGPMA inside it re-enters the state while its clip is still running - the
		// clip is not restarted (old animation, old time) and the arm mask stays the old arm's. A new layer session waits it out.
		std::atomic<double> g_layerFreeAt{ 0.0 };
		std::atomic<bool> g_keyHeld{ false };  // the Tab key as the input events last said
		RE::BGSArtObject* g_handArt = nullptr;
		void HandArt(bool a_on) {
			auto* pc = PC();
			if (!pc || !g_handArt) return;
			if (a_on) {
				RE::NiAVObject* hand = Node(true, "NPC L MagicNode [LMag]");
				pc->ApplyArtObject(g_handArt, -1.0f, nullptr, false, false, hand);
				return;
			}
			const auto me = pc->CreateRefHandle();
			RE::ProcessLists::GetSingleton()->ForEachModelEffect([&](RE::ModelReferenceEffect* a_e) {
				if (a_e && a_e->artObject == g_handArt && a_e->target == me) a_e->finished = true;
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}
		namespace CastSnd {
			RE::BGSSoundDescriptorForm *g_loop = nullptr, *g_draw = nullptr, *g_release = nullptr;
			RE::BSSoundHandle g_h;
			double g_t0 = 0.0;
			// Dec 13 (user: no healing sound with the HUD open): the sounds followed nothing - placed once at the feet, the 3D
			// cast loop barely reached the first-person camera, starting at 10 % volume; and the old "draw" sound is the spell's
			// readied hum, a LOOP, so playing it once left it running. Now: the charge whoosh on the way up, the concentration
			// loop riding the left hand (50 -> 100 % over 0.4 s), the release on the way down.
			// Dec 13 m (user: "constantly breaking"): the loop is an envelope loop (LNAM 0x10) - setting its volume every frame kept
			// re-triggering the envelope, and the first-person hand node jumps under Improved Camera. Now it rides the body's root
			// (moves smoothly with you) at full volume, set once.
			RE::NiAVObject* Hand() {
				auto* pc = PC();
				return pc ? pc->Get3D(false) : nullptr;
			}
			bool Once(RE::BGSSoundDescriptorForm* a_d) {
				if (!a_d) return false;
				RE::BSSoundHandle h;
				if (!RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(h, a_d)) return false;
				if (auto* n = Hand()) h.SetObjectToFollow(n);
				return h.Play();
			}
			void Start() {
				auto* pc = PC();
				if (!pc || !g_loop || g_h.IsValid()) return;
				const bool charge = Once(g_draw);
				const bool built = RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(g_h, g_loop);
				if (auto* n = Hand()) g_h.SetObjectToFollow(n);
				const bool played = g_h.Play();
				static int logged = 0;
				if (logged++ < 3) logger::info("FlipStatsHud: healing sound - charge {}, loop built {} playing {}", charge, built, played);
				g_t0 = Now();
			}
			void Stop() {
				if (g_h.IsValid()) {
					g_h.FadeOutAndRelease(400);
					Once(g_release);
				}
				g_h = RE::BSSoundHandle{};
			}
			void Tick(bool a_on, double a_now) {  // HUD thread: stop once the sigil is gone
				if (!g_h.IsValid()) return;
				if (!a_on && a_now - g_t0 > 0.5) {
					Stop();
					return;
				}
			}
		}
		RE::ExtraDataList* WornList(RE::TESForm* a_form, RE::ExtraDataType a_type) {
			auto* ch = PC()->GetInventoryChanges();
			if (!ch || !ch->entryList) return nullptr;
			for (auto* e : *ch->entryList) {
				if (!e || e->object != a_form || !e->extraLists) continue;  // (GetObject is a Windows macro here)
				for (auto* x : *e->extraLists)
					if (x && x->HasType(a_type)) return x;
			}
			return nullptr;
		}
		constexpr double kMinUp = 0.45;
		double g_upAt = 0.0;
		// Dec 12u v4: the hand HUD opens once the healing draw (0.73 s) is done; on release the card goes in (kCardIn), the rings
		// close (kRingsIn), and only then the hand goes down
		namespace Tab {
			constexpr double kDrawDone = 0.05, kCardIn = 0.2, kRingsIn = 0.2;  // Dec 13: 0.85 from the key -> 0.55 from the equip (user: ~2 s after the hand is up, cut it); Dec 13 later: 0.05 (user: half a second sooner)
			bool Shown();
		}
		bool g_closing = false;
		double g_closeAt = 0.0;
		int g_seq = 0;  // a new Raise cancels a restore still waiting
		double g_artAt = -1.0;  // Dec 13b: glow + casting sound start then (Tab after a put-away)
		double g_eqAt = -1.0;  // Dec 13: when the sigil was seen in the hand (its healing draw starts then; the queued equip can lag)
		// Dec 13 v4 (user: Tab hand stuck, both arms sheathing): the old left item coming back after Tab went through the swap
		// interceptor (sigil in hand = no one-hand plan -> full sheathe + draw, or held back) - Tab's own equips now pass straight
		std::atomic<RE::TESForm*> g_restoring{ nullptr };
		void Later(int a_ms, int a_seq, int a_try);
		namespace Swap::TabArm {  // Dec 13 hand split (below, after Swap::Hand)
			bool Start();
			bool Again();
			double Remaining();
			bool OnArm();
			double RaiseT();
			void Lower();
			void Tick();
			bool Active();
			bool Busy();
		}

		void Raise() {
			auto* pc = PC();
			auto* item = RingItem();
			auto* bo = item ? item->As<RE::TESBoundObject>() : nullptr;
			if (!pc || !bo) return;
			if (g_closing) {  // pressed again while the HUD was closing: it opens again, the hand stays up
				g_closing = false;
				++g_seq;
				g_upAt = Now() - Tab::kDrawDone;
				g_eqAt = Now() - Tab::kDrawDone;
				return;
			}
			++g_seq;
			// Dec 13 hand split (user: Tab blinked the right weapon, stuttered with a left item, emptied both hands on the way
			// down - each Tab equipped the sigil and re-equipped the old item, and every game equip moves both arms): first
			// person, nothing is equipped any more - the left arm alone raises / holds / lowers on the one-arm layer and the
			// left item is only hidden meanwhile
			if (Swap::TabArm::Busy()) {  // still lowering - on our arm player it turns round where it is (Dec 15e: "over and over")
				if (!Swap::TabArm::Again()) return;
				g_mine = true;
				g_closing = false;
				g_upAt = Now();
				const double rem = Swap::TabArm::Remaining();
				g_eqAt = Now() + std::max(0.05, rem - 0.1);
				if (rem > 0.4) g_artAt = Now() + rem - 0.3;
				else {
					HandArt(true);
					CastSnd::Start();
				}
				return;
			}
			if (Swap::TabArm::Start()) {
				g_mine = true;
				g_closing = false;
				g_upAt = Now();
				// the hand is up: the HUD opens (Dec 13b: after the left item's put-away when there is one; the glow and the
				// casting sound wait for the hand too)
				// Dec 14b (user: "the menu should only open once the item is put away and the hand has come up"): after a
				// put-away raise (longer than 1.2 s) the HUD opens as the hand arrives, not 0.45 s before
				const double rt = Swap::TabArm::RaiseT();
				// Dec 15e (user: the menu comes "a second or 1.5 second" after the hand is up): on our player RaiseT is when
				// the hand is (nearly) up - the HUD opens right then
				const double up = Swap::TabArm::OnArm() ? std::max(0.05, rt - 0.1) : std::max(0.5, rt - (rt > 1.2 ? 0.15 : 0.45));
				g_eqAt = Now() + up;
				if (up > 0.6) g_artAt = Now() + up - 0.3;
				else {
					HandArt(true);
					CastSnd::Start();
				}
				return;
			}
			if (!g_swapBusy) pc->NotifyAnimationGraph("OffsetGPMAStop");  // Dec 13 v4: a one-arm layer left running would hold the arm
			Away(false);  // raised again while going down: the hold comes back
			if (pc->GetEquippedObject(true) == item) {  // already in hand
				if (g_prev && !g_mine) {  // raised again before the old piece came back: keep it up
					g_mine = true;
					g_upAt = Now();
					g_eqAt = Now();
					HandArt(true);
					CastSnd::Start();
				}
				return;  // else the player put it there: it stays
			}
			g_mine = false;
			if (pc->GetItemCount(bo) <= 0) pc->AddObjectToContainer(bo, nullptr, 1, nullptr);  // the sigil is yours: it simply appears
			g_prev = pc->GetEquippedObject(true);
			g_prevXL = nullptr;
			if (g_prev) {
				g_prevXL = WornList(g_prev, RE::ExtraDataType::kWornLeft);
				if (!g_prevXL) g_prevXL = WornList(g_prev, RE::ExtraDataType::kWorn);
			}
			RE::ActorEquipManager::GetSingleton()->EquipObject(pc, bo, nullptr, 1, nullptr, true, false, false, false);  // queued
			g_mine = true;
			g_upAt = Now();
			g_eqAt = -1.0;
			HandArt(true);
			CastSnd::Start();
		}
		void Restore(int a_seq, int a_try) {
			auto* pc = PC();
			auto* eq = RE::ActorEquipManager::GetSingleton();
			auto* item = RingItem();
			if (a_seq != g_seq || g_mine || !pc || !eq || !item) return;  // raised again meanwhile
			if (pc->GetEquippedObject(true) != item) {  // still queued, or something else took the hand
				if (a_try < 6) Later(200, a_seq, a_try + 1);
				else g_prev = nullptr;
				return;
			}
			auto* prev = std::exchange(g_prev, nullptr);
			if (!prev) {
				eq->UnequipObject(pc, item->As<RE::TESBoundObject>(), nullptr, 1, nullptr, true, false, false, false);
				return;
			}
			static auto* left = RE::TESForm::LookupByID<RE::BGSEquipSlot>(0x13F43);
			if (prev->Is(RE::FormType::Spell))
				eq->EquipSpell(pc, prev->As<RE::SpellItem>(), left);
			else if (auto* b = prev->As<RE::TESBoundObject>()) {
				auto* w = prev->As<RE::TESObjectWEAP>();
				const bool both = w && (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || w->IsBow() || w->IsCrossbow());
				g_restoring = prev;  // the swap interceptor lets it through (queued: it runs a moment later)
				eq->EquipObject(pc, b, g_prevXL, 1, w && !both ? left : nullptr, true, false, false, false);
			}
		}
		void Later(int a_ms, int a_seq, int a_try) {
			std::thread([=] {
				std::this_thread::sleep_for(std::chrono::milliseconds(a_ms));
				SKSE::GetTaskInterface()->AddTask([=] { Restore(a_seq, a_try); });
			}).detach();
		}
		void LowerNow();
		void Lower() {
			if (!g_mine || g_closing) return;
			if (Tab::Shown()) {  // the HUD is up: card in, rings close, then the hand goes down
				g_closing = true;
				g_closeAt = Now();
				const int seq = g_seq;
				std::thread([seq] {
					std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>((Tab::kCardIn + Tab::kRingsIn) * 1000.0)));
					SKSE::GetTaskInterface()->AddTask([seq] {
						if (seq != g_seq || !g_closing) return;  // pressed again meanwhile
						g_closing = false;
						LowerNow();
					});
				}).detach();
				return;
			}
			LowerNow();
		}
		void LowerNow() {
			if (!g_mine) return;
			g_mine = false;
			g_artAt = -1.0;
			HandArt(false);
			CastSnd::Stop();
			if (Swap::TabArm::Active()) {  // Dec 13 hand split: the left arm lowers on its own, the item comes back after
				Swap::TabArm::Lower();
				return;
			}
			// Dec 12r (user: the healing spell's own draw and put-away): the hand goes down with the healing put-away first
			// (OAR HealAway while FLIP_SigilAway = 1; the draw, 0.75 s, finishes first), then the old item comes back
			const double up = Now() - g_upAt;
			const double wait = g_away ? std::max(0.0, 0.75 - up) + 0.55 : std::max(0.0, kMinUp - up);
			Away(true);
			Later(static_cast<int>(wait * 1000.0), g_seq, 0);
		}
		// main thread, every frame
		void SigilTick() {
			auto* pc = PC();
			auto* ui = RE::UI::GetSingleton();
			if (!pc || !ui) return;
			if (g_artAt > 0.0 && Now() >= g_artAt) {  // Dec 13b: the healing hand is coming up after the item's put-away
				g_artAt = -1.0;
				if (g_mine) {
					HandArt(true);
					CastSnd::Start();
				}
			}
			const bool paused = ui->GameIsPaused();
			if (g_away && g_away->value != 0.0f && !g_mine && pc->GetEquippedObject(true) != RingItem()) Away(false);  // sigil gone
			if (g_upPaused && !paused) {  // back from the pause: still held? then its release lowers it
				g_upPaused = false;
				if (g_keyHeld)
					g_up = g_down = true;
				else
					Lower();
			}
			if (g_mine && g_eqAt < 0.0 && pc->GetEquippedObject(true) == RingItem()) {
				g_eqAt = Now();
				static int logged = 0;
				if (logged++ < 5) logger::info("FlipStatsHud: Tab - sigil in hand {:.2f} s after the key", g_eqAt - g_upAt);
			}
			Swap::TabArm::Tick();
			if (paused || !g_mine || Now() - g_upAt < 0.8 || Swap::TabArm::Active()) return;
			if (pc->GetEquippedObject(true) != RingItem()) {  // user: another hotkey while held - that item stays, the glow goes
				g_mine = false;
				++g_seq;
				g_prev = nullptr;
				g_prevXL = nullptr;
				HandArt(false);
				CastSnd::Stop();
			}
		}
		namespace Tab {
			bool Active() { return g_mine; }
			double Open() { return g_mine && !g_closing && g_eqAt >= 0.0 ? Now() - g_eqAt - kDrawDone : -1.0; }  // seconds since the HUD began opening
			double Closing() { return g_closing ? Now() - g_closeAt : -1.0; }
			bool Shown() { return (g_mine && g_eqAt >= 0.0 && Now() - g_eqAt >= kDrawDone && (Swap::TabArm::Active() || PC()->GetEquippedObject(true) == RingItem())) || g_closing; }
		}
		// Dec 15k (user: FPS falls to ~10 only near walls / floors, fine when flying high above with tcl, any save; none of the
		// plugin's Dec 12-15 changes): every 5 s - lights hanging on the player (1st / 3rd person), art / shader effects on the
		// player and in the world, active magic effects, actors in high process. Our own Tab hand art (Restore Health's
		// casting art, applied with no end time) is taken off when Tab is not up, and when more than one copy is on.
		namespace LightDiag {
			double g_next = 0.0;
			int g_lines = 0;
			std::string g_last;
			void Tick() {
				const double now = Now();
				if (now < g_next) return;
				g_next = now + 5.0;
				auto* pc = PC();
				auto* pl = RE::ProcessLists::GetSingleton();
				if (!pc || !pl || !pc->Is3DLoaded()) return;
				int lights[2]{}, nodes[2]{};
				std::map<std::string, int> lnames;
				for (int fp = 0; fp < 2; ++fp) {
					std::vector<RE::NiAVObject*> st;
					if (auto* r = pc->Get3D(fp == 0)) st.push_back(r);
					while (!st.empty() && nodes[fp] < 30000) {
						auto* o = st.back();
						st.pop_back();
						if (!o) continue;
						++nodes[fp];
						if (const auto* rt = o->GetRTTI(); rt && rt->name && std::strstr(rt->name, "Light")) {
							++lights[fp];
							++lnames[std::string(rt->name) + " '" + (o->name.empty() ? "" : o->name.c_str()) + "'"];
						}
						if (auto* nd = o->AsNode())
							for (auto& c : nd->GetChildren()) st.push_back(c.get());
					}
				}
				const auto me = pc->CreateRefHandle();
				int artMe = 0, ours = 0, artAll = 0, shMe = 0, shAll = 0, temp = 0, high = 0;
				std::map<std::string, int> arts;
				std::map<RE::BGSArtObject*, int> perArt;
				pl->ForEachModelEffect([&](RE::ModelReferenceEffect* e) {
					if (!e) return RE::BSContainer::ForEachResult::kContinue;
					++artAll;
					if (e->target == me && !e->finished) {
						++artMe;
						++perArt[e->artObject];
						if (e->artObject == g_handArt) ++ours;
						++arts[e->artObject ? std::format("{:08X}", e->artObject->GetFormID()) : std::string("none")];
					}
					return RE::BSContainer::ForEachResult::kContinue;
				});
				pl->ForEachShaderEffect([&](RE::ShaderReferenceEffect* e) {
					if (!e) return RE::BSContainer::ForEachResult::kContinue;
					++shAll;
					if (e->target == me && !e->finished) ++shMe;
					return RE::BSContainer::ForEachResult::kContinue;
				});
				pl->ForEachMagicTempEffect([&](RE::BSTempEffect*) {
					++temp;
					return RE::BSContainer::ForEachResult::kContinue;
				});
				pl->ForEachHighActor([&](RE::Actor*) {
					++high;
					return RE::BSContainer::ForEachResult::kContinue;
				});
				int active = 0;
				if (auto* mt = pc->AsMagicTarget())
					if (auto* l = mt->GetActiveEffectList())
						for (auto* ae : *l)
							if (ae) ++active;
				// Dec 15k: the zz28 log found 47 copies of Underwater Bubbles' puff art (UnderwaterBubbles.esp ARTO 0x82A) on the player,
				// out of the water - they never ended and came back with every save. Any art piled up 8+ times on you is taken off.
				for (auto& kv : perArt) {
					auto* art = kv.first;
					if (!art || art == g_handArt || kv.second < 8) continue;
					int off = 0;
					pl->ForEachModelEffect([&](RE::ModelReferenceEffect* e) {
						if (e && e->target == me && e->artObject == art && !e->finished) e->finished = true, ++off;
						return RE::BSContainer::ForEachResult::kContinue;
					});
					logger::info("FlipLightDiag: {} copies of art {:08X} ('{}') were stuck on you - taken off", off, art->GetFormID(), art->GetModel() ? art->GetModel() : "");
				}
				{  // which magic effects are on you, most first (first 4 different lists)
					static int s_ae = 0;
					std::map<std::string, int> by;
					if (auto* mt = pc->AsMagicTarget())
						if (auto* l = mt->GetActiveEffectList())
							for (auto* ae : *l)
								if (auto* mg = ae ? ae->GetBaseObject() : nullptr) ++by[std::format("{:08X} {}", mg->GetFormID(), mg->GetFullName())];
					std::vector<std::pair<int, std::string>> top;
					for (auto& [k, v] : by) top.emplace_back(v, k);
					std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
					std::string t;
					for (std::size_t i = 0; i < top.size() && i < 15; ++i) t += std::format("{}{} x{}", t.empty() ? "" : ", ", top[i].second, top[i].first);
					static std::string s_lastTop;
					if (t != s_lastTop && s_ae < 4) {
						++s_ae;
						s_lastTop = t;
						logger::info("FlipLightDiag: {} kinds of magic effect on you; most: {}", by.size(), t);
					}
				}
				if (ours > 1 || (ours > 0 && !g_mine)) {  // ours left on with Tab down, or piled up
					HandArt(false);
					logger::info("FlipLightDiag: took {} copies of the Tab hand art off the player", ours);
				}
				std::string ln, ar;
				for (auto& [k, v] : lnames) ln += std::format("{}{} x{}", ln.empty() ? "" : ", ", k, v);
				for (auto& [k, v] : arts) ar += std::format("{}{} x{}", ar.empty() ? "" : ", ", k, v);
				const std::string line = std::format("lights on you: 1st person {} / 3rd person {} ({} / {} nodes) [{}] | art on you {} (Tab art {}) [{}] of {} | shader effects on you {} of {} | temp effects {} | active magic effects on you {} | actors in high process {}",
					lights[0], lights[1], nodes[0], nodes[1], ln, artMe, ours, ar, artAll, shMe, shAll, temp, active, high);
				if (line != g_last && g_lines < 80) {
					++g_lines;
					g_last = line;
					logger::info("FlipLightDiag: {}", line);
				}
			}
		}

		// Dec 15p (user: 6-30 fps near walls / shelves since Dec 14, GPU idle, fine while talking; zz32: the game's 6 job threads
		// all inside BetterThirdPersonSelection.dll+734F0): for every object it weighs, every frame, BTPS asks "does this object
		// carry script X?" and answers by walking the Papyrus VM's WHOLE table of attached scripts (attachedScripts: one slot
		// per scripted object in the game) instead of looking the object up - so its cost grows with the save. Its function
		// (BTPS +0x74E10: vm, handle, name -> bool) is sent to ours: the same answer by a hash lookup. Only this exact BTPS
		// build (its first bytes are checked); Native.ini [Fix] BtpsScriptLookup (default 1). Census(): what fills the table.
		namespace BtpsFix {
			bool HasScript(RE::BSScript::Internal::VirtualMachine* a_vm, RE::VMHandle a_h, const RE::BSFixedString* a_name) {
				if (!a_vm || !a_name) return false;
				RE::BSSpinLockGuard g(a_vm->attachedScriptsLock);
				const auto it = a_vm->attachedScripts.find(a_h);
				if (it == a_vm->attachedScripts.end()) return false;
				const auto& arr = it->second;
				for (std::uint32_t i = 0; i < arr.size(); ++i) {
					const auto* o = arr[i].get();
					const auto* t = o ? o->type.get() : nullptr;
					if (t && t->name == *a_name) return true;
				}
				return false;
			}
			bool g_on = false;
			void Install() {
				auto* m = REX::W32::GetModuleHandleA("BetterThirdPersonSelection.dll");
				if (!m) return;
				const auto at = reinterpret_cast<std::uintptr_t>(m) + 0x74E10;
				static constexpr std::uint8_t want[] = { 0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x8D, 0x44, 0x24, 0x48,
					0x4C, 0x89, 0x44, 0x24, 0x28, 0x48, 0x8D, 0x91, 0xA8, 0x93, 0x00, 0x00 };
				if (std::memcmp(reinterpret_cast<const void*>(at), want, sizeof(want)) != 0) {
					logger::info("FlipBtps: BetterThirdPersonSelection.dll is another build - left alone");
					return;
				}
				std::uint8_t jmp[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };  // jmp [rip+0] -> our HasScript
				const auto dst = reinterpret_cast<std::uint64_t>(&HasScript);
				std::memcpy(jmp + 6, &dst, sizeof(dst));
				REL::safe_write(at, jmp, sizeof(jmp));
				g_on = true;
				logger::info("FlipBtps: BTPS's \"has script\" check now looks the object up instead of walking every attached script");
			}
			void Census() {  // once in game: how big the table BTPS walked is, and what fills it
				auto* svm = RE::SkyrimVM::GetSingleton();
				auto* vm = svm ? static_cast<RE::BSScript::Internal::VirtualMachine*>(svm->impl.get()) : nullptr;
				if (!vm) return;
				std::unordered_map<std::string, int> byType;
				int n = 0, missing = 0;
				{
					RE::BSSpinLockGuard g(vm->attachedScriptsLock);
					for (auto& kv : vm->attachedScripts) {
						++n;
						if (!RE::TESForm::LookupByID(static_cast<RE::FormID>(kv.first & 0xFFFFFFFFull))) ++missing;
						for (std::uint32_t i = 0; i < kv.second.size(); ++i)
							if (const auto* o = kv.second[i].get(); o && o->type) ++byType[o->type->name.c_str()];
					}
				}
				std::vector<std::pair<int, std::string>> v;
				for (auto& kv : byType) v.emplace_back(kv.second, kv.first);
				std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
				std::string s;
				for (std::size_t i = 0; i < v.size() && i < 20; ++i) s += std::format("{}{} x{}", i ? ", " : "", v[i].second, v[i].first);
				logger::info("FlipBtps: Papyrus has {} scripted objects ({} not found as forms: aliases / effects / gone){} | most attached scripts: {}", n, missing,
					g_on ? "" : " - BTPS walks all of them for each object it weighs", s);
			}
		}

		// Dec 15m (user: at the laggy spots the GPU drops to 5-20 % busy at 2625 MHz, CPU 6 %, 6-13 fps; fine looking away
		// or at the back of a wall): something on the game's main thread holds every frame. A sampler thread stops the main
		// thread 200 times a second for a few microseconds, notes where it is (and the calls on its stack), lets it go, and
		// every 10 s logs the top places ("FlipProf"). Nothing is allocated or locked while a thread is stopped.
		// Dec 15n (zz31: the game thread waits 85 % of each frame, also when fast; talking to a guard there = full speed):
		// every 10 s also each thread's CPU time (which thread works while the game thread waits), the 3 busiest threads are
		// sampled the same way, and the references within 28 m of you are counted by kind.
		namespace Prof {
			struct MI { void* base; unsigned long size; void* entry; };
			struct RF { unsigned long b, e, u; };
			struct TE { unsigned long size, usage, tid, pid; long base, delta; unsigned long flags; };
			using OpenT = void* (*)(unsigned long, int, unsigned long);
			using DwH = unsigned long (*)(void*);
			using Gtc = int (*)(void*, void*);
			using Rpm = int (*)(void*, const void*, void*, size_t, size_t*);
			using Tid = unsigned long (*)();
			using Epm = int (*)(void*, void**, unsigned long, unsigned long*);
			using Gmi = int (*)(void*, void*, MI*, unsigned long);
			using Gmn = unsigned long (*)(void*, void*, char*, unsigned long);
			using Lfe = RF* (*)(std::uint64_t, std::uint64_t*, void*);
			using Snap = void* (*)(unsigned long, unsigned long);
			using T32 = int (*)(void*, TE*);
			using Close = int (*)(void*);
			using Gtt = int (*)(void*, std::uint64_t*, std::uint64_t*, std::uint64_t*, std::uint64_t*);
			using Nqit = long (*)(void*, int, void*, unsigned long, unsigned long*);
			std::atomic<unsigned long> g_main{ 0 };
			std::atomic<int> g_frames{ 0 };
			struct Mod { std::uintptr_t b, e; std::string n; };
			struct Stats {
				std::unordered_map<std::uint64_t, int> self, incl;
				std::unordered_map<int, int> mself, mincl;
				std::unordered_map<std::string, int> wself;
				int n = 0;
				void clear() { self.clear(), incl.clear(), mself.clear(), mincl.clear(), wself.clear(), n = 0; }
			};
			struct Thr { void* h = nullptr; std::uintptr_t start = 0; std::uint64_t cpu = 0; double pct = 0; bool alive = false; };

			void Run() {
				auto* k = REX::W32::GetModuleHandleA("kernel32.dll");
				auto* nt = REX::W32::GetModuleHandleA("ntdll.dll");
				if (!k || !nt) return;
				auto K = [&](const char* s) { return reinterpret_cast<void*>(REX::W32::GetProcAddress(k, s)); };
				auto openT = reinterpret_cast<OpenT>(K("OpenThread"));
				auto susp = reinterpret_cast<DwH>(K("SuspendThread"));
				auto resu = reinterpret_cast<DwH>(K("ResumeThread"));
				auto gtc = reinterpret_cast<Gtc>(K("GetThreadContext"));
				auto rpm = reinterpret_cast<Rpm>(K("ReadProcessMemory"));
				auto epm = reinterpret_cast<Epm>(K("K32EnumProcessModules"));
				auto gmi = reinterpret_cast<Gmi>(K("K32GetModuleInformation"));
				auto gmn = reinterpret_cast<Gmn>(K("K32GetModuleBaseNameA"));
				auto snap = reinterpret_cast<Snap>(K("CreateToolhelp32Snapshot"));
				auto t32f = reinterpret_cast<T32>(K("Thread32First"));
				auto t32n = reinterpret_cast<T32>(K("Thread32Next"));
				auto closeH = reinterpret_cast<Close>(K("CloseHandle"));
				auto gtt = reinterpret_cast<Gtt>(K("GetThreadTimes"));
				auto pidF = reinterpret_cast<Tid>(K("GetCurrentProcessId"));
				auto tidF = reinterpret_cast<Tid>(K("GetCurrentThreadId"));
				auto lfe = reinterpret_cast<Lfe>(REX::W32::GetProcAddress(nt, "RtlLookupFunctionEntry"));
				auto nqit = reinterpret_cast<Nqit>(REX::W32::GetProcAddress(nt, "NtQueryInformationThread"));
				if (!openT || !susp || !resu || !gtc || !rpm || !epm || !gmi || !gmn || !lfe || !snap || !t32f || !t32n || !closeH || !gtt || !pidF || !tidF || !nqit) {
					logger::info("FlipProf: Windows functions missing - off");
					return;
				}
				const unsigned long myPid = pidF(), myTid = tidF();
				std::vector<std::pair<std::uintptr_t, std::string>> waits;  // ntdll wait calls by name
				for (const char* w : { "NtWaitForSingleObject", "NtWaitForMultipleObjects", "NtDelayExecution", "NtWaitForAlertByThreadId",
						 "NtYieldExecution", "NtSignalAndWaitForSingleObject", "NtRemoveIoCompletion", "NtWaitForWorkViaWorkerFactory" })
					if (auto* a = reinterpret_cast<void*>(REX::W32::GetProcAddress(nt, w))) waits.emplace_back(reinterpret_cast<std::uintptr_t>(a), w);
				void* me = reinterpret_cast<void*>(static_cast<std::intptr_t>(-1));
				std::vector<Mod> mods;
				auto load = [&] {
					static void* hm[2048];
					unsigned long need = 0;
					if (!epm(me, hm, sizeof(hm), &need)) return;
					mods.clear();
					for (unsigned i = 0; i < need / sizeof(void*) && i < 2048; ++i) {
						MI mi{};
						char nm[128]{};
						if (gmi(me, hm[i], &mi, sizeof(mi)) && gmn(me, hm[i], nm, 127))
							mods.push_back({ reinterpret_cast<std::uintptr_t>(mi.base), reinterpret_cast<std::uintptr_t>(mi.base) + mi.size, nm });
					}
					std::sort(mods.begin(), mods.end(), [](const Mod& a, const Mod& b) { return a.b < b.b; });
				};
				auto find = [&](std::uintptr_t a) -> int {
					auto it = std::upper_bound(mods.begin(), mods.end(), a, [](std::uintptr_t v, const Mod& m) { return v < m.b; });
					if (it == mods.begin()) return -1;
					--it;
					return a < it->e ? static_cast<int>(it - mods.begin()) : -1;
				};
				auto where = [&](std::uintptr_t a) {
					const int m = find(a);
					return m < 0 ? std::format("{:X}", a) : std::format("{}+{:X}", mods[m].n, a - mods[m].b);
				};
				// a function's start inside its module (0 = no unwind entry)
				auto fstart = [&](std::uintptr_t a, std::uintptr_t& base) -> std::uint64_t {
					std::uint64_t ib = 0;
					auto* f = lfe(a, &ib, nullptr);
					base = static_cast<std::uintptr_t>(ib);
					return f && ib ? f->b : 0;
				};
				// a stack value that a call left behind (the code just before it is a call)
				auto isRet = [&](std::uintptr_t a, std::uint64_t& fb, int& mi) -> bool {
					mi = find(a);
					if (mi < 0) return false;
					std::uintptr_t base = 0;
					fb = fstart(a, base);
					if (!fb || a < base + fb + 6) return false;
					const auto* p = reinterpret_cast<const std::uint8_t*>(a);
					if (p[-5] == 0xE8) return true;                                                    // call rel32
					if (p[-6] == 0xFF && ((p[-5] & 0x38) == 0x10) && ((p[-5] & 0xC7) == 0x05 || (p[-5] & 0xC0) == 0x80)) return true;  // call [rip+d32] / [r+d32]
					if (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10 && (p[-2] & 0xC0) == 0x40) return true;  // call [r+d8]
					if (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10 && ((p[-1] & 0xC0) == 0xC0 || (p[-1] & 0xC0) == 0x00)) return true;  // call r / [r]
					return false;
				};
				load();
				alignas(16) static unsigned char ctx[1232];
				static std::uint64_t stk[1024];  // 8 KB of the stopped stack
				std::vector<std::uint64_t> seen;
				std::vector<int> seenM;
				seen.reserve(256);
				seenM.reserve(64);
				// stop one thread, note where it is, let it go, count it
				auto sample = [&](void* h, Stats& st) {
					std::memset(ctx, 0, sizeof(ctx));
					*reinterpret_cast<unsigned long*>(ctx + 0x30) = 0x100001;  // CONTEXT_CONTROL
					std::uintptr_t rip = 0, rsp = 0;
					size_t got = 0;
					if (susp(h) == static_cast<unsigned long>(-1)) return;
					if (gtc(h, ctx)) {
						rip = static_cast<std::uintptr_t>(*reinterpret_cast<std::uint64_t*>(ctx + 0xF8));
						rsp = static_cast<std::uintptr_t>(*reinterpret_cast<std::uint64_t*>(ctx + 0x98));
						if (!rpm(me, reinterpret_cast<const void*>(rsp), stk, sizeof(stk), &got)) {
							got = 0;
							if (rpm(me, reinterpret_cast<const void*>(rsp), stk, 2048, &got)) got = 2048;
						}
					}
					resu(h);
					if (!rip) return;
					++st.n;
					std::string wname;
					for (auto& w : waits)
						if (rip >= w.first && rip < w.first + 0x20) wname = w.second;
					const int m0 = find(rip);
					std::uintptr_t b0 = 0;
					const std::uint64_t f0 = m0 >= 0 ? fstart(rip, b0) : 0;
					const std::uint64_t key0 = m0 < 0 ? 0xFFFFFFFFull : (static_cast<std::uint64_t>(m0) << 32) | (f0 ? f0 : ((rip - mods[m0].b) & ~0xFFull) | 0x80000000ull);
					++st.self[key0];
					if (m0 >= 0) ++st.mself[m0];
					if (!wname.empty()) ++st.wself[wname];
					seen.clear();
					seenM.clear();
					if (m0 >= 0) seenM.push_back(m0);
					for (size_t i = 0; i < got / 8; ++i) {
						std::uint64_t fb = 0;
						int mi = -1;
						if (!isRet(static_cast<std::uintptr_t>(stk[i]), fb, mi)) continue;
						const std::uint64_t key = (static_cast<std::uint64_t>(mi) << 32) | fb;
						if (std::find(seen.begin(), seen.end(), key) == seen.end() && seen.size() < 256) seen.push_back(key);
						if (std::find(seenM.begin(), seenM.end(), mi) == seenM.end() && seenM.size() < 64) seenM.push_back(mi);
					}
					for (auto kk : seen) ++st.incl[kk];
					for (auto mm : seenM) ++st.mincl[mm];
				};
				auto nm = [&](std::uint64_t kk) {
					if (kk == 0xFFFFFFFFull) return std::string("?");
					const auto mi = static_cast<size_t>(kk >> 32);
					const auto off = kk & 0x7FFFFFFFull;
					return mi < mods.size() ? std::format("{}+{:X}{}", mods[mi].n, off, (kk & 0x80000000ull) ? "~" : "") : std::string("?");
				};
				auto top = [&](auto& mp, int cnt, int n, auto namer) {
					std::vector<std::pair<int, std::remove_cvref_t<decltype(mp.begin()->first)>>> v;
					for (auto& kv : mp) v.emplace_back(kv.second, kv.first);
					std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
					std::string s;
					for (int i = 0; i < cnt && i < static_cast<int>(v.size()); ++i)
						s += std::format("{}{} {}%", i ? ", " : "", namer(v[i].second), v[i].first * 100 / std::max(n, 1));
					return s;
				};
				auto mname = [&](int mi) { return mi >= 0 && mi < static_cast<int>(mods.size()) ? mods[mi].n : std::string("?"); };
				auto wn = [](const std::string& s) { return s; };
				// every thread of the game: handle, start address, CPU time
				std::unordered_map<unsigned long, Thr> thr;
				auto scan = [&] {
					for (auto& kv : thr) kv.second.alive = false;
					void* s = snap(0x4, 0);  // TH32CS_SNAPTHREAD
					if (!s || s == reinterpret_cast<void*>(static_cast<std::intptr_t>(-1))) return;
					TE te{};
					te.size = sizeof(TE);
					for (int ok = t32f(s, &te); ok; ok = t32n(s, &te)) {
						if (te.pid != myPid || te.tid == myTid) continue;
						auto& t = thr[te.tid];
						t.alive = true;
						if (!t.h) {
							t.h = openT(0x0002 | 0x0008 | 0x0040 | 0x0800, 0, te.tid);
							std::uint64_t sa = 0;
							if (t.h && nqit(t.h, 9, &sa, sizeof(sa), nullptr) == 0) t.start = static_cast<std::uintptr_t>(sa);  // ThreadQuerySetWin32StartAddress
						}
						te.size = sizeof(TE);
					}
					closeH(s);
					std::erase_if(thr, [&](auto& kv) {
						if (kv.second.alive) return false;
						if (kv.second.h) closeH(kv.second.h);
						return true;
					});
				};
				auto cpuOf = [&](Thr& t) -> std::uint64_t {
					std::uint64_t c = 0, x = 0, kt = 0, ut = 0;
					return t.h && gtt(t.h, &c, &x, &kt, &ut) ? kt + ut : t.cpu;
				};
				scan();
				for (auto& kv : thr) kv.second.cpu = cpuOf(kv.second);
				void* hMain = nullptr;
				unsigned long hid = 0;
				Stats mainSt;
				std::vector<std::pair<unsigned long, Stats>> hot;  // the busiest threads of the last 10 s, sampled now
				int frames0 = g_frames.load(), logs = 0, tick = 0;
				auto t0 = std::chrono::steady_clock::now(), tload = t0;
				for (;;) {
					std::this_thread::sleep_for(std::chrono::milliseconds(5));
					const auto id = g_main.load();
					if (!id) continue;
					if (id != hid) {
						hMain = openT(0x0002 | 0x0008 | 0x0040, 0, id);  // suspend/resume, get context, query
						hid = id;
					}
					if (hMain) sample(hMain, mainSt);
					if (!hot.empty()) {
						auto& hs = hot[static_cast<size_t>(tick++) % hot.size()];
						if (auto it = thr.find(hs.first); it != thr.end() && it->second.h) sample(it->second.h, hs.second);
					}
					const auto now = std::chrono::steady_clock::now();
					if (now - t0 < std::chrono::seconds(10) || mainSt.n < 50) continue;
					const double secs = std::chrono::duration<double>(now - t0).count();
					const int fr = g_frames.load();
					auto tname = [&](unsigned long tid) {
						auto it = thr.find(tid);
						return std::format("{}{}({})", tid == id ? "GAME " : "", tid, it != thr.end() ? where(it->second.start) : std::string("?"));
					};
					// CPU per thread over the window
					scan();
					std::vector<std::pair<double, unsigned long>> busy;
					for (auto& kv : thr) {
						const auto c = cpuOf(kv.second);
						kv.second.pct = (c >= kv.second.cpu ? static_cast<double>(c - kv.second.cpu) : 0.0) / (secs * 1e7) * 100.0;
						kv.second.cpu = c;
						busy.emplace_back(kv.second.pct, kv.first);
					}
					std::sort(busy.begin(), busy.end(), [](auto& a, auto& b) { return a.first > b.first; });
					std::string bs;
					double all = 0;
					for (auto& b : busy) all += b.first;
					for (size_t i = 0; i < busy.size() && i < 12; ++i) bs += std::format("{}{} {:.0f}%", i ? ", " : "", tname(busy[i].second), busy[i].first);
					logger::info("FlipProf: {:.0f} s, {:.1f} fps, {} threads, all CPU {:.0f}% of one core | busiest: {}", secs, (fr - frames0) / secs, thr.size(), all, bs);
					logger::info("FlipProf: GAME thread {} samples, waiting: {} | now: {} | on the stack: {}", mainSt.n, mainSt.wself.empty() ? std::string("-") : top(mainSt.wself, 3, mainSt.n, wn), top(mainSt.self, 6, mainSt.n, nm), top(mainSt.incl, 14, mainSt.n, nm));
					for (auto& hs : hot)
						if (hs.second.n >= 10)
							logger::info("FlipProf: thread {} {} samples, waiting: {} | modules now: {} | now: {} | modules on the stack: {} | on the stack: {}", tname(hs.first), hs.second.n,
								hs.second.wself.empty() ? std::string("-") : top(hs.second.wself, 3, hs.second.n, wn), top(hs.second.mself, 5, hs.second.n, mname), top(hs.second.self, 8, hs.second.n, nm),
								top(hs.second.mincl, 10, hs.second.n, mname), top(hs.second.incl, 16, hs.second.n, nm));
					// next window: the 3 busiest other threads
					hot.clear();
					for (auto& b : busy) {
						if (b.second == id || b.first < 5.0) continue;
						hot.emplace_back(b.second, Stats{});
						if (hot.size() >= 3) break;
					}
					mainSt.clear();
					frames0 = fr, t0 = now;
					if (++logs % 6 == 0 && now - tload > std::chrono::seconds(55)) load(), tload = now;
				}
			}
			// references within 28 m of you by kind, every 10 s (main thread)
			void Refs() {
				static double s_next = 0.0;
				const double t = Now();
				if (t < s_next) return;
				s_next = t + 10.0;
				auto* pc = RE::PlayerCharacter::GetSingleton();
				auto* tes = RE::TES::GetSingleton();
				if (!pc || !tes || !pc->Is3DLoaded()) return;
				int n = 0, with3D = 0, disabled = 0;
				std::unordered_map<RE::FormID, int> byBase;
				std::unordered_map<int, int> byType;
				tes->ForEachReferenceInRange(pc, 2000.f, [&](RE::TESObjectREFR* r) {
					if (!r) return RE::BSContainer::ForEachResult::kContinue;
					++n;
					if (r->Get3D()) ++with3D;
					if (r->IsDisabled()) ++disabled;
					if (auto* b = r->GetBaseObject()) ++byBase[b->GetFormID()], ++byType[static_cast<int>(b->GetFormType())];
					return RE::BSContainer::ForEachResult::kContinue;
				});
				std::vector<std::pair<int, RE::FormID>> v;
				for (auto& kv : byBase) v.emplace_back(kv.second, kv.first);
				std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
				std::string s;
				for (size_t i = 0; i < v.size() && i < 10; ++i) {
					auto* f = RE::TESForm::LookupByID(v[i].second);
					s += std::format("{}{:08X} '{}' x{}", i ? ", " : "", v[i].second, f ? f->GetName() : "", v[i].first);
				}
				std::vector<std::pair<int, int>> vt;
				for (auto& kv : byType) vt.emplace_back(kv.second, kv.first);
				std::sort(vt.begin(), vt.end(), [](auto& a, auto& b) { return a.first > b.first; });
				std::string st;
				for (size_t i = 0; i < vt.size() && i < 8; ++i) st += std::format("{}type {} x{}", i ? ", " : "", vt[i].second, vt[i].first);
				logger::info("FlipProf: {} references within 28 m ({} drawn, {} disabled) | kinds: {} | most: {}", n, with3D, disabled, st, s);
			}
			void Tick() {
				++g_frames;
				Refs();
				static bool s_started = false;
				if (s_started) return;
				s_started = true;
				BtpsFix::Census();
				auto* k = REX::W32::GetModuleHandleA("kernel32.dll");
				auto tid = k ? reinterpret_cast<Tid>(REX::W32::GetProcAddress(k, "GetCurrentThreadId")) : nullptr;
				if (!tid) return;
				g_main = tid();
				std::thread(Run).detach();
				logger::info("FlipProf: sampling the main thread (id {})", g_main.load());
			}
		}

		// ---- low health ----------------------------------------------------------------------------------------------
		namespace Edge {
			float g_low = 0.0f;     // Dec 13 (user: no red around the screen at low health): 0..1 how badly hurt
			double g_beat = -10.0;  // the last heartbeat (Low::Tick)
		}
		namespace Low {
			RE::BGSSoundDescriptorForm *g_beatA = nullptr, *g_beatB = nullptr;
			RE::TESImageSpaceModifier* g_imod = nullptr;
			RE::BSSoundHandle g_snd;
			int g_kind = 0;
			double g_pulse = 0.0, g_last = 0.0;
			float g_prev = 1.0f, g_shock = 0.0f, g_cut = 22000.0f;
			using HurtFn = void (*)(float);
			HurtFn g_cam = nullptr;
			bool g_camLooked = false;

			float LogLerp(float a, float b, float t) { return std::exp(std::log(a) + (std::log(b) - std::log(a)) * std::clamp(t, 0.0f, 1.0f)); }

			void Tick() {
				auto* pc = PC();
				if (!pc) return;
				const double now = Now();
				const float dt = static_cast<float>(std::clamp(now - g_last, 0.0, 0.1));
				g_last = now;
				const bool dead = pc->IsDead();
				const float hp = dead ? 1.0f : Pct(RE::ActorValue::kHealth);
				const float h = std::clamp((g_lowAt - hp) / std::max(0.05f, g_lowAt - 0.05f), 0.0f, 1.0f);
				if (!dead && ((g_prev - hp >= 0.12f && hp < 0.5f) || (g_prev >= 0.25f && hp < 0.25f))) g_shock = 1.0f;
				g_prev = hp;
				g_shock = std::max(0.0f, g_shock - dt / 4.5f);

				const int kind = h <= 0.0f ? 0 : (h > 0.66f ? 2 : 1);
				if (kind != g_kind) {
					g_kind = kind;
					if (g_snd.IsValid()) g_snd.FadeOutAndRelease(400);
					g_snd = RE::BSSoundHandle{};
					if (auto* d = kind == 2 ? g_beatB : kind == 1 ? g_beatA : nullptr) {
						RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(g_snd, d);
						g_snd.Play();
					}
				}
				if (g_snd.IsValid()) g_snd.SetVolume(0.35f + 0.65f * h);
				if (h > 0.0f && now >= g_pulse) {
					if (g_imod) RE::ImageSpaceModifierInstanceForm::Trigger(g_imod, 0.3f + 0.7f * h, nullptr);
					Edge::g_beat = now;
					g_pulse = now + 1.0 - 0.35 * h;
				}
				Edge::g_low = h;
				FlipAudioRing(std::max(0.3f * h, g_shock));  // Dec 13 (user): faint ear ringing when badly hurt, louder after a heavy blow
				float target = h > 0.0f ? LogLerp(5000.0f, 900.0f, h) : 22000.0f;
				target = std::min(target, LogLerp(22000.0f, 350.0f, std::sqrt(g_shock)));
				g_cut = target < g_cut ? target : g_cut + (target - g_cut) * std::min(1.0f, dt * 1.5f);  // drops at once, comes back slowly
				FlipAudioMuffle(g_cut, 1.0f - 0.35f * std::max(h * 0.6f, g_shock));
				if (!g_camLooked) {
					g_camLooked = true;
					if (auto* m = REX::W32::GetModuleHandleA("FLIP_CameraLife.dll")) g_cam = reinterpret_cast<HurtFn>(REX::W32::GetProcAddress(m, "FLIP_CL_Hurt"));
					logger::info("FlipStatsHud: Camera Life hurt shake {}", g_cam ? "found" : "not found");
				}
				if (g_cam) g_cam(std::max(h, g_shock * 0.8f));
			}
		}

		// ---- the screen's edges: a quick red blink for something harmful, a warm gold glow for something good -------
		// A Scaleform overlay (like the eyelids), so it sits over Improved Camera's view and over the low-health pulse
		// (that one is an image-space effect): a harmful blink always shows, even at low health.
		namespace Edge {
			double g_t0 = -10.0;
			int g_kind = 0;  // 1 harmful, 2 good

			bool Make(RE::GFxMovieView* mv) {
				if (!Clip(mv, "_root", "FLIP_Edge", 31000)) return false;
				const auto r = mv->GetVisibleFrameRect();
				const double L = r.left, T = r.top, W = r.right - r.left, H = r.bottom - r.top;
				for (int k = 0; k < 2; ++k) {
					const std::string n = k ? "gold" : "red", p = "_root.FLIP_Edge." + n;
					GV c;
					if (!Clip(mv, "_root.FLIP_Edge", n, k + 1) || !Get(mv, p, c)) continue;
					const double col = static_cast<double>(k ? 0xF2C060 : 0xB01010);
					GV colors, alphas, ratios, m;
					mv->CreateArray(&colors);
					mv->CreateArray(&alphas);
					mv->CreateArray(&ratios);
					const double a[3] = { 0.0, k ? 25.0 : 40.0, k ? 70.0 : 92.0 }, q[3] = { 135.0, 205.0, 255.0 };
					for (int i = 0; i < 3; ++i) {
						colors.PushBack(GV(col));
						alphas.PushBack(GV(a[i]));
						ratios.PushBack(GV(q[i]));
					}
					mv->CreateObject(&m);
					m.SetMember("matrixType", GV("box"));
					m.SetMember("x", GV(L));
					m.SetMember("y", GV(T));
					m.SetMember("w", GV(W));
					m.SetMember("h", GV(H));
					m.SetMember("r", GV(0.0));
					GV args[5] = { GV("radial"), colors, alphas, ratios, m };
					c.Invoke("beginGradientFill", nullptr, args, 5);
					Call(c, "moveTo", { GV(L), GV(T) });
					Call(c, "lineTo", { GV(L + W), GV(T) });
					Call(c, "lineTo", { GV(L + W), GV(T + H) });
					Call(c, "lineTo", { GV(L), GV(T + H) });
					Call(c, "lineTo", { GV(L), GV(T) });
					Call(c, "endFill");
					Set(mv, p + "._visible", GV(false));
				}
				return true;
			}

			void Flash(int a_kind) {
				g_kind = a_kind;
				g_t0 = Now();
			}

			void Tick(RE::GFxMovieView* mv, double a_now) {
				GV c;
				if (!Get(mv, "_root.FLIP_Edge", c) && !Make(mv)) return;
				const double t = a_now - g_t0;
				double red = 0.0, gold = 0.0;
				if (g_kind == 1) red = t < 0.06 ? t / 0.06 : t < 0.11 ? 1.0 : std::max(0.0, 1.0 - (t - 0.11) / 0.45);
				else if (g_kind == 2) gold = t < 0.15 ? t / 0.15 : std::max(0.0, 1.0 - (t - 0.15) / 0.9);
				if (g_low > 0.0f) {  // Dec 13: a steady red rim that thumps with each heartbeat (the image-space pulse doesn't show under ENB)
					const double b = a_now - g_beat;
					const double thump = b < 0.08 ? b / 0.08 : std::exp(-(b - 0.08) / 0.3);
					red = std::max(red, static_cast<double>(g_low) * (0.35 + 0.35 * thump));
				}
				Set(mv, "_root.FLIP_Edge.red._visible", GV(red > 0.0));
				Set(mv, "_root.FLIP_Edge.red._alpha", GV(red * 100.0));
				Set(mv, "_root.FLIP_Edge.gold._visible", GV(gold > 0.0));
				Set(mv, "_root.FLIP_Edge.gold._alpha", GV(gold * 100.0));
			}
		}

		// ---- a new timed effect on you (seen 4x a second): harmful -> red blink + blur pulse + a fizzle, good -> gold glow
		// + the shrine blessing chime. The same spell's effect counts again only after 10 s without it (no spam from DoTs).
		namespace Watch {
			std::unordered_map<std::uint64_t, double> g_seen;
			double g_next = 0.0, g_lastScan = 0.0, g_flash = 0.0;
			bool g_seeded = false;
			RE::BGSSoundDescriptorForm *g_bad = nullptr, *g_good = nullptr;

			void Play(RE::BGSSoundDescriptorForm* a_d) {
				if (!a_d) return;
				RE::BSSoundHandle h;
				RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(h, a_d);
				h.Play();
			}

			void Tick(double a_now) {
				if (a_now < g_next) return;
				if (a_now - g_lastScan > 2.0) {  // a load / a long menu: learn what's there without a fuss
					g_seen.clear();
					g_seeded = false;
				}
				g_lastScan = a_now;
				g_next = a_now + 0.25;
				auto* list = PC()->AsMagicTarget()->GetActiveEffectList();
				if (!list) return;
				int bad = 0, good = 0;
				for (auto* ae : *list) {
					if (!Shown(ae) || ae->duration < 3.0f) continue;  // Dec 11b: only effects the game itself lists, 3 s and longer
					auto* base = ae->GetBaseObject();
					if (ae->spell) {
						const auto ty = ae->spell->GetSpellType();
						if (ty == RE::MagicSystem::SpellType::kAbility || ty == RE::MagicSystem::SpellType::kDisease) continue;
					}
					const std::uint64_t key = (static_cast<std::uint64_t>(ae->spell ? ae->spell->GetFormID() : 0) << 32) | base->GetFormID();
					const auto it = g_seen.find(key);
					const bool fresh = it == g_seen.end() || a_now - it->second > 10.0;
					g_seen[key] = a_now;
					if (fresh && g_seeded) ++(base->IsDetrimental() ? bad : good);
				}
				g_seeded = true;
				std::erase_if(g_seen, [a_now](const auto& kv) { return a_now - kv.second > 30.0; });
				if ((bad || good) && a_now - g_flash < 3.0) return;  // one blink per 3 s at most
				if (bad || good) g_flash = a_now;
				if (bad) {
					Edge::Flash(1);
					Play(g_bad);
					if (Low::g_imod) RE::ImageSpaceModifierInstanceForm::Trigger(Low::g_imod, 0.55f, nullptr);
					Low::g_pulse = a_now + 0.8;  // the low-health pulse waits, so the blink reads on its own
				} else if (good) {
					Edge::Flash(2);
					Play(g_good);
				}
			}
		}

		// ---- animated hand swaps (Dec 12n) ---------------------------------------------------------------------------
		// User: "we are unable to play unequip animations and equip animations when we are swapping between items... in
		// combat... first we unequip, then we have the other thing getting in our hand". The game has draw and sheathe
		// animations (Weapon Styles gives each kind its own) but nothing for a swap while drawn - the model just pops. So a
		// hand item (weapon, shield, torch) equipped while drawn, outside menus, is held back: put away with the game's
		// sheathe, equipped once sheathed, then drawn again. Native.ini [Swap] Animated=false turns it off.
		namespace Swap {
			enum class S { kIdle, kStart, kSheathe, kDraw };
			S g_s = S::kIdle;
			double g_t = 0.0;
			bool g_on = true, g_bypass = false;
			RE::TESBoundObject* g_obj = nullptr;
			RE::ExtraDataList* g_xl = nullptr;
			const RE::BGSEquipSlot* g_slot = nullptr;
			std::int32_t g_count = 1;
			bool g_snd = true;
			std::mutex g_lock;  // the hook can run off the main thread (scripts)

			bool BothHands(RE::TESForm* a_f) {  // a weapon that takes both hands
				auto* w = a_f ? a_f->As<RE::TESObjectWEAP>() : nullptr;
				return w && (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || w->IsBow() || w->IsCrossbow());
			}
			bool HandItem(RE::TESBoundObject* a_o) {
				if (auto* w = a_o->As<RE::TESObjectWEAP>()) return !w->IsBound();
				if (auto* a = a_o->As<RE::TESObjectARMO>()) return a->IsShield();
				return a_o->Is(RE::FormType::Light);
			}
			// ---- one hand only (Dec 12s, first person, a small test set) ----------------------------------------------
			// The game's own swap draw drives BOTH arms (its mask), and CFPAO's clips for it are full draws, so the other
			// hand dropped and came back. Here: the changing arm alone puts the old item away / reaches down on the GPMA
			// one-arm layer (OAR clip picked by FLIP_HandSwap = plan code), the swap happens with that hand at the hip, then
			// the game's swap draw plays a one-arm copy of CFPAO's draw (OAR, FLIP_HandSwap == 50). Other combos: as before.
			namespace Hand {
				RE::TESGlobal* g_glob = nullptr;  // FLIP - Vitals.esp 0x803 FLIP_HandSwap
				bool g_on = true;
				struct Plan {
					int code = 0;
					bool left = false, un = false;
					float hide = -1.0f, swap = 0.0f, end = 0.0f;  // seconds into the layer clip: hide the old item, equip / unequip, drop the layer
					float show = 0.0f;  // Dec 13 v3: the new item is shown again here (its draw's weaponDraw)
				};
				Plan g_plan;
				int g_phase = 0;  // 0 idle, 1 layer playing, 2 layer dropped (blending out)
				double g_t0 = 0.0;
				bool g_hidden = false, g_done = false;
				int g_stopTries = 0;
				// Dec 13 v4 (user: thrust frames, shield draws missing, frozen player, a hand stuck in the swap pose): the one-arm layer
				// now does the whole job - old item away, equip / unequip at the hip with the layer still on, the new item's draw, settle
				// into SIGMA's idle - and is dropped only at `end` (anim/swaps_all3.py). FLIP_HandSwap keeps the code the whole time.
				// Codes: 100 + 10 old + new right, 200 + 10 old + new left (shield 5, empty 0); new = 0: put away (unequip).
				struct PlanRow { int code; bool left; float hide, swap, end; };
				constexpr PlanRow kPlans[] = {
					{ 110, false, 0.797f, 0.897f, 1.067f }, { 111, false, 1.130f, 1.230f, 2.600f }, { 112, false, 1.130f, 1.230f, 2.600f },
					{ 113, false, 1.130f, 1.230f, 2.567f }, { 114, false, 1.130f, 1.230f, 2.567f }, { 120, false, 0.797f, 0.897f, 1.067f },
					{ 121, false, 1.130f, 1.230f, 2.600f }, { 122, false, 1.130f, 1.230f, 2.600f }, { 123, false, 1.130f, 1.230f, 2.567f },
					{ 124, false, 1.130f, 1.230f, 2.567f }, { 130, false, 0.763f, 0.863f, 1.033f }, { 131, false, 1.097f, 1.197f, 2.567f },
					{ 132, false, 1.097f, 1.197f, 2.567f }, { 133, false, 1.097f, 1.197f, 2.533f }, { 134, false, 1.097f, 1.197f, 2.533f },
					{ 140, false, 0.763f, 0.863f, 1.033f }, { 141, false, 1.097f, 1.197f, 2.567f }, { 142, false, 1.097f, 1.197f, 2.567f },
					{ 143, false, 1.097f, 1.197f, 2.533f }, { 144, false, 1.097f, 1.197f, 2.533f }, { 201, true, 0.430f, 0.530f, 1.333f },
					{ 202, true, 0.430f, 0.530f, 1.333f }, { 203, true, 0.430f, 0.530f, 1.333f }, { 204, true, 0.430f, 0.530f, 1.333f },
					{ 205, true, 0.430f, 0.530f, 2.067f }, { 210, true, 0.397f, 0.497f, 1.100f }, { 211, true, 0.730f, 0.830f, 1.633f },
					{ 212, true, 0.730f, 0.830f, 1.633f }, { 213, true, 0.730f, 0.830f, 1.633f }, { 214, true, 0.730f, 0.830f, 1.633f },
					{ 215, true, 0.730f, 0.830f, 2.367f }, { 220, true, 0.397f, 0.497f, 1.100f }, { 221, true, 0.730f, 0.830f, 1.633f },
					{ 222, true, 0.730f, 0.830f, 1.633f }, { 223, true, 0.730f, 0.830f, 1.633f }, { 224, true, 0.730f, 0.830f, 1.633f },
					{ 225, true, 0.730f, 0.830f, 2.367f }, { 230, true, 0.397f, 0.497f, 1.100f }, { 231, true, 0.730f, 0.830f, 1.633f },
					{ 232, true, 0.730f, 0.830f, 1.633f }, { 233, true, 0.730f, 0.830f, 1.633f }, { 234, true, 0.730f, 0.830f, 1.633f },
					{ 235, true, 0.730f, 0.830f, 2.367f }, { 240, true, 0.397f, 0.497f, 1.100f }, { 241, true, 0.730f, 0.830f, 1.633f },
					{ 242, true, 0.730f, 0.830f, 1.633f }, { 243, true, 0.730f, 0.830f, 1.633f }, { 244, true, 0.730f, 0.830f, 1.633f },
					{ 245, true, 0.730f, 0.830f, 2.367f }, { 250, true, 0.900f, 0.997f, 1.600f }, { 251, true, 0.900f, 1.330f, 2.133f },
					{ 252, true, 0.900f, 1.330f, 2.133f }, { 253, true, 0.900f, 1.330f, 2.133f }, { 254, true, 0.900f, 1.330f, 2.133f },
					{ 255, true, 0.900f, 1.330f, 2.867f }
				};
				int Kind(RE::TESForm* a_f) {  // 0 empty, 1 sword, 2 dagger, 3 war axe, 4 mace, 5 shield, 6 torch, 7 compass, -1 anything else
					if (!a_f) return 0;
					if (a_f->Is(RE::FormType::Light)) return a_f == g_compass ? 7 : a_f == g_sigil ? -1 : 6;
					if (auto* w = a_f->As<RE::TESObjectWEAP>())
						return w->IsOneHandedSword() ? 1 : w->IsOneHandedDagger() ? 2 : w->IsOneHandedAxe() ? 3 : w->IsOneHandedMace() ? 4 : -1;
					if (auto* a = a_f->As<RE::TESObjectARMO>(); a && a->IsShield()) return 5;
					return -1;
				}
				bool Take(int a_code, bool a_un) {
					for (const auto& p : kPlans)
						if (a_code && p.code == a_code) {
							g_plan = { a_code, p.left, a_un, p.hide, p.swap, p.end, p.swap + 0.1f };
							return true;
						}
					return false;
				}
				// Dec 13 v3 (user: "use the same sheathe / unsheathe the game plays on R, per hand"): the changing arm plays the
				// LEFT / RIGHT arm of SIGMA's own sheathe of the old item, then of its own draw of the new one, real speed
				// (anim/handsplit_v3.py). Right sword / mace only; per Stances perk (H M L N). Codes: left 5000 + 100 right +
				// 10 old + new (0 empty 1 sword 4 mace 5 shield 6 torch 7 compass), right 4000 + 100 left-weapon + 10 old + new.
				// Dec 13b: the plan timings (hide / swap / show / end, seconds into each clip; Tab up: hide + end, Tab down: show +
				// end) are read from Data/SKSE/Plugins/EquipmentDurability/FLIP_HandSwaps.txt ("code stance hide swap show end" per
				// line, written by anim/handsplit_v3.py with the clips) - no file: the v3 swaps are off, the older ones play.
				struct PlanRow3 { int code = 0; int st = 0; float hide = -1.0f, swap = 0.0f, show = 0.0f, end = 0.0f; };
				std::unordered_map<int, PlanRow3> g_plans3;  // code * 10 + stance
				bool g_plans3Read = false;
				void Read3() {
					g_plans3Read = true;
					std::ifstream f("Data/SKSE/Plugins/EquipmentDurability/FLIP_HandSwaps.txt");
					PlanRow3 p;
					while (f >> p.code >> p.st >> p.hide >> p.swap >> p.show >> p.end) g_plans3[p.code * 10 + p.st] = p;
					logger::info("FlipSwap: {} one-arm plans (each arm's own sheathe -> draw) from FLIP_HandSwaps.txt", g_plans3.size());
				}
				int Stance(RE::PlayerCharacter* a_pc) {  // 0 High, 1 Mid, 2 Low, 3 Neutral (no stance perk)
					static RE::BGSPerk* p[3] = { nullptr, nullptr, nullptr };
					static bool once = false;
					if (!once) {
						once = true;
						if (auto* dh = RE::TESDataHandler::GetSingleton())
							for (int i = 0; i < 3; ++i) p[i] = dh->LookupForm<RE::BGSPerk>(0x42518 + i, "Stances - Dynamic Weapon Movesets SE.esp");
					}
					for (int i = 0; i < 3; ++i)
						if (p[i] && a_pc->HasPerk(p[i])) return i;
					return 3;
				}
				const PlanRow3* Find3(int a_code, int a_st) {
					if (!g_plans3Read) Read3();
					const auto it = g_plans3.find(a_code * 10 + a_st);
					return it == g_plans3.end() ? nullptr : &it->second;
				}
				bool Take3(RE::PlayerCharacter* a_pc, int a_code, bool a_un) {
					const auto* p = Find3(a_code, Stance(a_pc));
					if (!p) return false;
					g_plan = { a_code, a_code >= 5000, a_un, p->hide, p->swap, p->end, p->show };
					return true;
				}
				bool V3(int k) { return k == 0 || k == 1 || k == 4 || k == 5 || k == 6 || k == 7; }
				bool FirstPerson() {
					auto* cam = RE::PlayerCamera::GetSingleton();
					return g_on && g_glob && cam && cam->IsInFirstPerson();
				}
				bool Pick(RE::PlayerCharacter* a_pc, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams& a_p) {
					if (!FirstPerson()) return false;
					const int nw = Kind(a_obj), l = Kind(a_pc->GetEquippedObject(true)), r = Kind(a_pc->GetEquippedObject(false));
					const bool left = nw == 5 || nw == 6 || nw == 7 || (a_p.equipSlot && a_p.equipSlot->GetFormID() == 0x13F43);  // LeftHand slot
					if (r >= 1 && r <= 4) {  // v3: SIGMA's own sheathe -> draw on the changing arm (Dec 13b: dagger / war axe too)
						if (!left && nw >= 1 && nw <= 4 && l >= 0 && Take3(a_pc, 4000 + 100 * (l >= 1 && l <= 4) + 10 * r + nw, false)) return true;
						if (left && nw >= 1 && V3(l) && V3(nw) && Take3(a_pc, 5000 + 100 * r + 10 * l + nw, false)) return true;
					}
					// Dec 14g (user: "the shield ... appear and disappear out of thin air", log: no swap at all after the right weapon
					// was put away): right hand empty -> the left arm still does its own put-away / draw (the sword set's left arm)
					if (r == 0 && left && nw >= 1 && V3(l) && V3(nw) && Take3(a_pc, 5100 + 10 * l + nw, false)) return true;
					int code = 0;
					if (!left && r >= 1 && r <= 4 && nw >= 1 && nw <= 4 && l >= 0 && l <= 5) code = 100 + 10 * r + nw;
					else if (left && nw >= 1 && nw <= 5 && l >= 0 && r >= 1 && r <= 4) code = 200 + 10 * l + nw;
					return Take(code, false);  // torch / spell / staff / two-handed / fists: the game's own swap, as before
				}
				bool UnPick(RE::PlayerCharacter* a_pc, bool a_left) {  // Dec 13 v4: a hand item put away with the weapon out
					if (!FirstPerson()) return false;
					const int l = Kind(a_pc->GetEquippedObject(true)), r = Kind(a_pc->GetEquippedObject(false));
					if (r >= 1 && r <= 4) {
						if (!a_left && l >= 0 && Take3(a_pc, 4000 + 100 * (l >= 1 && l <= 4) + 10 * r, true)) return true;
						if (a_left && l >= 1 && V3(l) && Take3(a_pc, 5000 + 100 * r + 10 * l, true)) return true;
					}
					if (r == 0 && a_left && l >= 1 && V3(l) && Take3(a_pc, 5100 + 10 * l, true)) return true;  // Dec 14g: right hand empty
					int code = 0;
					if (!a_left && r >= 1 && r <= 4 && l >= 0) code = 100 + 10 * r;
					else if (a_left && l >= 1 && l <= 5 && r >= 1 && r <= 4) code = 200 + 10 * l;
					return Take(code, true);
				}
				// Dec 13 (user): "locked in that animation state until it's completely cleared, just how we lock the character in
				// Immersive Interactions": no walking, fighting, menus or activating while one hand swaps
				bool g_locked = false;
				void Lock(bool a_on) {
					if (g_locked == a_on) return;
					g_locked = a_on;
					g_swapBusy = a_on;
					using F = RE::ControlMap::UEFlag;
					// Dec 13 v4b (user: "my character comes to a full stop ... he should be able to move freely"): walking stays on.
					// Dec 13 v4d (user: shield put-away also sheathes the right weapon, swaps leave both hands sheathed): turning the
					// FIGHTING controls off makes the game sheathe the weapons at once (Game.DisablePlayerControls abFighting) - that
					// sheathe aborted every swap since zzl5. Only menus and activating wait for the hand now.
					constexpr auto kLock = static_cast<F>(static_cast<std::uint32_t>(F::kMenu) | static_cast<std::uint32_t>(F::kActivate));
					if (auto* cm = RE::ControlMap::GetSingleton()) cm->ToggleControls(kLock, !a_on);
				}
				// Dec 14 (user: Tab showed the shield "out" with the HUD on the palm in front of it): Improved Camera draws the
				// 3rd-person body too, and its shield / weapon hang on the 3rd-person SHIELD / WEAPON nodes - both models are culled
				// Dec 14b (user, third time: "the Tab menu opens with the item still in my hand"): one cull of the node did not
				// hold in Improved Camera's first person. Now the node AND every model on it are culled and shrunk, and the callers
				// repeat it every frame while the item must stay hidden; g_undone counts the frames something showed it again.
				int g_undone = 0;
				int Cull(RE::PlayerCharacter* a_pc, const char* a_node, bool a_on) {
					int n = 0;
					for (bool fp : { true, false })
						if (auto* root = a_pc ? a_pc->Get3D(fp) : nullptr)
							if (auto* o = root->GetObjectByName(a_node)) {
								if (a_on && fp && !o->GetAppCulled()) ++g_undone;
								o->SetAppCulled(a_on);
								if (auto* nd = o->AsNode())
									for (auto& c : nd->GetChildren())
										if (c) {
											c->SetAppCulled(a_on);
											if (a_on) c->local.scale = 0.001f;
											else if (c->local.scale < 0.01f) c->local.scale = 1.0f;
										}
								n += fp ? 1 : 2;
							}
					return n;
				}
				void Hide(RE::PlayerCharacter* a_pc, bool a_on) {  // the old item's 3D (left items hang on SHIELD, right on WEAPON)
					if (!g_hidden && !a_on) return;
					g_hidden = a_on;
					Cull(a_pc, g_plan.left ? "SHIELD" : "WEAPON", a_on);  // on: every frame it is called
				}
			}
			// Dec 13 hand split: Tab on the left arm only (first person = the 1st-person arms; Improved Camera shows those,
			// bEnableThirdPersonArms=0). The GPMA left layer plays FLIP_HandSwap 290 raise (not interruptible; when it loops OAR
			// re-picks) -> 292 hold loop (interruptible) -> 291 lower; then the layer stops (0.5 s blend back to the item's idle)
			// and the item is shown again. OAR: FLIP One Hand Swaps\Tab 290 / 291 / 292.
			namespace Arm {  // Dec 15e: Tab on our arm player (defined below)
				struct Piece;
				bool On();
				const Piece* TabPiece(int a_r, int a_l, int a_st);
				bool TabStart(RE::PlayerCharacter* a_pc, const Piece* a_tab, bool a_sheathed);
				void TabDir(int a_dir);
				double TabHide();
				double TabPos();
				double PieceMark(const Piece* a_p);
				double PieceUp(const Piece* a_p);
			}
			namespace TabArm {
				bool g_on = true;
				bool g_arm = false;  // Dec 15e: this Tab plays on our arm player (reversible at any point)
				int g_phase = 0;  // 1 raise, 2 hold, 3 lower
				double g_t0 = 0.0;
				bool g_hid = false;
				constexpr double kRaise = 0.93, kLower = 0.87, kHideAt = 0.18;
				// Dec 13b (user: "the shield is not getting put away at all ... first my shield got unequipped and then the tab menu
				// came up"): weapon out, right one-handed, left shield / sword / mace / torch / compass -> the raise is that item's
				// own sheathe (left arm), then the healing-spell raise (code 6000 + 100 right + 10 left); the lower is the healing
				// hand going down, then the item's own draw (7000 + ...). The item is hidden at its sheathe moment and shown at
				// its draw moment. Other cases: 290 / 291 as before.
				int g_up = 290, g_down = 291;
				double g_raiseT = kRaise, g_lowerT = kLower, g_hideT = kHideAt, g_showT = kLower;
				// Dec 14e (user: "if I cancel before the animation completes ... my hand will come up, do the action, then go back
				// down - I want it to smoothly transition back"): let go during the raise ->
				//  - item not put away yet (or the plain raise): the layer just lets go, the arm blends back to its idle (phase 4);
				//  - item already away: code 8000 + 100 right + 10 left - an OAR blend from wherever the arm is to the hip, then
				//    the item's own draw (clips "V3 Tab back"), instead of finishing the raise first.
				int g_back = 0;
				double g_backT = 0.0, g_backShow = 0.0;
				void HideLeft(bool a_on) {
					if (!g_hid && !a_on) return;
					const bool edge = g_hid != a_on;
					if (edge && a_on) Hand::g_undone = -1;  // the first cull finds it shown: not counted
					g_hid = a_on;
					const int n = Hand::Cull(PC(), "SHIELD", a_on);  // on: repeated every frame (Tick)
					static int s_n = 0;
					if (edge && s_n++ < 12) logger::info("FlipStatsHud: Tab - left item {} (SHIELD node: 1st person {}, 3rd person {}; shown again by something else on {} frames)", a_on ? "hidden" : "shown", (n & 1) != 0, (n & 2) != 0, a_on ? 0 : Hand::g_undone);
				}
				bool Active() { return g_phase == 1 || g_phase == 2; }
				double RaiseT() { return g_raiseT; }
				bool OnArm() { return g_arm && g_phase != 0; }
				bool Again() {  // Tab pressed again while the hand goes down: it turns round where it is and comes back up
					if (!g_arm || g_phase != 3) return false;
					Arm::TabDir(1);
					g_phase = 1;
					return true;
				}
				double Remaining() { return std::max(0.0, g_raiseT - std::max(0.0, Arm::TabPos())); }
				int Code() { return g_phase == 3 ? g_down : g_phase == 2 ? 292 : g_up; }
				bool Busy() { return g_phase != 0; }
				bool Start() {
					auto* pc = PC();
					auto* cam = RE::PlayerCamera::GetSingleton();
					if (!g_on || !Hand::g_glob || !pc || !cam || !cam->IsInFirstPerson() || g_swapBusy || g_phase != 0) return false;
					g_arm = false;
					// Dec 15h (user: "pressing and holding down tab doesn't work when the weapon is sheathed"): sheathed too - the empty
					// hand's raise (the item stays out of sight; Improved Camera's hidden first-person arm is shown while Tab is up)
					const bool sh = !pc->AsActorState()->IsWeaponDrawn();  // away, or still coming out
					if (Arm::On()) {  // Dec 15e: on our arm player
						const int r0 = Hand::Kind(pc->GetEquippedObject(false)), l0 = Hand::Kind(pc->GetEquippedObject(true));
						// Dec 15i (user: sheathed, the torch / compass Tab was "pretty fast"): those stay in the hand sheathed - their own raise
						const int r = sh ? (r0 >= 1 && r0 <= 4 ? r0 : 1) : (r0 == 0 ? 1 : r0), l = sh && l0 != 6 && l0 != 7 ? 0 : l0;
						const auto* t = r >= 1 && r <= 4 && l >= 0 && (Hand::V3(l) || l == 2 || l == 3) ? Arm::TabPiece(r, l, Hand::Stance(pc)) : nullptr;  // Dec 15i: left dagger / axe too
						if (t && Arm::TabStart(pc, t, sh)) {
							g_arm = true;
							g_up = g_down = 6000 + 100 * r + 10 * l;
							g_raiseT = Arm::PieceUp(t), g_hideT = sh && l == 0 ? 0.0 : Arm::PieceMark(t);
							g_back = 0;
							g_phase = 1;
							g_t0 = Now();
							static int s_a = 0;
							if (s_a++ < 8) logger::info("FlipStatsHud: Tab - left arm on our player ({}; item away at {:.2f} s, hand up at {:.2f} s)", sh ? "weapons sheathed" : "weapons out", g_hideT, g_raiseT);
							return true;
						}
					}
					g_up = 290, g_down = 291, g_raiseT = kRaise, g_lowerT = kLower, g_hideT = kHideAt, g_showT = kLower;
					g_back = 0;
					if (const int r0 = Hand::Kind(pc->GetEquippedObject(false)), r = r0 == 0 ? 1 : r0, l = Hand::Kind(pc->GetEquippedObject(true));  // Dec 14g: right empty = the sword set
						pc->AsActorState()->IsWeaponDrawn() && r >= 1 && r <= 4 && l >= 1 && Hand::V3(l)) {
						const int st = Hand::Stance(pc);
						const auto *u = Hand::Find3(6000 + 100 * r + 10 * l, st), *d = Hand::Find3(7000 + 100 * r + 10 * l, st);
						if (u && d) {
							g_up = u->code, g_down = d->code;
							g_raiseT = u->end, g_hideT = u->hide, g_lowerT = d->end, g_showT = d->show;
							if (const auto* b = Hand::Find3(8000 + 100 * r + 10 * l, st)) g_back = b->code, g_backT = b->end, g_backShow = b->show;
						}
					}
					Hand::g_glob->value = static_cast<float>(g_up);
					pc->SetGraphVariableInt("iGPMAOffsetType", 2);
					if (!pc->NotifyAnimationGraph("OffsetGPMA")) {
						Hand::g_glob->value = 0.0f;
						pc->SetGraphVariableInt("iGPMAOffsetType", 0);
						logger::info("FlipStatsHud: Tab arm layer refused - the sigil is equipped as before");
						return false;
					}
					g_phase = 1;
					g_t0 = Now();
					static int s_n = 0;
					if (s_n++ < 5) logger::info("FlipStatsHud: Tab - left arm layer up (code {}, raise {:.2f} s), nothing equipped", g_up, g_raiseT);
					return true;
				}
				void Lower() {
					if (g_phase != 1 && g_phase != 2) return;
					if (g_arm) {  // Dec 15e: the raise plays backward from where the hand is
						Arm::TabDir(-1);
						g_phase = 3;
						return;
					}
					if (g_phase == 1) {  // Dec 14e: let go before the hand was up
						if (g_up == 290 || Now() - g_t0 < g_hideT) {
							if (auto* pc = PC()) pc->NotifyAnimationGraph("OffsetGPMAStop");
							g_layerFreeAt = Now() + 0.56;
							HideLeft(false);
							g_phase = 4;
							g_t0 = Now();
							return;
						}
						if (g_back) {
							g_down = g_back, g_lowerT = g_backT, g_showT = g_backShow;
							if (Hand::g_glob) Hand::g_glob->value = static_cast<float>(g_down);
							g_phase = 3;
							g_t0 = Now();
							return;
						}
					}
					const double wait = g_phase == 1 ? std::max(0.0, g_raiseT - (Now() - g_t0)) : 0.0;  // the raise can't be cut: lower after it
					// Dec 14d: the raise folders are interruptible now (the hold blends in 0.12 s before the raise ends - at the loop
					// OAR let the raise start over for a few frames: the hand dropped 35 units to the item's idle, zz12 dump), so
					// the lower code is only set once the raise is through (Tick)
					if (Hand::g_glob && wait <= 0.0) Hand::g_glob->value = static_cast<float>(g_down);
					g_phase = 3;
					g_t0 = Now() + wait;
				}
				void Tick() {
					if (g_phase == 0) return;
					auto* pc = PC();
					if (!pc) return;
					if (g_arm) {
						const double p = Arm::TabPos();
						if (p < 0.0) {  // down again (or the arm player let go: sheathe, view change)
							HideLeft(false);
							g_phase = 0;
							g_arm = false;
							return;
						}
						const double h = Arm::TabHide();  // Dec 15h: from the piece playing now (sheathed: hidden all along)
						HideLeft(h >= 0.0 && p >= h);  // the left item: away from its put-away moment on, back below it
						if (g_phase == 1 && p >= g_raiseT - 1e-3) g_phase = 2;
						return;
					}
					const double t = Now() - g_t0;
					if (g_phase == 1) {
						if (t >= g_hideT) HideLeft(true);
						if (t >= g_raiseT - 0.12 && Hand::g_glob) {
							Hand::g_glob->value = 292.0f;  // taken when the raise loops
							g_phase = 2;
						}
					} else if (g_phase == 2) {
						HideLeft(true);  // Dec 14b: held hidden every frame
					} else if (g_phase == 4) {  // Dec 14e: let go early - the layer is blending out (0.5 s), then the code goes
						if (t >= 0.5) {
							if (Hand::g_glob) Hand::g_glob->value = 0.0f;
							pc->SetGraphVariableInt("iGPMAOffsetType", 0);
							g_phase = 0;
						}
					} else if (g_phase == 3) {
						if (t >= 0.0 && Hand::g_glob && Hand::g_glob->value != static_cast<float>(g_down)) Hand::g_glob->value = static_cast<float>(g_down);
						if (t >= 0.0) HideLeft(t < g_showT || (g_up == 290 && t < g_lowerT));  // v3: the item comes back at its draw moment
						if (t >= g_lowerT - 0.2) {  // Dec 14g: 0.2 s early, so the blend-out ends before the clip wraps
							g_layerFreeAt = Now() + 0.56;
							pc->NotifyAnimationGraph("OffsetGPMAStop");
							HideLeft(false);
							if (Hand::g_glob) Hand::g_glob->value = 0.0f;
							pc->SetGraphVariableInt("iGPMAOffsetType", 0);
							g_phase = 0;
						}
					}
				}
			}
			// Dec 14e (user: with Tab up "the compass's UI is still visible"): the compass stays equipped while Tab hides it
			bool LeftHidden() { return TabArm::g_hid || (Hand::g_hidden && Hand::g_plan.left); }
			struct Pend {
				RE::TESBoundObject* obj = nullptr;
				RE::ExtraDataList* xl = nullptr;
				const RE::BGSEquipSlot* slot = nullptr;
				std::int32_t count = 1;
				bool snd = true, un = false;
			};
			Pend g_pend;  // pressed during a one-hand swap: done (through the hooks again) once it is over
			bool g_un = false;  // the held-back call is a put-away
			double g_compassUntil = -1.0;  // SHIELD hidden till then (CompassTick)
			const RE::BGSEquipSlot* Slot(bool a_left) {
				static auto* l = RE::TESForm::LookupByID<RE::BGSEquipSlot>(0x13F43);
				static auto* r = RE::TESForm::LookupByID<RE::BGSEquipSlot>(0x13F42);
				return a_left ? l : r;
			}
			void EquipNow(RE::PlayerCharacter* a_pc) {  // under g_lock; g_bypass keeps the hooks from taking it again
				g_bypass = true;
				if (g_obj && g_un) {
					auto* xl = WornList(g_obj, Hand::g_plan.left ? RE::ExtraDataType::kWornLeft : RE::ExtraDataType::kWorn);
					RE::ActorEquipManager::GetSingleton()->UnequipObject(a_pc, g_obj, xl, 1, Slot(Hand::g_plan.left), false, false, g_snd, false, nullptr);
				} else if (g_obj) {
					if (g_obj == g_compass) g_compassUntil = Now() + 0.35;
					RE::ActorEquipManager::GetSingleton()->EquipObject(a_pc, g_obj, g_xl, g_count, g_slot, false, false, g_snd, false);
				}
				g_bypass = false;
				g_obj = nullptr;
				g_un = false;
			}
			// Dec 14d - the cause of "the hands and the shield just disappear / jump" at every equip (zz12 frame dump): after an
			// equip the game runs its own draw, the weapon state is 'drawing' for ~0.3 s, and Improved Camera treats that as "weapon
			// not out": it shrinks the 1st-person upper arms to 0.001 (both, or only the right one when the left holds a torch /
			// compass) and shows the 3rd-person arms instead - so for those ~10 frames our one-arm animation was invisible and the
			// body's arms popped in. The bone sizes of both skeletons are noted right before the equip; while the state is
			// 'drawing' they are put back every frame (Improved Camera writes before this runs, the world update comes after).
			// Dec 15f (user: "the model's position wasn't moving as much, but the textures on the model were", much less with
			// DLSS / frame generation off): NiAVObject::Update moves world into previousWorld before it works out the new world.
			// The game's own update this frame had already done that (previous = what was drawn last frame), so our second
			// update gave every arm node this frame's GAME pose as its "previous" one - the motion vectors the upscaler and frame
			// generation follow became (our pose - the game's pose): the arms stood still but their textures were dragged about
			// every frame. Updates of ours now put the previous transforms back (what was really drawn last frame).
			// Dec 15g (user: zz22 buzzed even more, the Tab hand too): which "previous" transforms our updates leave - 0 the body's
			// own previous one times where the node sat against the body last frame (default), 1 as Update leaves them (zz21b),
			// 2 put back to what they were before our update (zz22). '[' in game switches.
			// Dec 15j: 0 = the arms as zz23 + PrevFix over the whole first-person model (default), 1 = the arms only (zz23-26),
			// 2 = plain updates (zz21b).
			int g_motion = 0;
			void UpdateKeepPrev(RE::NiAVObject* a_o) {  // Dec 15j: a plain update - PrevFix sets every previous transform at the frame's end
				if (!a_o) return;
				RE::NiUpdateData ud{};
				a_o->Update(ud);
			}
			// Dec 15j (user: with frame generation "the equipment is sort of jumping and buzzing ... other things ... don't ever have
			// these"): the game's own nodes end each frame with previous = where they were drawn the frame before. Ours did not
			// always: item models shown again after a hide (Hand::Cull shrinks them to 0.001 and culls them - shown, they "grew" in
			// one frame), models attached mid-swap, Improved Camera's arm shrink undone by Guard with a plain update. So after all
			// of ours ran, every node of the first-person model gets previous = its world as drawn last frame - like the game's -
			// and a node new, hidden, or grown / shrunk in one frame gets none (no motion). '[' mode 0 (1: arms only, 2: plain)
			namespace PrevFix {
				struct Last {
					RE::NiTransform w;
					const char* name = nullptr;
					bool hid = false;
				};
				std::unordered_map<RE::NiAVObject*, Last> g_last, g_now;
				RE::NiAVObject* g_root = nullptr;
				double g_logAt = 0.0;
				int g_fixed = 0, g_fresh = 0, g_lines = 0;
				float g_big = 0.0f;
				std::string g_bigName;
				void Pass(RE::PlayerCharacter* a_pc) {  // main thread, the frame's last thing of ours
					auto* cam = RE::PlayerCamera::GetSingleton();
					auto* root = g_motion == 0 && a_pc && cam && cam->IsInFirstPerson() ? a_pc->Get3D(true) : nullptr;
					if (root != g_root) {
						g_last.clear();
						g_root = root;
					}
					if (!root) return;
					g_now.clear();
					g_now.reserve(g_last.size() + 64);
					static std::vector<std::pair<RE::NiAVObject*, bool>> st;
					st.clear();
					st.emplace_back(root, false);
					while (!st.empty() && g_now.size() < 8192) {
						auto* o = st.back().first;
						const bool up = st.back().second;
						st.pop_back();
						if (!o) continue;
						const bool hid = up || o->GetAppCulled();
						const char* nm = o->name.c_str();
						const auto it = g_last.find(o);
						const bool known = it != g_last.end() && it->second.name == nm;
						bool fresh = !known || hid || it->second.hid;
						if (!fresh) {
							const float s0 = it->second.w.scale, s1 = o->world.scale;
							if (s0 < 0.5f * s1 || s1 < 0.5f * s0) fresh = true;  // grown / shrunk in one frame (a hide undone, Improved Camera's arm switch)
						}
						if (fresh) {
							o->previousWorld = o->world;
							if (known && !hid) ++g_fresh;
						} else {
							const float d = o->previousWorld.translate.GetDistance(it->second.w.translate);
							if (d > 0.01f) {
								++g_fixed;
								if (d > g_big) g_big = d, g_bigName = nm ? nm : "";
							}
							o->previousWorld = it->second.w;
						}
						g_now[o] = Last{ o->world, nm, hid };
						if (auto* nd = o->AsNode())
							for (auto& c : nd->GetChildren()) st.emplace_back(c.get(), hid);
					}
					g_last.swap(g_now);
					const double now = Now();
					if (now >= g_logAt) {
						if ((g_fixed || g_fresh) && g_lines < 80) {
							++g_lines;
							logger::info("FlipPrev: last 2 s - {} node-frames had a wrong previous place (biggest {:.1f} units, '{}'), {} shown / grown / attached given no motion", g_fixed, g_big, g_bigName, g_fresh);
						}
						g_logAt = now + 2.0, g_fixed = g_fresh = 0, g_big = 0.0f;
						g_bigName.clear();
					}
				}
			}
			namespace Guard {
				struct Kept {
					RE::NiPointer<RE::NiAVObject> o;
					float s;
				};
				std::vector<Kept> g_keep;
				RE::NiAVObject* g_roots[2] = { nullptr, nullptr };
				int g_frames = 0, g_bones = 0;
				void Snap(RE::PlayerCharacter* a_pc) {
					g_keep.clear();
					g_frames = g_bones = 0;
					for (int fp = 0; fp < 2; ++fp) {
						auto* root = a_pc->Get3D(fp != 0);
						g_roots[fp] = root;
						std::vector<RE::NiAVObject*> st;
						if (root) st.push_back(root);
						while (!st.empty()) {
							auto* o = st.back();
							st.pop_back();
							if (!o) continue;
							if (!o->name.empty() && std::strncmp(o->name.c_str(), "NPC ", 4) == 0) g_keep.push_back({ RE::NiPointer<RE::NiAVObject>(o), o->local.scale });
							if (auto* nd = o->AsNode())
								for (auto& c : nd->GetChildren()) st.push_back(c.get());
						}
					}
				}
				void Hold(RE::PlayerCharacter* a_pc) {
					if (g_keep.empty() || a_pc->Get3D(true) != g_roots[1] || a_pc->Get3D(false) != g_roots[0]) return;  // a rebuilt model: leave it
					int n = 0;
					for (auto& k : g_keep)
						if (k.o->local.scale != k.s) {
							k.o->local.scale = k.s;
							UpdateKeepPrev(k.o.get());  // Dec 15f
							++n;
						}
					if (n) ++g_frames, g_bones = std::max(g_bones, n);
				}
				void Done(int a_code) {
					static int s_n = 0;
					if (g_frames && s_n++ < 40) logger::info("FlipSwap: code {} - Improved Camera's switch to the body's arms (weapon state 'drawing' after the equip) undone on {} frames, {} bones", a_code, g_frames, g_bones);
					g_keep.clear();
					g_frames = 0;
				}
			}
			// ---- our own arm player (Dec 14h) ------------------------------------------------------------------------------
			// User: "both the hands are independent ... a completely modular animation system instead of Skyrim's janky old one";
			// the game's graph has ONE layer clip for the arms (one arm at a time, restarts, wraps, fixed blends). The bone test
			// (zz15: the left forearm turned here every frame stayed "bent, holding still") showed a bone written in Step reaches
			// the screen - so each arm gets its own player. It reads the pieces our clips were built from, uncompressed
			// (FLIP_ArmPoses.bin: 26 bones a side, 30 fps; AWAY of the old item, DRAW of the new one from the hip) and writes the
			// arm chain over the game's pose every frame: away -> the real equip at the hip -> draw -> a 0.35 s blend back.
			// The user's rules: the other hand is free; a new pick for the same hand while it is going down / down just replaces
			// what comes up; once the last pick is already coming up, the hand goes back down from where it is and the new one
			// comes up; picking the item that is still in the hand calls the swap off. Native.ini [Swap] ArmPlayer.
			namespace Arm {
				struct Piece {
					int n = 0, side = 0;
					float mark = 0.0f, mark2 = -1.0f;  // away: hide time; draw: show time; mark2 (v3): right draw - the game's WeaponDraw; Tab - hand up
					std::vector<float> d;  // n * bones * 7: pos x y z, quat x y z w
				};
				struct Bone {
					RE::NiPoint3 p;
					float q[4]{ 0.0f, 0.0f, 0.0f, 1.0f };
				};
				std::vector<std::string> g_bone[2];
				std::vector<Piece> g_piece;
				std::unordered_map<std::uint32_t, int> g_key;
				bool g_on = true, g_loaded = false;
				double g_codeUntil = -1.0, g_guardUntil = -1.0, g_last = 0.0;
				std::uint32_t Key(int a_side, int a_kind, int a_a, int a_item, int a_st) { return static_cast<std::uint32_t>(a_side | a_kind << 1 | a_a << 4 | a_item << 8 | a_st << 12); }
				void Load() {
					g_loaded = true;
					std::ifstream f("Data/SKSE/Plugins/EquipmentDurability/FLIP_ArmPoses.bin", std::ios::binary);
					char mg[4]{};
					std::uint32_t ver = 0, np = 0, nk = 0;
					std::uint16_t nb[2]{};
					f.read(mg, 4);
					f.read(reinterpret_cast<char*>(&ver), 4);
					f.read(reinterpret_cast<char*>(&nb[0]), 2);
					f.read(reinterpret_cast<char*>(&nb[1]), 2);
					f.read(reinterpret_cast<char*>(&np), 4);
					f.read(reinterpret_cast<char*>(&nk), 4);
					if (!f || std::memcmp(mg, "FARM", 4) != 0 || (ver != 2 && ver != 3) || nb[0] == 0 || nb[0] > 64 || nb[1] == 0 || nb[1] > 64 || np > 4096 || nk > 8192) {
						logger::info("FlipArm: FLIP_ArmPoses.bin not found / not ours - the layer clips play as before");
						return;
					}
					for (int s = 0; s < 2; ++s)
						for (int i = 0; i < nb[s]; ++i) {
							std::uint8_t n = 0;
							f.read(reinterpret_cast<char*>(&n), 1);
							std::string nm(n, '\0');
							f.read(nm.data(), n);
							g_bone[s].push_back(nm);
						}
					for (std::uint32_t i = 0; i < nk; ++i) {
						std::uint8_t k[6]{};
						std::uint16_t pid = 0;
						f.read(reinterpret_cast<char*>(k), 6);
						f.read(reinterpret_cast<char*>(&pid), 2);
						g_key[Key(k[0], k[1], k[2], k[3], k[4])] = pid;
					}
					g_piece.resize(np);
					for (auto& p : g_piece) {
						std::uint16_t n = 0, side = 0;
						f.read(reinterpret_cast<char*>(&n), 2);
						f.read(reinterpret_cast<char*>(&side), 2);
						f.read(reinterpret_cast<char*>(&p.mark), 4);
						if (ver >= 3) f.read(reinterpret_cast<char*>(&p.mark2), 4);
						if (!f || side > 1 || n == 0) break;
						p.n = n, p.side = side;
						p.d.resize(static_cast<std::size_t>(n) * nb[side] * 7);
						f.read(reinterpret_cast<char*>(p.d.data()), static_cast<std::streamsize>(p.d.size() * 4));
					}
					if (!f) {
						g_piece.clear();
						logger::info("FlipArm: FLIP_ArmPoses.bin is cut short - the layer clips play as before");
						return;
					}
					int tabs = 0;
					for (const auto& kv : g_key) tabs += ((kv.first >> 1) & 7) == 2 ? 1 : 0;
					logger::info("FlipArm: {} pieces, {} keys ({} Tab raises), {} + {} bones - each arm plays on its own", np, nk, tabs, nb[0], nb[1]);
				}
				// Dec 15i (user: "do the rest of the one-handed items as well"): a left dagger / war axe moves like a left sword - every
				// left weapon's away / draw / Tab is the LEFT arm of the right weapon's dual-wield clip (handsplit_v3: only the right
				// kind and the left group pick it), so they play the sword's pieces
				bool LV(int k) { return Hand::V3(k) || k == 2 || k == 3; }
				const Piece* Find(int a_side, int a_kind, int a_a, int a_item, int a_st) {
					if (a_side == 0 && (a_item == 2 || a_item == 3)) a_item = 1;
					const auto it = g_key.find(Key(a_side, a_kind, a_a, a_item, a_st));
					return it != g_key.end() && it->second < static_cast<int>(g_piece.size()) && g_piece[it->second].n > 0 ? &g_piece[it->second] : nullptr;
				}
				// Dec 15 (user: "when one animation is happening, the other always breaks ... make both of them completely separate
				// entities"): the zz18b frame dump showed why - at every equip the game starts its own equip clip on the WHOLE body
				// (both arms ~20-30 units, the spine 4-7 up), and so far only the arm that swaps was ours. Now, from the first
				// press until the game has settled again, we own BOTH arms: the swapping arm plays its pieces, the other one
				// holds the pose it had, and both hang on the spine as it was when the first arm started (kept in the
				// camera's frame) - whatever the game plays underneath is never seen. Once no arm swaps, the game's equip clip
				// is over and its swap code cleared, both arms blend back to the game together in 0.4 s.
				struct Xf {
					RE::NiMatrix3 R;
					RE::NiPoint3 T;
					float S = 1.0f;
				};
				RE::NiMatrix3 MM(const RE::NiMatrix3& a_a, const RE::NiMatrix3& a_b) {
					RE::NiMatrix3 r;
					for (int i = 0; i < 3; ++i)
						for (int j = 0; j < 3; ++j) r.entry[i][j] = a_a.entry[i][0] * a_b.entry[0][j] + a_a.entry[i][1] * a_b.entry[1][j] + a_a.entry[i][2] * a_b.entry[2][j];
					return r;
				}
				RE::NiMatrix3 MT(const RE::NiMatrix3& a_a) {
					RE::NiMatrix3 r;
					for (int i = 0; i < 3; ++i)
						for (int j = 0; j < 3; ++j) r.entry[i][j] = a_a.entry[j][i];
					return r;
				}
				RE::NiPoint3 MV(const RE::NiMatrix3& a_a, const RE::NiPoint3& a_v) {
					return { a_a.entry[0][0] * a_v.x + a_a.entry[0][1] * a_v.y + a_a.entry[0][2] * a_v.z,
						a_a.entry[1][0] * a_v.x + a_a.entry[1][1] * a_v.y + a_a.entry[1][2] * a_v.z,
						a_a.entry[2][0] * a_v.x + a_a.entry[2][1] * a_v.y + a_a.entry[2][2] * a_v.z };
				}
				Xf Of(const RE::NiTransform& a_t) { return { a_t.rotate, a_t.translate, a_t.scale }; }
				Xf Id() {
					Xf r;
					for (int i = 0; i < 3; ++i)
						for (int j = 0; j < 3; ++j) r.R.entry[i][j] = i == j ? 1.0f : 0.0f;
					r.T = {};
					return r;
				}
				Xf Mul(const Xf& a_a, const Xf& a_b) { return { MM(a_a.R, a_b.R), a_a.T + MV(a_a.R, a_b.T * a_a.S), a_a.S * a_b.S }; }  // parent * local
				Xf Inv(const Xf& a_a) {
					Xf r;
					r.R = MT(a_a.R);
					r.S = a_a.S != 0.0f ? 1.0f / a_a.S : 1.0f;
					r.T = MV(r.R, a_a.T * -1.0f) * r.S;
					return r;
				}
				RE::NiTransform ToT(const Xf& a_x) {
					RE::NiTransform t;
					t.rotate = a_x.R;
					t.translate = a_x.T;
					t.scale = a_x.S;
					return t;
				}
				struct Player {
					// 0 the game's, 1 away (old item down), 2 draw (new item up), 3 blending back to the game, 4 held by us,
					// 5 follows Tab's layer (left, older Tab), 6 Tab on our player (left)
					int side = 0, state = 0, bound = -1;  // bound: the side its bones are
					// Dec 15e (user: mid-swap picks made "the shield just disappear ... the models just swap immediately"; "the
					// animation which just happened can be reversed directly"): every motion is a piece played at pos / dir, so
					// any of them can turn round where it is - a new pick while the new item comes up plays that draw BACK to the
					// hip, then the newest pick comes up; the item still in hand pressed again plays the away back up
					const Piece *away = nullptr, *draw = nullptr, *cur = nullptr, *tab = nullptr;  // draw: the pick's; cur: the draw playing
					bool rev = false, curRev = false, curUn = false;  // that draw plays backwards (left put-away: hip -> empty hand); curUn: it brings no item
					double pos = 0.0, equipAt = 0.0, began = 0.0;
					int dir = 1;
					bool equipped = false, hidden = false, un = false, snd = true, follow = false;
					RE::TESBoundObject* obj = nullptr;
					RE::TESBoundObject* sndObj = nullptr;  // Dec 15e: its equip sound plays when its draw is done (never if called off)
					RE::TESForm* oldObj = nullptr;
					RE::ExtraDataList* xl = nullptr;
					const RE::BGSEquipSlot* slot = nullptr;
					std::int32_t count = 1;
					int code = 0, oldKind = 0, picks = 0;
					float w = 0.0f, wRel = 1.0f;  // how much of the arm is ours (vs the game's); w when the blend back began
					double t0 = 0.0, relDur = 0.4;
					std::vector<Bone> hold, home, from, shown;  // held pose; pose before this swap (call-off); crossfade start; last written (ours)
					double fadeT0 = 0.0, fadeDur = 0.0, fadeOffAt = -1.0;
					std::vector<Bone> fadeOff;  // Dec 15e: the old pose's offset from the new motion, taken on the fade's first frame
					bool tabPick = false, tabDown = false;  // Dec 15g: a left pick waits for Tab's hand to come down to the hip
					const Piece* tabAway = nullptr;  // Tab with an empty left hand: the empty hand's way to the hip
					const Piece* holdP = nullptr;    // Dec 15o: Tab's healing hold loop while Tab stays up (kind 3)
					double holdT = 0.0;
					std::unordered_map<RE::NiAVObject*, Xf> rel;  // Dec 15g: each node against the body, as drawn last frame
					// Dec 15h (user: holding Tab, then drawing the weapon "shouldn't change the left hand position or make it sway"): during
					// Tab the left arm hangs on the camera as at its start (not on the body the draw / sheathe clips swing); tabSh: Tab began
					// sheathed (the empty hand's raise); forced: first-person arm bones Improved Camera had shrunk, shown while Tab is up
					bool tabVis = false, tabSh = false, anchored = false;
					Xf camK;
					RE::NiAVObject* uarm = nullptr;
					std::vector<std::pair<RE::NiAVObject*, float>> forced;
					std::vector<RE::NiAVObject*> node, chain;  // chain: the clavicle's parent up to (not incl.) the root
					RE::NiAVObject *root = nullptr, *cam = nullptr, *hand = nullptr;
					RE::NiPoint3 hp, hv;  // the hand after our write, in the camera's frame (pop check)
					bool have = false;
					double worst = 0.0;
				};
				Player g_p[2];
				bool g_sess = false, g_cap = false, g_relOk[2]{}, g_spineNew = false;
				Xf g_rel[2];  // each clavicle's parent (the spine) as it was when the first arm started
				int g_relN[2]{};  // how many spine nodes (from the clavicle up) are kept
				// Dec 15e (user: "the buzzing is still there ... the biggest thing"): which part of the spine is kept - 0 the spine
				// bones only (Improved Camera / the walk move the nodes above), 1 none (as the game has it), 2 up to the root (zz20).
				// '[' switches in game (corner note), Native.ini [Swap] ArmSpine.
				int g_spine = 0;
				Xf g_camK;  // Dec 15h: the left clavicle's parent against the camera, last seen with the weapon out and no swap
				bool g_camKOk = false;
				double g_sessT0 = 0.0, g_lastEquip = -10.0, g_lastAct = 0.0;
				float g_chainMove[32]{}, g_chainTurn[32]{};  // probe: biggest per-frame change of each spine node (left chain)
				RE::NiTransform g_chainPrev[32]{};
				bool g_chainHave = false;
				bool Busy() { return g_p[0].state != 0 || g_p[1].state != 0; }
				bool Active() { return g_p[0].state == 1 || g_p[0].state == 2 || g_p[1].state == 1 || g_p[1].state == 2; }
				int Code() { return 9000 + (g_p[0].state ? 1 : 0) + (g_p[1].state ? 2 : 0); }
				float Ease(float x) {
					x = std::clamp(x, 0.0f, 1.0f);
					return x * x * (3.0f - 2.0f * x);
				}
				void Mix(Bone& a_out, const Bone& a_a, const Bone& a_b, float a_w) {  // a -> b
					float d = 0.0f;
					for (int i = 0; i < 4; ++i) d += a_a.q[i] * a_b.q[i];
					const float s = d < 0.0f ? -1.0f : 1.0f;
					float n = 0.0f;
					for (int i = 0; i < 4; ++i) {
						a_out.q[i] = a_a.q[i] * (1.0f - a_w) + s * a_b.q[i] * a_w;
						n += a_out.q[i] * a_out.q[i];
					}
					n = n > 1e-12f ? 1.0f / std::sqrt(n) : 1.0f;
					for (int i = 0; i < 4; ++i) a_out.q[i] *= n;
					a_out.p = a_a.p * (1.0f - a_w) + a_b.p * a_w;
				}
				void QMul(float* a_out, const float* a_a, const float* a_b) {  // Hamilton product (x y z w), the same turn order as QToM
					const float x1 = a_a[0], y1 = a_a[1], z1 = a_a[2], w1 = a_a[3], x2 = a_b[0], y2 = a_b[1], z2 = a_b[2], w2 = a_b[3];
					a_out[0] = w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2;
					a_out[1] = w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2;
					a_out[2] = w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2;
					a_out[3] = w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2;
				}
				void MToQ(const RE::NiMatrix3& a_m, float* a_q) {
					const auto& m = a_m.entry;
					float x, y, z, w;
					const float tr = m[0][0] + m[1][1] + m[2][2];
					if (tr > 0.0f) {
						const float s = std::sqrt(tr + 1.0f) * 2.0f;
						w = 0.25f * s, x = (m[2][1] - m[1][2]) / s, y = (m[0][2] - m[2][0]) / s, z = (m[1][0] - m[0][1]) / s;
					} else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
						const float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
						w = (m[2][1] - m[1][2]) / s, x = 0.25f * s, y = (m[0][1] + m[1][0]) / s, z = (m[0][2] + m[2][0]) / s;
					} else if (m[1][1] > m[2][2]) {
						const float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
						w = (m[0][2] - m[2][0]) / s, x = (m[0][1] + m[1][0]) / s, y = 0.25f * s, z = (m[1][2] + m[2][1]) / s;
					} else {
						const float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
						w = (m[1][0] - m[0][1]) / s, x = (m[0][2] + m[2][0]) / s, y = (m[1][2] + m[2][1]) / s, z = 0.25f * s;
					}
					a_q[0] = x, a_q[1] = y, a_q[2] = z, a_q[3] = w;
				}
				RE::NiMatrix3 QToM(const float* a_q) {  // the game keeps a bone's turn as this matrix (checked against the zz12 dump)
					const float x = a_q[0], y = a_q[1], z = a_q[2], w = a_q[3];
					RE::NiMatrix3 r;
					auto& m = r.entry;
					m[0][0] = 1 - 2 * (y * y + z * z), m[0][1] = 2 * (x * y - z * w), m[0][2] = 2 * (x * z + y * w);
					m[1][0] = 2 * (x * y + z * w), m[1][1] = 1 - 2 * (x * x + z * z), m[1][2] = 2 * (y * z - x * w);
					m[2][0] = 2 * (x * z - y * w), m[2][1] = 2 * (y * z + x * w), m[2][2] = 1 - 2 * (x * x + y * y);
					return r;
				}
				void FromNode(Bone& a_b, const RE::NiAVObject* a_n) {
					MToQ(a_n->local.rotate, a_b.q);
					a_b.p = a_n->local.translate;
				}
				void ToNode(RE::NiAVObject* a_n, const Bone& a_b) {
					a_n->local.rotate = QToM(a_b.q);
					a_n->local.translate = a_b.p;
				}
				void GamePose(std::vector<Bone>& a_out, const Player& a_p) {
					a_out.assign(a_p.node.size(), Bone{});
					for (std::size_t i = 0; i < a_p.node.size(); ++i)
						if (a_p.node[i]) FromNode(a_out[i], a_p.node[i]);
				}
				void Sample(std::vector<Bone>& a_out, const Piece& a_p, double a_t) {  // 30 fps, held on its last frame
					const std::size_t nb = a_out.size();
					const double f = std::clamp(a_t * 30.0, 0.0, static_cast<double>(a_p.n - 1));
					const int i0 = static_cast<int>(f), i1 = std::min(i0 + 1, a_p.n - 1);
					const float u = static_cast<float>(f - i0);
					for (std::size_t b = 0; b < nb; ++b) {
						const float *A = &a_p.d[(static_cast<std::size_t>(i0) * nb + b) * 7], *B = &a_p.d[(static_cast<std::size_t>(i1) * nb + b) * 7];
						Bone x, y;
						x.p = RE::NiPoint3(A[0], A[1], A[2]);
						y.p = RE::NiPoint3(B[0], B[1], B[2]);
						for (int k = 0; k < 4; ++k) x.q[k] = A[3 + k], y.q[k] = B[3 + k];
						Mix(a_out[b], x, y, u);
					}
				}
				double Dur(const Piece* a_p) { return a_p ? (a_p->n - 1) / 30.0 : 0.0; }
				double Lead(const Piece* a_draw) { return a_draw && a_draw->mark2 > a_draw->mark ? a_draw->mark2 - a_draw->mark : 0.0; }
				void Show(RE::PlayerCharacter* a_pc, Player& a_p) {
					if (!a_p.hidden) return;
					a_p.hidden = false;
					Hand::Cull(a_pc, a_p.side ? "WEAPON" : "SHIELD", false);
				}
				void Sound(RE::PlayerCharacter* a_pc, RE::TESBoundObject* a_obj, bool a_up) {
					if (a_pc && a_obj) a_pc->PlayPickUpSound(a_obj, a_up, false);
				}
				void Done(Player& a_p, double a_now) {  // its swap is over: it holds the last pose till both arms go back together
					static int s_n = 0;
					if (s_n++ < 60) logger::info("FlipArm: {} arm done in {:.2f} s ({} picks) - holds till the game has settled", a_p.side ? "right" : "left", a_now - a_p.began, a_p.picks);
					a_p.state = 4;
					a_p.obj = nullptr;
				}
				void End(RE::PlayerCharacter* a_pc, double a_now) {  // both arms are the game's again
					static int s_n = 0;
					if (s_n++ < 60) {
						logger::info("FlipArm: both arms back to the game after {:.2f} s (biggest jump of the hand as drawn: left {:.1f}, right {:.1f}; spine mode {})", a_now - g_sessT0, g_p[0].worst, g_p[1].worst, g_spine);
						std::string m;
						const auto& c = g_p[0].chain;
						for (std::size_t i = 0; i < c.size() && i < 32; ++i)
							m += std::format("{}{} {:.2f}/{:.1f}", i ? ", " : "", c[i]->name.c_str(), g_chainMove[i], g_chainTurn[i]);
						logger::info("FlipArm: spine nodes, biggest move / turn in one frame meanwhile (units / deg): {}", m);
					}
					const bool out = a_pc->AsActorState()->GetWeaponState() == RE::WEAPON_STATE::kDrawn;
					for (auto& p : g_p) {
						Show(a_pc, p);
						p.state = 0, p.obj = nullptr, p.sndObj = nullptr, p.have = false, p.follow = false;
						p.rel.clear(), p.tabPick = false;
						if (!out)
							for (auto& f : p.forced) {  // Dec 15h: the weapon is away - the shrunk arm goes back to Improved Camera
								f.first->local.scale = f.second;
								UpdateKeepPrev(f.first);
							}
						p.forced.clear();
						p.tabVis = p.tabSh = p.anchored = false;
					}
					g_sess = false;
					::FlipArmShared::g_busy = false;
					if (!Hand::g_phase) {
						Hand::Lock(false);
						g_swapBusy = false;
					}
				}
				void DoEquip(RE::PlayerCharacter* a_pc, Player& a_p, double a_now, RE::WEAPON_STATE a_ws) {  // under g_lock; g_bypass keeps the hooks out
					a_p.equipped = true;
					if (!a_p.obj) return;
					if (a_ws == RE::WEAPON_STATE::kDrawn) Guard::Snap(a_pc);  // the arms as they are with the weapon out
					g_guardUntil = a_now + 1.5;
					if (Hand::g_glob && !TabArm::Busy() && !Tab::Active()) {  // picks the game's equip clip underneath (unseen now); Tab's own code stays
						Hand::g_glob->value = static_cast<float>(a_p.code);
						g_codeUntil = a_now + 1.2;
					}
					g_lastEquip = a_now;
					// Dec 15e (user: the sounds come out of sync, a called-off swap should make none, "the torch full equip sound ...
					// only after the torch has been equipped"): no sound at the equip itself - a left item's equip sound plays when
					// its draw is done; a right weapon's draw sound is the game's equip clip's (its WeaponDraw - the equip is timed so
					// it lines up with our draw); a put-away's sound plays here, at the hip
					g_bypass = true;
					if (a_p.un) {
						auto* x = WornList(a_p.obj, a_p.side ? RE::ExtraDataType::kWorn : RE::ExtraDataType::kWornLeft);
						RE::ActorEquipManager::GetSingleton()->UnequipObject(a_pc, a_p.obj, x, 1, Slot(a_p.side == 0), false, false, false, false, nullptr);
						if (a_p.snd && a_p.side == 0) Sound(a_pc, a_p.obj, false);
					} else {
						RE::ActorEquipManager::GetSingleton()->EquipObject(a_pc, a_p.obj, a_p.xl, a_p.count, a_p.slot, false, false, false, false);
						a_p.sndObj = a_p.snd && a_p.side == 0 ? a_p.obj : nullptr;
					}
					g_bypass = false;
				}
				void Open(double a_now) {  // an arm starts: a session (the other arm held from the next frame on)
					if (!g_sess) {
						g_sess = true;
						g_sessT0 = a_now;
						g_relOk[0] = g_relOk[1] = false;
						g_chainHave = false;
						for (auto& m : g_chainMove) m = 0.0f;
						for (auto& m : g_chainTurn) m = 0.0f;
						for (auto& p : g_p) p.worst = 0.0, p.have = false;
					}
					g_cap = true;
					g_lastAct = a_now;
					::FlipArmShared::g_busy = true;
				}
				double EquipPos(const Player& a_p) {  // when (seconds into the away) the real equip happens
					if (!a_p.away) return 0.5;
					const double hip = Dur(a_p.away) + 0.1;
					if (a_p.un || !a_p.obj) return hip;
					return std::max(a_p.away->mark >= 0.0f ? static_cast<double>(a_p.away->mark) : 0.0, hip - Lead(a_p.draw));  // right sword: its draw sound lines up
				}
				void Start(RE::PlayerCharacter* a_pc, Player& a_p, int a_side, const Piece* a_away, const Piece* a_draw, bool a_rev, RE::TESBoundObject* a_obj, RE::ExtraDataList* a_xl, const RE::BGSEquipSlot* a_slot, std::int32_t a_count, bool a_snd, bool a_un, int a_oldKind, int a_code) {
					const double now = Now();
					const bool held = a_p.state == 3 || a_p.state == 4 || a_p.state == 5;  // starts from our pose (else from the game's: w 0 -> 1)
					if (held) {
						a_p.home = a_p.shown;
						a_p.from = a_p.shown, a_p.fadeT0 = now, a_p.fadeDur = 0.2;
					} else {
						a_p.home.clear();
						a_p.from.clear();
						a_p.fadeDur = 0.0;
						a_p.w = 0.0f;
					}
					if (!a_away) a_p.from.clear();  // empty hand: Play eases from the pose it has (held or the game's)
					a_p.follow = false;
					a_p.side = a_side, a_p.state = 1, a_p.away = a_away, a_p.draw = a_draw, a_p.rev = a_rev, a_p.cur = nullptr;
					a_p.pos = 0.0, a_p.dir = 1, a_p.began = a_p.t0 = now;
					a_p.equipped = a_p.hidden = false, a_p.un = a_un, a_p.snd = a_snd;
					a_p.obj = a_obj, a_p.xl = a_xl, a_p.slot = a_slot, a_p.count = a_count, a_p.sndObj = nullptr;
					a_p.oldObj = a_pc->GetEquippedObject(a_side == 0);
					a_p.code = a_code, a_p.oldKind = a_oldKind, a_p.picks = 1;
					a_p.equipAt = EquipPos(a_p);
					Open(now);
					if (a_side == 0) g_swapBusy = true;  // Tab waits for a LEFT swap only. Dec 15: no control lock (it turned the hotkeys off)
				}
				// a new pick for an arm that is swapping: still going down - the newest pick is what comes up; its draw already
				// coming up - that draw plays BACK to the hip from where it is, then the newest pick comes up
				void Again(RE::PlayerCharacter*, Player& a_p, const Piece* a_draw, bool a_rev, RE::TESBoundObject* a_obj, RE::ExtraDataList* a_xl, const RE::BGSEquipSlot* a_slot, std::int32_t a_count, bool a_snd, bool a_un, int a_code) {
					const double now = Now();
					++a_p.picks;
					a_p.obj = a_obj, a_p.xl = a_xl, a_p.slot = a_slot, a_p.count = a_count, a_p.snd = a_snd, a_p.un = a_un, a_p.code = a_code;
					a_p.draw = a_draw, a_p.rev = a_rev;
					a_p.equipped = false;  // the pick waits for the hip
					g_lastAct = now;
					if (a_p.state == 1) {
						a_p.dir = 1;  // a called-off away goes down again
						a_p.equipAt = EquipPos(a_p);
					} else if (a_p.state == 2 && a_p.dir > 0) {
						a_p.dir = -1;
						a_p.sndObj = nullptr;  // that item never got all the way up: no equip sound for it
					}
				}
				// the item still in the hand pressed again: going down -> the away plays back up; its draw going back for another
				// pick -> it comes up again. The swap is called off where the arm is.
				bool Back(RE::PlayerCharacter* a_pc, RE::TESBoundObject* a_obj) {  // under g_lock
					for (auto& p : g_p) {
						if (a_pc->GetEquippedObject(p.side == 0) != a_obj) continue;
						const double now = Now();
						if (p.state == 1 && !p.equipped && a_obj == p.oldObj) {
							if (!p.away) {  // the empty hand's ease: back to where it was
								if (p.home.size() == p.shown.size() && !p.home.empty()) {
									p.from = p.shown, p.fadeT0 = now, p.fadeDur = 0.35;
									p.hold = p.home;
								} else
									p.hold = p.shown;
								Done(p, now);
							} else
								p.dir = -1;
						} else if (p.state == 2 && p.dir < 0 && !p.equipped && p.cur) {
							p.dir = 1;
							if (p.side == 0 && p.snd && !p.curUn) p.sndObj = a_obj;
						} else
							continue;
						p.obj = nullptr;
						p.equipped = true;  // nothing waits for the hip any more
						++p.picks;
						g_lastAct = now;
						return true;
					}
					return false;
				}
				bool Pick(RE::PlayerCharacter* a_pc, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams& a_e) {  // under g_lock
					if (!g_on || !Hand::FirstPerson()) return false;
					if (!g_loaded) Load();
					if (g_piece.empty()) return false;
					const int nw = Hand::Kind(a_obj), l = Hand::Kind(a_pc->GetEquippedObject(true)), r = Hand::Kind(a_pc->GetEquippedObject(false));
					const bool left = nw == 5 || nw == 6 || nw == 7 || (a_e.equipSlot && a_e.equipSlot->GetFormID() == 0x13F43);
					const int st = Hand::Stance(a_pc);
					const std::int32_t cnt = a_e.count > 0 ? a_e.count : 1;
					if (left) {
						auto& p = g_p[0];
						if (p.state == 6) return false;  // Tab has the left arm
						const int rr = r == 0 ? 1 : r;  // right hand empty: the sword set's left arm
						if (nw < 1 || !LV(nw) || rr < 1 || rr > 4) return false;
						const auto* dr = Find(0, 1, rr, nw, st);
						if (!dr) return false;
						if (p.state == 1 || p.state == 2) {
							Again(a_pc, p, dr, false, a_obj, a_e.extraDataList, a_e.equipSlot, cnt, a_e.playEquipSounds, false, 5000 + 100 * rr + 10 * p.oldKind + nw);
							return true;
						}
						const auto* aw = LV(l) ? Find(0, 0, rr, l, st) : nullptr;
						if (!aw) return false;
						Start(a_pc, p, 0, aw, dr, false, a_obj, a_e.extraDataList, a_e.equipSlot, cnt, a_e.playEquipSounds, false, l, 5000 + 100 * rr + 10 * l + nw);
						return true;
					}
					auto& p = g_p[1];
					if (nw < 1 || nw > 4 || l < 0) return false;
					const int g = l >= 1 && l <= 4 ? 1 : 0;
					const auto* dr = Find(1, 1, g, nw, st);
					if (!dr) return false;
					if (p.state == 1 || p.state == 2) {
						Again(a_pc, p, dr, false, a_obj, a_e.extraDataList, a_e.equipSlot, cnt, a_e.playEquipSounds, false, 4000 + 100 * g + 10 * p.oldKind + nw);
						return true;
					}
					const auto* aw = r >= 1 && r <= 4 ? Find(1, 0, g, r, st) : nullptr;
					if (!aw && r != 0) return false;  // right hand empty: no away piece, Play eases it down
					Start(a_pc, p, 1, aw, dr, false, a_obj, a_e.extraDataList, a_e.equipSlot, cnt, a_e.playEquipSounds, false, r, 4000 + 100 * g + 10 * r + nw);
					return true;
				}
				bool UnPick(RE::PlayerCharacter* a_pc, bool a_left, RE::TESBoundObject* a_obj) {  // under g_lock: a hand item put away
					if (!g_on || !Hand::FirstPerson()) return false;
					if (!g_loaded) Load();
					if (g_piece.empty()) return false;
					const int l = Hand::Kind(a_pc->GetEquippedObject(true)), r = Hand::Kind(a_pc->GetEquippedObject(false));
					const int st = Hand::Stance(a_pc);
					auto& p = g_p[a_left ? 0 : 1];
					if (p.state == 6) return false;
					const int rr = r == 0 ? 1 : r, g = l >= 1 && l <= 4 ? 1 : 0;
					const Piece* up = a_left ? Find(0, 0, rr, 0, st) : nullptr;  // empty left hand idle -> hip, played backwards
					if (p.state == 1 || p.state == 2) {
						Again(a_pc, p, up, up != nullptr, a_obj, nullptr, Slot(a_left), 1, true, true, a_left ? 5000 + 100 * rr + 10 * p.oldKind : 4000 + 100 * g + 10 * p.oldKind);
						return true;
					}
					const Piece* aw = nullptr;
					if (a_left && l >= 1 && LV(l) && rr >= 1 && rr <= 4) aw = Find(0, 0, rr, l, st);
					else if (!a_left && r >= 1 && r <= 4 && l >= 0) aw = Find(1, 0, g, r, st);
					if (!aw) return false;
					Start(a_pc, p, a_left ? 0 : 1, aw, up, up != nullptr, a_obj, nullptr, Slot(a_left), 1, true, true, a_left ? l : r, a_left ? 5000 + 100 * rr + 10 * l : 4000 + 100 * g + 10 * r);
					return true;
				}
				// ---- Tab on our player (Dec 15e, user: "the tab cancel and tab back again should be something that can keep happening
				// over and over ... cancel the animation again in half"): the left arm plays the Tab raise forward, a let-go plays
				// it backward from where it is, Tab again turns it forward again - as often as you like
				bool On() { return g_on; }
				const Piece* TabPiece(int a_r, int a_l, int a_st) {
					std::scoped_lock l(g_lock);
					if (!g_on || !Hand::FirstPerson()) return nullptr;
					if (!g_loaded) Load();
					return Find(0, 2, a_r, a_l, a_st);
				}
				double PieceMark(const Piece* a_p) { return a_p ? a_p->mark : -1.0; }
				double PieceUp(const Piece* a_p) { return a_p && a_p->mark2 > 0.0f ? a_p->mark2 : Dur(a_p); }
				bool TabStart(RE::PlayerCharacter*, const Piece* a_tab, bool a_sheathed) {
					std::scoped_lock l(g_lock);
					auto& p = g_p[0];
					if (!a_tab || p.state == 1 || p.state == 2 || p.state == 6) return false;
					const double now = Now();
					const bool held = p.state == 3 || p.state == 4 || p.state == 5;
					if (held) p.from = p.shown, p.fadeT0 = now, p.fadeDur = 0.2;
					else p.from.clear(), p.fadeDur = 0.0, p.w = 0.0f;
					p.home.clear();
					p.follow = false;
					p.side = 0, p.state = 6, p.tab = a_tab, p.pos = 0.0, p.dir = 1, p.began = now;
					p.tabPick = p.tabDown = false;
					p.holdP = nullptr, p.holdT = 0.0;
					p.tabVis = true, p.tabSh = a_sheathed, p.anchored = false;
					p.obj = nullptr, p.sndObj = nullptr, p.picks = 1;
					Open(now);
					return true;
				}
				void TabDir(int a_dir) {
					std::scoped_lock l(g_lock);
					if (g_p[0].state == 6) g_p[0].dir = a_dir, g_p[0].tabDown = a_dir < 0;
				}
				double TabPos() {
					std::scoped_lock l(g_lock);
					return g_p[0].state == 6 ? g_p[0].pos : -1.0;
				}
				double TabHide() {  // the left item's away moment in the Tab piece playing now (-1: none; Tab begun sheathed: 0)
					std::scoped_lock l(g_lock);
					const auto& p = g_p[0];
					if (p.state != 6 || !p.tab) return -1.0;
					return p.tabSh && p.tab->mark < 0.0f ? 0.0 : p.tab->mark;  // sheathed, empty hand's raise: hidden all along
				}
				void NextSpine() {  // '[' in game
					g_spine = (g_spine + 1) % 3;
					g_spineNew = true;
					static const char* kName[3] = { "spine bones kept", "spine as the game has it", "spine kept up to the root" };
					RE::DebugNotification(std::format("FLIP arms: {} ({})", kName[g_spine], g_spine).c_str());
					logger::info("FlipArm: spine mode {} - {}", g_spine, kName[g_spine]);
				}
				void Bind(Player& a_p, RE::NiAVObject* a_root) {
					const auto& names = g_bone[a_p.side];
					if (a_root == a_p.root && a_p.bound == a_p.side && a_p.node.size() == names.size()) return;
					a_p.root = a_root;
					a_p.bound = a_p.side;
					a_p.rel.clear();
					a_p.forced.clear(), a_p.anchored = false;
					a_p.uarm = a_root ? a_root->GetObjectByName(a_p.side ? "NPC R UpperArm [RUar]" : "NPC L UpperArm [LUar]") : nullptr;
					a_p.node.assign(names.size(), nullptr);
					a_p.cam = a_root ? a_root->GetObjectByName("Camera1st [Cam1]") : nullptr;
					a_p.hand = a_root ? a_root->GetObjectByName(a_p.side ? "NPC R Hand [RHnd]" : "NPC L Hand [LHnd]") : nullptr;
					if (a_root)
						for (std::size_t i = 0; i < names.size(); ++i) a_p.node[i] = a_root->GetObjectByName(names[i]);
					a_p.chain.clear();
					if (a_root && !a_p.node.empty() && a_p.node[0])  // Dec 15i: no pose file read yet = no bones (zz24 crashed here on load)
						for (RE::NiAVObject* n = a_p.node[0]->parent; n && n != a_root && a_p.chain.size() < 32; n = n->parent) a_p.chain.push_back(n);
				}
				int SpineN(const Player& a_p) {  // how many nodes above the clavicle the kept spine covers
					if (g_spine == 1) return 0;
					if (g_spine == 2) return static_cast<int>(a_p.chain.size());
					int n = 0;
					while (n < static_cast<int>(a_p.chain.size()) && std::strncmp(a_p.chain[n]->name.c_str(), "NPC Spine", 9) == 0) ++n;
					return n;
				}
				Xf Chain(const Player& a_p, int a_n) {  // those spine nodes as the game has them this frame, from their local transforms
					Xf c = Id();
					for (int i = std::min(a_n, static_cast<int>(a_p.chain.size())) - 1; i >= 0; --i) c = Mul(c, Of(a_p.chain[i]->local));
					return c;
				}
				void Keep(int a_s) {  // note the spine now: from here on the arm hangs on it as it is now
					g_relN[a_s] = SpineN(g_p[a_s]);
					g_rel[a_s] = Chain(g_p[a_s], g_relN[a_s]);
					g_relOk[a_s] = true;
					static bool s_named = false;
					if (!s_named && a_s == 0) {
						s_named = true;
						std::string m;
						for (auto* n : g_p[0].chain) m += std::format("{}{}", m.empty() ? "" : " < ", n->name.c_str());
						logger::info("FlipArm: left clavicle's parents up to the root: {} (spine mode {} keeps {})", m, g_spine, g_relN[0]);
					}
				}
				bool TabLeft() { return TabArm::Busy() && !TabArm::OnArm(); }  // the older Tab's layer works the left arm
				// Dec 15g: our arm update, and the "previous" transforms the upscaler / frame generation take the motion from
				void UpdateArm(Player& a_p, RE::NiAVObject* a_cl) {
					if (g_motion == 2 || !a_p.root) {
						UpdateKeepPrev(a_cl);
						return;
					}
					static std::vector<std::pair<RE::NiAVObject*, RE::NiTransform>> s_prev;
					static std::vector<RE::NiAVObject*> s_st;
					s_prev.clear();
					s_st.clear();
					s_st.push_back(a_cl);
					while (!s_st.empty() && s_prev.size() < 4096) {
						auto* o = s_st.back();
						s_st.pop_back();
						if (!o) continue;
						s_prev.emplace_back(o, o->previousWorld);
						if (auto* nd = o->AsNode())
							for (auto& c : nd->GetChildren()) s_st.push_back(c.get());
					}
					RE::NiUpdateData ud{};
					a_cl->Update(ud);
					const Xf bodyPrev = Of(a_p.root->previousWorld), bodyInv = Inv(Of(a_p.root->world));
					std::unordered_map<RE::NiAVObject*, Xf> now;
					now.reserve(s_prev.size());
					for (auto& [o, t] : s_prev) {
						if (const auto it = a_p.rel.find(o); it != a_p.rel.end()) o->previousWorld = ToT(Mul(bodyPrev, it->second));
						else o->previousWorld = t;  // first frame of ours: what the game had
						now[o] = Mul(bodyInv, Of(o->world));
					}
					a_p.rel.swap(now);
				}
				void NextMv() {  // '[' in game
					g_motion = (g_motion + 1) % 3;
					static const char* kName[3] = { "motion fixed for the whole first-person model", "motion fixed for the arms only (zz26)", "motion as the game leaves it" };
					RE::DebugNotification(std::format("FLIP arms: {} ({})", kName[g_motion], g_motion).c_str());
					logger::info("FlipArm: motion mode {} - {}", g_motion, kName[g_motion]);
				}
				// Dec 15g (user: "when tab menu is being put away ... we should be able to mid swap after the tab is released as well,
				// or while holding tab ... directly that item should be equipped instead of the last one"): a left pick / put-away
				// during Tab waits on the Tab arm; when Tab's hand comes down to the hip (the item's away moment) the pick comes up
				bool TabPick(RE::PlayerCharacter* a_pc, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams* a_e, bool a_un) {  // under g_lock
					auto& p = g_p[0];
					if (p.state != 6 || !p.tab) return false;
					const int nw = Hand::Kind(a_obj), r = Hand::Kind(a_pc->GetEquippedObject(false)), l = Hand::Kind(a_pc->GetEquippedObject(true));
					const int rr = r == 0 ? 1 : r, st = Hand::Stance(a_pc);
					if (rr < 1 || rr > 4) return false;
					const Piece* dr = nullptr;
					if (a_un) dr = Find(0, 0, rr, 0, st);  // empty left hand idle -> hip, played backwards
					else {
						if (nw < 1 || !LV(nw)) return false;
						dr = Find(0, 1, rr, nw, st);
						if (!dr) return false;
					}
					p.obj = a_obj, p.un = a_un, p.draw = dr, p.rev = a_un && dr;
					p.xl = a_e ? a_e->extraDataList : nullptr;
					p.slot = a_e ? a_e->equipSlot : Slot(true);
					p.count = a_e && a_e->count > 0 ? a_e->count : 1;
					p.snd = a_e ? a_e->playEquipSounds : true;
					p.oldKind = l < 0 ? 0 : l;
					p.code = 5000 + 100 * rr + 10 * p.oldKind + (a_un ? 0 : nw);
					p.tabAway = Find(0, 0, rr, 0, st);
					p.equipped = false, p.tabPick = true;
					g_swapBusy = true;  // a new Tab waits for this swap (as for any left swap)
					++p.picks;
					g_lastAct = Now();
					return true;
				}
				void Play(RE::PlayerCharacter* a_pc, Player& a_p, double a_now, double a_dt, RE::WEAPON_STATE a_ws) {
					const std::size_t nb = a_p.node.size();
					std::vector<Bone> ours(nb);
					const double t = a_now - a_p.t0;
					if (a_p.state == 1 && a_p.home.empty()) GamePose(a_p.home, a_p);  // started from the game's pose: what a call-off goes back to
					if (a_p.state == 1 && !a_p.away) {  // empty hand: no away piece - it eases down to where the draw starts
						if (a_p.from.size() != nb) {
							a_p.from = a_p.home, a_p.fadeT0 = a_now - 1e-6, a_p.fadeDur = 0.45;  // starts this frame (the target is already in ours)
							a_p.w = 1.0f;
						}
						a_p.pos += a_dt;
						if (a_p.draw) Sample(ours, *a_p.draw, 0.0);
						else ours = a_p.home;
						if (a_p.pos >= 0.5) {
							if (!a_p.equipped) DoEquip(a_pc, a_p, a_now, a_ws);
							if (a_p.obj && !a_p.un) a_p.hidden = true;
							a_p.state = 2, a_p.cur = a_p.draw, a_p.curRev = a_p.rev, a_p.curUn = a_p.un, a_p.pos = 0.0, a_p.dir = 1;
						}
					} else if (a_p.state == 1) {  // the old item goes down (dir -1: called off, it comes back up)
						a_p.pos = std::max(0.0, a_p.pos + a_p.dir * a_dt);
						const double mark = a_p.away->mark;
						if (a_p.dir > 0 && mark >= 0.0 && a_p.pos >= mark && a_p.oldKind) a_p.hidden = true;
						if (a_p.dir < 0 && a_p.hidden && a_p.pos < mark) Show(a_pc, a_p);
						Sample(ours, *a_p.away, a_p.pos);
						if (a_p.dir > 0 && !a_p.equipped && a_p.pos >= a_p.equipAt) DoEquip(a_pc, a_p, a_now, a_ws);  // right sword: a moment before the hip
						if (a_p.dir > 0 && a_p.pos >= Dur(a_p.away) + 0.1) {  // the hand is at the hip: the newest pick comes up
							if (!a_p.equipped) DoEquip(a_pc, a_p, a_now, a_ws);
							if (a_p.obj && !a_p.un) a_p.hidden = true;  // the new model stays hidden till its draw shows it
							a_p.state = 2, a_p.cur = a_p.draw, a_p.curRev = a_p.rev, a_p.curUn = a_p.un, a_p.pos = 0.0, a_p.dir = 1;
							a_p.from = ours, a_p.fadeT0 = a_now, a_p.fadeDur = 0.15;
						} else if (a_p.dir < 0 && a_p.pos <= 0.0) {
							Show(a_pc, a_p);
							a_p.hold = ours;
							Done(a_p, a_now);
						}
					} else if (a_p.state == 2 && a_p.cur) {  // a draw (dir -1: back to the hip for a newer pick)
						const double D = Dur(a_p.cur);
						a_p.pos = std::clamp(a_p.pos + a_p.dir * a_dt, 0.0, D);
						Sample(ours, *a_p.cur, a_p.curRev ? D - a_p.pos : a_p.pos);
						if (!a_p.curUn) {  // the model it brings: in the hand from its draw moment on, hidden below it
							if (a_p.pos >= a_p.cur->mark) Show(a_pc, a_p);
							else a_p.hidden = true;
						}
						if (a_p.dir > 0 && a_p.pos >= D) {
							if (a_p.sndObj) Sound(a_pc, std::exchange(a_p.sndObj, nullptr), true);  // in the hand now: its equip sound
							a_p.hold = ours;
							Done(a_p, a_now);
						} else if (a_p.dir < 0 && a_p.pos <= 0.0) {  // back at the hip: the newest pick
							if (!a_p.equipped) DoEquip(a_pc, a_p, a_now, a_ws);
							a_p.cur = a_p.draw, a_p.curRev = a_p.rev, a_p.curUn = a_p.un, a_p.pos = 0.0, a_p.dir = 1;
							a_p.from = ours, a_p.fadeT0 = a_now, a_p.fadeDur = 0.15;
							if (a_p.obj && !a_p.un) a_p.hidden = true;
							if (!a_p.cur) {
								a_p.hold = ours;
								Done(a_p, a_now);
							}
						}
					} else if (a_p.state == 2) {  // no draw: the right hand put away waits at the hip (the blend back lifts it)
						if (a_p.away) Sample(ours, *a_p.away, 1e9);
						else ours = a_p.shown.size() == nb ? a_p.shown : a_p.home;
						if (a_p.equipped) {
							a_p.hold = ours;
							Done(a_p, a_now);
						}
					} else if (a_p.state == 6) {  // Tab: forward = raise, backward = lower / cancel
						if (a_p.tabSh && a_p.tabDown && a_ws == RE::WEAPON_STATE::kDrawn) {  // Dec 15h: begun sheathed, drawn meanwhile, let go
							a_p.tabSh = false;
							const int r0 = Hand::Kind(a_pc->GetEquippedObject(false)), l = Hand::Kind(a_pc->GetEquippedObject(true));
							const int r = r0 >= 1 && r0 <= 4 ? r0 : 1;
							if (const auto* t = l >= 1 && LV(l) ? Find(0, 2, r, l, Hand::Stance(a_pc)) : nullptr; t && t != a_p.tab) {  // the drawn item's own Tab piece, from its hand-up
								a_p.from = a_p.shown, a_p.fadeT0 = a_now, a_p.fadeDur = 0.25;
								a_p.tab = t, a_p.pos = PieceUp(t);
							}
						}
						const double D = Dur(a_p.tab), hide = a_p.tab->mark;  // hide: the left item's away moment (-1: none)
						const bool pick = a_p.tabPick && a_p.tabDown;  // a left pick, Tab let go: the hand heads for the hip
						if (pick && hide >= 0.0) a_p.dir = a_p.pos > hide ? -1 : 1;
						const double before = a_p.pos;
						a_p.pos = std::clamp(a_p.pos + a_p.dir * a_dt, 0.0, D);
						if (pick && hide >= 0.0 && (before - hide) * (a_p.pos - hide) <= 0.0) a_p.pos = hide;
						// Dec 15o (user: Tab held, "just a stiff hand" - it used to move like the spell): the raise ends on 24 frames of
						// its last pose; from there, while Tab stays up, the healing hold loop (kind 3 = the old OAR 292 layer, its
						// first frame = the raise's last) plays on, looped. Let go / a pick: back onto the raise where its last pose
						// begins (no more 0.8 s of standing still before the hand comes down), faded from the loop's pose.
						const double holdAt = std::max(0.0, D - 0.8);
						const bool holding = a_p.dir > 0 && !pick;
						if (a_p.holdP && !holding) {
							a_p.holdP = nullptr;
							a_p.pos = std::min(a_p.pos, holdAt);
							a_p.from = a_p.shown, a_p.fadeT0 = a_now, a_p.fadeDur = 0.2;
						}
						Sample(ours, *a_p.tab, a_p.pos);
						if (holding && a_p.pos >= holdAt) {
							if (!a_p.holdP) a_p.holdP = Find(0, 3, 1, 0, 0), a_p.holdT = 0.0;  // one loop for every Tab (the item is away by then)
							if (a_p.holdP) {
								const double L = Dur(a_p.holdP);
								a_p.holdT = L > 0.0 ? std::fmod(a_p.holdT + a_dt, L) : 0.0;
								Sample(ours, *a_p.holdP, a_p.holdT);
							}
						}
						if (pick && hide >= 0.0 && a_p.pos == hide) {  // at the hip: the pick comes up instead of the old item
							DoEquip(a_pc, a_p, a_now, a_ws);
							a_p.tabPick = false;
							g_cap = true;  // the game's equip clip moves the other arm too: it is held from here on
							a_p.hidden = a_p.obj != nullptr;  // the new model till its draw shows it; a put-away: the old one stays out of sight
							a_p.state = 2, a_p.cur = a_p.draw, a_p.curRev = a_p.rev, a_p.curUn = a_p.un, a_p.pos = 0.0, a_p.dir = 1, a_p.began = a_now;
							a_p.from = ours, a_p.fadeT0 = a_now, a_p.fadeDur = 0.15;
							if (!a_p.cur) {
								a_p.hold = ours;
								Done(a_p, a_now);
							}
						} else if (a_p.dir < 0 && a_p.pos <= 0.0) {
							if (pick && a_p.tabAway) {  // Tab with an empty left hand: down to the hip first, then the pick
								a_p.tabPick = false;
								g_cap = true;
								a_p.state = 1, a_p.away = a_p.tabAway, a_p.pos = 0.0, a_p.dir = 1, a_p.oldKind = 0, a_p.began = a_now;
								a_p.home = ours;
								a_p.equipAt = EquipPos(a_p);
								a_p.from = ours, a_p.fadeT0 = a_now, a_p.fadeDur = 0.15;
							} else {
								a_p.hold = ours;
								if (a_p.tabSh && a_p.tab->mark < 0.0f) a_p.hidden = true;  // sheathed, empty hand's raise: the item stays out of sight while the arm goes back
								a_p.state = 4;  // Tab is over: held till the game has settled, then back to the game
							}
						}
					} else if (a_p.follow) {  // 5 (or its blend back): what the older Tab's layer plays
						GamePose(ours, a_p);
					} else {  // 3 / 4: held
						ours = a_p.hold.size() == nb ? a_p.hold : a_p.shown;
						if (ours.size() != nb) GamePose(ours, a_p);
					}
					if (a_p.hidden) Hand::Cull(a_pc, a_p.side ? "WEAPON" : "SHIELD", true);  // every frame (something un-hides the node each frame)
					// Dec 15e: crossfades are inertial - the difference between the old pose and the new motion, taken on the first
					// frame, fades to nothing while the new motion plays on (a plain blend between two very different hand turns,
					// e.g. a sword's draw from the hip, flipped the hand half-way: offline 45-170 deg in one frame -> 4)
					if (a_p.fadeDur > 0.0 && a_now > a_p.fadeT0 && a_now < a_p.fadeT0 + a_p.fadeDur && a_p.from.size() == nb) {
						if (a_p.fadeOffAt != a_p.fadeT0 || a_p.fadeOff.size() != nb) {
							a_p.fadeOffAt = a_p.fadeT0;
							a_p.fadeOff.resize(nb);
							for (std::size_t i = 0; i < nb; ++i) {
								const float c[4] = { -ours[i].q[0], -ours[i].q[1], -ours[i].q[2], ours[i].q[3] };
								QMul(a_p.fadeOff[i].q, a_p.from[i].q, c);
								a_p.fadeOff[i].p = a_p.from[i].p - ours[i].p;
							}
						}
						const float k = 1.0f - Ease(static_cast<float>((a_now - a_p.fadeT0) / a_p.fadeDur));
						for (std::size_t i = 0; i < nb; ++i) {
							const auto& o = a_p.fadeOff[i];
							const float s = o.q[3] < 0.0f ? -1.0f : 1.0f;
							float d[4] = { s * o.q[0] * k, s * o.q[1] * k, s * o.q[2] * k, s * o.q[3] * k + (1.0f - k) };
							const float n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2] + d[3] * d[3]);
							for (auto& x : d) x /= n > 1e-9f ? n : 1.0f;
							const float t4[4] = { ours[i].q[0], ours[i].q[1], ours[i].q[2], ours[i].q[3] };
							QMul(ours[i].q, d, t4);
							ours[i].p = ours[i].p + o.p * k;
						}
					}
					if (a_p.state == 3) a_p.w = a_p.wRel * (1.0f - Ease(static_cast<float>(t / a_p.relDur)));
					else a_p.w = std::min(1.0f, a_p.w + static_cast<float>(a_dt / 0.2));
					a_p.shown = ours;
					// the clavicle hangs on the spine as it was when the first arm started (the game's equip clips move the spine)
					auto* cl = a_p.node[0];
					if (g_relOk[a_p.side] && g_relN[a_p.side] > 0) {
						const Xf loc = Mul(Inv(Chain(a_p, g_relN[a_p.side])), Mul(g_rel[a_p.side], Xf{ QToM(ours[0].q), ours[0].p, cl->local.scale }));
						MToQ(loc.R, ours[0].q);
						ours[0].p = loc.T;
					}
					if (a_p.tabVis && a_p.cam && cl && cl->parent) {  // Dec 15h: Tab's arm hangs on the camera, not on the swaying body
						const Xf camW = Of(a_p.cam->world), parW = Of(cl->parent->world), kNow = Mul(Inv(camW), parW);
						if (!a_p.anchored) {
							a_p.anchored = true;
							a_p.camK = a_p.tabSh && g_camKOk ? g_camK : kNow;  // sheathed: where the arm hangs with the weapon out
							static int s_k = 0;
							if (s_k++ < 12) {
								const Xf d = Mul(Inv(g_camKOk ? g_camK : kNow), kNow);
								float q[4];
								MToQ(d.R, q);
								logger::info("FlipArm: Tab arm held on the camera (weapons {}; the body's shoulder vs where it is with the weapon out: {:.1f} units, {:.0f} deg{})", a_p.tabSh ? "sheathed" : "out",
									d.T.Length(), 2.0f * std::acos(std::min(1.0f, std::abs(q[3]))) * 57.2958f, g_camKOk ? "" : ", not seen yet");
							}
						}
						const Xf loc = Mul(Inv(parW), Mul(Mul(camW, a_p.camK), Xf{ QToM(ours[0].q), ours[0].p, cl->local.scale }));
						MToQ(loc.R, ours[0].q);
						ours[0].p = loc.T;
					}
					for (std::size_t i = 0; i < (a_p.follow ? 1 : nb); ++i) {  // the older Tab's arm: the clavicle only
						auto* n = a_p.node[i];
						if (!n) continue;
						if (a_p.w >= 0.999f) ToNode(n, ours[i]);
						else {
							Bone game, out;
							FromNode(game, n);
							Mix(out, game, ours[i], a_p.w);
							ToNode(n, out);
						}
					}
					if (a_p.tabVis) {  // Dec 15h: Improved Camera shrinks the first-person arms while the weapon is not out (it shows the body's)
						auto force = [&](RE::NiAVObject* n) {
							if (!n || n->local.scale >= 0.01f) return;
							bool seen = false;
							for (auto& f : a_p.forced) seen |= f.first == n;
							if (!seen) a_p.forced.emplace_back(n, n->local.scale);
							n->local.scale = 1.0f;
						};
						for (auto* n : a_p.node) force(n);
						force(a_p.uarm);
					}
					UpdateArm(a_p, cl);  // Dec 15g: the motion the upscaler / frame generation see
					if (a_p.hand && a_p.cam) {  // what is drawn: any jump left?
						const auto p = MV(MT(a_p.cam->world.rotate), a_p.hand->world.translate - a_p.cam->world.translate);
						if (a_p.have) {
							const auto v = p - a_p.hp;
							a_p.worst = std::max(a_p.worst, static_cast<double>((v - a_p.hv).Length()));
							a_p.hv = v;
						} else a_p.hv = {};
						a_p.hp = p, a_p.have = true;
					}
					if (a_p.state == 3 && t >= a_p.relDur) {
						a_p.state = 0;
						a_p.have = false, a_p.follow = false;
					}
				}
				void Tick(RE::PlayerCharacter* a_pc) {  // main thread, every frame, under g_lock
					const double now = Now();
					auto* ui = RE::UI::GetSingleton();
					const auto ws = a_pc->AsActorState()->GetWeaponState();
					if (g_guardUntil > 0.0) {  // Improved Camera's arm switch after our equips: undone for 1.5 s, playing or not
						if (now < g_guardUntil) {
							if (ws == RE::WEAPON_STATE::kWantToDraw || ws == RE::WEAPON_STATE::kDrawing) Guard::Hold(a_pc);
						} else if (!Busy()) {
							g_guardUntil = -1.0;
							if (!Hand::g_phase) Guard::Done(9000);
						}
					}
					if (g_codeUntil > 0.0 && now > g_codeUntil) {  // the game's equip clip has been picked: the code can go
						g_codeUntil = -1.0;
						if (Hand::g_glob && !Hand::g_phase && !TabArm::Busy()) Hand::g_glob->value = 0.0f;
					}
					if (!Busy()) {
						g_last = now;
						if (ws == RE::WEAPON_STATE::kDrawn && Hand::FirstPerson() && g_loaded && !g_bone[0].empty()) {  // Dec 15h: where the left shoulder hangs against the camera, weapon out
							auto& L = g_p[0];
							L.side = 0;
							Bind(L, a_pc->Get3D(true));
							if (L.cam && !L.node.empty() && L.node[0] && L.node[0]->parent) g_camK = Mul(Inv(Of(L.cam->world)), Of(L.node[0]->parent->world)), g_camKOk = true;
						}
						return;
					}
					if (!ui || ui->GameIsPaused()) return;
					double dt = now - g_last;
					if (dt > 0.1) {  // paused / a long hitch: the players' clocks waited
						for (auto& p : g_p)
							if (p.state) p.t0 += dt, p.fadeT0 += dt, p.began += dt;
						g_lastEquip += dt, g_lastAct += dt, g_sessT0 += dt;
						dt = 0.0;
					}
					g_last = now;
					auto* root = a_pc->Get3D(true);
					for (int s = 0; s < 2; ++s) {  // zz19 bug: the right player kept the side 0 it was made with and grabbed the LEFT arm's bones
						g_p[s].side = s;
						Bind(g_p[s], root);
					}
					const bool sheathe = ws == RE::WEAPON_STATE::kWantToSheathe || ws == RE::WEAPON_STATE::kSheathing || ws == RE::WEAPON_STATE::kSheathed;
					bool stuck = false;
					for (auto& p : g_p) stuck |= (p.state == 1 || p.state == 2) && now - p.began > 12.0;
					if (!root || g_p[0].node.empty() || g_p[1].node.empty() || !g_p[0].node[0] || !g_p[1].node[0] || !g_p[0].cam || !Hand::FirstPerson() || stuck) {  // no arms to move (view changed) / stuck: do what was asked, stop
						for (auto& p : g_p)
							if ((p.state == 1 || p.state == 2) && !p.equipped) DoEquip(a_pc, p, now, ws);
						End(a_pc, now);
						return;
					}
					if (g_cap) {  // an arm started: note the spine (new session) and hold every arm that was the game's / going back
						g_cap = false;
						for (int s = 0; s < 2; ++s)
							if (!g_relOk[s]) Keep(s);
						for (auto& p : g_p) {
							if (p.state == 0 && p.side == 0 && TabLeft()) {
								p.follow = true, p.w = 1.0f, p.fadeDur = 0.0;
								p.state = 5;
							} else if (p.state == 0 && !(p.side == 1 && g_p[0].state == 6)) {  // Dec 15h: Tab alone equips nothing - the right arm stays the game's (draw / sheathe play)
								GamePose(p.hold, p);
								p.shown = p.hold;
								p.w = 1.0f, p.fadeDur = 0.0, p.follow = false;
								p.state = 4;
							} else if (p.state == 3 && p.follow) {
								p.state = 5;
							} else if (p.state == 3) {
								p.hold = p.shown;
								p.state = 4;  // w climbs back to 1
							}
						}
					}
					static int s_pf = 0;  // Dec 15g probe: are the game's "previous" transforms what was drawn the frame before? (15 frames, moving)
					static RE::NiPoint3 s_rootEnd{}, s_handEnd{};
					static bool s_endOk = false;
					if (auto* hd = g_p[0].hand; hd && s_endOk && s_pf < 15 && root->world.translate.GetDistance(s_rootEnd) > 1.0f) {
						++s_pf;
						const auto &rw = root->world.translate, &rp = root->previousWorld.translate, &hw = hd->world.translate, &hp = hd->previousWorld.translate;
						logger::info("FlipArm: motion probe {} (mode {}) | body now {:.1f} {:.1f} {:.1f}, its previous {:.1f} {:.1f} {:.1f}, drawn last frame {:.1f} {:.1f} {:.1f} | left hand now {:.1f} {:.1f} {:.1f}, its previous {:.1f} {:.1f} {:.1f}, drawn last frame {:.1f} {:.1f} {:.1f}",
							s_pf, g_motion, rw.x, rw.y, rw.z, rp.x, rp.y, rp.z, s_rootEnd.x, s_rootEnd.y, s_rootEnd.z, hw.x, hw.y, hw.z, hp.x, hp.y, hp.z, s_handEnd.x, s_handEnd.y, s_handEnd.z);
					}
					if (g_spineNew) {  // '[': the other spine mode from here on (taken as it is now - no jump)
						g_spineNew = false;
						Keep(0), Keep(1);
					}
					{  // probe (user: "the buzzing is still there"): how much each spine node moves from one frame to the next
						const auto& c = g_p[0].chain;
						for (std::size_t i = 0; i < c.size() && i < 32; ++i) {
							const auto& L = c[i]->local;
							if (g_chainHave) {
								g_chainMove[i] = std::max(g_chainMove[i], L.translate.GetDistance(g_chainPrev[i].translate));
								float q0[4], q1[4];
								MToQ(L.rotate, q0), MToQ(g_chainPrev[i].rotate, q1);
								const float d = std::abs(q0[0] * q1[0] + q0[1] * q1[1] + q0[2] * q1[2] + q0[3] * q1[3]);
								g_chainTurn[i] = std::max(g_chainTurn[i], 2.0f * std::acos(std::min(1.0f, d)) * 57.2958f);
							}
							g_chainPrev[i] = L;
						}
						g_chainHave = !c.empty();
					}
					{  // the older Tab took the left arm while it was held / let it go while the session goes on
						auto& L = g_p[0];
						if ((L.state == 4 || (L.state == 3 && !L.follow)) && TabLeft()) L.follow = true, L.w = 1.0f, L.fadeDur = 0.0, L.state = 5;
						else if (L.state == 5 && !TabLeft()) {
							GamePose(L.hold, L);
							L.shown = L.hold, L.follow = false, L.w = 1.0f, L.fadeDur = 0.0;
							L.state = 4;
						}
					}
					if (sheathe) {  // weapons going away: finish what was asked at once, the game's sheathe plays
						for (auto& p : g_p) {
							if (p.state == 6) continue;  // Dec 15h: Tab's hand stays up (weapons away or not)
							if ((p.state == 1 || p.state == 2) && !p.equipped) DoEquip(a_pc, p, now, ws);
							Show(a_pc, p);
							if (p.state && p.state != 3) {
								p.hold = p.shown, p.wRel = p.w, p.relDur = 0.25, p.t0 = now, p.fadeDur = 0.0;
								p.state = 3;
							}
						}
					} else if (!Active()) {  // nothing swaps: back to the game once its equip clip is over (Tab's arm stays)
						bool eq = false, uneq = false;
						a_pc->GetGraphVariableBool("IsEquipping", eq);
						a_pc->GetGraphVariableBool("IsUnequipping", uneq);
						const bool settled = ws == RE::WEAPON_STATE::kDrawn && !eq && !uneq && g_codeUntil < 0.0 && now - g_lastEquip > 0.3;
						if ((settled || now - g_lastAct > 6.0) && (g_p[0].state == 4 || g_p[0].state == 5 || g_p[1].state == 4 || g_p[1].state == 5)) {
							float mv[2]{};  // how far each arm still has to go to the game's pose (user: "influence of the left hand on the right")
							for (auto& p : g_p)
								if (p.state == 4 && p.shown.size() == p.node.size()) {
									std::vector<Bone> g;
									GamePose(g, p);
									for (std::size_t i = 1; i < 4 && i < g.size(); ++i) {
										float d = 0.0f;
										for (int k = 0; k < 4; ++k) d += g[i].q[k] * p.shown[i].q[k];
										mv[p.side] = std::max(mv[p.side], 2.0f * std::acos(std::min(1.0f, std::abs(d))) * 57.2958f);
									}
								}
							static int s_r = 0;
							if (s_r++ < 40) logger::info("FlipArm: blending back to the game - upper arm / forearm / hand turn by up to: left {:.0f} deg, right {:.0f} deg", mv[0], mv[1]);
						}
						if (settled || now - g_lastAct > 6.0)
							for (auto& p : g_p)
								if ((p.state == 4 || p.state == 5) && (p.fadeDur <= 0.0 || now >= p.fadeT0 + p.fadeDur)) {
									p.hold = p.shown, p.wRel = p.w, p.relDur = 0.4, p.t0 = now;
									p.state = 3;
								}
					} else
						g_lastAct = now;
					for (auto& p : g_p)
						if (p.state) Play(a_pc, p, now, dt, ws);
					if (g_p[0].hand) s_rootEnd = root->world.translate, s_handEnd = g_p[0].hand->world.translate, s_endOk = true;
					if (!Busy()) End(a_pc, now);
					else if (!Hand::g_phase) g_swapBusy = g_p[0].state == 1 || g_p[0].state == 2;
				}
			}
			void HandStep(RE::PlayerCharacter* a_pc, double a_now, RE::WEAPON_STATE a_ws, Pend& a_re) {  // under g_lock
				using namespace Hand;
				const double t = a_now - g_t0;
				if (g_phase == 1 && g_t0 < 0.0) {  // start the one-arm layer (main thread)
					if (a_now < g_layerFreeAt) return;  // Dec 14f: the last layer is still blending out
					g_glob->value = static_cast<float>(g_plan.code);
					// Dec 14b: back on the ONE-ARM layer (2 left, 1 right). The both-arm state (0, zz10) changed nothing at the equip
					// (same jumps in the log) and its blender has Havok's SYNC flag: it re-times our clip against the body's own
					// animations (user: "its in-game clock is imbalanced", the compass came up, went down again, came up) - the
					// one-arm states have no sync. The clips keep the other arm's tracks; the one-arm mask ignores them.
					a_pc->SetGraphVariableInt("iGPMAOffsetType", g_plan.left ? 2 : 1);
					const bool ok = a_pc->NotifyAnimationGraph("OffsetGPMA");
					logger::info("FlipSwap: {} {} code {} - layer {}", g_plan.un ? "put away" : "swap", g_plan.left ? "left" : "right", g_plan.code, ok ? "on" : "REFUSED, plain");
					if (!ok) {  // refused by the graph: done at once, as the game does it
						g_glob->value = 0.0f;
						EquipNow(a_pc);
						g_phase = 0;
						return;
					}
					g_t0 = a_now;
					g_done = false;
					g_stopTries = 0;
					Lock(true);
					return;
				}
				if (g_phase == 1) {
					const bool abort = a_ws != RE::WEAPON_STATE::kDrawn || t > g_plan.end + 2.0;  // sheathing, or stuck
					if (!g_done) {
						if (!abort && g_plan.hide >= 0.0f && t >= g_plan.hide) Hide(a_pc, true);
						if (abort || t >= g_plan.swap) {  // the hand is at the hip: equip / unequip there, the layer stays on
							if (!abort) Guard::Snap(a_pc);  // Dec 14d: the arms as they are with the weapon out
							EquipNow(a_pc);
							g_done = true;
							g_t0 -= abort ? 1e3 : 0.0;  // aborted: drop the layer right away
						}
						return;
					}
					if (a_ws == RE::WEAPON_STATE::kWantToDraw || a_ws == RE::WEAPON_STATE::kDrawing) Guard::Hold(a_pc);  // Dec 14d
					if (t > g_plan.show) Hide(a_pc, false);  // v3: at the new item's weaponDraw (old plans: swap + 0.1)
					else if (g_hidden) Hide(a_pc, true);  // Dec 14b: held every frame till then (the new model arrives a frame or two after the equip)
					// Dec 14g (user: the torch "comes up all the way, then goes down a bit and comes back up"; log: left pop 15.5 at
					// end + 0.33 s): the stop is a 0.5 s blend but the clips only hold their last pose for 0.33 s - the clip wrapped
					// (and with the code gone, OAR put the default hands-at-the-sides clip in) while a third of the blend was left.
					// The stop now goes 0.2 s before the end and the code stays until the blend is over.
					if (t >= std::max(g_plan.swap + 0.15, g_plan.end - 0.2)) {  // drop the layer (retried: a refused stop left the arm stuck before)
						const bool ok = a_pc->NotifyAnimationGraph("OffsetGPMAStop");
						if (ok || ++g_stopTries > 20) {
							g_layerFreeAt = a_now + 0.56;
							if (!ok) logger::info("FlipSwap: code {} - the layer never took its stop", g_plan.code);
							Hide(a_pc, false);
							g_phase = 2;
							g_t0 = a_now;
						}
					}
					return;
				}
				if (a_ws == RE::WEAPON_STATE::kWantToDraw || a_ws == RE::WEAPON_STATE::kDrawing) Guard::Hold(a_pc);
				if (t > 0.56) {  // the layer has blended out (its clip choice kept the code till now)
					Guard::Done(g_plan.code);
					g_glob->value = 0.0f;
					a_pc->SetGraphVariableInt("iGPMAOffsetType", 0);
					g_phase = 0;
					Lock(false);
					a_re = g_pend;
					g_pend = {};
				}
			}
			// the EquipObject hook (Events.cpp): true = held back, Step() equips it after the sheathe
			bool Intercept(RE::Actor* a_actor, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams& a_p) {
				if ((!g_on && !Hand::g_on) || g_bypass || !a_obj || a_p.forceEquip) return false;
				auto* pc = PC();
				auto* ui = RE::UI::GetSingleton();
				if (a_actor != pc || !ui) return false;
				if (Arm::Busy()) {
					static int s_i = 0;
					if (s_i++ < 30) logger::info("FlipArm: equip of {:08X} reached us while an arm plays", a_obj->GetFormID());
				}
				RE::TESForm* back = a_obj;
				if (a_obj == RingItem() || g_restoring.compare_exchange_strong(back, nullptr)) return false;  // Dec 13 v4: Tab's own equips
				const int kNew = Swap::Hand::Kind(a_obj);
				const bool tabRight = TabArm::Busy() && Arm::g_on && !ui->GameIsPaused() && kNew >= 1 && kNew <= 4 &&
				                      !(a_p.equipSlot && a_p.equipSlot->GetFormID() == 0x13F43) && pc->AsActorState()->IsWeaponDrawn();
				if (TabArm::OnArm() && Arm::g_on && !tabRight && !ui->GameIsPaused() && HandItem(a_obj) && pc->AsActorState()->IsWeaponDrawn()) {  // Dec 15g
					std::scoped_lock l(g_lock);
					if (Arm::TabPick(pc, a_obj, &a_p, false)) {
						g_pend = {};  // the newest pick wins
						return true;
					}
				}
				if ((Tab::Active() || TabArm::Busy()) && !tabRight) {  // Dec 15d: a right weapon during Tab plays at once (below)
					// Dec 14b (user: "a proper queuing system ... everything is queued"): a hand item picked while the Tab hand is
					// up / going down waits - Step() plays it as a normal swap once Tab is over (the newest pick wins)
					if (!TabArm::Busy() || ui->GameIsPaused() || !HandItem(a_obj) || !pc->AsActorState()->IsWeaponDrawn()) return false;
					std::scoped_lock l(g_lock);
					g_pend = { a_obj, a_p.extraDataList, a_p.equipSlot, a_p.count > 0 ? a_p.count : 1, a_p.playEquipSounds, false };
					return true;
				}
				// Dec 13 (user): equipping from the inventory / favourites "should exit from the menu ... then play that animation" -
				// a one-hand pair picked in those menus closes them and plays like a hotkey swap; anything else in a menu: as before
				const bool fromMenu = ui->GameIsPaused();
				if (fromMenu && !ui->IsMenuOpen("InventoryMenu") && !ui->IsMenuOpen("FavoritesMenu")) return false;
				if (!HandItem(a_obj) || !(pc->AsActorState()->IsWeaponDrawn() || Arm::Busy())) return false;
				std::scoped_lock l(g_lock);
				if (Arm::Back(pc, a_obj)) return true;  // Dec 14h: the item still in that hand picked again - the swap is called off
				if (pc->GetEquippedObject(false) == a_obj || pc->GetEquippedObject(true) == a_obj) return false;
				if (g_s == S::kIdle && !Hand::g_phase && Arm::Pick(pc, a_obj, a_p)) {  // Dec 14h: our own arm player takes it (each arm on its own)
					if (fromMenu)
						for (const char* m : { "InventoryMenu", "FavoritesMenu", "TweenMenu" })
							if (ui->IsMenuOpen(m)) RE::UIMessageQueue::GetSingleton()->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
					return true;
				}
				{  // Dec 15d: why a hand swap did not get our arms (user: "the model itself got swapped out")
					static int s_f = 0;
					if (Arm::g_on && s_f++ < 30)
						logger::info("FlipArm: no arm piece for {:08X} (left {}, right {}, new {}, stance {}) - {}", a_obj->GetFormID(), Hand::Kind(pc->GetEquippedObject(true)),
							Hand::Kind(pc->GetEquippedObject(false)), Hand::Kind(a_obj), Hand::Stance(pc), Hand::g_phase || Arm::Busy() || TabArm::Busy() ? "waits" : "older path");
				}
				if (Hand::g_phase || Arm::Busy() || TabArm::Busy()) {  // Dec 15: also while our arm player plays / Tab has the left arm
					g_pend = { a_obj, a_p.extraDataList, a_p.equipSlot, a_p.count > 0 ? a_p.count : 1, a_p.playEquipSounds, false };
					return true;
				}
				const bool hand = g_s == S::kIdle && Hand::Pick(pc, a_obj, a_p);  // Dec 12s: only the changing arm moves
				// Dec 14 (user): "for two-handed ones (bow, crossbow, anything that takes both hands) the whole R sheathe and then
				// the R draw plays" - both arms change anyway: the full sheathe -> swap -> draw director below
				const bool both = !hand && (BothHands(a_obj) || BothHands(pc->GetEquippedObject(false)));
				if (!hand && !both && (!g_on || fromMenu)) return false;  // [Swap] Animated=false: other swaps stay the game's own
				g_obj = a_obj;  // a second press during a swap just changes what comes out
				g_xl = a_p.extraDataList;
				g_slot = a_p.equipSlot;
				g_count = a_p.count > 0 ? a_p.count : 1;
				g_snd = a_p.playEquipSounds;
				g_un = false;
				if (hand) {
					Hand::g_phase = 1;
					Hand::g_t0 = -1.0;
					if (fromMenu)  // the swap starts once play resumes (Step waits while paused)
						for (const char* m : { "InventoryMenu", "FavoritesMenu", "TweenMenu" })
							if (ui->IsMenuOpen(m)) RE::UIMessageQueue::GetSingleton()->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
					return true;
				}
				if (both && fromMenu)  // like the one-arm swaps: the menu closes, the sheathe starts once play resumes
					for (const char* m : { "InventoryMenu", "FavoritesMenu", "TweenMenu" })
						if (ui->IsMenuOpen(m)) RE::UIMessageQueue::GetSingleton()->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
				if (g_s == S::kIdle) g_s = S::kStart;
				return true;
			}
			// ---- put-aways (Dec 13 v4, user: "make unequip anims as well") ------------------------------------------------
			// The game's ActorEquipManager::UnequipObject (Address Library 37945 / 38901) calls its worker at +0x138 / +0x1B9 for
			// every unequip (the spot Immersive Weapon Switch hooks too); a drawn one-handed item put away from a hotkey, the inventory
			// or the favourites is held back like a swap. Dropping / selling / storing go through RemoveItem: those pass straight.
			std::atomic<int> g_removing{ 0 };
			thread_local double t_passEquip = -1.0;  // an equip the game is doing right now (it unequips the old item itself)
			bool UnIntercept(RE::Actor* a_actor, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams* a_p) {
				if (!Hand::g_on || g_bypass || !a_obj || !a_p || g_removing > 0 || Now() - t_passEquip < 0.05) return false;
				auto* pc = PC();
				auto* ui = RE::UI::GetSingleton();
				if (a_actor != pc || !ui || a_obj == RingItem()) return false;
				if (Arm::Busy()) {
					static int s_u = 0;
					if (s_u++ < 30) logger::info("FlipArm: put-away of {:08X} reached us while an arm plays", a_obj->GetFormID());
				}
				const bool tabRight = TabArm::Busy() && Arm::g_on && !ui->GameIsPaused() && pc->AsActorState()->IsWeaponDrawn() &&
				                      pc->GetEquippedObject(false) == a_obj && pc->GetEquippedObject(true) != a_obj;
				if (TabArm::OnArm() && Arm::g_on && !ui->GameIsPaused() && pc->AsActorState()->IsWeaponDrawn() && pc->GetEquippedObject(true) == a_obj && pc->GetEquippedObject(false) != a_obj) {  // Dec 15g
					std::scoped_lock lk(g_lock);
					if (Arm::TabPick(pc, a_obj, nullptr, true)) {
						g_pend = {};
						return true;
					}
				}
				if ((Tab::Active() || TabArm::Busy()) && !tabRight) {  // Dec 14b: a put-away pressed during Tab waits for Tab to end too (Dec 15d: not the right hand's)
					if (!TabArm::Busy() || ui->GameIsPaused() || !pc->AsActorState()->IsWeaponDrawn()) return false;
					const bool l = pc->GetEquippedObject(true) == a_obj;
					if (!l && pc->GetEquippedObject(false) != a_obj) return false;
					std::scoped_lock lk(g_lock);
					g_pend = { a_obj, nullptr, Slot(l), 1, true, true };
					return true;
				}
				const bool fromMenu = ui->GameIsPaused();
				if (fromMenu && !ui->IsMenuOpen("InventoryMenu") && !ui->IsMenuOpen("FavoritesMenu")) return false;
				if (!pc->AsActorState()->IsWeaponDrawn() && !Arm::Busy()) return false;
				auto *lo = pc->GetEquippedObject(true), *ro = pc->GetEquippedObject(false);
				bool left;
				if (lo == a_obj && ro != a_obj) left = true;
				else if (ro == a_obj && lo != a_obj) left = false;
				else if (lo == a_obj) left = a_p->equipSlot == Slot(true);  // the same item in both hands
				else return false;  // not in a hand
				std::scoped_lock l(g_lock);
				if (g_s != S::kIdle) return false;
				if (Hand::g_phase) {
					g_pend = { a_obj, nullptr, Slot(left), 1, true, true };
					return true;
				}
				if (Arm::Back(pc, a_obj)) return true;  // Dec 15: its hotkey pressed while the hand goes down for another item - it stays
				if (Arm::UnPick(pc, left, a_obj)) {  // Dec 14h
					if (fromMenu)
						for (const char* m : { "InventoryMenu", "FavoritesMenu", "TweenMenu" })
							if (ui->IsMenuOpen(m)) RE::UIMessageQueue::GetSingleton()->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
					return true;
				}
				{
					static int s_f = 0;
					if (Arm::g_on && s_f++ < 30)
						logger::info("FlipArm: no arm piece to put away {:08X} (left {}, right {}) - {}", a_obj->GetFormID(), Hand::Kind(lo), Hand::Kind(ro), Arm::Busy() || TabArm::Busy() ? "waits" : "older path");
				}
				if (Arm::Busy() || TabArm::Busy()) {  // Dec 15: no piece for it - waits for the arm that plays / for Tab
					g_pend = { a_obj, nullptr, Slot(left), 1, true, true };
					return true;
				}
				if (!Hand::UnPick(pc, left)) return false;
				g_obj = a_obj;
				g_snd = true;
				g_un = true;
				Hand::g_phase = 1;
				Hand::g_t0 = -1.0;
				if (fromMenu)
					for (const char* m : { "InventoryMenu", "FavoritesMenu", "TweenMenu" })
						if (ui->IsMenuOpen(m)) RE::UIMessageQueue::GetSingleton()->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
				return true;
			}
			struct UnequipHook {
				static std::uint64_t thunk(RE::ActorEquipManager* a_m, RE::Actor* a_a, RE::TESBoundObject* a_o, const RE::ObjectEquipParams* a_p) {
					if (UnIntercept(a_a, a_o, a_p)) return 1;
					return func(a_m, a_a, a_o, a_p);
				}
				static inline REL::Relocation<decltype(thunk)> func;
			};
			struct RemoveHook {  // PlayerCharacter::RemoveItem (vtable 0x56): a member function on both sides, so the hidden return slot matches
				using Fn = RE::ObjectRefHandle (RemoveHook::*)(RE::TESBoundObject*, std::int32_t, RE::ITEM_REMOVE_REASON, RE::ExtraDataList*, RE::TESObjectREFR*, const RE::NiPoint3*, const RE::NiPoint3*);
				static inline Fn func = nullptr;
				RE::ObjectRefHandle Thunk(RE::TESBoundObject* a_i, std::int32_t a_n, RE::ITEM_REMOVE_REASON a_r, RE::ExtraDataList* a_x, RE::TESObjectREFR* a_to, const RE::NiPoint3* a_at, const RE::NiPoint3* a_rot) {
					++g_removing;
					auto h = (this->*func)(a_i, a_n, a_r, a_x, a_to, a_at, a_rot);
					--g_removing;
					return h;
				}
			};
			void InstallUnequip() {
				static_assert(sizeof(RemoveHook::Fn) == sizeof(std::uintptr_t));
				const auto site = REL::RelocationID(37945, 38901).address() + REL::Relocate(0x138, 0x1B9);
				if (*reinterpret_cast<const std::uint8_t*>(site) != 0xE8) {
					logger::info("FlipSwap: put-away hook skipped - no call at {:X}", site - REL::Module::get().base());
					return;
				}
				auto mine = &RemoveHook::Thunk;
				std::uintptr_t a = 0;
				std::memcpy(&a, &mine, sizeof a);
				const auto old = REL::Relocation<std::uintptr_t>{ RE::VTABLE_PlayerCharacter[0] }.write_vfunc(0x56, a);
				std::memcpy(&RemoveHook::func, &old, sizeof old);
				UnequipHook::func = SKSE::GetTrampoline().write_call<5>(site, UnequipHook::thunk);
				logger::info("FlipSwap: put-away hook on");
			}
			// Dec 13 v4 (user: "as soon as we press 4 ... it's already in the hand"): the compass's draw starts with the hand low
			// (anim compass_equip_v8: out of view until ~0.35 s), but the game shows the model at once, so it rode the hand down -
			// SHIELD stays hidden that long after a compass equip
			void CompassTick() {
				if (g_compassUntil < 0.0) return;
				auto* pc = PC();
				auto* root = pc ? pc->Get3D(true) : nullptr;
				auto* n = root ? root->GetObjectByName("SHIELD") : nullptr;
				const bool on = Now() < g_compassUntil;
				if (n) n->SetAppCulled(on);
				if (!on) g_compassUntil = -1.0;
			}
			// Dec 13b (user: "the arms flicker in place, most where an equip / unequip starts or ends"): during each one-hand swap
			// and Tab, both 1st-person hands are followed in the camera's frame every frame; the biggest sudden change of their
			// motion (a pop: units the hand jumped beyond its own movement) is logged once per swap with when it happened, and
			// any frame the 1st-person model was rebuilt (an equip re-attaches the arms) - so the next test shows the cause.
			namespace Watch {
				RE::NiPoint3 g_p[2], g_v[2];
				bool g_have = false, g_on = false;
				int g_code = 0, g_lines = 0;
				double g_t0 = 0.0, g_worst[2] = { 0.0, 0.0 }, g_at[2] = { 0.0, 0.0 };
				RE::NiAVObject* g_root = nullptr;
				RE::NiAVObject* g_m[2] = { nullptr, nullptr };  // Dec 14: the item model hanging on SHIELD / WEAPON (1st person)
				int g_mLines = 0;
				// Dec 14b (the jump right after an equip is the same size whatever the clip, on both arms, zz10 log): the last
				// 10 frames are kept; a jump over 8 units writes them out with 4 more - both hands in the camera's and the
				// model's frame, the shoulders and the camera bone in the model's frame, the upper arm / forearm turns as the
				// animation set them, the arm scales and the weapon state - enough to tell which pose showed on that frame.
				struct Rec {
					float t = 0, dt = 0;
					int ws = 0;
					RE::NiPoint3 hc[2], hr[2], cl[2], cam;
					float rot[4][6]{};
					float sc[3]{};
					float spd = 0, dir = 0;
				};
				Rec g_ring[10];
				int g_rn = 0, g_after = -1, g_dumps = 0, g_buzz = 0;
				double g_lastT = 0.0;
				// Dec 14e (user: just walking, "both hands stutter together ... shaking violently in that split second, a few
				// pixels"): code 1 = first person, weapon out, no swap. a_buzz = both hands reversed their motion on the same
				// frame (a shake, not a sway - a sway is slow where it turns); such frames are written out the same way (6 times).
				void Keep(RE::PlayerCharacter* a_pc, RE::NiAVObject* a_root, double a_t, const RE::NiPoint3 a_hc[2], double a_pop, bool a_buzz) {
					static constexpr const char* kArm[4] = { "NPC L UpperArm [LUar]", "NPC L Forearm [LLar]", "NPC R UpperArm [RUar]", "NPC R Forearm [RLar]" };
					Rec r;
					r.t = static_cast<float>(a_t);
					r.dt = static_cast<float>(a_t - g_lastT);
					g_lastT = a_t;
					r.ws = static_cast<int>(a_pc->AsActorState()->GetWeaponState());
					const auto rinv = a_root->world.rotate.Transpose();
					const auto In = [&](const char* a_n) {
						auto* o = a_root->GetObjectByName(a_n);
						return o ? rinv * (o->world.translate - a_root->world.translate) : RE::NiPoint3{};
					};
					r.hc[0] = a_hc[0], r.hc[1] = a_hc[1];
					r.hr[0] = In("NPC L Hand [LHnd]"), r.hr[1] = In("NPC R Hand [RHnd]");
					r.cl[0] = In("NPC L Clavicle [LClv]"), r.cl[1] = In("NPC R Clavicle [RClv]");
					r.cam = In("Camera1st [Cam1]");
					for (int i = 0; i < 4; ++i)
						if (auto* o = a_root->GetObjectByName(kArm[i])) {
							for (int k = 0; k < 6; ++k) r.rot[i][k] = o->local.rotate.entry[k / 3][k % 3];
							if (i % 2 == 0) r.sc[i / 2] = o->local.scale;
						}
					r.sc[2] = a_root->local.scale;
					a_pc->GetGraphVariableFloat("Speed", r.spd);
					a_pc->GetGraphVariableFloat("Direction", r.dir);
					g_ring[g_rn++ % 10] = r;
					if (g_after < 0 && g_rn > 3 && a_pop > 8.0 && g_code != 1 && g_dumps < 8) g_after = 4, ++g_dumps;
					else if (g_after < 0 && g_rn > 3 && a_buzz && g_buzz < 6) g_after = 4, ++g_buzz;
					else if (g_after > 0) --g_after;
					if (g_after != 0) return;
					g_after = -1;
					const auto P = [](const RE::NiPoint3& a_p) { return std::format("{:.1f} {:.1f} {:.1f}", a_p.x, a_p.y, a_p.z); };
					for (int k = std::max(0, g_rn - 10); k < g_rn; ++k) {
						const auto& q = g_ring[k % 10];
						std::string rots;
						for (int i = 0; i < 4; ++i) rots += std::format(" | {:.3f} {:.3f} {:.3f} {:.3f} {:.3f} {:.3f}", q.rot[i][0], q.rot[i][1], q.rot[i][2], q.rot[i][3], q.rot[i][4], q.rot[i][5]);
						logger::info("FlipSwapFrames: code {} t {:.3f} dt {:.3f} ws {} | Lc {} | Rc {} | Lr {} | Rr {} | clL {} | clR {} | cam {}{} | sc {:.3f} {:.3f} {:.3f} | spd {:.1f} dir {:.2f}", g_code, q.t, q.dt, q.ws, P(q.hc[0]), P(q.hc[1]), P(q.hr[0]), P(q.hr[1]), P(q.cl[0]), P(q.cl[1]), P(q.cam), rots, q.sc[0], q.sc[1], q.sc[2], q.spd, q.dir);
					}
				}
				void Frame(RE::PlayerCharacter* a_pc, int a_code) {
					if (!a_code) {
						if (g_on && g_code != 1 && g_lines < 60) {
							++g_lines;
							logger::info("FlipSwapWatch: code {} - biggest pop left {:.1f} at {:.2f} s, right {:.1f} at {:.2f} s", g_code, g_worst[0], g_at[0], g_worst[1], g_at[1]);
						}
						g_on = g_have = false;
						return;
					}
					auto* root = a_pc->Get3D(true);
					if (!root) return;
					if (!g_on || a_code != g_code) {
						if (g_on && g_code != 1 && g_lines < 60) {
							++g_lines;
							logger::info("FlipSwapWatch: code {} - biggest pop left {:.1f} at {:.2f} s, right {:.1f} at {:.2f} s", g_code, g_worst[0], g_at[0], g_worst[1], g_at[1]);
						}
						g_on = true, g_have = false, g_code = a_code, g_t0 = Now(), g_root = root;
						g_rn = 0, g_after = -1, g_lastT = 0.0;
						g_worst[0] = g_worst[1] = 0.0;
					}
					const double t = Now() - g_t0;
					if (root != g_root && g_lines < 60) {
						++g_lines;
						logger::info("FlipSwapWatch: code {} - the 1st-person model was rebuilt at {:.2f} s", g_code, t);
					}
					g_root = root;
					// Dec 14 (user: "the hands and the shield sort of just disappear"): does the engine take an item model off its
					// node at the equip (a real blink), or does the arm only jump? Logs each time a hand's model leaves / comes back.
					for (int i = 0; i < 2; ++i) {
						RE::NiAVObject* m = nullptr;
						if (auto* n = root->GetObjectByName(i ? "WEAPON" : "SHIELD"); n && n->AsNode())
							for (auto& c : n->AsNode()->GetChildren())
								if (c && !c->GetAppCulled()) {
									m = c.get();
									break;
								}
						if (g_have && m != g_m[i] && g_code != 1 && g_mLines < 80) {
							++g_mLines;
							logger::info("FlipSwapWatch: code {} - {} item model {} at {:.2f} s", g_code, i ? "right" : "left", !m ? "GONE" : !g_m[i] ? "back" : "replaced", t);
						}
						g_m[i] = m;
					}
					auto* cam = root->GetObjectByName("Camera1st [Cam1]");
					const auto& cw = cam ? cam->world : root->world;
					const auto inv = cw.rotate.Transpose();
					double big = 0.0;
					int rev = 0;
					for (int i = 0; i < 2; ++i) {
						auto* h = root->GetObjectByName(i ? "NPC R Hand [RHnd]" : "NPC L Hand [LHnd]");
						if (!h) return;
						const auto p = inv * (h->world.translate - cw.translate);
						if (g_have) {
							const auto v = p - g_p[i];
							const double pop = (v - g_v[i]).Length();
							if (pop > g_worst[i]) g_worst[i] = pop, g_at[i] = t;
							big = std::max(big, pop);
							if (const float a = v.Length(), b = g_v[i].Length(); a > 0.3f && b > 0.3f && v.Dot(g_v[i]) < -0.5f * a * b) ++rev;
							g_v[i] = v;
						} else g_v[i] = {};
						g_p[i] = p;
					}
					Keep(a_pc, root, t, g_p, big, rev == 2);
					g_have = true;
				}
			}
			// Dec 14f - the "buzzing" (user: just walking, "both hands stutter together ... shaking violently in that split second";
			// zz14 recorder): on a long frame the first-person model's own size was 1.000 instead of 1.100 for exactly one
			// frame - the whole arm rig shrank 9 % towards the feet and came back. A size that slips for up to 3 frames after
			// 30 steady ones is put back (and the model's transforms redone) before it is drawn; a lasting change is taken over.
			void RootScale(RE::PlayerCharacter* a_pc) {
				static float s_ok = 0.0f;
				static int s_held = 0, s_bad = 0, s_n = 0;
				static RE::NiAVObject* s_root = nullptr;
				auto* cam = RE::PlayerCamera::GetSingleton();
				auto* root = cam && cam->IsInFirstPerson() ? a_pc->Get3D(true) : nullptr;
				if (!root || root != s_root) {
					s_root = root;
					s_held = s_bad = 0;
					s_ok = root ? root->local.scale : 0.0f;
					return;
				}
				const float sc = root->local.scale;
				if (std::abs(sc - s_ok) < 1e-4f) {
					if (s_held < 1000) ++s_held;
					s_bad = 0;
					return;
				}
				if (s_held >= 30 && s_bad < 3) {
					++s_bad;
					root->local.scale = s_ok;
					UpdateKeepPrev(root);  // Dec 15f
					if (s_n++ < 12) logger::info("FlipSwap: the first-person model's size was {:.3f} for a frame (normally {:.3f}) - put back", sc, s_ok);
					return;
				}
				s_ok = sc;
				s_held = s_bad = 0;
			}
			// Dec 14f/g: a 2 s test turned the left forearm 40 degrees here every frame (+ Update) - the user saw the arm "stuck in
			// a weird" pose, steady: a bone written at this point reaches the screen. That is the ground for our own arm player.
			void Full(RE::PlayerCharacter* pc, double now, RE::WEAPON_STATE ws);
			void Step() {  // main thread, every frame
				CompassTick();
				if (auto* p = PC()) {
					auto* cam = RE::PlayerCamera::GetSingleton();
					Watch::Frame(p, Hand::g_phase ? Hand::g_plan.code : TabArm::Busy() ? TabArm::Code() : Arm::Busy() ? Arm::Code() : (cam && cam->IsInFirstPerson() && p->AsActorState()->IsWeaponDrawn()) ? 1 : 0);
					RootScale(p);
					std::scoped_lock l(g_lock);
					Arm::Tick(p);  // Dec 14h: our own arm player writes the arms last
				}
				if (g_s == S::kIdle && !Hand::g_phase) {
					// Dec 14c (user: "my torch is stuck in a loop of animation which I cannot exit", after loading Save267 - written the
					// second swap 5365 began): the swap code is a game global and the arm layer + the menu / activate lock live in the
					// save too, but this DLL starts fresh - nothing ever ended them and the layer clip looped for good. A swap code
					// with no swap / Tab running is stale: code 0, layer stopped (again a second later), items shown, controls back.
					static double s_stopAgain = -1.0;
					if (Hand::g_glob && Hand::g_glob->value != 0.0f && !TabArm::Busy() && !Arm::Busy() && Arm::g_codeUntil < 0.0) {
						if (auto* p = PC()) {
							static int s_n = 0;
							if (s_n++ < 5) logger::info("FlipSwap: swap code {:.0f} with no swap running (a save made mid-swap) - arm layer stopped, items shown, controls back", Hand::g_glob->value);
							Hand::g_glob->value = 0.0f;
							p->NotifyAnimationGraph("OffsetGPMAStop");
							p->SetGraphVariableInt("iGPMAOffsetType", 0);
							Hand::Cull(p, "SHIELD", false);
							Hand::Cull(p, "WEAPON", false);
							Hand::g_locked = true;  // the lock came with the save: take it off for real
							Hand::Lock(false);
							s_stopAgain = Now() + 1.0;
						}
					} else if (s_stopAgain > 0.0 && Now() >= s_stopAgain) {
						s_stopAgain = -1.0;
						if (auto* p = PC()) p->NotifyAnimationGraph("OffsetGPMAStop");
					}
					if (g_pend.obj && !TabArm::Busy() && !Tab::Active() && !Arm::Busy()) {  // Dec 14b: picked during Tab - its turn now
						Pend q;
						{
							std::scoped_lock l(g_lock);
							q = g_pend;
							g_pend = {};
						}
						if (auto* p = PC(); p && q.obj && q.un) RE::ActorEquipManager::GetSingleton()->UnequipObject(p, q.obj, nullptr, 1, q.slot, false, false, true, false, nullptr);
						else if (p && q.obj) RE::ActorEquipManager::GetSingleton()->EquipObject(p, q.obj, q.xl, q.count, q.slot, false, false, q.snd, false);
					}
					return;
				}
				auto* pc = PC();
				auto* ui = RE::UI::GetSingleton();
				static double last = 0.0;
				if (!pc || !ui || ui->GameIsPaused()) return;
				const double now = Now();
				if (now - last > 0.1 && Hand::g_phase && Hand::g_t0 > 0.0) Hand::g_t0 += now - last;  // paused mid-swap: its clock waited
				last = now;
				const auto ws = pc->AsActorState()->GetWeaponState();
				Pend re;
				{
					std::scoped_lock l(g_lock);
					if (Hand::g_phase) HandStep(pc, now, ws, re);
					else Full(pc, now, ws);
				}
				if (re.obj && re.un) RE::ActorEquipManager::GetSingleton()->UnequipObject(pc, re.obj, nullptr, 1, re.slot, false, false, true, false, nullptr);
				else if (re.obj) RE::ActorEquipManager::GetSingleton()->EquipObject(pc, re.obj, re.xl, re.count, re.slot, false, false, re.snd, false);
			}
			void Full(RE::PlayerCharacter* pc, double now, RE::WEAPON_STATE ws) {  // under g_lock: full sheathe, swap, draw (Dec 12n)
				switch (g_s) {
				case S::kStart:
					pc->DrawWeaponMagicHands(false);
					g_s = S::kSheathe;
					g_t = now;
					break;
				case S::kSheathe:
					if (ws == RE::WEAPON_STATE::kSheathed || now - g_t > 2.0) {
						EquipNow(pc);
						pc->DrawWeaponMagicHands(true);
						g_s = S::kDraw;
						g_t = now;
					}
					break;
				case S::kDraw:
					if (ws == RE::WEAPON_STATE::kDrawn || now - g_t > 3.0) g_s = g_obj ? S::kStart : S::kIdle;  // pressed again meanwhile: once more
					break;
				default:
					break;
				}
			}
		}

		// ---- the 3D HUD (Dec 12e, rebuilt Dec 12m) -------------------------------------------------------------------
		// User: "make these real 3D items" - camera-facing billboards that ride the hand like the compass needle: no projection,
		// the same in first and third person. Rings are 72 ink segments each (R_x_00..71) shown up to the value, a start blot
		// (R_x_B0) and an end blot turned round to the value (node R_x_E). Words are ready-made tiles (one per choice in each
		// slot node: TT_* time, TD_* date, LV_* level); free text is character quads. Main thread, every frame; only what
		// changed is touched. Since Dec 12m the models are our own, hung on the skeleton by Tick below.
		namespace H3 {
			constexpr int kSeg = 72;
			float g_tpScale = 2.0f;  // third person: the camera is far, the faced groups are drawn this much bigger
			constexpr std::pair<std::string_view, float> kTileW[] = { { "0", 0.4925f }, { "1", 0.4030f }, { "2", 0.4925f }, { "3", 0.4776f }, { "4", 0.5075f }, { "5", 0.4925f }, { "6", 0.4925f }, { "7", 0.4627f }, { "8", 0.4776f }, { "9", 0.4925f }, { ":", 0.2985f }, { "AM", 1.0896f }, { "PM", 1.0149f }, { ",", 0.2985f }, { "of", 0.6567f }, { "st", 0.5522f }, { "nd", 0.8209f }, { "rd", 0.7164f }, { "th", 0.6269f }, { "Sundas", 2.1493f }, { "Morndas", 2.5821f }, { "Tirdas", 1.8209f }, { "Middas", 2.1642f }, { "Turdas", 1.9552f }, { "Fredas", 1.9851f }, { "Loredas", 2.3433f }, { "Morning Star", 3.8060f }, { "Sun's Dawn", 3.3284f }, { "First Seed", 2.9403f }, { "Rain's Hand", 3.4328f }, { "Second Seed", 3.8507f }, { "Midyear", 2.4030f }, { "Sun's Height", 3.6418f }, { "Last Seed", 2.8358f }, { "Hearthfire", 2.9851f }, { "Frostfall", 2.3284f }, { "Sun's Dusk", 3.1493f }, { "Evening Star", 3.6866f } };  // Dec 12m: Jost 600 with its dark outline
			float TileW(std::string_view a_t) {
				for (const auto& [k, w] : kTileW)
					if (k == a_t) return w;
				return 0.5f;
			}
			struct Group {
				RE::NiAVObject* root = nullptr;
				std::unordered_map<std::string, RE::NiAVObject*> n;
				int k[5]{ -1, -1, -1, -1, -1 };
				std::string key[3];
				std::unordered_map<std::string, std::string> txt;  // last text per slot row
			};
			Group g_g[4][2];  // [vitals, clock, left fist ring, right fist ring][third, first person]
			void Index(Group& a_g, RE::NiAVObject* a_root) {
				a_g = Group{};
				a_g.root = a_root;
				if (!a_root) return;
				std::vector<RE::NiAVObject*> st{ a_root };
				while (!st.empty()) {
					auto* o = st.back();
					st.pop_back();
					if (!o) continue;
					if (!o->name.empty()) a_g.n[o->name.c_str()] = o;
					if (auto* nd = o->AsNode())
						for (auto& c : nd->GetChildren()) st.push_back(c.get());
				}
			}
			RE::NiAVObject* N(Group& a_g, const std::string& a_n) {
				const auto it = a_g.n.find(a_n);
				return it == a_g.n.end() ? nullptr : it->second;
			}
			void Vis(RE::NiAVObject* a_o, bool a_on) {
				if (a_o) a_o->SetAppCulled(!a_on);
			}
			// free text picks each glyph at run time: every character quad has a material of its own (the nif gives each a
			// distinct tiny UV offset), so moving its UVs to an atlas cell touches only it. Works for both looks (lit / fx).
			constexpr float kAdv[95] = { 0.2219f, 0.2424f, 0.3601f, 0.4612f, 0.4343f, 0.6116f, 0.5161f, 0.2219f, 0.2432f, 0.2432f, 0.4226f, 0.4666f, 0.2349f, 0.1663f, 0.2322f, 0.4136f, 0.4578f, 0.3533f, 0.4480f, 0.4260f, 0.4707f, 0.4419f, 0.4556f, 0.4136f, 0.4294f, 0.4556f, 0.2322f, 0.2720f, 0.4556f, 0.4438f, 0.4556f, 0.4316f, 0.5449f, 0.5044f, 0.4495f, 0.4941f, 0.5078f, 0.4185f, 0.3840f, 0.5669f, 0.5408f, 0.2192f, 0.2231f, 0.4680f, 0.3621f, 0.6111f, 0.5574f, 0.5732f, 0.4275f, 0.5938f, 0.4419f, 0.4287f, 0.3806f, 0.4810f, 0.5044f, 0.7312f, 0.4590f, 0.4480f, 0.4253f, 0.2515f, 0.3840f, 0.2515f, 0.3662f, 0.3738f, 0.2734f, 0.3738f, 0.4294f, 0.3518f, 0.4294f, 0.3972f, 0.2397f, 0.4268f, 0.3972f, 0.2019f, 0.1978f, 0.3828f, 0.1931f, 0.5710f, 0.3999f, 0.4116f, 0.4294f, 0.4294f, 0.2837f, 0.3174f, 0.2178f, 0.3999f, 0.3594f, 0.5217f, 0.3574f, 0.3567f, 0.3613f, 0.2708f, 0.2412f, 0.2708f, 0.4109f };  // Jost 600 glyph advances, ASCII 32..126, in cell widths
			RE::BSShaderProperty* Prop(RE::NiAVObject* a_o) {
				auto* g = a_o ? a_o->AsGeometry() : nullptr;
				return g ? netimmerse_cast<RE::BSShaderProperty*>(g->GetGeometryRuntimeData().properties[RE::BSGeometry::States::kEffect].get()) : nullptr;
			}
			constexpr std::uint32_t kTier[8] = { 0x9E3B36, 0xE0782E, 0xE8CF3A, 0x5DBB45, 0x3D7BE0, 0xF2F2F2, 0xB262E6, 0xE02020 };  // the gear icons' temper colours
			void Tint(RE::NiAVObject* a_o, std::uint32_t a_rgb) {  // Dec 12u: recolour one shape (fx base colour / lit emissive)
				auto* p = Prop(a_o);
				if (!p) return;
				const float r = ((a_rgb >> 16) & 255) / 255.0f, g = ((a_rgb >> 8) & 255) / 255.0f, b = (a_rgb & 255) / 255.0f;
				if (auto* fx = netimmerse_cast<RE::BSEffectShaderProperty*>(p)) {
					if (auto* m = static_cast<RE::BSEffectShaderMaterial*>(fx->material)) m->baseColor = RE::NiColorA(r, g, b, 1.0f);
				} else if (auto* lit = netimmerse_cast<RE::BSLightingShaderProperty*>(p); lit && lit->emissiveColor) {
					*lit->emissiveColor = RE::NiColor(r, g, b);
				}
			}
			// Dec 13 p2b (user screenshot: page 2 showed no text and every bar full): the nif loader shares one lit material
			// between look-alike quads, so a glyph's / bar's UV slide went to all of them. Each such quad gets its own copy
			// (the engine's own way: a new material, then SetMaterial(.., true) + SetupGeometry).
			int Unique(Group& a_g, std::string_view a_prefix) {
				int n = 0;
				for (auto& [nm, o] : a_g.n) {
					auto* g = o && std::string_view(nm).starts_with(a_prefix) ? o->AsGeometry() : nullptr;
					auto* p = g ? Prop(o) : nullptr;
					auto* m = p ? p->material : nullptr;
					auto* c = m ? m->Create() : nullptr;
					if (!c) continue;
					c->CopyMembers(m);
					p->SetMaterial(c, true);
					p->SetupGeometry(g);
					p->FinishSetupGeometry(g);
					c->~BSShaderMaterial();
					RE::free(c);
					++n;
				}
				return n;
			}
			void Cell(RE::NiAVObject* a_o, int a_cell) {  // atlases are 16 x 8 cells
				auto* p = Prop(a_o);
				if (p && p->material) p->material->texCoordOffset[0] = p->material->texCoordOffset[1] = RE::NiPoint2(static_cast<float>(a_cell % 16) / 16.0f, static_cast<float>(a_cell / 16) / 8.0f);
			}
			void Ring(Group& a_g, int a_i, const char* a_id, float a_frac) {
				const int k = static_cast<int>(std::lround(std::clamp(a_frac, 0.0f, 1.0f) * kSeg));
				if (k == a_g.k[a_i]) return;
				a_g.k[a_i] = k;
				for (int i = 0; i < kSeg; ++i) Vis(N(a_g, std::format("{}_{:02}", a_id, i)), i < k);
				Vis(N(a_g, std::format("{}_B0", a_id)), k > 0);
				if (auto* e = N(a_g, std::format("{}_E", a_id))) {
					Vis(e, k > 0 && k < kSeg);
					const float th = 2.0f * std::numbers::pi_v<float> * k / kSeg, c = std::cos(th), sn = std::sin(th);
					auto& m = e->local.rotate.entry;  // turned clockwise (as seen) from the top: (0, r) -> (r sin, r cos)
					m[0][0] = c;
					m[0][1] = sn;
					m[0][2] = 0.0f;
					m[1][0] = -sn;
					m[1][1] = c;
					m[1][2] = 0.0f;
					m[2][0] = 0.0f;
					m[2][1] = 0.0f;
					m[2][2] = 1.0f;
				}
			}
			struct S { const char* slot; std::string tile; float gap; };
			void Line(Group& a_g, int a_i, const std::vector<S>& a_s, float a_h) {
				std::string key;
				for (const auto& e : a_s) key += e.tile + "|";
				if (key == a_g.key[a_i]) return;
				a_g.key[a_i] = key;
				float total = 0.0f;
				for (const auto& e : a_s)
					if (!e.tile.empty()) total += (TileW(e.tile) + e.gap) * a_h;
				float x = -total / 2.0f;
				for (const auto& e : a_s) {
					auto* o = N(a_g, e.slot);
					if (!o) continue;
					Vis(o, !e.tile.empty());
					if (e.tile.empty()) continue;
					o->local.translate.x = x;
					if (auto* nd = o->AsNode()) {
						const std::string want = std::string(e.slot) + "_" + e.tile;
						for (auto& c : nd->GetChildren())
							if (c) Vis(c.get(), want == c->name.c_str());
					}
					x += (TileW(e.tile) + e.gap) * a_h;
				}
			}
			std::string D(int a_v) { return std::to_string(a_v); }
			// a row of character slots <prefix>_0..n-1 (h x h quads, left edge at their x): a_align 0 left of a_x, 1 centred, 2 ending at a_x
			void Text(Group& a_g, const std::string& a_prefix, int a_n, std::string a_s, float a_h, int a_align, float a_x) {
				for (auto& c : a_s)
					if (c < 32 || c > 126) c = '?';
				if (static_cast<int>(a_s.size()) > a_n) a_s = a_s.substr(0, a_n - 2) + "..";
				auto& last = a_g.txt[a_prefix];
				if (last == a_s && !last.empty()) return;
				last = a_s.empty() ? std::string("\x01") : a_s;
				float w = 0.0f;
				for (const char c : a_s) w += kAdv[c - 32] * a_h;
				float x = a_align == 0 ? a_x : a_align == 1 ? a_x - w / 2.0f : a_x - w;
				for (int k = 0; k < a_n; ++k) {
					auto* o = N(a_g, std::format("{}_{}", a_prefix, k));
					if (!o) continue;
					const bool on = k < static_cast<int>(a_s.size());
					Vis(o, on);
					if (!on) continue;
					const char c = a_s[k];
					Cell(o, c - 32);
					o->local.translate.x = x;
					x += kAdv[c - 32] * a_h;
				}
			}
			// Dec 13 v4c (user: the level number never flickers, the resistances do; thicker glyphs did not help): the resistances
			// are drawn like the level now - each character slot <prefix>_k holds ready-made tiles <prefix>_k_<c> (0-9, p = %,
			// m = -) and one is shown; nothing changes a material at run time (Text() slid each glyph's UVs, and the engine can share
			// one material between look-alike quads). Right-aligned: the text ends at a_xEnd.
			void Tiles(Group& a_g, const std::string& a_prefix, int a_n, std::string a_s, float a_h, float a_xEnd, int a_align = 2) {
				std::erase_if(a_s, [](char c) { return !((c >= '0' && c <= '9') || c == '%' || c == '-' || c == '.' || c == 'k' || c == 'M'); });  // Dec 13 v10: . k M for the gold amount
				if (static_cast<int>(a_s.size()) > a_n) a_s = a_s.substr(a_s.size() - a_n);
				auto& last = a_g.txt[a_prefix];
				if (last == a_s && !last.empty()) return;
				last = a_s.empty() ? std::string("\x01") : a_s;
				float w = 0.0f;
				for (const char c : a_s) w += kAdv[c - 32] * a_h;
				float x = a_align == 1 ? a_xEnd - w / 2.0f : a_xEnd - w;
				for (int k = 0; k < a_n; ++k) {
					auto* o = N(a_g, std::format("{}_{}", a_prefix, k));
					if (!o) continue;
					const bool on = k < static_cast<int>(a_s.size());
					Vis(o, on);
					if (!on) continue;
					const char c = a_s[k];
					o->local.translate.x = x;
					const std::string want = std::format("{}_{}_{}", a_prefix, k, c == '%' ? 'p' : c == '-' ? 'm' : c == '.' ? 'd' : c);
					if (auto* nd = o->AsNode())
						for (auto& ch : nd->GetChildren())
							if (ch) Vis(ch.get(), want == ch->name.c_str());
					x += kAdv[c - 32] * a_h;
				}
			}
			// the bar against what the character would have at most without the needs penalties (user: starving / debilitated /
			// cold shrink the maximum and the bar must show that). Dec 12j: Survival Mode Improved lowers the maximum with a
			// permanent modifier and keeps that penalty in Variable02 (stamina) / 03 (magicka) / 04 (health) - its own
			// AvPenaltyManager::GetMaxAttributeAv adds it back the same way (buffs stay counted, unlike the 12i guess)
			float TruePct(RE::ActorValue a_av) {
				auto* pc = PC();
				if (!pc) return 0.0f;
				auto* o = pc->AsActorValueOwner();
				const RE::ActorValue pen = a_av == RE::ActorValue::kHealth ? RE::ActorValue::kVariable04 : a_av == RE::ActorValue::kStamina ? RE::ActorValue::kVariable02 : RE::ActorValue::kVariable03;
				const float mx = o->GetPermanentActorValue(a_av) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, a_av) + std::max(0.0f, o->GetActorValue(pen));
				return mx > 0.0f ? std::clamp(o->GetActorValue(a_av) / mx, 0.0f, 1.0f) : 0.0f;
			}
			float NeedFill(RE::FormID a_val, RE::FormID a_max, const char* a_file, float a_defMax) {  // 1 = full / watered, -1 = no mod
				auto* dh = RE::TESDataHandler::GetSingleton();
				auto* v = dh ? dh->LookupForm<RE::TESGlobal>(a_val, a_file) : nullptr;
				auto* m = dh ? dh->LookupForm<RE::TESGlobal>(a_max, a_file) : nullptr;
				const float mx = m && m->value > 0.0f ? m->value : a_defMax;
				return v ? std::clamp(1.0f - v->value / mx, 0.0f, 1.0f) : -1.0f;
			}
			// the level's XP progress (0..1)
			float XpFrac() {
				auto* pc = PC();
				auto* sk = pc ? pc->GetInfoRuntimeData().skills : nullptr;
				auto* d = sk ? sk->data : nullptr;
				return d && d->levelThreshold > 0.0f ? std::clamp(d->xp / d->levelThreshold, 0.0f, 1.0f) : 0.0f;
			}
			// Adrenaline Gate: seconds left before it is ready again = AG_PlayerAlias's own Rest (read from the script, so
			// whatever speeds it up - Second Chance - is in it); -1 = not found
			float AdrenalineRest() {
				static RE::BGSRefAlias* alias = nullptr;
				static bool tried = false;
				if (!tried) {
					tried = true;
					auto* q = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESQuest>(0x800, "Adrenaline Gate.esp");
					if (q && !q->aliases.empty() && q->aliases[0] && q->aliases[0]->GetVMTypeID() == RE::BGSRefAlias::VMTYPEID) alias = static_cast<RE::BGSRefAlias*>(q->aliases[0]);
					logger::info("FlipStatsHud: adrenaline arc {}", alias ? "reads AG_PlayerAlias.Rest" : "off (Adrenaline Gate's alias not found)");
				}
				auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
				auto* pol = vm ? vm->GetObjectHandlePolicy() : nullptr;
				if (!alias || !pol) return -1.0f;
				RE::BSTSmartPointer<RE::BSScript::Object> obj;
				if (!vm->FindBoundObject(pol->GetHandleForObject(RE::BGSRefAlias::VMTYPEID, alias), "AG_PlayerAlias", obj) || !obj) return -1.0f;
				auto* ti = obj->GetTypeInfo();
				auto* it = ti ? ti->GetVariableIter() : nullptr;
				if (!it) return -1.0f;
				for (std::uint32_t i = 0; i < ti->GetNumVariables(); ++i)  // AG_PlayerAlias extends ReferenceAlias (no variables of its own): index = i
					if (_stricmp(it[i].name.c_str(), "Rest") == 0) return obj->variables[i].IsFloat() ? obj->variables[i].GetFloat() : -1.0f;
				return -1.0f;
			}
			// the arc right of the health ring: gold while ready; during the cooldown a grey arc fills from the bottom up
			void Adrenaline(Group& a_g) {
				static float restMax = 180.0f;
				const float rest = AdrenalineRest();
				int k;
				if (rest < 0.0f) k = -1;
				else if (rest <= 0.0f) {
					k = 100;
					restMax = 180.0f;
				} else {
					restMax = std::max(restMax, rest);
					k = std::clamp(static_cast<int>(std::lround((1.0f - rest / restMax) * 18.0f)), 0, 18);
				}
				const std::string key = std::to_string(k);
				auto& last = a_g.txt["R_A"];
				if (last == key) return;
				last = key;
				for (int i = 0; i < 18; ++i) {
					Vis(N(a_g, std::format("R_A_g_{:02}", i)), k == 100);
					Vis(N(a_g, std::format("R_A_c_{:02}", i)), k >= 0 && k < 100 && i < k);
				}
			}
			void Extras(Group& a_g) {  // icons + numbers round the rings, from the 4-a-second snapshot
				Snap sn;
				{
					std::scoped_lock l(g_snapLock);
					sn = g_snap;
				}
				if (!sn.ready) return;
				// Dec 12m (user: a sword stacked on every durability icon): no picture swapping any more - each slot node DU_<s>
				// holds a ready-made icon per kind and condition colour (DU_<s>_<icon>_<tier>, tier 7 = about to break); the
				// one that fits is shown, the rest stay hidden
				const Piece* bySlot[6]{};
				for (const auto& p : sn.pieces)
					if (p.slot >= 0 && p.slot < 6) bySlot[p.slot] = &p;
				int n = 0;
				for (const auto* p : bySlot) n += p != nullptr;
				int idx = 0;
				for (int s = 0; s < 6; ++s) {
					auto* slot = N(a_g, std::format("DU_{}", s));
					if (!slot) continue;
					const Piece* p = bySlot[s];
					Vis(slot, p != nullptr);
					if (!p) continue;
					// Dec 13 v9 (user): the card sits above the rings, landscape - gear in one row on top, centred
					slot->local.translate = RE::NiPoint3((static_cast<float>(idx++) - (n - 1) / 2.0f) * 1.6f, 1.25f, 0.0f);
					const int tier = std::clamp(static_cast<int>(std::floor((p->val - 100.0) / (2000.0 / 7.0))), 0, 6);
					// user: black outline layer + the fill in the tier colour (ready-made, 5 strips) that empties from the top as the piece
					// wears (100 = sound / tempered = full); broken = a red outline, no fill. No run-time tint (it never showed in the lit look)
					const int seg = p->brk ? 0 : std::clamp(static_cast<int>(std::lround(std::min(p->val, 100.0) / 20.0)), 1, 5);
					const std::string key = std::format("{}_{}_{}_{}", p->icon, seg, tier, p->brk);
					auto& last = a_g.txt[std::format("DU_{}", s)];
					if (last == key) continue;
					last = key;
					const std::string base = std::format("DU_{}_{}_", s, p->icon), fill = std::format("DU_{}_{}_{}_", s, p->icon, tier);
					if (auto* nd = slot->AsNode())
						for (auto& c : nd->GetChildren()) {
							if (!c) continue;
							const std::string_view nm = c->name.c_str();
							bool on = false;
							if (nm == base + "O") on = !p->brk;
							else if (nm == base + "R") on = p->brk;
							else if (nm.starts_with(fill) && nm.size() == fill.size() + 1) on = nm.back() - '0' < seg;
							Vis(c.get(), on);
						}
				}
				for (int i = 0; i < kRes; ++i) Tiles(a_g, std::format("RS_{}_c", i), 4, std::format("{:.0f}", sn.res[i]), 1.05f, 0.0f, 1);  // Dec 13 v9: small numbers centred above their icons, no % (tiles like the level)
			}

			// ---- Dec 12m: our own models, hung on the skeleton --------------------------------------------------------
			// User: the HUD clipped into the hand, the torch / enchant rings were gone, and Tab is the healing spell now - so
			// the pieces no longer live inside held items: meshes\FLIP\hud3d\VitalsHUD / ClockHUD / RingHUD.nif are loaded
			// once and a copy is hung on the skeleton of the view in use (the other view's copy hidden): the vitals on the left
			// magic node (the healing orb), the clock on the left hand's SHIELD node at the compass dial, a fist ring on SHIELD
			// (torch fuel, left weapon charge) or WEAPON (right weapon charge). Each sits g_fwd towards the camera ("it
			// shouldn't clip into our hand, so we can have it a bit forward") and faces it; first-person vitals also move a
			// little towards the middle of the screen (g_centre: "the hands in this animation are a little bit towards the side").
			bool g_on = true;     // Dec 12t: Native.ini [StatsHud] Hud3D - the vitals on the healing hand + the compass clock
			std::string g_style;  // "" lit (default), "_fx" the old blended look - Native.ini [StatsHud] Hud3DStyle
			float g_fwd = 6.0f, g_centre = 0.25f;
			RE::NiPointer<RE::NiNode> g_src[3];
			bool g_tried[3]{};
			RE::NiPointer<RE::NiAVObject> g_inst[4][2];
			RE::NiPointer<RE::NiNode> g_at[4][2];  // held, so the node it hangs on stays valid until it is moved

			RE::NiNode* Src(int a_m) {
				if (g_tried[a_m]) return g_src[a_m].get();
				g_tried[a_m] = true;
				static constexpr const char* kName[3] = { "VitalsHUD", "ClockHUD", "RingHUD" };
				RE::BSModelDB::DBTraits::ArgsType args{};
				for (const char* pre : { "FLIP\\hud3d\\", "Meshes\\FLIP\\hud3d\\" }) {
					const std::string path = std::format("{}{}{}.nif", pre, kName[a_m], g_style);
					RE::NiPointer<RE::NiNode> m;
					const auto err = RE::BSModelDB::Demand(path.c_str(), m, args);
					logger::info("FlipStatsHud 3D: {} {} ({})", path, m ? "loaded" : "not loaded", static_cast<int>(err));
					if (m) {
						g_src[a_m] = m;
						break;
					}
				}
				return g_src[a_m].get();
			}
			RE::NiAVObject* Inst(int a_k, int a_v) {
				if (!g_inst[a_k][a_v]) {
					auto* s = Src(a_k >= 2 ? 2 : a_k);
					auto* c = s ? s->Clone() : nullptr;
					if (!c) return nullptr;
					g_inst[a_k][a_v].reset(static_cast<RE::NiAVObject*>(c));
				}
				return g_inst[a_k][a_v].get();
			}
			// shows copy k of view v hung on a_at (nullptr: hidden where it is)
			RE::NiAVObject* Hang(int a_k, int a_v, RE::NiAVObject* a_at) {
				auto* nd = a_at ? a_at->AsNode() : nullptr;
				if (!nd) {
					if (g_inst[a_k][a_v]) g_inst[a_k][a_v]->SetAppCulled(true);
					return nullptr;
				}
				auto* o = Inst(a_k, a_v);
				if (!o) return nullptr;
				if (g_at[a_k][a_v].get() != nd || o->parent != nd) {
					if (o->parent) o->parent->DetachChild2(o);
					nd->AttachChild(o, true);
					g_at[a_k][a_v].reset(nd);
					Index(g_g[a_k][a_v], o);
					logger::info("FlipStatsHud 3D: piece {} hung in {} person on {} ({} named nodes)", a_k, a_v ? "first" : "third", nd->name.c_str(), g_g[a_k][a_v].n.size());
					if (a_k == 0) logger::info("FlipStatsHud 3D: page 2 - {} quads got their own material", Unique(g_g[a_k][a_v], "P2_"));
				}
				o->SetAppCulled(false);
				return o;
			}
			// at a_base in the node's frame, moved a_fwd towards the camera and (a_centre) sideways towards the screen middle
			void Place(RE::NiAVObject* a_o, const RE::NiPoint3& a_base, float a_fwd, float a_centre, float a_scale) {
				auto* p = a_o->parent;
				auto* pcam = RE::PlayerCamera::GetSingleton();
				if (!p || !pcam || !pcam->cameraRoot) return;
				const auto& W = p->world;
				const float ws = W.scale > 1e-4f ? W.scale : 1.0f;
				const RE::NiPoint3 at = W.translate + (W.rotate * a_base) * ws;
				const RE::NiPoint3 cam = pcam->cameraRoot->world.translate;
				RE::NiPoint3 off{};
				RE::NiPoint3 d = cam - at;
				const float len = d.Length();
				if (len > 1.0f) off = d * (a_fwd / len);
				if (a_centre > 0.0f) {  // first person: the camera turns with the player - its right is the player's right
					const float z = PC()->GetAngleZ();
					const RE::NiPoint3 right(std::cos(z), -std::sin(z), 0.0f);
					off -= right * ((at - cam).Dot(right) * a_centre);
				}
				a_o->local.translate = a_base + (W.rotate.Transpose() * off) / ws;
				a_o->local.rotate = RE::NiMatrix3();
				a_o->local.scale = a_scale;
			}
			// Dec 12u v3 (user: "the hud is completely flat... like it's tracking our camera, it needs to be moving in 3D"): no billboard
			// any more. First person: a fixed spot + turn in NPC L Hand's frame, so it moves AND turns with the hand like a spell cast
			// from the palm (at the rest pose it sits where the old code put it, facing the camera: preview/lock.py on the Tab hold v3 and
			// the compass v8 hold). Third person: turned to face the camera here.
			constexpr float kLockT[2][3] = { { -1.776f, -6.574f, 0.916f },  /* Dec 13 v9: 2 units lower in the HUD plane (the card now sits above the rings) */ { -0.75f, -7.329f, 6.215f } };  // vitals v5: on the palm (preview/lock.py palm_lock), Dec 13 v4: 2.5 further off it (user: the thumb / wrist covered the rings; preview/thumbchk2.py: the thumb tip comes 1.7 through); clock Dec 13: ON the dial (dial_lock)
			constexpr float kLockR[2][3][3] = { { { 0.9483f, -0.054f, -0.3128f }, { -0.3099f, -0.37f, -0.8758f }, { -0.0684f, 0.9274f, -0.3677f } },  // palm's turn, 55 % toward the camera
				{ { 0.7248f, -0.6808f, -0.1052f }, { -0.543f, -0.4706f, -0.6955f }, { 0.424f, 0.5612f, -0.7108f } } };  // Dec 13: facing the camera, averaged over the hold loop
			constexpr float kLockS[2] = { 1.2f, 1.0f };  // Dec 13 v9: vitals 1.4 -> 1.2 (user screenshot: rings ~245 px, the card above them must stay on screen)
			// Dec 12u v4 (user): the rings and the card show only once the healing draw is done; the card pops out from behind the
			// rings like the perk book's cards (slight overshoot); let go of Tab -> the card slides back in, then the rings close,
			// then the hand goes down (Lower() waits for this)
			float Ease(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
			float Back(float x) { x = std::clamp(x, 0.0f, 1.0f) - 1.0f; return 1.0f + 2.6f * x * x * x + 1.6f * x * x; }
			// ---- Dec 13: Tab page 2 (user: while holding Tab, scroll up -> buffs / debuffs / disease + the needs strip, scroll
			// down -> back; it opens on the page it was left on; every piece animates in and out). The same nif and hand lock as
			// page 1 ("use whatever method you use for the current tab menu"): PAGE2 = P2_S (strip) + P2_C0..2 (cards), free text
			// (each glyph quad slides its UVs), bars slide their UVs (left half of the bar texture filled), colours baked in
			int g_page = 0;               // 0 = rings + gear card, 1 = page 2
			double g_swAt = -10.0;        // when the page last changed
			double g_p2Next[2] = { 0.0, 0.0 };
			constexpr const char* kPageFile = "Data/SKSE/Plugins/EquipmentDurability/FLIP_TabPage.txt";
			void LoadPage() {
				std::ifstream f(kPageFile);
				int p = 0;
				if (f >> p) g_page = p == 1 ? 1 : 0;
			}
			void SetPage(int a_p) {  // main thread; one change at a time (the last one must have finished)
				if (a_p == g_page || Now() - g_swAt < 0.45 || !Tab::Shown() || g_closing) return;
				g_page = a_p;
				g_swAt = Now();
				g_p2Next[0] = g_p2Next[1] = 0.0;
				std::ofstream(kPageFile) << g_page;
				static int s_log = 0;
				if (s_log++ < 10) logger::info("FlipStatsHud: Tab page {}", g_page + 1);
			}
			constexpr float kNameH = 0.775f / 0.72f, kValH = 0.652f / 0.72f, kSubH = 0.571f / 0.72f, kGoldH = 0.61f / 0.72f;  // glyph cells (font = 0.72 cell)
			constexpr float kRight = 9.62f / 2.0f - 0.57f, kGoldR = 15.0f - 0.65f, kCoin = 0.9f;  // = make_hud3p.py
			float Width(const std::string& a_s, float a_h) {
				float w = 0.0f;
				for (const char c : a_s) w += kAdv[(c >= 32 && c <= 126 ? c : '?') - 32] * a_h;
				return w;
			}
			std::string Fit(std::string a_s, float a_h, float a_w) {  // cut to a width, ".." at the end
				for (auto& c : a_s)
					if (c < 32 || c > 126) c = '?';
				if (Width(a_s, a_h) <= a_w) return a_s;
				while (!a_s.empty() && Width(a_s + "..", a_h) > a_w) a_s.pop_back();
				return a_s + "..";
			}
			void Bar(RE::NiAVObject* a_o, float a_f) {  // a_f < 0: hidden
				Vis(a_o, a_f >= 0.0f);
				auto* p = a_f >= 0.0f ? Prop(a_o) : nullptr;
				if (p && p->material) p->material->texCoordOffset[0] = p->material->texCoordOffset[1] = RE::NiPoint2(0.5f - 0.5f * std::clamp(a_f, 0.0f, 1.0f), 0.0f);
			}
			struct Row {
				std::string name, val, sub;
				float frac = 1.0f, left = 0.0f;
				int kind = 0;  // 0 timed / building up, 1 no end (constant), 2 caught
			};
			std::string Clock(float a_s) {
				const int t = static_cast<int>(a_s);
				return t >= 3600 ? std::format("{}h", t / 3600) : std::format("{}:{:02}", t / 60, t % 60);
			}
			std::vector<Row> FxRows(bool a_bad) {  // user: buffs = only ones with a timer (no gear / always-on); debuffs = everything
				std::vector<Row> out;
				auto* list = PC()->AsMagicTarget()->GetActiveEffectList();
				if (!list) return out;
				for (auto* ae : *list) {
					auto* base = ae ? ae->GetBaseObject() : nullptr;
					if (!base || base->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) continue;
					if (ae->flags.any(RE::ActiveEffect::Flag::kInactive, RE::ActiveEffect::Flag::kDispelled) || base->IsDetrimental() != a_bad) continue;
					auto* sp = ae->spell;
					if (sp && sp->GetSpellType() == RE::MagicSystem::SpellType::kDisease) continue;  // the disease card has those
					const bool timed = ae->duration > 0.0f;
					if (!a_bad && (!timed || (sp && sp->GetCastingType() == RE::MagicSystem::CastingType::kConstantEffect))) continue;
					const char* nm = sp && sp->GetName() && *sp->GetName() ? sp->GetName() : base->GetName();
					if (!nm || !*nm || std::any_of(out.begin(), out.end(), [&](const Row& r) { return r.name == nm; })) continue;  // one line per spell
					Row r;
					r.name = nm;
					const char* en = base->GetName();
					const std::string mg = std::abs(ae->magnitude) >= 1.0f ? std::format("{:.0f}", std::abs(ae->magnitude)) : "";
					r.sub = en && *en && r.name != en ? (mg.empty() ? std::string(en) : std::format("{} {}", en, mg)) : mg;
					if (timed) {
						r.left = std::max(0.0f, ae->duration - ae->elapsedSeconds);
						r.val = Clock(r.left);
						r.frac = r.left / ae->duration;
					} else {
						r.kind = 1;
						r.left = 1e9f;
					}
					out.push_back(std::move(r));
				}
				std::stable_sort(out.begin(), out.end(), [](const Row& a, const Row& b) { return a.left < b.left; });  // soonest to end on top
				if (out.size() > 6) out.resize(6);
				return out;
			}
			std::vector<Row> DiseaseRows() {  // caught ones, then FlipDisease's build-ups (most first)
				std::vector<Row> out;
				for (auto* s : PC()->GetActorRuntimeData().addedSpells)
					if (s && s->GetSpellType() == RE::MagicSystem::SpellType::kDisease && s->GetName() && *s->GetName()) {
						Row r;
						r.name = s->GetName();
						r.kind = 2;
						r.sub = "cure: priest or potion";
						out.push_back(std::move(r));
					}
				auto build = FlipDiseaseBuild();
				std::sort(build.begin(), build.end(), [](const auto& a, const auto& b) { return std::get<1>(a) > std::get<1>(b); });
				for (const auto& [nm, pts, cap, fade] : build) {
					Row r;
					r.name = nm;
					r.val = std::format("{:.0f}/{:.0f}", pts, cap);
					r.frac = cap > 0.0f ? pts / cap : 0.0f;
					r.sub = std::format("fades {:.0f} a game hour", fade);
					out.push_back(std::move(r));
				}
				if (out.size() > 6) out.resize(6);
				return out;
			}
			void Rows(Group& a_g, int a_c, const std::vector<Row>& a_rows) {
				for (int r = 0; r < 6; ++r) {
					const std::string p = std::format("P2_{}_{}", a_c, r);
					const bool on = r < static_cast<int>(a_rows.size());
					Vis(N(a_g, p), on);
					if (!on) continue;
					const Row& x = a_rows[r];
					Vis(N(a_g, p + "_inf"), x.kind == 1);
					Vis(N(a_g, p + "_cg"), x.kind == 2);
					const std::string val = x.kind == 0 ? Fit(x.val, kValH, 3.2f) : "";
					Text(a_g, p + "_v", 7, val, kValH, 2, kRight);
					const float vw = x.kind == 1 ? 0.65f : x.kind == 2 ? 2.9f : Width(val, kValH);
					const std::string nm = Fit(x.name, kNameH, 2.0f * kRight - vw - 0.3f);
					Text(a_g, p + "_n", 20, x.kind == 2 ? "" : nm, kNameH, 0, -kRight);
					if (a_c == 2) Text(a_g, p + "_m", 20, x.kind == 2 ? nm : "", kNameH, 0, -kRight);
					Text(a_g, p + "_s", 26, Fit(x.sub, kSubH, 2.0f * kRight), kSubH, 0, -kRight);
					Bar(N(a_g, p + "_b"), x.kind == 0 ? x.frac : -1.0f);
					if (a_c == 2) Bar(N(a_g, p + "_c"), x.kind == 2 ? 1.0f : -1.0f);
				}
			}
			void Strip(Group& a_g) {  // hunger / thirst / tiredness fill as you are fed / watered / rested (as page 1's icons did)
				Snap sn;
				{
					std::scoped_lock l(g_snapLock);
					sn = g_snap;
				}
				const float f[4] = { NeedFill(0x81A, 0x80C, "ccQDRSSE001-SurvivalMode.esl", 468.0f), NeedFill(0x800, 0x802, "DVSsurvivaltweaks.esp", 600.0f),
					NeedFill(0x816, 0x84A, "ccQDRSSE001-SurvivalMode.esl", 578.0f), sn.carry > 0.0f ? sn.weight / sn.carry : 0.0f };
				for (int i = 0; i < 4; ++i) {
					Text(a_g, std::format("P2_S_p{}", i), 5, f[i] < 0.0f ? "--" : std::format("{}%", std::lround(f[i] * 100.0f)), kValH, 2, 0.0f);
					Bar(N(a_g, std::format("P2_S_b{}", i)), std::max(f[i], 0.0f));
				}
				std::string gs = std::to_string(std::max(sn.gold, 0));  // user: the full amount, "12,438"
				for (int i = static_cast<int>(gs.size()) - 3; i > 0; i -= 3) gs.insert(static_cast<std::size_t>(i), ",");
				Text(a_g, "P2_S_g", 13, gs, kGoldH, 2, kGoldR);
				if (auto* c = N(a_g, "P2_S_coin")) c->local.translate.x = kGoldR - Width(gs, kGoldH) - 0.2f - kCoin / 2.0f;
			}
			void Page2(Group& a_g) {
				Strip(a_g);
				Rows(a_g, 0, FxRows(false));
				Rows(a_g, 1, FxRows(true));
				Rows(a_g, 2, DiseaseRows());
			}
			float Seg(double a_t, double a_from, double a_len) { return std::clamp(static_cast<float>((a_t - a_from) / a_len), 0.0f, 1.0f); }
			void Pop(Group& a_g) {
				const double op = Tab::Open(), cl = Tab::Closing(), sw = Now() - g_swAt;
				float rs, cp, st, cc[3];
				if (cl >= 0.0) {  // all done within kCardIn + kRingsIn (Lower() waits that long)
					cp = 1.0f - Seg(cl, 0.0, Tab::kCardIn);
					rs = 1.0f - Ease(Seg(cl, Tab::kCardIn, Tab::kRingsIn));
					st = 1.0f - Seg(cl, 0.2, 0.2);
					for (int i = 0; i < 3; ++i) cc[i] = 1.0f - Seg(cl, 0.05 * i, 0.15);
				} else {
					rs = Ease(Seg(op, 0.0, 0.15));  // Dec 13: snappier (0.25 / 0.15-0.45 -> 0.15 / 0.05-0.25)
					cp = Seg(op, 0.05, 0.2);
					st = Seg(op, 0.0, 0.2);
					for (int i = 0; i < 3; ++i) cc[i] = Seg(op, 0.05 + 0.05 * i, 0.2);
				}
				// a page change: the leaving page's pieces go back in while the new page's pop out, overlapping (user: seamless)
				if (g_page == 1) {
					cp = std::min(cp, 1.0f - Seg(sw, 0.0, 0.15));
					rs = std::min(rs, 1.0f - Ease(Seg(sw, 0.1, 0.15)));
					st = std::min(st, Seg(sw, 0.12, 0.2));
					for (int i = 0; i < 3; ++i) cc[i] = std::min(cc[i], Seg(sw, 0.17 + 0.05 * i, 0.2));
				} else {
					for (int i = 0; i < 3; ++i) cc[i] = std::min(cc[i], 1.0f - Seg(sw, 0.04 * (2 - i), 0.15));
					st = std::min(st, 1.0f - Seg(sw, 0.1, 0.15));
					rs = std::min(rs, Ease(Seg(sw, 0.15, 0.15)));
					cp = std::min(cp, Seg(sw, 0.2, 0.2));
				}
				if (auto* r = N(a_g, "RINGS")) {
					Vis(r, rs > 0.01f);
					r->local.scale = std::max(0.02f, rs);
				}
				if (auto* c = N(a_g, "CARD")) {
					Vis(c, cp > 0.01f);
					// v5 (user): on the LEFT of the wheel (the screen's middle stays free); it grows out of the rings' edge with its
					// inner edge held just outside them (rings 6.2 out, 0.5 gap, card 8.6 wide), so it never covers them
					const float k = 0.35f + 0.65f * Back(cp);
					c->local.translate = RE::NiPoint3(0.0f, 6.6f + 3.44f * k, 0.0f);  // Dec 13 v9: above the rings (card 13.76 x 6.88, bottom edge held at 6.6)
					c->local.scale = k;
				}
				bool any = false;  // page 2: each piece grows out of its own middle like the gear card
				const auto piece = [&](const char* a_n, float a_v) {
					auto* o = N(a_g, a_n);
					if (!o) return;
					Vis(o, a_v > 0.01f);
					o->local.scale = 0.35f + 0.65f * Back(a_v);
					any = any || a_v > 0.01f;
				};
				piece("P2_S", st);
				piece("P2_C0", cc[0]);
				piece("P2_C1", cc[1]);
				piece("P2_C2", cc[2]);
				Vis(N(a_g, "PAGE2"), any);
				// Dec 13 p2c (user screenshot: the rings drawn over page 2): a check line every 3 s while page 2 is fully up
				static double s_diag = 0.0;
				static int s_n = 0;
				if (g_page == 1 && sw > 0.6 && op > 0.6 && Now() > s_diag && s_n < 12) {
					s_diag = Now() + 3.0;
					++s_n;
					auto* r = N(a_g, "RINGS");
					auto* c = N(a_g, "CARD");
					logger::info("FlipStatsHud: page 2 check - rings {} hidden {} scale {:.2f} world {:.2f}, gear card hidden {}, rs {:.2f}", r ? "found" : "MISSING",
						r && r->GetAppCulled(), r ? r->local.scale : -1.0f, r ? r->world.scale : -1.0f, c && c->GetAppCulled(), rs);
				}
			}
			void Lock(RE::NiAVObject* a_o, int a_k, float a_sc) {
				a_o->local.translate = RE::NiPoint3(kLockT[a_k][0], kLockT[a_k][1], kLockT[a_k][2]);
				for (int r = 0; r < 3; ++r)
					for (int c = 0; c < 3; ++c) a_o->local.rotate.entry[r][c] = kLockR[a_k][r][c];
				a_o->local.scale = a_sc * kLockS[a_k];
			}
			void Face(RE::NiAVObject* a_o) {  // after Place(): the plane's +Z toward the camera, +Y up
				auto* pcam = RE::PlayerCamera::GetSingleton();
				auto* p = a_o->parent;
				if (!pcam || !pcam->cameraRoot || !p) return;
				const auto& W = p->world;
				const float ws = W.scale > 1e-4f ? W.scale : 1.0f;
				const RE::NiPoint3 at = W.translate + (W.rotate * a_o->local.translate) * ws;
				RE::NiPoint3 z = pcam->cameraRoot->world.translate - at;
				if (z.Length() < 1e-3f) return;
				z = z / z.Length();
				RE::NiPoint3 x = RE::NiPoint3(0.0f, 0.0f, 1.0f).Cross(z);
				if (x.Length() < 1e-3f) return;
				x = x / x.Length();
				const RE::NiPoint3 y = z.Cross(x);
				RE::NiMatrix3 F;
				for (int r = 0; r < 3; ++r) {
					F.entry[r][0] = (&x.x)[r];
					F.entry[r][1] = (&y.x)[r];
					F.entry[r][2] = (&z.x)[r];
				}
				a_o->local.rotate = W.rotate.Transpose() * F;
			}
			// Dec 13 (user screenshot: time / date right of the compass, the date half behind the thumb): the preview's hand ->
			// dial offset is not the game's, so the clock now goes to the compass model's own dial (PC_Dial in the first-person
			// 3D), 4 units along the line to the real camera (Main::WorldRootCamera - IC's camera, not cameraRoot) so it stays
			// centred on the dial on screen and in front of the fingers, upright and facing the camera, scaled back to its size
			void DialFace(RE::NiAVObject* a_o, float a_sc) {
				auto* pc = PC();
				auto* root = pc ? pc->Get3D(true) : nullptr;
				auto* dial = root ? root->GetObjectByName("PC_Dial") : nullptr;
				auto* cam = RE::Main::WorldRootCamera();
				auto* par = a_o ? a_o->parent : nullptr;
				if (!dial || !cam || !par) return;  // no compass model: the hand lock stays
				const RE::NiPoint3 d0 = dial->world.translate;
				RE::NiPoint3 v = cam->world.translate - d0;
				const float D = v.Length();
				if (D < 2.0f) return;
				v = v / D;
				const float push = std::min(4.0f, D * 0.4f);
				const RE::NiPoint3 at = d0 + v * push;
				const auto& W = par->world;
				const float ws = W.scale > 1e-4f ? W.scale : 1.0f;
				a_o->local.translate = (W.rotate.Transpose() * (at - W.translate)) / ws;
				RE::NiPoint3 x = RE::NiPoint3(0.0f, 0.0f, 1.0f).Cross(v);
				if (x.Length() < 1e-3f) return;
				x = x / x.Length();
				const RE::NiPoint3 y = v.Cross(x);
				RE::NiMatrix3 F;
				for (int r = 0; r < 3; ++r) {
					F.entry[r][0] = (&x.x)[r];
					F.entry[r][1] = (&y.x)[r];
					F.entry[r][2] = (&v.x)[r];
				}
				a_o->local.rotate = W.rotate.Transpose() * F;
				a_o->local.scale = a_sc * kLockS[1] * (D - push) / std::max(D - 1.0f, 1.0f) / ws;  // the v5 sizes were made 1 unit off the dial
				// Dec 13 v13 (user: with a weapon out the clock card sat on the compass): the hand then holds the compass like a
				// torch, so the model reaches higher on screen than the dial's rim. Lift the card (its bottom edge is 4.69 clock
				// units above the dial) clear of the compass model's own bound, seen from the camera; sheathed stays as it is.
				if (pc->AsActorState()->IsWeaponDrawn()) {
					RE::NiAVObject* model = dial;
					for (int i = 0; i < 12 && model->parent && model->parent != root; ++i) {
						if (std::string_view(model->parent->name.c_str()) == "SHIELD") break;
						model = model->parent;
					}
					static int s_log = 0;
					if (model->parent && model->parent != root) {
						const auto& bd = model->worldBound;
						const float sw = ws * a_o->local.scale;                                  // world units per clock unit
						const float need = ((bd.center - d0).Dot(y) + bd.radius) * (D - push) / D + 0.3f * sw;
						const float lift = need - 4.69f * sw;
						if (lift > 0.0f) a_o->local.translate += (W.rotate.Transpose() * (y * lift)) / ws;
						if (s_log < 3) {
							s_log++;
							logger::info("FlipStatsHud: weapon out - compass bound r {:.1f}, clock card lifted {:.1f}", bd.radius, std::max(lift, 0.0f));
						}
					} else if (s_log < 3) {
						s_log++;
						logger::info("FlipStatsHud: weapon out - compass model root not found under SHIELD, card not lifted");
					}
				}
			}
			float ChargeOf(bool a_left) {  // an enchanted weapon's charge 0..1, -1 for none
				auto* pc = PC();
				auto* w = pc->GetEquippedObject(a_left);
				if (!w || !w->IsWeapon()) return -1.0f;
				const auto av = a_left ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge;
				auto* o = pc->AsActorValueOwner();
				const float mx = o->GetPermanentActorValue(av) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, av);
				return mx > 0.0f ? std::clamp(o->GetActorValue(av) / mx, 0.0f, 1.0f) : -1.0f;
			}

			// Dec 13 (user: half the hunger points to be full, the same time to get hungry): Needs Tweaks.esp halves the hunger
			// scale (max 234, stages halved); the hunger rate and DVSMP's health -> hunger ratio must halve with it. Both are
			// non-constant globals that saves carry (and Needs Tweaks' sleep script puts back what it saw), so every 5 s they
			// are held at the half values (0 while that script freezes them for a sleep is left alone).
			void HungerScale() {
				static double next = 0.0;
				const double t = Now();
				if (t < next) return;
				next = t + 5.0;
				auto* dh = RE::TESDataHandler::GetSingleton();
				static auto* rate = dh ? dh->LookupForm<RE::TESGlobal>(0x829, "ccQDRSSE001-SurvivalMode.esl") : nullptr;    // Survival_HungerNeedRate
				static auto* ratio = dh ? dh->LookupForm<RE::TESGlobal>(0x804, "DVSsurvivaltweaks.esp") : nullptr;          // DVSMP_HealthHungerRatio
				static int s_log = 0;
				if (rate && rate->value > 29.3f) {
					if (s_log++ < 4) logger::info("FlipStatsHud: hunger rate {:.2f} -> 29.25 / h (half scale)", rate->value);
					rate->value = 29.25f;
				}
				if (ratio && ratio->value > 0.0051f) {
					if (s_log++ < 4) logger::info("FlipStatsHud: health -> hunger ratio {:.4f} -> 0.005 (half scale)", ratio->value);
					ratio->value = 0.005f;
				}
			}
			void Tick() {
				auto* pc = PC();
				auto* pcam = RE::PlayerCamera::GetSingleton();
				if (!pc || !pcam) return;
				HungerScale();
				const int v = pcam->IsInFirstPerson() ? 1 : 0;
				auto* left = pc->GetEquippedObject(true);
				const bool drawn = pc->AsActorState()->IsWeaponDrawn();
				const float fuel = FlipTorchFuel();
				const bool torch = left && left->Is(RE::FormType::Light) && left != g_compass && left != g_sigil && fuel >= 0.0f;
				const float chL = ChargeOf(true), chR = ChargeOf(false);
				const bool on[4] = { Tab::Shown(), left && left == g_compass && !Swap::LeftHidden(), torch || (drawn && chL >= 0.0f && !Tab::Active()), drawn && chR >= 0.0f };
				static constexpr const char* kAt[4] = { "NPC L MagicNode [LMag]", "SHIELD", "SHIELD", "WEAPON" };
				static constexpr float kBase[4][3] = { { 0.0f, 0.0f, 0.0f }, { -0.48f, 0.72f, 4.01f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } };  // the compass dial in SHIELD's frame
				for (int k = 0; k < 4; ++k) {
					for (int w = 0; w < 2; ++w) {
						auto* o = Hang(k, w, on[k] && k < 2 && w == v ? Node(w == 1, w == 1 ? "NPC L Hand [LHnd]" : kAt[k]) : nullptr);  // fist rings off; 1st person: on the hand
						if (!o) {
							if (k == 0) {
								g_g[0][w].k[0] = -1;  // closed: the next open reads the vitals at once (Dec 13)
								g_p2Next[w] = 0.0;    // ... and page 2
							}
							continue;
						}
						Group& g = g_g[k][w];
						float sc = w == 1 ? 1.0f : g_tpScale;
						if (k == 0) Pop(g);  // Dec 12u v4: rings open, the card pops out (after the draw); on release the card goes in, rings close
						Place(o, RE::NiPoint3(kBase[k][0], kBase[k][1], kBase[k][2]), w == 1 ? g_fwd : g_fwd * 0.5f, w == 1 && k == 0 ? g_centre : 0.0f, sc);
						if (w == 1) Lock(o, k, sc);  // Dec 12u v3: locked to the hand in 3D
						else Face(o);
						if (w == 1 && k == 1) DialFace(o, sc);  // Dec 13: the clock sits on the compass's own dial
						if (k == 0) {
							if (g_page == 1 || Now() - g_swAt < 0.6) {  // page 2 up (or just going): its lines every 0.5 s
								if (const double tn = Now(); tn >= g_p2Next[w]) {
									g_p2Next[w] = tn + 0.5;
									Page2(g);
								}
							}
							// Dec 13 (user): "only refresh on a change ... health and these things can only update every 2 seconds" - the
							// rings, gear and resistances are read when the HUD opens, then every 2 s
							static double nextVit[2] = { 0.0, 0.0 };
							if (const double tn = Now(); tn >= nextVit[w] || g.k[0] < 0) {
								nextVit[w] = tn + 2.0;
								Ring(g, 0, "R_H", TruePct(RE::ActorValue::kHealth));
								Ring(g, 1, "R_S", TruePct(RE::ActorValue::kStamina));
								Ring(g, 2, "R_M", TruePct(RE::ActorValue::kMagicka));
								Ring(g, 3, "R_X", XpFrac());  // Dec 13 v10: XP ring inside the plate
								Adrenaline(g);
								Extras(g);
							}
							const std::string lv = D(std::clamp<int>(pc->GetLevel(), 1, 999));
							Line(g, 0, { { "LV_a", lv.substr(0, 1), 0.02f }, { "LV_b", lv.size() > 1 ? lv.substr(1, 1) : "", 0.02f }, { "LV_c", lv.size() > 2 ? lv.substr(2, 1) : "", 0.0f } }, 1.7f);  // Dec 13 v9: smaller, on the round plate; v10 1.7 (smaller plate)
							// Dec 13 v12 (user): the shout cooldown is an arc LEFT of the rings, the mirror of the adrenaline arc on the right:
							// white when ready; during the cooldown a grey arc fills from the bottom up (the card's shout line is gone)
							static float shoutMax = 0.0f;
							const float vr = std::max(0.0f, pc->GetVoiceRecoveryTime());
							int sk = 100;
							if (vr <= 0.0f) shoutMax = 0.0f;
							else {
								shoutMax = std::max(shoutMax, vr);
								sk = std::clamp(static_cast<int>(std::lround((1.0f - vr / shoutMax) * 18.0f)), 0, 18);
							}
							if (sk != g.k[4]) {
								g.k[4] = sk;
								for (int i = 0; i < 18; ++i) {
									Vis(N(g, std::format("R_Q_w_{:02}", i)), sk == 100);
									Vis(N(g, std::format("R_Q_c_{:02}", i)), sk < 100 && i < sk);
								}
							}
						} else if (k >= 2) {
							Ring(g, 4, "R_T", k == 3 ? chR : torch ? fuel : chL);
						} else {
							Ring(g, 3, "R_F", fuel < 0.0f ? 0.0f : fuel);
							auto* cal = RE::Calendar::GetSingleton();
							if (!cal) continue;
							const float hr = cal->GetHour();
							const int h = static_cast<int>(hr) % 24, mi = std::clamp(static_cast<int>((hr - static_cast<int>(hr)) * 60.0f), 0, 59), h12 = h % 12 == 0 ? 12 : h % 12;
							Line(g, 1, { { "TT_a", h12 >= 10 ? "1" : "", 0.0f }, { "TT_b", D(h12 % 10), 0.02f }, { "TT_c", ":", 0.02f }, { "TT_d", D(mi / 10), 0.0f },
								{ "TT_e", D(mi % 10), 0.25f }, { "TT_f", h < 12 ? "AM" : "PM", 0.0f } }, 1.65f);  // Dec 13: ClockHUD v5 text sizes
							const int day = std::clamp(static_cast<int>(cal->GetDay()), 1, 31);
							Line(g, 2, { { "TD_a", std::string(cal->GetDayName()), 0.0f }, { "TD_b", ",", 0.3f }, { "TD_c", day >= 10 ? D(day / 10) : "", 0.0f }, { "TD_d", D(day % 10), 0.0f },
								{ "TD_e", std::string(cal->GetOrdinalSuffix()), 0.3f }, { "TD_f", "of", 0.3f }, { "TD_g", std::string(cal->GetMonthName()), 0.0f } }, 1.2f);
						}
					}
				}
			}
		}

		// ---- what is left in a hand (Dec 12q) ---------------------------------------------------------------------
		// User: the torch / compass time and weapon enchantments stay visible, but as "a white thin capsule which is getting
		// slowly lower and lower... on the very left of it the icon of the item which is equipped... overlapping the capsule"
		// - instead of the round blue meters and our torch / compass rings. Left hand bottom-left, right hand bottom-right; a
		// torch or the compass whenever held, an enchanted weapon while drawn. Icons: SkyUI's set, or what Inventory
		// Injector gives the item (as the durability icons did).
		namespace Cap {
			struct St { RE::TESForm* form = nullptr; std::string src, label, loaded; double frac = -2.0; };
			St g_st[2];
			float Charge01(bool a_left) {
				auto* pc = PC();
				auto* w = pc->GetEquippedObject(a_left);
				if (!w || !w->IsWeapon()) return -1.0f;
				const auto av = a_left ? RE::ActorValue::kLeftItemCharge : RE::ActorValue::kRightItemCharge;
				auto* o = pc->AsActorValueOwner();
				const float mx = o->GetPermanentActorValue(av) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, av);
				return mx > 0.0f ? std::clamp(o->GetActorValue(av) / mx, 0.0f, 1.0f) : -1.0f;
			}
			void Pill(GV& c, double x, double y, double w, double h) {  // a rounded-end box, top-left at (x, y)
				const double r = std::min(w, h) / 2.0;
				Call(c, "moveTo", { GV(x + r), GV(y) });
				Call(c, "lineTo", { GV(x + w - r), GV(y) });
				Call(c, "curveTo", { GV(x + w), GV(y), GV(x + w), GV(y + r) });
				Call(c, "lineTo", { GV(x + w), GV(y + h - r) });
				Call(c, "curveTo", { GV(x + w), GV(y + h), GV(x + w - r), GV(y + h) });
				Call(c, "lineTo", { GV(x + r), GV(y + h) });
				Call(c, "curveTo", { GV(x), GV(y + h), GV(x), GV(y + h - r) });
				Call(c, "lineTo", { GV(x), GV(y + r) });
				Call(c, "curveTo", { GV(x), GV(y), GV(x + r), GV(y) });
			}
			void Icon(RE::GFxMovieView* mv, St& a_s, RE::TESForm* a_f) {  // which picture, when the item changes
				a_s.form = a_f;
				a_s.src = "skyui/icons_item_psychosteve.swf";
				a_s.label = a_f->Is(RE::FormType::Light) ? "misc_torch" : "default_weapon";
				GV data;
				if (auto* bo = a_f->As<RE::TESBoundObject>(); bo && !a_f->Is(RE::FormType::Light)) {
					FoundEquipData fe(bo, nullptr);
					I4Data::Items::ItemStack stack{ &fe };
					const char* lab = stack.GetData().iconLabel.value;
					if (lab && *lab) a_s.label = lab;
					data = stack.BuildDataObject(mv);
				} else {
					mv->CreateObject(&data);
					data.SetMember("formId", GV(static_cast<double>(a_f->GetFormID())));
					data.SetMember("formType", GV(static_cast<double>(static_cast<std::uint8_t>(a_f->GetFormType()))));
					data.SetMember("text", GV(a_f->GetName()));
					data.SetMember("iconLabel", GV(a_s.label.c_str()));
					data.SetMember("iconSource", GV(a_s.src.c_str()));
				}
				GV inj, m;
				if (mv->GetVariable(&inj, "_global.skse.plugins.InventoryInjector") && inj.IsObject() && data.IsObject()) {
					inj.Invoke("ProcessEntry", nullptr, &data, 1);
					if (data.GetMember("iconSource", &m) && m.IsString() && *m.GetString()) a_s.src = m.GetString();
					if (data.GetMember("iconLabel", &m) && m.IsString() && *m.GetString()) a_s.label = m.GetString();
				}
				a_s.loaded.clear();
			}
			void Draw(const Proj& pj, int a_h, RE::TESForm* a_f, float a_frac) {
				auto* mv = pj.mv;
				const std::string name = std::format("FLIP_Cap{}", a_h), p = "_root." + name;
				GV c;
				if (!Get(mv, p, c)) {
					if (a_frac < 0.0f || !Clip(mv, "_root", name, 31010 + a_h) || !Get(mv, p, c)) return;
					Clip(mv, p, "bar", 1);
					Clip(mv, p, "ic", 2);
				}
				// Dec 12s (preview: the timers drew OVER the eyelids): keep our clip under SkyUI's WidgetContainer, which
				// holds the eyelids widget - swap places with it whenever we sit above it
				if (GV wc, dw, dc; Get(mv, "_root.WidgetContainer", wc) && wc.IsDisplayObject() && c.Invoke("getDepth", &dc, nullptr, 0) &&
					wc.Invoke("getDepth", &dw, nullptr, 0) && dc.IsNumber() && dw.IsNumber() && dc.GetNumber() > dw.GetNumber())
					c.Invoke("swapDepths", nullptr, &wc, 1);
				St& s = g_st[a_h];
				Set(mv, p + "._visible", GV(a_frac >= 0.0f));
				if (a_frac < 0.0f) return;
				// Dec 12r (user): very thin and small, on the screen's left / right edge (outline still clear of it), centred
				// top to bottom, the icon under the bar and only twice the bar's width
				constexpr double kW = 4.0, kH = 84.0, kEdge = 5.0, kIc = 2.0 * kW, kGap = 3.0;
				const double H = pj.rect.bottom - pj.rect.top;
				Set(mv, p + "._x", GV(a_h == 0 ? pj.rect.left + kEdge : pj.rect.right - kEdge - kW));
				Set(mv, p + "._y", GV(pj.rect.top + (H - kH - kGap - kIc) / 2.0));
				if (a_f != s.form) Icon(mv, s, a_f);
				if (s.loaded != s.src + "|" + s.label) {  // load the icon movie, then pick its frame once it is in
					GV ic, tf;
					if (Get(mv, p + ".ic", ic)) {
						if (s.loaded != "loading:" + s.src) {
							Set(mv, p + ".ic._visible", GV(false));  // hidden until sized (it showed full size for a moment)
							Call(ic, "loadMovie", { GV(s.src.c_str()) });
							s.loaded = "loading:" + s.src;
						} else if (Set(mv, p + ".ic._visible", GV(false)), mv->GetVariable(&tf, (p + ".ic._totalframes").c_str()) && tf.IsNumber() && tf.GetNumber() >= 1.0) {  // Dec 13: one-frame icon movies too (the compass icon showed huge, unsized)
							Call(ic, "gotoAndStop", { GV(s.label.c_str()) });
							GV iw, ih;
							mv->GetVariable(&iw, (p + ".ic._width").c_str());
							mv->GetVariable(&ih, (p + ".ic._height").c_str());
							const double w0 = iw.IsNumber() ? iw.GetNumber() : 0.0, h0 = ih.IsNumber() ? ih.GetNumber() : 0.0;
							if (w0 > 0.0 && h0 > 0.0) {  // fit inside kIc x kIc, keep its shape
								const double k = kIc / std::max(w0, h0);
								Set(mv, p + ".ic._width", GV(w0 * k));
								Set(mv, p + ".ic._height", GV(h0 * k));
								Set(mv, p + ".ic._x", GV((kW - w0 * k) / 2.0));
								Set(mv, p + ".ic._y", GV(kH + kGap + (kIc - h0 * k) / 2.0));
								Set(mv, p + ".ic._visible", GV(true));
								s.loaded = s.src + "|" + s.label;
							}
						}
					}
				}
				if (std::abs(a_frac - s.frac) < 0.002) return;
				s.frac = a_frac;
				GV b;
				if (!Get(mv, p + ".bar", b)) return;
				Call(b, "clear");
				Call(b, "lineStyle", { GV(0.8), GV(static_cast<double>(0xFFFFFF)), GV(85.0) });
				Call(b, "beginFill", { GV(static_cast<double>(0x000000)), GV(25.0) });
				Pill(b, 0.0, 0.0, kW, kH);
				Call(b, "endFill");
				constexpr double kIn = 1.2;  // the gap between the outline and the fill
				const double in = kH - 2.0 * kIn, fill = in * std::clamp(static_cast<double>(a_frac), 0.0, 1.0);
				if (fill > 0.3) {
					Call(b, "lineStyle");
					Call(b, "beginFill", { GV(static_cast<double>(0xFFFFFF)), GV(95.0) });
					Pill(b, kIn, kIn + in - fill, kW - 2.0 * kIn, fill);
					Call(b, "endFill");
				}
			}
			void Tick(const Proj& pj) {  // HUD thread, every frame
				auto* pc = PC();
				const bool drawn = pc->AsActorState()->IsWeaponDrawn();
				auto* l = pc->GetEquippedObject(true);
				auto* r = pc->GetEquippedObject(false);
				float fl = -1.0f, fr = -1.0f;
				if (l && l != g_sigil && l->Is(RE::FormType::Light)) fl = FlipTorchFuel();
				else if (l && l != r && drawn) fl = Charge01(true);  // (a two-handed weapon shows once, on the right)
				if (r && drawn) fr = Charge01(false);
				Draw(pj, 0, l, fl);
				Draw(pj, 1, r, fr);
			}
		}

		struct HudHook {
			static void thunk(RE::HUDMenu* a_this, float a_interval, std::uint32_t a_time) {
				func(a_this, a_interval, a_time);
				auto* mv = a_this ? a_this->uiMovie.get() : nullptr;
				auto* pc = PC();
				if (!mv || !pc) return;
				auto* left = pc->GetEquippedObject(true);
				const bool rings = g_mine;  // Dec 12q: the HUD shows while the sigil is up
				const double now = Now();
				Hide(mv, rings, now);
				Edge::Tick(mv, now);
				static double nextTask = 0.0;
				if (now >= nextTask && !g_taskQueued.exchange(true)) {  // the list-walking work, on the main thread
					nextTask = now + 0.25;
					SKSE::GetTaskInterface()->AddTask([rings] {
						g_taskQueued = false;
						Watch::Tick(Now());
						if (rings) Gather();
					});
				}
				static std::atomic<bool> h3Queued{ false };  // Dec 12e: the 3D HUD, every frame on the main thread
				if (!h3Queued.exchange(true))  // Dec 12m: every frame - the Tab steps, and the HUD models hung or hidden
					SKSE::GetTaskInterface()->AddTask([] {
						h3Queued = false;
						SigilTick();
						Swap::Step();  // (off unless Native.ini [Swap] Animated=true)
						if (H3::g_on) H3::Tick();  // Dec 12t: hand HUD v2 (thick rings + level on the healing hand, big time on the compass)
						Swap::PrevFix::Pass(PC());  // Dec 15j: last - every first-person node's previous place = where it was drawn
						LightDiag::Tick();  // Dec 15k: what hangs on the player (FPS near walls)
						Prof::Tick();  // Dec 15m: where the main thread spends its time (GPU idle near walls)
					});
				const Proj pj = MakeProj(mv);
				Rings(pj, rings && g_draw2D);                    // Dec 12q: the drawn / 3D sigil HUDs are off; the game's own
				Clock(pj, left && left == g_compass && g_draw2D && !Swap::LeftHidden());  // HUD shows while Tab is held (Hide), the capsules always
				Fuel(pj, left);
				Cap::Tick(pj);
				if (g_low) Low::Tick();
				CastSnd::Tick(g_mine, now);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// ---- hold Tab: the input side -----------------------------------------------------------------------------
		RE::MenuOpenHandler* g_handler = nullptr;
		RE::BSFixedString g_userEvent;

		// Dec 13 (user): a Tab tap also CLOSES the inventory, containers (wardrobes...), barter, gift, magic and the tween
		// menu - before, only Esc did; and holding Tab inside a menu never brings the healing hand up
		std::atomic<bool> g_swallow{ false };  // this press closed a menu: no replay / raise until it is let go
		constexpr const char* kCloseMenus[] = { "InventoryMenu", "ContainerMenu", "BarterMenu", "GiftMenu", "MagicMenu", "TweenMenu" };
		bool CloseItemMenu() {
			auto* ui = RE::UI::GetSingleton();
			auto* q = RE::UIMessageQueue::GetSingleton();
			if (!ui || !q) return false;
			bool any = false;
			for (const char* m : kCloseMenus)
				if (ui->IsMenuOpen(m)) {
					q->AddMessage(m, RE::UI_MESSAGE_TYPE::kHide, nullptr);
					any = true;
				}
			return any;
		}
		bool InMenu() {
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return false;
			if (ui->GameIsPaused()) return true;
			for (const char* m : kCloseMenus)
				if (ui->IsMenuOpen(m)) return true;
			return false;
		}

		// Tab never reaches the game's menu opener directly: the input sink below decides
		struct TabHook {
			static bool thunk(RE::MenuOpenHandler* a_this, RE::ButtonEvent* a_event) {
				if (!a_event || a_event->GetDevice() != RE::INPUT_DEVICE::kKeyboard || a_event->GetIDCode() != g_key) return func(a_this, a_event);
				g_handler = a_this;
				if (g_swallow) return true;
				if (a_event->IsDown()) {
					g_down = true;
					g_userEvent = a_event->QUserEvent();
				}
				return true;
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// Dec 13 (Tab page 2): the mouse wheel turns the page while Tab is held - the cameras must not zoom (scrolling down in
		// first person would leave it): their input handlers are told they can't take a wheel event then
		struct ZoomHook {
			static bool Wheel(RE::InputEvent* a_ev) {
				auto* b = a_ev ? a_ev->AsButtonEvent() : nullptr;
				return b && b->GetDevice() == RE::INPUT_DEVICE::kMouse &&
				       (b->GetIDCode() == RE::BSWin32MouseDevice::Key::kWheelUp || b->GetIDCode() == RE::BSWin32MouseDevice::Key::kWheelDown);
			}
			static bool First(RE::PlayerInputHandler* a_this, RE::InputEvent* a_ev) { return !(g_up && Wheel(a_ev)) && first(a_this, a_ev); }
			static bool Third(RE::PlayerInputHandler* a_this, RE::InputEvent* a_ev) { return !(g_up && Wheel(a_ev)) && third(a_this, a_ev); }
			static inline REL::Relocation<decltype(First)> first;
			static inline REL::Relocation<decltype(Third)> third;
		};

		// a short tap: the press the game never saw, then its release
		void Replay() {
			static RE::ButtonEvent* e = nullptr;
			if (!g_handler) return;
			if (!e) e = RE::ButtonEvent::Create(RE::INPUT_DEVICE::kKeyboard, g_userEvent, g_key, 1.0f, 0.0f);
			if (!e) return;
			e->userEvent = g_userEvent;
			auto& d = e->GetRuntimeData();
			d.value = 1.0f;
			d.heldDownSecs = 0.0f;
			TabHook::func(g_handler, e);
			d.value = 0.0f;
			d.heldDownSecs = 0.1f;
			TabHook::func(g_handler, e);
		}

		struct Sink : RE::BSTEventSink<RE::InputEvent*> {
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				for (auto* ev = a_ev ? *a_ev : nullptr; ev; ev = ev->next) {
					auto* b = ev->AsButtonEvent();
					if (ZoomHook::Wheel(ev)) {  // Dec 13: Tab held -> wheel up = page 2, down = page 1
						if (g_up && b->IsPressed()) {
							const int pg = b->GetIDCode() == RE::BSWin32MouseDevice::Key::kWheelUp ? 1 : 0;
							SKSE::GetTaskInterface()->AddTask([pg] { H3::SetPage(pg); });
						}
						continue;
					}
					if (b && b->GetDevice() == RE::INPUT_DEVICE::kKeyboard && b->IsDown() && b->GetIDCode() == 0x1A && !InMenu())  // '[': Dec 15e spine test
						SKSE::GetTaskInterface()->AddTask([] { Swap::Arm::NextMv(); });
					if (b && b->GetDevice() == RE::INPUT_DEVICE::kKeyboard && b->IsDown() && Swap::Arm::Busy()) {
						static int s_k = 0;
						if (s_k++ < 30) logger::info("FlipArm: key {} pressed while an arm plays", b->GetIDCode());
					}
					if (!b || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard || b->GetIDCode() != g_key) continue;
					g_keyHeld = !b->IsUp();
					if (b->IsDown() && !g_up && CloseItemMenu()) {  // Dec 13: Tab closes the menu it is pressed in
						g_swallow = true;
						g_down = false;
						continue;
					}
					if (g_swallow) {  // the rest of that press does nothing
						if (b->IsUp()) g_swallow = g_down = g_up = false;
						continue;
					}
					if (b->IsHeld() && g_down && !g_up && b->HeldDuration() >= g_hold && !InMenu() && !g_swapBusy && Now() >= g_layerFreeAt) {
						g_up = true;
						SKSE::GetTaskInterface()->AddTask([] { Raise(); });
					} else if (b->IsUp()) {
						auto* ui = RE::UI::GetSingleton();
						if (g_up && ui && ui->GameIsPaused())
							g_upPaused = true;  // user: paused while holding Tab - it stays up until play resumes
						else if (g_up)
							SKSE::GetTaskInterface()->AddTask([] { Lower(); });
						else if (g_down)
							SKSE::GetTaskInterface()->AddTask([] { Replay(); });
						g_up = g_down = false;
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		bool on = true;
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") >= 0) {
			on = ini.GetBoolValue("StatsHud", "Enabled", true);
			g_enemy = ini.GetBoolValue("StatsHud", "EnemyHealth", false);
			g_key = static_cast<std::uint32_t>(ini.GetLongValue("StatsHud", "TabKey", 15));
			g_hold = static_cast<float>(ini.GetDoubleValue("StatsHud", "HoldSeconds", 0.2));
			g_size = static_cast<float>(ini.GetDoubleValue("StatsHud", "ClockSize", 1.0));
			g_ringScreen = static_cast<float>(ini.GetDoubleValue("StatsHud", "RingScreen", 0.09));
			g_dial = static_cast<float>(ini.GetDoubleValue("StatsHud", "DialRing", 1.2));
			g_torchRing = static_cast<float>(ini.GetDoubleValue("StatsHud", "TorchRing", 6.0));
			g_torchDrop = static_cast<float>(ini.GetDoubleValue("StatsHud", "TorchDrop", 0.0));
			g_plateY = static_cast<float>(ini.GetDoubleValue("StatsHud", "TorchPlateY", 25.0));
			g_plateR = static_cast<float>(ini.GetDoubleValue("StatsHud", "TorchPlateR", 4.45));
			g_fovFix = ini.GetBoolValue("StatsHud", "FovFix", true);
			g_draw2D = ini.GetBoolValue("StatsHud", "Draw2D", false);
			g_low = ini.GetBoolValue("LowHealth", "Enabled", true);
			g_lowAt = static_cast<float>(ini.GetDoubleValue("LowHealth", "LowAt", 0.35));
			H3::g_on = ini.GetBoolValue("StatsHud", "Hud3D", true);  // Dec 12t
			H3::g_style = std::string(ini.GetValue("StatsHud", "Hud3DStyle", "lit")) == "fx" ? "_fx" : "";  // Dec 12m: fx = the old blended look
			H3::g_fwd = static_cast<float>(ini.GetDoubleValue("StatsHud", "HudForward", 6.0));
			H3::g_centre = static_cast<float>(ini.GetDoubleValue("StatsHud", "HudCentre", 0.25));
			Swap::g_on = ini.GetBoolValue("Swap", "Animated", true);  // Dec 12n
			Swap::Hand::g_on = ini.GetBoolValue("Swap", "OneHand", true);  // Dec 12s
			Swap::TabArm::g_on = ini.GetBoolValue("Swap", "TabArm", true);  // Dec 13 hand split
			Swap::Arm::g_on = ini.GetBoolValue("Swap", "ArmPlayer", true);  // Dec 14h: our own arm player
			Swap::Arm::g_spine = std::clamp(static_cast<int>(ini.GetLongValue("Swap", "ArmSpine", 0)), 0, 2);  // Dec 15e
		}
		if (ini.GetBoolValue("Fix", "BtpsScriptLookup", true)) BtpsFix::Install();  // Dec 15p
		if (!on) return;
		auto* dh = RE::TESDataHandler::GetSingleton();
		g_compass = dh->LookupForm(0x801, "PlainCompass.esp");
		if (auto* f = dh->LookupForm(0x800, "FLIP - Vitals.esp")) g_sigil = f->As<RE::TESBoundObject>();
		if (auto* f = dh->LookupForm(0x802, "FLIP - Vitals.esp")) g_away = f->As<RE::TESGlobal>();
		if (auto* f = dh->LookupForm(0x803, "FLIP - Vitals.esp")) Swap::Hand::g_glob = f->As<RE::TESGlobal>();  // Dec 12s FLIP_HandSwap
		Low::g_beatA = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x4DAAD);
		Low::g_beatB = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x4DAAE);
		Low::g_imod = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x10C445);
		// Dec 13 (user): no healing orb over the hand on Tab, only the animation -> the casting art (ARTO 0x1C859) stays off
		g_handArt = nullptr;
		CastSnd::g_loop = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x3E958);  // its concentration cast loop
		CastSnd::g_draw = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x56622);  // MAGRestorationChargeSD, one shot (Dec 13: 0x3E957 is the readied hum, a loop)
		CastSnd::g_release = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x57C61);  // its release
		Watch::g_bad = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x3D0D3);    // MAGFailSD: a spell fizzling out
		Watch::g_good = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x1702C);   // MAGAltarsBlessingFireA2D
		logger::info("FlipStatsHud: compass {}, sigil {}, Tab key {} after {} s, low health {} (heartbeat {}, imod {})", g_compass != nullptr, g_sigil != nullptr,
			g_key, g_hold, g_low, Low::g_beatA != nullptr, Low::g_imod != nullptr);
		HudHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_HUDMenu[0] }.write_vfunc(0x5, HudHook::thunk);
		if (Swap::Hand::g_on) Swap::InstallUnequip();  // Dec 13 v4: put-aways animated too
		if (g_key && RingItem()) {
			TabHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_MenuOpenHandler[0] }.write_vfunc(0x5, TabHook::thunk);
			ZoomHook::first = REL::Relocation<std::uintptr_t>{ RE::VTABLE_FirstPersonState[1] }.write_vfunc(0x1, ZoomHook::First);  // Dec 13: page 2
			ZoomHook::third = REL::Relocation<std::uintptr_t>{ RE::VTABLE_ThirdPersonState[1] }.write_vfunc(0x1, ZoomHook::Third);
			H3::LoadPage();
			logger::info("FlipStatsHud: Tab page 2 ready - mouse wheel while Tab is held, opens on page {}", H3::g_page + 1);
			static Sink sink;
			RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(&sink));
		}
	}
}

void FlipStatsHudInit() { FlipStatsHud::Init(); }
bool FlipSwapIntercept(RE::Actor* a_actor, RE::TESBoundObject* a_obj, const RE::ObjectEquipParams& a_p) {
	using namespace FlipStatsHud;
	if (Swap::Intercept(a_actor, a_obj, a_p)) return true;
	Swap::t_passEquip = Now();  // the game equips it now: its own unequip of the old item passes the put-away hook
	if (a_obj && a_obj == g_compass && a_actor == PC()) Swap::g_compassUntil = Now() + 0.35;
	return false;
}
