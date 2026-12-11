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
// Native.ini [StatsHud]: Enabled (1), EnemyHealth (0), TabKey (15, 0 = no hold), HoldSeconds (0.2), ClockSize (1.0),
// RingScreen (0.09 = outer ring radius / screen height), DialRing (1.2: the compass band's outer edge x the compass's size;
// inner edge 1.05), TorchRing (6 world units), TorchDrop (0 units below the fire's base), FovFix (1); [LowHealth] Enabled (1), LowAt (0.35), Muffle (1).
#include "SimpleIni.h"
#include "Settings.h"  // EDS: FoundEquipData, break zone, colours
#include <algorithm>
#include <array>
#include <cctype>
#include <initializer_list>
#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>
#include <numbers>
#include <string>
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
		bool g_enemy = false, g_fovFix = true, g_low = true;
		float g_hold = 0.2f, g_size = 1.0f, g_ringScreen = 0.09f, g_dial = 1.2f, g_torchRing = 6.0f, g_torchDrop = 0.0f, g_lowAt = 0.35f;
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

			bool To(const RE::NiPoint3& a_p, float& a_x, float& a_y) const {
				static auto* m = reinterpret_cast<float(*)[4]>(RELOCATION_ID(519579, 406126).address());
				static auto* port = reinterpret_cast<RE::NiRect<float>*>(RELOCATION_ID(519618, 406160).address());
				float z = 0.0f;
				if (!RE::NiCamera::WorldPtToScreenPt3(m, *port, a_p, a_x, a_y, z, 1e-5f) || z < 0.0f) return false;
				a_x = 0.5f + (a_x - 0.5f) * k;
				a_y = 0.5f + (a_y - 0.5f) * k;
				a_x = rect.left + (rect.right - rect.left) * a_x;
				a_y = rect.top + (rect.bottom - rect.top) * (1.0f - a_y);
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

		Proj MakeProj(RE::GFxMovieView* mv) {
			Proj p;
			p.mv = mv;
			p.rect = mv->GetVisibleFrameRect();
			auto* cam = RE::PlayerCamera::GetSingleton();
			if (!cam) return p;
			p.fp = cam->IsInFirstPerson();
			if (const auto& rt = cam->GetRuntimeData2(); p.fp && g_fovFix && rt.firstPersonFOV > 1.0f && rt.worldFOV > 1.0f) {
				constexpr float half = std::numbers::pi_v<float> / 360.0f;  // first-person arms are drawn with their own field of view
				p.k = std::tan(rt.worldFOV * half) / std::tan(rt.firstPersonFOV * half);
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
				const auto ctr = needle->world.translate;
				show = pj.To(ctr, x, y);
				if (show) px = pj.Px(ctr, std::max(body->worldBound.radius, 0.5f) * g_size, x, y);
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
			const auto& R = a_o->world.rotate.entry;
			return V3(R[0][a_c], R[1][a_c], R[2][a_c]);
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

		void FrontBand(GV& c, const Proj& pj, const V3& a_c, const V3& a_u, const V3& a_v, float a_r, float a_frac) {
			auto* cam = RE::PlayerCamera::GetSingleton();
			if (a_frac <= 0.0f || !cam || !cam->cameraRoot) return;
			const V3 d = cam->cameraRoot->world.translate - a_c;
			const double mid = std::atan2(d.Dot(a_v), d.Dot(a_u));  // the side facing us
			constexpr double half = 75.0 * kPi / 180.0;
			double a0 = mid - half, a1 = mid + half;
			auto at = [&](double a) { return a_c + a_u * (a_r * static_cast<float>(std::cos(a))) + a_v * (a_r * static_cast<float>(std::sin(a))); };
			float x0, y0, x1, y1;
			if (pj.To(at(a0), x0, y0) && pj.To(at(a1), x1, y1) && x1 < x0) std::swap(a0, a1);  // start on the left
			Band(c, pj, a_c, a_u, a_v, a_r, a_r * 0.24f, a0, a0 + (a1 - a0) * a_frac, 90.0);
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
			if (hand) FrontBand(c, pj, hand->world.translate, V3(1, 0, 0), V3(0, 1, 0), g_torchRing * 0.8f, std::clamp(o->GetActorValue(av) / mx, 0.0f, 1.0f));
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
			if (a_left == g_compass && Dial(pj.fp, needle, body)) {
				const auto* dial = needle->parent ? static_cast<RE::NiAVObject*>(needle->parent) : needle;
				const V3 ctr = needle->world.translate, u = Col(dial, 0), v = Col(dial, 1);
				const float r = std::max(body->worldBound.radius, 0.5f) * g_dial;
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
				Band(c, pj, ctr, u, v, r, std::max(0.0f, r - std::max(body->worldBound.radius, 0.5f) * 1.05f), top, top + dir * 2.0 * kPi * f, 90.0);
			} else if (auto* t = Held3D(pj.fp)) {
				// the shaft runs from the grip to the fire's base (TorchFire, else AttachLight, else the model's own up)
				auto* fire = t->GetObjectByName(RE::BSFixedString("TorchFire"));
				if (!fire) fire = t->GetObjectByName(RE::BSFixedString("AttachLight"));
				V3 axis = fire ? fire->world.translate - t->world.translate : Col(t, 2);
				if (axis.Length() < 0.01f) axis = Col(t, 2);
				axis.Unitize();
				const V3 base = fire ? fire->world.translate : t->world.translate + axis * 12.0f;
				V3 u = axis.Cross(std::abs(axis.z) < 0.9f ? V3(0, 0, 1) : V3(1, 0, 0));
				u.Unitize();
				FrontBand(c, pj, base - axis * g_torchDrop, u, axis.Cross(u), g_torchRing, f);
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

		// an arc from the top, clockwise, frac of a full turn
		void Arc(GV& c, double r, double frac) {
			if (frac <= 0.002) return;
			const double total = std::min(frac, 1.0) * 2.0 * kPi;
			const int n = std::max(1, static_cast<int>(std::ceil(total / (kPi / 4.0))));
			const double step = total / n, rc = r / std::cos(step / 2.0);
			Call(c, "moveTo", { GV(0.0), GV(-r) });
			for (int k = 1; k <= n; ++k) {
				const double a1 = k * step, am = a1 - step / 2.0;
				Call(c, "curveTo", { GV(rc * std::sin(am)), GV(-rc * std::cos(am)), GV(r * std::sin(a1)), GV(-r * std::cos(a1)) });
			}
		}

		// ---- the durability figure (Dec 11e) ---------------------------------------------------------------------------
		// user: "like a man in a pose, each part of body separated as per armor pieces, and when we swap to either type
		// (armor / naked / robes) in that slot then that part shows... outlines with a fill of the same colours we are using
		// for the durability hud". Slots: head (helmet, else hood / hair / circlet), body (torso + upper arms + thighs),
		// hands (forearms), feet (shins); light and heavy armor share the armored look, the rest worn there is clothing.
		// Colour = the durability HUD's v6 tier of the health multiplier (bright red = EDS's break zone), the fill drains
		// from the bottom once per temper level and then with the real durability, as that HUD does. Shield / weapon beside
		// the hands; while the sigil is up, the piece it took the place of. Seen from behind (your left = left).
		// generated by make_fig.py (Dec 11e) from the HUD v3 mockup - figure units: 300 tall, x 0 = middle, y 0 = top of the head.
		// each shape: y0, y1, outline rings {n, x, y...}, dark rings, detail polylines
		namespace Fig {
			constexpr float k_head_naked[] = { 3.1f, 42.9f, 1.0f, 27.0f, -0.9f, 3.1f, -4.8f, 3.9f, -7.4f, 5.3f, -12.2f, 10.1f, -13.8f, 12.9f, -15.2f, 16.8f, -15.8f, 20.1f, -15.9f, 24.6f, -14.4f, 31.6f, -11.1f, 37.4f, -8.9f, 39.6f, -5.1f, 41.9f, -2.1f, 42.8f, 0.8f, 42.9f, 4.4f, 42.2f, 7.4f, 40.7f, 12.2f, 35.9f, 13.7f, 33.3f, 15.2f, 29.2f, 15.9f, 24.6f, 15.9f, 21.4f, 14.4f, 14.4f, 13.2f, 11.7f, 10.9f, 8.4f, 7.4f, 5.3f, 4.8f, 3.9f, 2.1f, 3.2f, 0.0f, 0.0f };
			constexpr float k_head_armored[] = { -3.9f, 45.3f, 1.0f, 30.0f, -12.8f, -0.3f, -15.7f, 2.4f, -17.3f, 4.8f, -18.9f, 8.3f, -20.2f, 12.8f, -20.9f, 19.4f, -20.9f, 44.9f, -19.2f, 45.3f, -14.8f, 45.2f, -12.1f, 44.2f, -9.8f, 42.4f, -8.1f, 40.1f, -7.9f, 30.9f, 7.9f, 30.9f, 8.1f, 40.1f, 9.7f, 42.3f, 12.1f, 44.2f, 14.8f, 45.2f, 19.2f, 45.3f, 20.9f, 44.9f, 20.7f, 16.2f, 19.4f, 9.8f, 16.4f, 3.4f, 14.4f, 1.1f, 11.1f, -1.4f, 7.2f, -3.1f, 3.4f, -3.8f, -1.8f, -3.9f, -5.7f, -3.4f, -9.3f, -2.3f, 0.0f, 3.0f, 2.0f, -14.0f, 24.0f, 14.0f, 24.0f, 2.0f, 0.0f, -4.0f, 0.0f, 24.0f, 2.0f, -21.0f, 14.0f, 21.0f, 14.0f };
			constexpr float k_head_clothing[] = { -6.2f, 47.9f, 1.0f, 23.0f, 9.7f, -3.9f, 6.9f, -5.3f, 3.8f, -6.2f, 0.9f, -6.2f, -2.4f, -5.3f, -5.4f, -3.8f, -9.7f, -0.6f, -13.9f, 3.9f, -15.3f, 6.1f, -19.4f, 15.3f, -21.6f, 25.3f, -22.1f, 34.7f, -20.9f, 47.9f, -11.8f, 46.2f, -3.1f, 45.4f, 9.2f, 45.8f, 21.9f, 47.9f, 22.3f, 42.4f, 22.1f, 32.2f, 19.9f, 12.9f, 18.1f, 6.7f, 15.9f, 2.4f, 13.8f, -0.4f, 1.0f, 17.0f, -0.9f, 13.1f, -4.6f, 14.6f, -7.7f, 18.1f, -9.6f, 22.9f, -9.9f, 28.4f, -8.8f, 33.6f, -6.4f, 37.7f, -3.1f, 40.3f, 0.6f, 40.9f, 4.6f, 39.4f, 7.7f, 35.9f, 9.6f, 31.1f, 9.9f, 25.6f, 8.8f, 20.4f, 6.4f, 16.3f, 3.3f, 13.8f, 0.9f, 13.1f, 1.0f, 9.0f, -20.0f, 44.0f, -15.0f, 42.7f, -9.9f, 41.8f, -4.9f, 41.2f, 0.2f, 41.0f, 5.4f, 41.2f, 10.6f, 41.8f, 15.8f, 42.7f, 21.0f, 44.0f };
			constexpr float k_body_naked[] = { 50.1f, 211.9f, 1.0f, 69.0f, -23.4f, 51.3f, -29.8f, 53.9f, -34.2f, 57.6f, -37.9f, 57.1f, -41.4f, 58.2f, -44.1f, 60.4f, -45.3f, 62.6f, -57.8f, 122.3f, -57.7f, 126.1f, -56.7f, 128.1f, -55.2f, 129.6f, -51.8f, 130.9f, -48.3f, 130.4f, -46.1f, 128.9f, -45.1f, 127.7f, -32.3f, 82.7f, -26.9f, 108.9f, -24.8f, 126.3f, -24.9f, 132.1f, -27.1f, 136.3f, -29.1f, 142.1f, -30.4f, 151.6f, -29.7f, 159.7f, -27.9f, 203.1f, -27.1f, 206.2f, -25.9f, 208.1f, -23.7f, 210.2f, -21.9f, 211.2f, -19.1f, 211.9f, -16.1f, 211.8f, -13.3f, 210.8f, -10.9f, 209.1f, -9.2f, 206.7f, -8.2f, 203.8f, -0.1f, 158.3f, 8.7f, 205.6f, 10.8f, 208.9f, 14.1f, 211.2f, 16.9f, 211.9f, 20.9f, 211.6f, 23.7f, 210.2f, 25.9f, 208.1f, 27.1f, 206.2f, 27.9f, 203.1f, 30.3f, 149.2f, 28.8f, 141.2f, 24.9f, 132.1f, 24.8f, 126.3f, 26.9f, 108.9f, 32.3f, 82.7f, 45.1f, 127.7f, 46.1f, 128.9f, 48.3f, 130.4f, 51.8f, 130.9f, 53.7f, 130.4f, 55.9f, 128.9f, 57.8f, 125.6f, 57.8f, 122.3f, 45.7f, 63.7f, 44.1f, 60.4f, 41.4f, 58.2f, 37.9f, 57.1f, 34.2f, 57.6f, 32.3f, 55.7f, 28.9f, 53.4f, 24.7f, 51.7f, 20.6f, 50.7f, 14.7f, 50.1f, -14.7f, 50.1f, 0.0f, 0.0f };
			constexpr float k_body_armored[] = { 48.1f, 213.9f, 1.0f, 94.0f, -47.3f, 52.2f, -51.4f, 54.9f, -53.6f, 57.8f, -54.6f, 60.4f, -54.7f, 65.2f, -53.1f, 69.3f, -54.7f, 71.9f, -55.4f, 74.8f, -60.4f, 123.9f, -59.8f, 126.3f, -58.1f, 128.9f, -56.1f, 130.4f, -53.7f, 131.3f, -51.1f, 131.4f, -48.7f, 130.8f, -46.1f, 129.1f, -44.7f, 127.3f, -43.6f, 124.2f, -34.6f, 76.6f, -33.6f, 76.2f, -32.9f, 92.3f, -29.2f, 114.1f, -27.9f, 129.9f, -37.9f, 139.9f, -35.9f, 175.9f, -32.1f, 176.2f, -30.9f, 203.2f, -30.2f, 206.3f, -28.9f, 208.7f, -26.6f, 211.3f, -22.2f, 213.6f, -20.3f, 213.9f, -16.3f, 213.7f, -13.6f, 212.7f, -11.4f, 211.3f, -8.4f, 207.7f, -7.3f, 204.6f, -3.3f, 176.1f, 3.2f, 175.9f, 7.2f, 204.1f, 8.4f, 207.7f, 11.4f, 211.3f, 14.7f, 213.2f, 17.7f, 213.9f, 20.3f, 213.9f, 23.3f, 213.2f, 26.6f, 211.3f, 28.2f, 209.7f, 30.4f, 205.6f, 30.9f, 203.2f, 32.1f, 176.1f, 35.9f, 175.9f, 37.9f, 139.9f, 27.9f, 129.9f, 29.2f, 114.1f, 32.9f, 92.3f, 33.6f, 76.2f, 34.6f, 76.6f, 43.6f, 124.2f, 44.7f, 127.3f, 46.1f, 129.1f, 48.7f, 130.8f, 51.1f, 131.4f, 53.7f, 131.3f, 56.1f, 130.4f, 57.9f, 129.1f, 59.3f, 127.3f, 60.3f, 124.7f, 60.4f, 122.1f, 55.4f, 74.8f, 54.6f, 71.7f, 53.1f, 69.3f, 54.2f, 67.1f, 54.8f, 64.3f, 54.2f, 59.2f, 51.2f, 54.7f, 48.8f, 52.9f, 45.2f, 51.4f, 42.6f, 50.9f, 36.7f, 51.4f, 32.7f, 53.1f, 30.6f, 54.6f, 27.4f, 52.1f, 23.6f, 50.2f, 18.7f, 48.8f, 12.8f, 48.1f, -12.8f, 48.1f, -16.4f, 48.4f, -24.8f, 50.7f, -28.2f, 52.6f, -30.6f, 54.6f, -34.2f, 52.3f, -38.8f, 51.1f, -42.6f, 50.9f, 0.0f, 10.0f, 9.0f, -31.0f, 100.0f, -23.2f, 102.2f, -15.5f, 103.8f, -7.8f, 104.7f, 0.0f, 105.0f, 7.8f, 104.7f, 15.5f, 103.8f, 23.2f, 102.2f, 31.0f, 100.0f, 2.0f, 0.0f, 52.0f, 0.0f, 104.0f, 2.0f, -29.0f, 128.0f, 29.0f, 128.0f, 2.0f, -34.0f, 138.0f, 34.0f, 138.0f, 2.0f, -37.0f, 157.0f, 37.0f, 157.0f, 2.0f, 0.0f, 138.0f, 0.0f, 176.0f, 9.0f, -28.0f, 58.0f, -31.4f, 58.2f, -34.8f, 58.8f, -37.9f, 59.7f, -41.0f, 61.0f, -43.9f, 62.7f, -46.8f, 64.8f, -49.4f, 67.2f, -52.0f, 70.0f, 2.0f, -10.0f, 188.0f, -28.0f, 188.0f, 9.0f, 28.0f, 58.0f, 31.4f, 58.2f, 34.8f, 58.8f, 37.9f, 59.7f, 41.0f, 61.0f, 43.9f, 62.7f, 46.8f, 64.8f, 49.4f, 67.2f, 52.0f, 70.0f, 2.0f, 10.0f, 188.0f, 28.0f, 188.0f };
			constexpr float k_body_clothing[] = { 49.1f, 210.9f, 1.0f, 35.0f, -26.8f, 52.2f, -30.9f, 54.6f, -34.3f, 57.7f, -42.1f, 61.3f, -60.9f, 125.8f, -56.7f, 129.1f, -51.7f, 130.9f, -45.9f, 131.2f, -41.1f, 129.9f, -31.3f, 89.9f, -28.1f, 112.8f, -26.9f, 130.2f, -44.9f, 207.9f, -26.7f, 209.9f, -6.7f, 210.9f, 17.1f, 210.6f, 32.4f, 209.4f, 44.9f, 207.9f, 26.9f, 130.2f, 27.9f, 113.9f, 31.3f, 89.9f, 41.1f, 129.9f, 45.9f, 131.2f, 51.7f, 130.9f, 56.7f, 129.1f, 60.9f, 125.8f, 42.1f, 61.3f, 34.3f, 57.7f, 30.9f, 54.6f, 26.8f, 52.2f, 22.7f, 50.7f, 16.4f, 49.4f, 12.8f, 49.1f, -12.8f, 49.1f, -20.2f, 50.1f, 0.0f, 8.0f, 2.0f, -28.0f, 125.0f, 28.0f, 125.0f, 2.0f, -28.0f, 133.0f, 28.0f, 133.0f, 2.0f, 0.0f, 133.0f, 0.0f, 210.0f, 3.0f, -12.0f, 49.0f, 0.0f, 74.0f, 12.0f, 49.0f, 9.0f, -58.0f, 120.0f, -56.0f, 121.4f, -54.0f, 122.4f, -52.0f, 123.2f, -50.0f, 123.8f, -48.0f, 124.0f, -46.0f, 123.9f, -44.0f, 123.6f, -42.0f, 123.0f, 2.0f, -14.0f, 140.0f, -30.0f, 205.0f, 9.0f, 58.0f, 120.0f, 56.0f, 121.4f, 54.0f, 122.4f, 52.0f, 123.2f, 50.0f, 123.8f, 48.0f, 124.0f, 46.0f, 123.9f, 44.0f, 123.6f, 42.0f, 123.0f, 2.0f, 14.0f, 140.0f, 30.0f, 205.0f };
			constexpr float k_hands_naked[] = { 135.6f, 215.9f, 2.0f, 27.0f, 53.2f, 135.6f, 50.7f, 136.4f, 48.9f, 137.9f, 47.8f, 140.1f, 47.6f, 142.8f, 57.1f, 190.8f, 58.2f, 193.2f, 59.9f, 194.6f, 58.7f, 197.2f, 57.9f, 201.3f, 58.7f, 207.9f, 60.3f, 211.8f, 61.6f, 213.6f, 63.7f, 215.3f, 66.1f, 215.9f, 68.8f, 214.8f, 70.9f, 211.8f, 71.9f, 207.9f, 71.8f, 202.3f, 69.7f, 196.2f, 68.4f, 194.4f, 66.2f, 192.6f, 66.9f, 190.6f, 60.2f, 140.1f, 59.1f, 137.9f, 57.3f, 136.4f, 55.4f, 135.7f, 27.0f, -53.2f, 135.6f, -55.4f, 135.7f, -57.3f, 136.4f, -59.1f, 137.9f, -60.2f, 140.1f, -66.9f, 190.6f, -66.2f, 192.6f, -68.4f, 194.4f, -69.7f, 196.2f, -71.8f, 202.3f, -72.1f, 206.7f, -70.9f, 211.8f, -68.8f, 214.8f, -66.1f, 215.9f, -63.7f, 215.3f, -61.6f, 213.6f, -60.3f, 211.8f, -58.7f, 207.9f, -57.9f, 201.3f, -58.7f, 197.2f, -59.9f, 194.6f, -58.2f, 193.2f, -57.1f, 190.8f, -47.6f, 142.8f, -47.8f, 140.1f, -48.9f, 137.9f, -50.7f, 136.4f, 0.0f, 0.0f };
			constexpr float k_hands_armored[] = { 133.1f, 216.8f, 2.0f, 26.0f, 44.1f, 133.1f, 46.1f, 151.9f, 47.3f, 152.3f, 55.3f, 188.1f, 56.7f, 190.6f, 59.3f, 192.4f, 57.9f, 195.3f, 57.1f, 199.2f, 57.1f, 203.9f, 57.9f, 208.1f, 59.6f, 211.7f, 62.1f, 214.8f, 65.3f, 216.7f, 68.7f, 216.7f, 72.1f, 214.3f, 73.8f, 211.3f, 74.8f, 207.7f, 75.1f, 203.7f, 74.3f, 198.8f, 72.4f, 194.3f, 70.8f, 192.1f, 67.9f, 189.8f, 68.8f, 187.6f, 68.9f, 185.2f, 63.9f, 145.9f, 64.9f, 134.1f, 26.0f, -44.1f, 133.1f, -64.9f, 134.1f, -63.9f, 145.9f, -68.9f, 185.2f, -68.8f, 187.6f, -67.9f, 189.8f, -70.9f, 192.2f, -73.1f, 195.4f, -74.6f, 199.8f, -75.1f, 203.6f, -74.9f, 206.9f, -73.8f, 211.3f, -72.1f, 214.3f, -68.7f, 216.7f, -65.8f, 216.8f, -62.8f, 215.4f, -59.9f, 212.3f, -57.9f, 208.1f, -57.1f, 203.9f, -57.1f, 199.1f, -57.9f, 195.3f, -59.3f, 192.4f, -56.7f, 190.6f, -55.3f, 188.1f, -47.3f, 152.3f, -46.1f, 151.9f, 0.0f, 6.0f, 2.0f, -63.0f, 155.0f, -46.0f, 152.0f, 2.0f, -69.0f, 194.0f, -58.0f, 193.0f, 2.0f, -70.0f, 202.0f, -60.0f, 202.0f, 2.0f, 63.0f, 155.0f, 46.0f, 152.0f, 2.0f, 69.0f, 194.0f, 58.0f, 193.0f, 2.0f, 70.0f, 202.0f, 60.0f, 202.0f };
			constexpr float k_hands_clothing[] = { 135.1f, 215.9f, 2.0f, 30.0f, 53.2f, 135.1f, 50.3f, 136.1f, 48.3f, 137.9f, 47.2f, 140.4f, 47.2f, 143.7f, 56.6f, 190.8f, 57.6f, 193.2f, 59.6f, 194.9f, 58.4f, 196.9f, 57.6f, 200.4f, 57.6f, 204.9f, 58.2f, 207.9f, 59.8f, 211.7f, 61.3f, 213.7f, 63.4f, 215.3f, 66.1f, 215.9f, 68.9f, 214.8f, 71.3f, 211.7f, 72.4f, 207.6f, 72.4f, 203.1f, 71.8f, 200.1f, 70.2f, 196.3f, 68.7f, 194.3f, 66.7f, 192.8f, 67.3f, 191.3f, 67.4f, 189.1f, 60.7f, 139.9f, 59.7f, 137.9f, 57.7f, 136.1f, 55.6f, 135.2f, 30.0f, -53.2f, 135.1f, -55.6f, 135.2f, -57.7f, 136.1f, -59.7f, 137.9f, -60.7f, 139.9f, -67.4f, 189.1f, -67.3f, 191.3f, -66.7f, 192.8f, -68.4f, 194.1f, -70.2f, 196.3f, -71.4f, 198.9f, -72.4f, 203.1f, -72.4f, 207.6f, -71.3f, 211.7f, -68.9f, 214.8f, -66.1f, 215.9f, -63.4f, 215.3f, -61.3f, 213.7f, -59.8f, 211.7f, -58.2f, 207.9f, -57.6f, 204.9f, -57.6f, 200.4f, -58.4f, 196.9f, -59.6f, 194.9f, -57.6f, 193.2f, -56.6f, 190.8f, -47.2f, 143.7f, -47.2f, 140.4f, -48.3f, 137.9f, -50.3f, 136.1f, 0.0f, 8.0f, 2.0f, -50.0f, 146.0f, -61.0f, 154.0f, 2.0f, -52.0f, 156.0f, -63.0f, 164.0f, 2.0f, -54.0f, 166.0f, -65.0f, 174.0f, 2.0f, -56.0f, 176.0f, -67.0f, 184.0f, 2.0f, 50.0f, 146.0f, 61.0f, 154.0f, 2.0f, 52.0f, 156.0f, 63.0f, 164.0f, 2.0f, 54.0f, 166.0f, 65.0f, 174.0f, 2.0f, 56.0f, 176.0f, 67.0f, 184.0f };
			constexpr float k_feet_naked[] = { 217.1f, 294.9f, 2.0f, 30.0f, 17.1f, 217.1f, 14.6f, 217.7f, 12.3f, 219.1f, 10.2f, 221.6f, 9.1f, 225.1f, 15.1f, 278.8f, 16.2f, 281.6f, 17.4f, 282.8f, 19.6f, 283.8f, 16.1f, 286.2f, 15.2f, 287.8f, 15.1f, 289.7f, 16.1f, 291.8f, 18.2f, 293.6f, 21.3f, 294.7f, 25.1f, 294.9f, 27.7f, 294.4f, 30.4f, 293.2f, 31.9f, 291.8f, 32.9f, 289.7f, 32.6f, 287.2f, 30.9f, 285.2f, 28.4f, 283.8f, 24.3f, 282.9f, 26.1f, 281.2f, 26.9f, 278.8f, 26.9f, 225.1f, 25.8f, 221.6f, 23.7f, 219.1f, 20.7f, 217.4f, 30.0f, -17.1f, 217.1f, -20.7f, 217.4f, -23.7f, 219.1f, -25.8f, 221.6f, -26.9f, 225.1f, -26.9f, 278.8f, -26.1f, 281.2f, -24.3f, 282.9f, -28.4f, 283.8f, -30.9f, 285.2f, -32.6f, 287.2f, -32.9f, 289.7f, -31.9f, 291.8f, -30.4f, 293.2f, -27.7f, 294.4f, -25.1f, 294.9f, -21.9f, 294.8f, -18.2f, 293.6f, -16.1f, 291.8f, -15.1f, 289.7f, -15.2f, 287.8f, -16.1f, 286.2f, -19.6f, 283.8f, -17.8f, 283.1f, -16.2f, 281.6f, -15.1f, 278.8f, -9.1f, 225.1f, -9.7f, 222.6f, -10.9f, 220.4f, -13.6f, 218.2f, 0.0f, 0.0f };
			constexpr float k_feet_armored[] = { 215.1f, 296.3f, 2.0f, 35.0f, 16.1f, 215.2f, 12.2f, 216.7f, 9.7f, 218.9f, 8.3f, 221.2f, 7.6f, 223.9f, 7.7f, 226.8f, 8.4f, 228.9f, 8.1f, 233.2f, 13.1f, 276.9f, 14.1f, 279.9f, 15.9f, 282.2f, 13.4f, 284.8f, 12.7f, 286.7f, 12.6f, 288.8f, 13.9f, 291.9f, 18.1f, 295.1f, 22.4f, 296.3f, 27.6f, 296.3f, 31.9f, 295.1f, 34.6f, 293.4f, 36.6f, 291.2f, 37.4f, 288.8f, 37.1f, 285.8f, 34.6f, 282.6f, 31.9f, 280.9f, 28.1f, 279.7f, 28.9f, 276.9f, 29.9f, 230.9f, 29.4f, 228.6f, 28.3f, 226.3f, 28.1f, 222.2f, 26.3f, 218.9f, 24.2f, 216.9f, 21.8f, 215.7f, 18.9f, 215.1f, 34.0f, -17.1f, 215.1f, -19.9f, 215.2f, -23.8f, 216.7f, -26.8f, 219.6f, -28.1f, 222.2f, -28.3f, 226.3f, -29.4f, 228.6f, -29.9f, 230.9f, -28.9f, 276.9f, -28.1f, 279.7f, -31.9f, 280.9f, -34.6f, 282.6f, -36.6f, 284.8f, -37.4f, 287.3f, -37.1f, 290.2f, -34.6f, 293.4f, -31.9f, 295.1f, -27.6f, 296.3f, -22.4f, 296.3f, -18.1f, 295.1f, -13.9f, 291.9f, -12.6f, 288.8f, -12.7f, 286.7f, -13.4f, 284.8f, -15.9f, 282.2f, -14.1f, 279.9f, -13.1f, 276.9f, -8.1f, 233.2f, -8.4f, 228.9f, -7.7f, 226.8f, -7.6f, 224.1f, -8.8f, 220.2f, -11.3f, 217.3f, -14.2f, 215.7f, 0.0f, 6.0f, 2.0f, -29.0f, 234.0f, -9.0f, 234.0f, 2.0f, -30.0f, 276.0f, -13.0f, 276.0f, 2.0f, -25.0f, 280.0f, -25.0f, 296.0f, 2.0f, 29.0f, 234.0f, 9.0f, 234.0f, 2.0f, 30.0f, 276.0f, 13.0f, 276.0f, 2.0f, 25.0f, 280.0f, 25.0f, 296.0f };
			constexpr float k_feet_clothing[] = { 219.1f, 295.9f, 2.0f, 28.0f, 17.1f, 219.1f, 14.6f, 219.7f, 12.3f, 221.1f, 10.2f, 223.6f, 9.1f, 227.1f, 14.6f, 278.8f, 15.6f, 281.6f, 17.6f, 283.4f, 14.3f, 286.3f, 13.7f, 287.7f, 13.6f, 289.7f, 14.7f, 292.2f, 17.4f, 294.4f, 21.7f, 295.8f, 25.3f, 295.9f, 29.2f, 295.1f, 32.1f, 293.4f, 34.1f, 290.9f, 34.4f, 288.3f, 33.7f, 286.3f, 31.6f, 284.2f, 29.2f, 282.9f, 26.1f, 282.1f, 27.4f, 278.8f, 26.7f, 225.7f, 25.4f, 222.9f, 23.2f, 220.7f, 20.7f, 219.4f, 28.0f, -17.1f, 219.1f, -20.7f, 219.4f, -23.2f, 220.7f, -25.4f, 222.9f, -26.7f, 225.7f, -27.4f, 278.8f, -26.1f, 282.1f, -29.8f, 283.2f, -31.9f, 284.4f, -33.7f, 286.3f, -34.4f, 288.3f, -34.1f, 290.9f, -32.1f, 293.4f, -29.2f, 295.1f, -25.3f, 295.9f, -21.7f, 295.8f, -17.4f, 294.4f, -14.7f, 292.2f, -13.6f, 289.7f, -13.7f, 287.7f, -14.3f, 286.3f, -17.6f, 283.4f, -15.6f, 281.6f, -14.6f, 278.8f, -9.1f, 227.1f, -9.7f, 224.6f, -10.9f, 222.4f, -13.6f, 220.2f, 0.0f, 16.0f, 2.0f, -26.0f, 240.0f, -13.0f, 246.0f, 2.0f, -13.0f, 240.0f, -26.0f, 246.0f, 2.0f, -26.0f, 250.0f, -13.0f, 256.0f, 2.0f, -13.0f, 250.0f, -26.0f, 256.0f, 2.0f, -26.0f, 260.0f, -13.0f, 266.0f, 2.0f, -13.0f, 260.0f, -26.0f, 266.0f, 2.0f, -26.0f, 270.0f, -13.0f, 276.0f, 2.0f, -13.0f, 270.0f, -26.0f, 276.0f, 2.0f, 26.0f, 240.0f, 13.0f, 246.0f, 2.0f, 13.0f, 240.0f, 26.0f, 246.0f, 2.0f, 26.0f, 250.0f, 13.0f, 256.0f, 2.0f, 13.0f, 250.0f, 26.0f, 256.0f, 2.0f, 26.0f, 260.0f, 13.0f, 266.0f, 2.0f, 13.0f, 260.0f, 26.0f, 266.0f, 2.0f, 26.0f, 270.0f, 13.0f, 276.0f, 2.0f, 13.0f, 270.0f, 26.0f, 276.0f };
			constexpr float k_left_shield[] = { 174.1f, 223.9f, 1.0f, 13.0f, -99.9f, 174.1f, -99.9f, 196.8f, -98.4f, 205.9f, -96.4f, 211.6f, -93.7f, 216.6f, -90.7f, 220.4f, -86.9f, 223.9f, -83.3f, 220.4f, -80.3f, 216.6f, -77.6f, 211.6f, -75.6f, 205.9f, -74.1f, 196.8f, -74.1f, 174.1f, 0.0f, 2.0f, 2.0f, -87.0f, 174.0f, -87.0f, 222.0f, 2.0f, -100.0f, 190.0f, -74.0f, 190.0f };
			constexpr float k_right_sword[] = { 140.2f, 234.4f, 1.0f, 22.0f, 87.9f, 140.2f, 84.1f, 149.9f, 84.1f, 211.9f, 77.1f, 212.1f, 77.1f, 216.9f, 85.6f, 217.1f, 85.6f, 227.9f, 86.2f, 228.1f, 84.7f, 229.9f, 84.6f, 231.6f, 85.8f, 233.7f, 88.4f, 234.4f, 90.2f, 233.7f, 91.4f, 231.6f, 91.3f, 229.9f, 89.8f, 228.1f, 90.4f, 227.9f, 90.4f, 217.1f, 98.9f, 216.9f, 98.9f, 212.1f, 91.9f, 211.9f, 91.9f, 149.9f, 0.0f, 1.0f, 2.0f, 88.0f, 146.0f, 88.0f, 210.0f };
			const float* const kSlots[4][3] = { { k_head_naked, k_head_armored, k_head_clothing }, { k_body_naked, k_body_armored, k_body_clothing },
				{ k_hands_naked, k_hands_armored, k_hands_clothing }, { k_feet_naked, k_feet_armored, k_feet_clothing } };
		}
		struct Slot { int look = -1; double val = -1.0; bool brk = false; };  // look: -1 none, 0 bare, 1 armored, 2 clothing, 3 weapon, 4 shield
		std::string g_figKey[6];

		Slot Read(FoundEquipData a_e, int a_look) {
			Slot s;
			if (!a_e.baseForm || a_e.IsUnarmed()) return s;
			s.look = a_look;
			if (!a_e.objectData) {  // no extra data at all: never worn down
				s.val = 100.0;
				return s;
			}
			s.val = std::max(std::round((a_e.GetItemHealthForWidget() - Degredation::kMinHealth) * 1000.0), 0.0);
			auto* st = Settings::GetSingleton();
			s.brk = st->GetBreakChance(a_e.baseForm) != 0.0 && s.val <= st->ED_BreakThreshold && a_e.CanBreak();
			return s;
		}

		bool TwoHanded(RE::TESForm* a_f) {
			auto* w = a_f ? a_f->As<RE::TESObjectWEAP>() : nullptr;
			return w && (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || w->IsBow() || w->IsCrossbow());
		}

		std::array<Slot, 6> Slots() {
			std::array<Slot, 6> out{};
			auto* pc = PC();
			auto* ch = pc ? pc->GetInventoryChanges() : nullptr;
			if (!ch) return out;
			using S = RE::BGSBipedObjectForm::BipedObjectSlot;
			auto look = [](const FoundEquipData& e) {
				auto* a = e.baseForm ? e.baseForm->As<RE::TESObjectARMO>() : nullptr;
				return a && (a->IsLightArmor() || a->IsHeavyArmor()) ? 1 : 2;
			};
			FoundEquipData head = FindEquippedArmor(ch, S::kHead);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kHair);
			if (!head.baseForm) head = FindEquippedArmor(ch, S::kCirclet);
			out[0] = Read(head, look(head));
			const S body[3] = { S::kBody, S::kHands, S::kFeet };
			for (int i = 0; i < 3; ++i) {
				const auto e = FindEquippedArmor(ch, body[i]);
				out[1 + i] = Read(e, look(e));
			}
			for (int i = 0; i < 4; ++i)
				if (out[i].look < 0) out[i].look = 0;  // nothing there: the bare part
			if (auto* r = pc->GetEquippedObject(false); r && r->IsWeapon()) out[5] = Read(FindEquippedWeapon(ch, r, false), 3);
			auto* l = pc->GetEquippedObject(true);
			if (g_mine && g_prev) {  // the sigil is in the left hand: show what it replaced
				const FoundEquipData e(g_prev, g_prevXL);
				if (g_prev->IsWeapon()) out[TwoHanded(g_prev) ? 5 : 4] = Read(e, 3);
				else if (g_prev->IsArmor()) out[4] = Read(e, 4);
			} else if (l && l->IsWeapon() && !TwoHanded(l))
				out[4] = Read(FindEquippedWeapon(ch, l, true), 3);
			else if (const auto sh = FindEquippedArmor(ch, S::kShield); sh.baseForm)
				out[4] = Read(sh, 4);
			return out;
		}

		using Pts = std::vector<std::pair<float, float>>;
		void ReadRings(const float*& p, std::vector<Pts>& a_out) {
			const int n = static_cast<int>(*p++);
			for (int i = 0; i < n; ++i) {
				const int m = static_cast<int>(*p++);
				Pts r;
				r.reserve(m);
				for (int j = 0; j < m; ++j, p += 2) r.emplace_back(p[0], p[1]);
				a_out.push_back(std::move(r));
			}
		}

		Pts Below(const Pts& a_r, float a_y) {  // the part of a ring at or below a_y (one Sutherland-Hodgman edge)
			Pts out;
			for (std::size_t i = 0; i < a_r.size(); ++i) {
				const auto& A = a_r[i];
				const auto& B = a_r[(i + 1) % a_r.size()];
				const bool ina = A.second >= a_y, inb = B.second >= a_y;
				if (ina) out.push_back(A);
				if (ina != inb) {
					const float t = (a_y - A.second) / (B.second - A.second);
					out.emplace_back(A.first + t * (B.first - A.first), a_y);
				}
			}
			return out;
		}

		void Poly(GV& c, const std::vector<Pts>& a_rings, bool a_close) {
			for (const auto& r : a_rings) {
				if (r.size() < 2) continue;
				Call(c, "moveTo", { GV(static_cast<double>(r[0].first)), GV(static_cast<double>(r[0].second)) });
				for (std::size_t i = 1; i < r.size(); ++i) Call(c, "lineTo", { GV(static_cast<double>(r[i].first)), GV(static_cast<double>(r[i].second)) });
				if (a_close) Call(c, "lineTo", { GV(static_cast<double>(r[0].first)), GV(static_cast<double>(r[0].second)) });
			}
		}

		void DrawFig(GV& c, const float* d, bool a_worn, double a_frac, double a_col) {
			Call(c, "clear");
			const float y0 = d[0], y1 = d[1];
			const float* p = d + 2;
			std::vector<Pts> shape, dark, lines;
			ReadRings(p, shape);
			ReadRings(p, dark);
			ReadRings(p, lines);
			Call(c, "lineStyle");
			Call(c, "beginFill", { GV(static_cast<double>(0xFFFFFF)), GV(a_worn ? 10.0 : 4.0) });  // the empty part
			Poly(c, shape, true);
			Call(c, "endFill");
			if (a_worn && a_frac > 0.0) {
				const float yt = static_cast<float>(y1 - (y1 - y0) * a_frac);
				std::vector<Pts> low;
				for (const auto& r : shape) low.push_back(Below(r, yt));
				Call(c, "beginFill", { GV(a_col), GV(88.0) });
				Poly(c, low, true);
				Call(c, "endFill");
			}
			if (a_worn && !dark.empty()) {  // a hood's face opening
				Call(c, "beginFill", { GV(static_cast<double>(0x0A0806)), GV(80.0) });
				Poly(c, dark, true);
				Call(c, "endFill");
			}
			if (a_worn) {
				Call(c, "lineStyle", { GV(1.3), GV(static_cast<double>(0x140E0A)), GV(45.0), GV(false), GV("normal"), GV("round"), GV("round") });
				Poly(c, lines, false);
			}
			Call(c, "lineStyle", { GV(a_worn ? 2.6 : 1.8), GV(static_cast<double>(0xFFFFFF)), GV(a_worn ? 95.0 : 45.0), GV(false), GV("normal"), GV("round"), GV("round") });
			Poly(c, shape, true);
		}

		void Figure(RE::GFxMovieView* mv) {
			static constexpr std::uint32_t kTiers[7] = { 0x9E3B36, 0xE0782E, 0xE8CF3A, 0x5DBB45, 0x3D7BE0, 0xF2F2F2, 0xB262E6 };  // durability HUD v6
			const auto sl = Slots();
			for (int i = 0; i < 6; ++i) {
				const Slot& s = sl[i];
				const float* d = i < 4 ? Fig::kSlots[i][std::clamp(s.look, 0, 2)] : s.look == 4 ? Fig::k_left_shield : s.look == 3 ? Fig::k_right_sword : nullptr;
				const bool worn = s.look >= 1;
				double frac = 1.0, col = static_cast<double>(0xF2F2F2);  // no durability: white and full
				if (worn && s.val >= 0.0) {
					const int tier = std::clamp(static_cast<int>(std::floor((s.val - 100.0) / (2000.0 / 7.0))), 0, 6);
					col = static_cast<double>(s.brk ? Settings::GetSingleton()->ED_Color_Broken : kTiers[tier]);
					double v = s.val;
					while (v > 100.0) v -= 100.0;  // tempered: drains once per temper level
					frac = std::clamp(v / 100.0, 0.0, 1.0);
				}
				const auto key = std::format("{}|{}|{:.3f}|{}", static_cast<const void*>(d), worn, frac, col);
				if (key == g_figKey[i]) continue;
				g_figKey[i] = key;
				const std::string p = std::format("_root.FLIP_Rings.fig.s{}", i);
				GV c;
				if (!Get(mv, p, c)) continue;
				Set(mv, p + "._xscale", GV(i == 4 && s.look == 3 ? -100.0 : 100.0));  // a left-hand weapon: the sword mirrored
				if (d) DrawFig(c, d, worn, frac, col);
				else Call(c, "clear");
			}
		}

		void DrawRing(GV& g, const Ring& a_r, double a_v) {
			Call(g, "clear");
			if (a_v <= 0.002) return;
			const double layers[4][2] = { { 13.0, 6.0 }, { 8.5, 14.0 }, { 5.5, 40.0 }, { 3.4, 97.0 } };  // width, alpha: soft halo -> hot core (Dec 11e: thicker core)
			for (int i = 0; i < 4; ++i) {
				Call(g, "lineStyle", { GV(layers[i][0]), GV(i == 3 ? a_r.light : a_r.color), GV(layers[i][1]), GV(false), GV("normal"), GV("round"), GV("round") });
				Arc(g, a_r.r, a_v);
			}
			const double end = a_v * 2.0 * kPi;
			Call(g, "lineStyle", { GV(1.2), GV(a_r.light), GV(55.0), GV(false), GV("normal"), GV("none"), GV("round") });
			for (double a = 0.0; a < end; a += kPi / 15.0) {  // rune ticks across the ring
				const double s = std::sin(a), co = std::cos(a);
				Call(g, "moveTo", { GV((a_r.r - 4.5) * s), GV(-(a_r.r - 4.5) * co) });
				Call(g, "lineTo", { GV((a_r.r + 4.5) * s), GV(-(a_r.r + 4.5) * co) });
			}
			Call(g, "lineStyle", { GV(0.8), GV(a_r.light), GV(40.0) });
			for (double a = 0.05; a + 0.12 < end; a += 0.21) {  // a broken hairline just inside
				const double rr = a_r.r - 6.5;
				Call(g, "moveTo", { GV(rr * std::sin(a)), GV(-rr * std::cos(a)) });
				Call(g, "lineTo", { GV(rr * std::sin(a + 0.12)), GV(-rr * std::cos(a + 0.12)) });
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
				Set(mv, p + ".blendMode", GV("add"));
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
			Holder(mv, R, "gw", 7, -150.0, kOut + 8.0, 300.0, 20.0);  // gold + weight: one line under the rings
			// the durability figure right of the rings: 300 figure units tall -> 186 here
			Clip(mv, R, "fig", 8);
			Set(mv, R + ".fig._x", GV(kOut + 87.0));
			Set(mv, R + ".fig._y", GV(-95.0));
			Set(mv, R + ".fig._xscale", GV(62.0));
			Set(mv, R + ".fig._yscale", GV(62.0));
			for (int i = 0; i < 6; ++i) {
				Clip(mv, R + ".fig", std::format("s{}", i), i + 1);
				g_figKey[i].clear();
			}
			for (int i = 0; i < kRes; ++i) Holder(mv, R, std::format("r{}", i), 30 + i, -170.0, -10.0, 170.0, 22.0);
			for (int i = 0; i < kFx; ++i) Holder(mv, R, std::format("e{}", i), 40 + i, -200.0, 0.0, 400.0, 22.0);
			for (int i = 0; i < kBuffs; ++i) Holder(mv, R, std::format("b{}", i), 50 + i, -200.0, -22.0, 400.0, 22.0);
			g_lv.clear();
			g_gw.clear();
			g_slow = 0.0;
			return true;
		}

		void Slow(RE::GFxMovieView* mv) {
			const std::string R = "_root.FLIP_Rings";
			auto* pc = PC();
			Figure(mv);
			// resistances along the left edge, centred on 9 o'clock, right-aligned to the ring
			struct Res { const char* name; RE::ActorValue av; bool pct; };
			static const Res res[kRes] = { { "Armor", RE::ActorValue::kDamageResist, false }, { "Magic", RE::ActorValue::kResistMagic, true },
				{ "Fire", RE::ActorValue::kResistFire, true }, { "Frost", RE::ActorValue::kResistFrost, true },
				{ "Shock", RE::ActorValue::kResistShock, true }, { "Poison", RE::ActorValue::kPoisonResist, true },
				{ "Disease", RE::ActorValue::kResistDisease, true } };
			for (int i = 0; i < kRes; ++i) {
				const std::string p = std::format("{}.r{}", R, i);
				const double a = (270.0 + (i - (kRes - 1) / 2.0) * 14.0) * kPi / 180.0, r = kOut + 18.0;
				Set(mv, p + "._x", GV(r * std::sin(a)));
				Set(mv, p + "._y", GV(-r * std::cos(a)));
				const float v = pc->AsActorValueOwner()->GetActorValue(res[i].av);
				Text(mv, p, std::format("{} {:.0f}{}", res[i].name, v, res[i].pct ? "%" : ""), 12, kWhite, "right");
			}
			// gold and what you carry, one line under the rings
			auto* av = pc->AsActorValueOwner();
			const auto gw = std::format("{} gold   |   {:.0f} / {:.0f}", pc->GetGoldAmount(), av->GetActorValue(RE::ActorValue::kInventoryWeight),
				av->GetActorValue(RE::ActorValue::kCarryWeight));
			if (gw != g_gw) {
				g_gw = gw;
				Text(mv, R + ".gw", gw, 11, kWhite);
			}
			// harmful effects with their time left under the rings, good ones over them
			const auto bad = Effects(true, kFx), good = Effects(false, kBuffs);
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
				RE::NiAVObject* anchor = Held3D(pj.fp);
				if (!anchor) anchor = Node(pj.fp, "SHIELD");
				show = anchor && pj.To(anchor->world.translate, hx, hy);
			}
			if (!have && (!show || !MakeRings(mv))) return;
			Set(mv, R + "._visible", GV(show));
			const double H = pj.rect.bottom - pj.rect.top, W = pj.rect.right - pj.rect.left;
			const double rp = std::max(20.0, g_ringScreen * H);  // the outer ring's radius on screen
			const double s = rp / kR;
			const double x = std::clamp(static_cast<double>(hx), pj.rect.left + rp * 2.2, pj.rect.left + W - rp * 2.6);  // the figure on the right
			const double y = std::clamp(static_cast<double>(hy) - rp * 1.45, pj.rect.top + rp * 1.7, pj.rect.top + H - rp * 1.7);
			const double t = Now();
			Cast(mv, show, hx, hy, static_cast<float>(x), static_cast<float>(y), t, s);
			if (!show) return;
			Set(mv, R + "._x", GV(x));
			Set(mv, R + "._y", GV(y));
			Set(mv, R + "._xscale", GV(s * 100.0));
			Set(mv, R + "._yscale", GV(s * 100.0));
			for (auto& ring : g_rings) {
				const double v = Pct(ring.av);
				const std::string p = R + "." + ring.name;
				Set(mv, p + "._alpha", GV(85.0 + 15.0 * std::sin(t * 2.0 * kPi * 0.7 + ring.r)));  // a slow shimmer
				for (int k = 0; k <= kMotes; ++k) {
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
				Watch::Tick(now);
				const Proj pj = MakeProj(mv);
				Rings(pj, rings);
				Clock(pj, left && left == g_compass);
				Fuel(pj, left);
				if (g_low) Low::Tick();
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

		void Raise() {
			auto* pc = PC();
			auto* item = RingItem();
			auto* bo = item ? item->As<RE::TESBoundObject>() : nullptr;
			g_mine = false;
			if (!pc || !bo || pc->GetEquippedObject(true) == item) return;  // already in hand: it stays there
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
			RE::ActorEquipManager::GetSingleton()->EquipObject(pc, bo, nullptr, 1, nullptr, false, false, false, true);
			g_mine = true;
		}

		void Lower() {
			auto* pc = PC();
			auto* eq = RE::ActorEquipManager::GetSingleton();
			auto* item = RingItem();
			if (!g_mine || !pc || !eq || !item) return;
			g_mine = false;
			if (pc->GetEquippedObject(true) != item) return;  // something else took the hand meanwhile
			auto* prev = std::exchange(g_prev, nullptr);
			if (!prev) {
				eq->UnequipObject(pc, item->As<RE::TESBoundObject>(), nullptr, 1, nullptr, false, false, false, true);
				return;
			}
			static auto* left = RE::TESForm::LookupByID<RE::BGSEquipSlot>(0x13F43);
			if (prev->Is(RE::FormType::Spell))
				eq->EquipSpell(pc, prev->As<RE::SpellItem>(), left);
			else if (auto* b = prev->As<RE::TESBoundObject>()) {
				auto* w = prev->As<RE::TESObjectWEAP>();
				const bool both = w && (w->IsTwoHandedSword() || w->IsTwoHandedAxe() || w->IsBow() || w->IsCrossbow());
				eq->EquipObject(pc, b, g_prevXL, 1, w && !both ? left : nullptr, false, false, false, true);
			}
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
			g_fovFix = ini.GetBoolValue("StatsHud", "FovFix", true);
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
