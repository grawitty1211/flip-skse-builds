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
#include <mutex>
#include <cctype>
#include <initializer_list>
#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>
#include <numbers>
#include <string>
#include <thread>
#include <utility>
#include <vector>

float FlipTorchFuel();                                                    // FlipTorch.cpp: what's left of the held torch / compass, -1 none
std::vector<std::pair<std::string, double>> FlipDurabilityIcons();       // DurabilityMenu.cpp: icon label + health (0-100+) per worn piece
void FlipAudioMuffle(float a_cutoffHz, float a_gain);                     // FlipAudio.cpp

namespace FlipStatsHud {
	namespace {
		using GV = RE::GFxValue;
		constexpr double kPi = std::numbers::pi;

		RE::TESForm* g_compass = nullptr;
		RE::TESBoundObject* g_sigil = nullptr;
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

		void Hide(RE::GFxMovieView* mv, bool a_rings, double a_now) {
			const std::string base = "_root.HUDMovieBaseInstance.";
			for (const char* n : { "Health", "Magica", "Stamina", "LeftChargeMeterAnim", "RightChargeMeterAnim", "ChargeMeterBaseAlt", "ChargeMeterBase" })
				Set(mv, base + n + "._visible", GV(false));
			if (!g_enemy) Set(mv, base + "EnemyHealth_mc._visible", GV(false));
			Set(mv, "_root.shoutWidget._visible", GV(a_rings));  // STB's shout meter lives inside the HUD
			auto* ui = RE::UI::GetSingleton();
			struct W { const char* name; bool withRings; };
			for (const W& w : { W{ "shoutWidget", true }, W{ "playtimeWidget", true }, W{ "goldWidget", false }, W{ "weightWidget", false },
					 W{ "equipWidget_STB", false }, W{ "lvlWidget", false }, W{ "resistWidget", false }, W{ "gametimeWidget", false },
					 W{ "DurabilityMenu", false } }) {
				const bool want = w.withRings && a_rings;
				auto m = ui->GetMenu(w.name);
				if (m && m->uiMovie && m->uiMovie->GetVisible() != want) m->uiMovie->SetVisible(want);
			}
			for (const auto& p : g_hideWidgets) {
				Set(mv, p + "._visible", GV(false));
				Set(mv, p + "._alpha", GV(0.0));
			}
			// SkyUI widgets in the HUD: the Active Effects icons (Biggie Traits' potion bottles among them) and the Witcher
			// toxicity meter - the sigil's buff / harmful lists replace them. Our own (FLIP eyelids) and the rest stay.
			if (a_now < g_scan) return;
			g_scan = a_now + 2.0;
			g_hideWidgets.clear();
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
				if (u.find("activeeffects") != std::string::npos || u.find("witchertoxicity") != std::string::npos) g_hideWidgets.push_back(p);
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
			Charge(c, pj, false);
			Charge(c, pj, true);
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

		std::vector<FoundEquipData> Worn() {
			std::vector<FoundEquipData> out;
			auto* pc = PC();
			auto* ch = pc ? pc->GetInventoryChanges() : nullptr;
			if (!ch) return out;
			using S = RE::BGSBipedObjectForm::BipedObjectSlot;
			FoundEquipData head = FindEquippedArmor(ch, S::kHead);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kHair);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kCirclet);
			out.push_back(head);
			for (auto sl : { S::kBody, S::kHands, S::kFeet }) out.push_back(FindEquippedArmor(ch, sl));
			auto* l = pc->GetEquippedObject(true);
			if (g_prev) {  // up, or on its way back (Restore)
				if (g_prev->IsWeapon() || g_prev->IsArmor()) out.emplace_back(g_prev, g_prevXL);
			} else if (auto sh = FindEquippedArmor(ch, S::kShield); sh.baseForm)
				out.push_back(sh);
			else if (l && l->IsWeapon() && !TwoHanded(l))
				out.push_back(FindEquippedWeapon(ch, l, true));
			if (auto* r = pc->GetEquippedObject(false); r && r->IsWeapon()) out.push_back(FindEquippedWeapon(ch, r, false));
			std::erase_if(out, [](FoundEquipData& e) { return !e.baseForm || e.IsUnarmed(); });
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
		struct Piece { RE::TESForm* form = nullptr; double val = 100.0; bool brk = false; std::string label; };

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
			for (auto& e : Worn()) {
				Piece p{ e.baseForm };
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

		// Dec 12c (user: "also the actual sound... slowly playing as we are holding it down"): absorb health's own cast loop
		// (its MGEF 0x8D5BE plays MAGShockConcentrationFireLPMSD 0x3F205 while casting), fading in while the sigil is up
		namespace CastSnd {
			RE::BGSSoundDescriptorForm* g_loop = nullptr;
			RE::BSSoundHandle g_h;
			double g_t0 = 0.0;
			void Start() {
				auto* pc = PC();
				if (!pc || !g_loop || g_h.IsValid()) return;
				RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(g_h, g_loop);
				g_h.SetPosition(pc->GetPosition());
				g_h.SetVolume(0.1f);
				g_h.Play();
				g_t0 = Now();
			}
			void Stop() {
				if (g_h.IsValid()) g_h.FadeOutAndRelease(500);
				g_h = RE::BSSoundHandle{};
			}
			void Tick(bool a_on, double a_now) {  // HUD thread: follow the player, swell over 1.5 s, stop if the sigil went away
				if (!g_h.IsValid()) return;
				if (!a_on && a_now - g_t0 > 0.5) { Stop(); return; }   // (a moment of grace while the equip lands)
				if (auto* pc = PC()) g_h.SetPosition(pc->GetPosition());
				g_h.SetVolume(0.1f + 0.55f * static_cast<float>(std::clamp((a_now - g_t0) / 1.5, 0.0, 1.0)));
			}
		}

		// ---- low health ----------------------------------------------------------------------------------------------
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
				if (h > 0.0f && g_imod && now >= g_pulse) {
					RE::ImageSpaceModifierInstanceForm::Trigger(g_imod, 0.3f + 0.7f * h, nullptr);
					g_pulse = now + 1.0 - 0.35 * h;
				}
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

		// ---- Dec 12e: the 3D HUD ------------------------------------------------------------------------------------
		// User: "nothing has worked because we are trying to draw it as HUD - the compass works perfectly, make these real
		// 3D items". The Vital Sigil's model (FLIP - Steadfast meshes\FLIP\hud3d\VitalSigil.nif) is now the three rings and
		// the level, and Plain Compass's Compass.nif carries the clock (time, date) and its fuel ring - all inside a
		// camera-facing billboard at the dial centre, so they ride the hand like the needle does: no projection, nothing to
		// line up, the same in first and third person. Rings are 72 ink segments each (R_x_00..71) shown up to the value,
		// a start blot (R_x_B0) and an end blot turned round to the value (node R_x_E). Text is ready-made tiles: one per
		// choice in each slot node (TT_* time, TD_* date, LV_* level), shown and packed here. Main thread, every frame
		// while one is held; only what changed is touched.
		namespace H3 {
			constexpr int kSeg = 72;
			float g_tpScale = 2.0f;  // third person: the camera is far, the faced groups are drawn this much bigger
			constexpr std::pair<std::string_view, float> kTileW[] = { { "0", 0.4262f }, { "1", 0.3279f }, { "2", 0.4098f }, { "3", 0.3934f }, { "4", 0.4262f }, { "5", 0.4098f }, { "6", 0.4098f }, { "7", 0.3770f }, { "8", 0.3934f }, { "9", 0.4098f }, { ":", 0.2131f }, { "AM", 1.0328f }, { "PM", 0.9508f }, { ",", 0.2295f }, { "of", 0.5902f }, { "st", 0.4590f }, { "nd", 0.7705f }, { "rd", 0.6393f }, { "th", 0.5410f }, { "Sundas", 2.1311f }, { "Morndas", 2.5738f }, { "Tirdas", 1.7705f }, { "Middas", 2.1639f }, { "Turdas", 1.9016f }, { "Fredas", 1.9508f }, { "Loredas", 2.3115f }, { "Morning Star", 3.8361f }, { "Sun's Dawn", 3.3607f }, { "First Seed", 2.9344f }, { "Rain's Hand", 3.4754f }, { "Second Seed", 3.9344f }, { "Midyear", 2.3934f }, { "Sun's Height", 3.6885f }, { "Last Seed", 2.8197f }, { "Hearthfire", 2.9508f }, { "Frostfall", 2.2623f }, { "Sun's Dusk", 3.1475f }, { "Evening Star", 3.6885f } };  // Dec 12g: Jost (the UI font)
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
			Group g_g[3][2];  // [sigil, compass, torch][third, first person]
			bool g_logged[3][2]{};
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
			// Dec 12h: icons and free text pick their picture at run time - each such shape has a material of its own
			// (the nif gives each a distinct tiny UV offset), so moving its UVs (atlas cell) or colour touches only it
			constexpr float kAdv[95] = { 0.2312f, 0.2349f, 0.3542f, 0.4556f, 0.4360f, 0.5698f, 0.5073f, 0.2227f, 0.2412f, 0.2412f, 0.4412f, 0.4626f, 0.2385f, 0.1672f, 0.2334f, 0.3938f, 0.4519f, 0.3440f, 0.4319f, 0.4146f, 0.4448f, 0.4282f, 0.4375f, 0.3994f, 0.4153f, 0.4375f, 0.2334f, 0.2585f, 0.4756f, 0.4585f, 0.4756f, 0.4216f, 0.5691f, 0.4966f, 0.4260f, 0.5095f, 0.5088f, 0.4153f, 0.3794f, 0.5762f, 0.5359f, 0.1982f, 0.1960f, 0.4331f, 0.3455f, 0.6050f, 0.5740f, 0.5864f, 0.4160f, 0.5898f, 0.4253f, 0.4160f, 0.3584f, 0.4719f, 0.4966f, 0.7336f, 0.4260f, 0.4275f, 0.4138f, 0.2363f, 0.3887f, 0.2363f, 0.3821f, 0.3779f, 0.2852f, 0.3665f, 0.4297f, 0.3606f, 0.4297f, 0.3909f, 0.2263f, 0.4290f, 0.3965f, 0.2039f, 0.1975f, 0.3433f, 0.1846f, 0.5798f, 0.3972f, 0.4116f, 0.4297f, 0.4297f, 0.2678f, 0.3096f, 0.1946f, 0.3972f, 0.3391f, 0.5115f, 0.3269f, 0.3391f, 0.3513f, 0.2463f, 0.2190f, 0.2463f, 0.4290f };  // Jost glyph advances, ASCII 32..126, in cell widths
			constexpr std::pair<std::string_view, int> kIconIdx[] = { { "default_weapon", 0 }, { "weapon_sword", 1 }, { "weapon_greatsword", 2 }, { "weapon_daedra", 3 }, { "weapon_dagger", 4 }, { "weapon_waraxe", 5 }, { "weapon_battleaxe", 6 }, { "weapon_mace", 7 }, { "weapon_hammer", 8 }, { "weapon_staff", 9 }, { "weapon_bow", 10 }, { "weapon_arrow", 11 }, { "weapon_pickaxe", 12 }, { "weapon_woodaxe", 13 }, { "weapon_crossbow", 14 }, { "weapon_bolt", 15 }, { "default_armor", 16 }, { "lightarmor_body", 17 }, { "lightarmor_head", 18 }, { "lightarmor_hands", 19 }, { "lightarmor_forearms", 20 }, { "lightarmor_feet", 21 }, { "lightarmor_calves", 22 }, { "lightarmor_shield", 23 }, { "lightarmor_mask", 24 }, { "armor_body", 25 }, { "armor_head", 26 }, { "armor_hands", 27 }, { "armor_forearms", 28 }, { "armor_feet", 29 }, { "armor_calves", 30 }, { "armor_shield", 31 }, { "armor_mask", 32 }, { "armor_bracer", 33 }, { "armor_daedra", 34 }, { "clothing_body", 35 }, { "clothing_robe", 36 }, { "clothing_head", 37 }, { "clothing_pants", 38 }, { "clothing_hands", 39 }, { "clothing_forearms", 40 }, { "clothing_feet", 41 }, { "clothing_calves", 42 }, { "clothing_shoes", 43 }, { "clothing_shield", 44 }, { "clothing_mask", 45 }, { "armor_amulet", 46 }, { "armor_ring", 47 }, { "armor_circlet", 48 }, { "default_scroll", 49 }, { "default_book", 50 }, { "default_book_read", 51 }, { "book_tome", 52 }, { "book_tome_read", 53 }, { "book_journal", 54 }, { "book_note", 55 }, { "book_map", 56 }, { "default_food", 57 }, { "food_wine", 58 }, { "food_beer", 59 }, { "default_ingredient", 60 }, { "default_key", 61 }, { "key_house", 62 }, { "default_potion", 63 }, { "potion_health", 64 }, { "potion_stam", 65 }, { "potion_magic", 66 }, { "potion_poison", 67 }, { "potion_frost", 68 }, { "potion_fire", 69 }, { "potion_shock", 70 }, { "default_misc", 71 }, { "misc_artifact", 72 }, { "misc_clutter", 73 }, { "misc_lockpick", 74 }, { "misc_soulgem", 75 }, { "soulgem_empty", 76 }, { "soulgem_partial", 77 }, { "soulgem_full", 78 }, { "soulgem_grandempty", 79 }, { "soulgem_grandpartial", 80 }, { "soulgem_grandfull", 81 }, { "soulgem_azura", 82 }, { "misc_gem", 83 }, { "misc_ore", 84 }, { "misc_ingot", 85 }, { "misc_hide", 86 }, { "misc_strips", 87 }, { "misc_leather", 88 }, { "misc_wood", 89 }, { "misc_remains", 90 }, { "misc_trollskull", 91 }, { "misc_torch", 92 }, { "misc_goldsack", 93 }, { "misc_gold", 94 }, { "misc_dragonclaw", 95 }, { "default_alteration", 96 }, { "default_illusion", 97 }, { "default_destruction", 98 }, { "default_conjuration", 99 }, { "default_restoration", 100 }, { "default_shout", 101 }, { "default_power", 102 }, { "default_effect", 103 }, { "magic_fire", 104 }, { "magic_frost", 105 }, { "magic_shock", 106 }, { "weapon_spear", 107 }, { "weapon_javelin", 108 }, { "weapon_pike", 109 }, { "weapon_halberd", 110 }, { "weapon_rapier", 111 }, { "weapon_quarterstaff", 112 }, { "weapon_claw", 113 }, { "weapon_whip", 114 }, { "weapon_katana", 115 }, { "weapon_scythe", 116 }, { "weapon_gun", 117 } };
			int IconIdx(std::string_view a_label) {
				for (const auto& [k, i] : kIconIdx)
					if (k == a_label) return i;
				return 16;  // default_armor
			}
			RE::BSEffectShaderProperty* Prop(RE::NiAVObject* a_o) {
				auto* g = a_o ? a_o->AsGeometry() : nullptr;
				return g ? netimmerse_cast<RE::BSEffectShaderProperty*>(g->GetGeometryRuntimeData().properties[RE::BSGeometry::States::kEffect].get()) : nullptr;
			}
			void Cell(RE::NiAVObject* a_o, int a_cell) {  // atlases are 16 x 8 cells
				auto* p = Prop(a_o);
				if (p && p->material) p->material->texCoordOffset[0] = RE::NiPoint2(static_cast<float>(a_cell % 16) / 16.0f, static_cast<float>(a_cell / 16) / 8.0f);
			}
			void Tint(RE::NiAVObject* a_o, std::uint32_t a_rgb) {
				auto* p = Prop(a_o);
				if (!p || !p->material) return;
				static_cast<RE::BSEffectShaderMaterial*>(p->material)->baseColor =
					RE::NiColorA(((a_rgb >> 16) & 0xFF) / 255.0f, ((a_rgb >> 8) & 0xFF) / 255.0f, (a_rgb & 0xFF) / 255.0f, 1.0f);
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
			void Extras(Group& a_g) {  // icons + numbers round the rings, from the 4-a-second snapshot
				Snap sn;
				{
					std::scoped_lock l(g_snapLock);
					sn = g_snap;
				}
				if (!sn.ready) return;
				static constexpr std::uint32_t kTier[7] = { 0x9E3B36, 0xE0782E, 0xE8CF3A, 0x5DBB45, 0x3D7BE0, 0xF2F2F2, 0xB262E6 };  // durability HUD v6
				const int n = std::min(static_cast<int>(sn.pieces.size()), 6);
				for (int i = 0; i < 6; ++i) {
					auto* slot = N(a_g, std::format("DU_{}", i));
					if (!slot) continue;
					Vis(slot, i < n);
					if (i >= n) continue;
					const Piece& pc = sn.pieces[i];
					const float a = static_cast<float>((90.0 + (i - (n - 1) / 2.0) * 22.0) * kPi / 180.0), r = 5.8f;
					slot->local.translate = RE::NiPoint3(r * std::sin(a), r * std::cos(a), 0.0f);
					const int tier = std::clamp(static_cast<int>(std::floor((pc.val - 100.0) / (2000.0 / 7.0))), 0, 6);
					const std::uint32_t col = pc.brk ? static_cast<std::uint32_t>(Settings::GetSingleton()->ED_Color_Broken) : kTier[tier];
					const int cell = IconIdx(pc.label);
					const std::string key = std::format("{}|{}", cell, col);
					auto& last = a_g.txt[std::format("DU_{}", i)];
					if (last == key) continue;
					last = key;
					auto* ic = N(a_g, std::format("DU_{}_I", i));  // Dec 12i: one icon per piece, its condition as the tint
					Cell(ic, cell);
					Tint(ic, col);
				}
				for (int i = 0; i < kRes; ++i) Text(a_g, std::format("RS_{}_c", i), 5, std::format("{:.0f}{}", sn.res[i], kResist[i].pct ? "%" : ""), 0.62f, 2, -0.55f);
				Text(a_g, "GD_c", 7, std::to_string(sn.gold), 0.66f, 0, 0.55f);
				Text(a_g, "WT_c", 11, std::format("{:.0f}/{:.0f}", sn.weight, sn.carry), 0.66f, 0, 0.55f);
				int row = 0;
				for (int j = 0; j < 7; ++j) {
					const auto& list = j < 3 ? sn.bad : sn.good;
					const std::size_t idx = j < 3 ? j : j - 3;
					auto* line = N(a_g, std::format("EF_{}", j));
					const bool on = idx < list.size();
					Vis(line, on);
					if (!on || !line) continue;
					line->local.translate.y = 5.3f + 0.7f * row++;
					Text(a_g, std::format("EF_{}_c", j), 34, list[idx], 0.55f, 1, 0.0f);
				}
			}
			void Tick() {
				auto* pc = PC();
				if (!pc) return;
				static const char* kGroup[3] = { "FLIP_Vitals", "FLIP_Clock", "FLIP_FistRing" };
				const float fuel = FlipTorchFuel();
				for (int v = 0; v < 2; ++v) {
					auto* sh = Node(v == 1, "SHIELD");
					for (int kind = 0; kind < 3; ++kind) {
						Group& g = g_g[kind][v];
						auto* o = sh ? sh->GetObjectByName(RE::BSFixedString(kGroup[kind])) : nullptr;
						if (!o) {
							g.root = nullptr;
							continue;
						}
						if (o != g.root) {
							Index(g, o);
							if (!g_logged[kind][v]) {
								g_logged[kind][v] = true;
								logger::info("FlipStatsHud 3D: {} found in {} person ({} named nodes)", kGroup[kind], v ? "first" : "third", g.n.size());
							}
						}
						// Dec 12g (user: "I want everything to change"): both views; third person draws the faced groups larger
						o->local.scale = v == 1 ? 1.0f : g_tpScale;
						Vis(o, kind < 2 || fuel >= 0.0f);
						if (kind == 0) {
							// Dec 12j (user: off centre from the absorb-health glow): centred on the hand's magic node, where that glow sits
							auto* mn = Node(v == 1, "NPC L MagicNode [LMag]");
							auto* pos = o->parent;
							auto* base = pos ? pos->parent : nullptr;
							if (mn && base && base->world.scale > 1e-4f) {
								const RE::NiPoint3 d = mn->world.translate - base->world.translate;
								pos->local.translate = (base->world.rotate.Transpose() * d) / base->world.scale;
							}
							Ring(g, 0, "R_H", TruePct(RE::ActorValue::kHealth));
							Ring(g, 1, "R_S", TruePct(RE::ActorValue::kStamina));
							Ring(g, 2, "R_M", TruePct(RE::ActorValue::kMagicka));
							Extras(g);
							const std::string lv = D(std::clamp<int>(pc->GetLevel(), 1, 999));
							Line(g, 0, { { "LV_a", lv.substr(0, 1), 0.02f }, { "LV_b", lv.size() > 1 ? lv.substr(1, 1) : "", 0.02f }, { "LV_c", lv.size() > 2 ? lv.substr(2, 1) : "", 0.0f } }, 1.9f);
						} else if (kind == 2) {
							Ring(g, 4, "R_T", fuel < 0.0f ? 0.0f : fuel);
						} else {
							Ring(g, 3, "R_F", fuel < 0.0f ? 0.0f : fuel);
							auto* cal = RE::Calendar::GetSingleton();
							if (!cal) continue;
							const float hr = cal->GetHour();
							const int h = static_cast<int>(hr) % 24, mi = std::clamp(static_cast<int>((hr - static_cast<int>(hr)) * 60.0f), 0, 59), h12 = h % 12 == 0 ? 12 : h % 12;
							Line(g, 1, { { "TT_a", h12 >= 10 ? "1" : "", 0.0f }, { "TT_b", D(h12 % 10), 0.02f }, { "TT_c", ":", 0.02f }, { "TT_d", D(mi / 10), 0.0f },
								{ "TT_e", D(mi % 10), 0.25f }, { "TT_f", h < 12 ? "AM" : "PM", 0.0f } }, 1.15f);
							const int day = std::clamp(static_cast<int>(cal->GetDay()), 1, 31);
							Line(g, 2, { { "TD_a", std::string(cal->GetDayName()), 0.0f }, { "TD_b", ",", 0.3f }, { "TD_c", day >= 10 ? D(day / 10) : "", 0.0f }, { "TD_d", D(day % 10), 0.0f },
								{ "TD_e", std::string(cal->GetOrdinalSuffix()), 0.3f }, { "TD_f", "of", 0.3f }, { "TD_g", std::string(cal->GetMonthName()), 0.0f } }, 0.8f);
						}
					}
				}
			}
		}

		struct HudHook {
			static void thunk(RE::HUDMenu* a_this, float a_interval, std::uint32_t a_time) {
				func(a_this, a_interval, a_time);
				auto* mv = a_this ? a_this->uiMovie.get() : nullptr;
				auto* pc = PC();
				if (!mv || !pc) return;
				auto* left = pc->GetEquippedObject(true);
				const bool rings = left && left == RingItem();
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
				if (left && left->Is(RE::FormType::Light) && !h3Queued.exchange(true))
					SKSE::GetTaskInterface()->AddTask([] { h3Queued = false; H3::Tick(); });
				const Proj pj = MakeProj(mv);
				Rings(pj, rings && g_draw2D);                    // Dec 12g: the 3D HUD in both views; the drawn one only if
				Clock(pj, left && left == g_compass && g_draw2D);  // Native.ini [StatsHud] Draw2D=1
				Fuel(pj, left);
				if (g_low) Low::Tick();
				CastSnd::Tick(rings && g_mine, now);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// ---- hold Tab: raise the sigil -------------------------------------------------------------------------------
		bool g_down = false, g_up = false;
		RE::MenuOpenHandler* g_handler = nullptr;
		RE::BSFixedString g_userEvent;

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

		// Dec 12b (user: "no magical effect... absorb health already has an effect that comes out of the hand"): the
		// absorb-health hand art (Skyrim ARTO 0xABF02 AbsorbRedHandFX01) on the left hand while the sigil is up
		RE::BGSArtObject* g_handArt = nullptr;
		void HandArt(bool a_on) {
			auto* pc = PC();
			if (!pc || !g_handArt) return;
			if (a_on) {
				RE::NiAVObject* hand = Node(true, "NPC L MagicNode [LMag]");  // Dec 12c: where a spell sits (the hand node is the wrist)
				pc->ApplyArtObject(g_handArt, -1.0f, nullptr, false, false, hand);
				return;
			}
			const auto me = pc->CreateRefHandle();
			RE::ProcessLists::GetSingleton()->ForEachModelEffect([&](RE::ModelReferenceEffect* a_e) {
				if (a_e && a_e->artObject == g_handArt && a_e->target == me) a_e->finished = true;
				return RE::BSContainer::ForEachResult::kContinue;
			});
		}

		// Dec 12k (user: "hands get stuck in combat... as soon as we leave the tab button, the thing which was being swapped
		// out comes back almost immediately... the shield kind of flickers"): both swaps now go through the game's own
		// equip queue (it waits while an attack, draw or sheathe plays, so the arm's animation state follows) instead of
		// applying at once, and the hand stays up at least kMinUpMs, so a quick tap never swaps twice within a few frames
		constexpr int kMinUpMs = 450;
		std::chrono::steady_clock::time_point g_upAt;
		int g_seq = 0;  // a new Raise cancels a restore still waiting
		void Later(int a_ms, int a_seq, int a_try);

		void Raise() {
			auto* pc = PC();
			auto* item = RingItem();
			auto* bo = item ? item->As<RE::TESBoundObject>() : nullptr;
			if (!pc || !bo) return;
			++g_seq;
			if (pc->GetEquippedObject(true) == item) {  // already in hand
				if (g_prev && !g_mine) {  // raised again before the old piece came back: keep it up
					g_mine = true;
					g_upAt = std::chrono::steady_clock::now();
					HandArt(true);
					CastSnd::Start();
				}
				return;  // else the player put it there: it stays
			}
			g_mine = false;
			if (pc->GetItemCount(bo) <= 0) {
				if (bo != g_sigil) {
					RE::DebugNotification("You have no compass.");
					return;
				}
				pc->AddObjectToContainer(bo, nullptr, 1, nullptr);  // the sigil is yours: it simply appears
			}
			g_prev = pc->GetEquippedObject(true);
			g_prevXL = nullptr;
			if (g_prev) {
				g_prevXL = WornList(g_prev, RE::ExtraDataType::kWornLeft);
				if (!g_prevXL) g_prevXL = WornList(g_prev, RE::ExtraDataType::kWorn);
			}
			RE::ActorEquipManager::GetSingleton()->EquipObject(pc, bo, nullptr, 1, nullptr, true, false, false, false);  // queued
			g_mine = true;
			g_upAt = std::chrono::steady_clock::now();
			HandArt(true);
			CastSnd::Start();
		}

		// the old piece goes back once the sigil is really in hand (a queued equip lands a moment later)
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
				eq->EquipObject(pc, b, g_prevXL, 1, w && !both ? left : nullptr, true, false, false, false);
			}
		}

		void Later(int a_ms, int a_seq, int a_try) {
			std::thread([=] {
				std::this_thread::sleep_for(std::chrono::milliseconds(a_ms));
				SKSE::GetTaskInterface()->AddTask([=] { Restore(a_seq, a_try); });
			}).detach();
		}

		void Lower() {
			if (!g_mine) return;
			g_mine = false;
			HandArt(false);
			CastSnd::Stop();
			const auto up = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_upAt).count();
			Later(static_cast<int>(std::max<long long>(0, kMinUpMs - up)), g_seq, 0);
		}

		// Tab never reaches the game's menu opener directly: the input sink below decides
		struct TabHook {
			static bool thunk(RE::MenuOpenHandler* a_this, RE::ButtonEvent* a_event) {
				if (!a_event || a_event->GetDevice() != RE::INPUT_DEVICE::kKeyboard || a_event->GetIDCode() != g_key) return func(a_this, a_event);
				g_handler = a_this;
				if (a_event->IsDown()) {
					g_down = true;
					g_userEvent = a_event->QUserEvent();
				}
				return true;
			}
			static inline REL::Relocation<decltype(thunk)> func;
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
					if (!b || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard || b->GetIDCode() != g_key) continue;
					if (b->IsHeld() && g_down && !g_up && b->HeldDuration() >= g_hold) {
						g_up = true;
						SKSE::GetTaskInterface()->AddTask([] { Raise(); });
					} else if (b->IsUp()) {
						if (g_up) SKSE::GetTaskInterface()->AddTask([] { Lower(); });
						else if (g_down) SKSE::GetTaskInterface()->AddTask([] { Replay(); });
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
		}
		if (!on) return;
		auto* dh = RE::TESDataHandler::GetSingleton();
		g_compass = dh->LookupForm(0x801, "PlainCompass.esp");
		if (auto* f = dh->LookupForm(0x800, "FLIP - Vitals.esp")) g_sigil = f->As<RE::TESBoundObject>();
		Low::g_beatA = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x4DAAD);
		Low::g_beatB = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x4DAAE);
		Low::g_imod = RE::TESForm::LookupByID<RE::TESImageSpaceModifier>(0x10C445);
		g_handArt = RE::TESForm::LookupByID<RE::BGSArtObject>(0xABF02);  // AbsorbRedHandFX01
		CastSnd::g_loop = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x3F205);  // MAGShockConcentrationFireLPMSD
		Watch::g_bad = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x3D0D3);    // MAGFailSD: a spell fizzling out
		Watch::g_good = RE::TESForm::LookupByID<RE::BGSSoundDescriptorForm>(0x1702C);   // MAGAltarsBlessingFireA2D
		logger::info("FlipStatsHud: compass {}, sigil {}, Tab key {} after {} s, low health {} (heartbeat {}, imod {})", g_compass != nullptr, g_sigil != nullptr,
			g_key, g_hold, g_low, Low::g_beatA != nullptr, Low::g_imod != nullptr);
		HudHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_HUDMenu[0] }.write_vfunc(0x5, HudHook::thunk);
		if (g_key && RingItem()) {
			TabHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_MenuOpenHandler[0] }.write_vfunc(0x5, TabHook::thunk);
			static Sink sink;
			RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(&sink));
		}
	}
}

void FlipStatsHudInit() { FlipStatsHud::Init(); }
