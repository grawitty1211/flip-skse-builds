// FlipPerkBook (Dec 10, user): the skills menu on parchment, flat, in place of the 3D star menu.
// Opening the skills menu shows Interface/FLIP_PerkBook.swf on top of it (the stars below take no input):
//  - a top bar: level + xp bar, magicka / health / stamina, perk points;
//  - the skills page: 18 cards (name, level, progress); click one to open its perks;
//  - a tree page: One-Handed is the user's sword (each part a perk), every other tree is drawn flat from its perk
//    layout (exported 'node' / 'line' symbols). Hover a perk to read its full text (no length limit; a hub also lists
//    its cluster parts), click it to choose it, click again to learn it.
// Esc / Tab / B: tree page -> skills page -> closes the skills menu (the book goes once it's gone). The book opens the
// moment the skills menu does (menu open event) and sits right above it; a level-up window or a message box goes above
// the book. The page is Interface/FLIP_Parchment.dds (vector parchment under it if the picture is missing). The swf only reports _root.hov / _root.clk (AS2 rollover / release); everything else is done here.
#include "SimpleIni.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <atomic>
#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace FlipPerkTree {
	void RefreshStars();

	namespace {
		namespace Book {
			using Ctl = RE::BSEventNotifyControl;
			constexpr const char*                   kName = "FLIP_PerkBook";
			constexpr const char*                   kPlugin = "FLIP - Perk Trees.esp";
			constexpr const char*                   kLevelUp = "LevelUp Menu";
			constexpr std::uint32_t                 kOneHanded = 6;
			constexpr std::array<std::uint32_t, 18> kOrder{ 10, 11, 9, 7, 6, 8, 12, 15, 14, 13, 17, 16, 21, 19, 20, 22, 18, 23 };

			struct SwordDef
			{
				RE::FormID               id;
				std::vector<std::string> pieces;
			};
			const std::vector<SwordDef>& Sword() {
				static const std::vector<SwordDef> d{
					{ 0x96E, { "ringB", "ringR", "ringL", "ringT" } },  // Weapon Mastery
					{ 0x855, { "bladeR1" } },                           // Weapon Focus
					{ 0xA8A, { "bladeR2" } },                           // Thundering Blow
					{ 0x858, { "bladeR3" } },                           // Focus Mastery
					{ 0xA8B, { "tipR" } },                              // Aftershock
					{ 0x85D, { "tipL" } },                              // Relentless
					{ 0xA8C, { "bladeL1" } },                           // Spellsword: Spellblade
					{ 0xA8D, { "bladeL2" } },                           // Spellsword: Energy Roil
					{ 0xA8E, { "bladeL3" } },                           // Spellsword: Rend Resistances
					{ 0x973, { "armL1", "armR1" } },                    // Twin Blades
					{ 0x975, { "armL2", "armR2" } },                    // Parrying Blades
					{ 0x976, { "armL3", "armR3" } },                    // Twin Fang
					{ 0x85B, { "strap1" } },                            // Duelist's Stance
					{ 0x972, { "strap2" } },                            // Riposte
					{ 0x85A, { "pommel" } }                             // Final Stand
				};
				return d;
			}

			struct Def
			{
				RE::BGSPerk*             first = nullptr;
				std::vector<std::string> clips;  // under _root.pageTree
			};

			std::atomic<bool> g_open{ false };    // the book's movie is up: the stars below take no input
			std::atomic<bool> g_back{ false };    // Esc on a tree page
			std::atomic<int>  g_page{ 0 };        // 0 skills, 1 tree
			bool              g_want = false, g_suppress = false;
			double            g_wantAt = 0.0;
			bool              g_closing = false, g_logged = false;
			int               g_moves = 0;
			RE::IMenu*        g_self = nullptr;
			int               g_ticks = 0;
			std::uint32_t     g_tree = 0;
			std::vector<Def>  g_defs;
			std::unordered_map<std::string, int> g_byClip;
			int                                  g_hover = -1, g_sel = -1;
			std::string                          g_hoverName;
			std::unordered_map<RE::BGSPerk*, std::vector<RE::BGSPerk*>> g_parts;   // cluster hub -> its parts (Native.ini)
			std::unordered_set<RE::BGSPerk*>                            g_sats;

			double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
			RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
			RE::TESForm*         Parse(std::string v) {  // 0xID~Plugin
                while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.erase(0, 1);
                while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.pop_back();
                const auto t = v.find('~');
                if (t == std::string::npos) return nullptr;
                const auto id = static_cast<RE::FormID>(std::strtoul(v.substr(0, t).c_str(), nullptr, 16));
                return RE::TESDataHandler::GetSingleton()->LookupForm(id, v.substr(t + 1));
			}
			void LoadParts() {
				CSimpleIniA ini;
				ini.SetUnicode();
				ini.SetMultiKey(false);
				if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") < 0) return;
				CSimpleIniA::TNamesDepend keys;
				if (!ini.GetAllKeys("PerkClusters", keys)) return;
				for (auto& k : keys) {
					auto* hf = Parse(k.pItem);
					auto* hub = hf ? hf->As<RE::BGSPerk>() : nullptr;
					if (!hub) continue;
					std::string list = ini.GetValue("PerkClusters", k.pItem, "");
					std::size_t a = 0;
					while (a <= list.size()) {
						auto b = list.find(',', a);
						if (b == std::string::npos) b = list.size();
						if (auto* f = Parse(list.substr(a, b - a)); f && f->As<RE::BGSPerk>()) {
							g_parts[hub].push_back(f->As<RE::BGSPerk>());
							g_sats.insert(f->As<RE::BGSPerk>());
						}
						a = b + 1;
					}
				}
			}
			RE::ActorValueInfo* AVI(std::uint32_t a_av) {
				auto* l = RE::ActorValueList::GetSingleton();  // the list's own array (GetActorValueInfo is miswired on 1.6.1170)
				return l && a_av < static_cast<std::uint32_t>(RE::ActorValue::kTotal) ? l->actorValues[a_av] : nullptr;
			}
			std::string SkillName(std::uint32_t a_av) {
				auto*       avi = AVI(a_av);
				const char* s = avi ? avi->GetFullName() : nullptr;
				return s ? s : "";
			}
			std::string Name(RE::BGSPerk* a_p) {
				const char* s = a_p ? a_p->GetFullName() : nullptr;
				return s ? s : "";
			}
			std::string Desc(RE::BGSPerk* a_p) {
				if (!a_p) return {};
				RE::BSString s;
				a_p->GetDescription(s, a_p);
				const char* c = s.c_str();
				return c ? c : "";
			}
			std::vector<RE::BGSSkillPerkTreeNode*> Nodes(std::uint32_t a_av) {   // every node of the tree, root first
				std::vector<RE::BGSSkillPerkTreeNode*> out;
				auto*                                  avi = AVI(a_av);
				if (!avi || !avi->perkTree) return out;
				std::vector<RE::BGSSkillPerkTreeNode*>        todo{ avi->perkTree };
				std::unordered_set<RE::BGSSkillPerkTreeNode*> seen;
				while (!todo.empty()) {
					auto* n = todo.back();
					todo.pop_back();
					if (!n || !seen.insert(n).second) continue;
					out.push_back(n);
					for (auto* c : n->children) todo.push_back(c);
				}
				return out;
			}
			RE::BGSSkillPerkTreeNode* Node(std::uint32_t a_av, RE::BGSPerk* a_perk) {
				for (auto* n : Nodes(a_av))
					if (n->perk == a_perk) return n;
				return nullptr;
			}
			bool Shown(RE::BGSSkillPerkTreeNode* a_n) { return a_n && a_n->perk && !g_sats.contains(a_n->perk); }

			struct Info
			{
				RE::BGSPerk* first = nullptr;
				RE::BGSPerk* next = nullptr;   // the rank you'd learn now (none: all learned)
				RE::BGSPerk* needs = nullptr;  // a perk before it that isn't learned yet
				int          ranks = 0, owned = 0;
				bool         parentOk = false, condOk = false;
				float        req = 0.f;
			};
			Info Get(RE::BGSPerk* a_first) {
				Info  i;
				auto* pc = PC();
				i.first = a_first;
				for (auto* p = i.first; p && i.ranks < 8; p = p->nextPerk) {
					++i.ranks;
					if (pc->HasPerk(p)) ++i.owned;
					else if (!i.next) i.next = p;
				}
				if (auto* n = Node(g_tree, i.first)) {
					if (n->parents.empty()) i.parentOk = true;
					for (auto* par : n->parents) {
						if (!par || !par->perk || pc->HasPerk(par->perk)) { i.parentOk = true; break; }
						i.needs = par->perk;
					}
				}
				if (i.next) {
					i.condOk = i.next->perkConditions.IsTrue(pc, pc);
					for (auto* c = i.next->perkConditions.head; c; c = c->next)
						if (c->data.functionData.function.get() == RE::FUNCTION_DATA::FunctionID::kGetBaseActorValue &&
							reinterpret_cast<std::uintptr_t>(c->data.functionData.params[0]) == g_tree)
							i.req = c->data.comparisonValue.f;
				}
				return i;
			}
			int  Points() { return static_cast<int>(PC()->GetGameStatsData().perkCount); }
			bool CanLearn(const Info& i) { return i.next && i.parentOk && i.condOk && Points() > 0; }
			int  Frame(const Info& i) { return i.owned > 0 ? 3 : (i.next && i.parentOk && i.condOk ? 2 : 1); }

			void Set(RE::GFxMovieView* a_mv, const std::string& a_path, const std::string& a_text) { a_mv->SetVariable(a_path.c_str(), a_text.c_str()); }
			void SetNum(RE::GFxMovieView* a_mv, const std::string& a_path, double a_v) { a_mv->SetVariable(a_path.c_str(), RE::GFxValue(a_v)); }
			void SetBool(RE::GFxMovieView* a_mv, const std::string& a_path, bool a_v) { a_mv->SetVariable(a_path.c_str(), RE::GFxValue(a_v)); }
			void Goto(RE::GFxMovieView* a_mv, const std::string& a_path, double a_frame) {
				RE::GFxValue mc;
				if (!a_mv->GetVariable(&mc, a_path.c_str()) || !mc.IsDisplayObject()) return;
				RE::GFxValue arg(a_frame);
				mc.Invoke("gotoAndStop", nullptr, &arg, 1);
			}
			std::string Num(float a_v) { return std::to_string(static_cast<int>(std::lround(a_v))); }

			void Head(RE::GFxMovieView* a_mv, const std::string& r = "_root.") {
				auto* pc = PC();
				auto* av = pc->AsActorValueOwner();
				Set(a_mv, r + "tLevel.htmlText", std::to_string(pc->GetLevel()));
				if (auto* sk = pc->GetInfoRuntimeData().skills; sk && sk->data && sk->data->levelThreshold > 0.f)
					SetNum(a_mv, r + "xp._xscale", std::clamp(sk->data->xp / sk->data->levelThreshold, 0.f, 1.f) * 100.0);
				const std::array<std::pair<RE::ActorValue, const char*>, 3> bars{ { { RE::ActorValue::kMagicka, "tMag.htmlText" },
					{ RE::ActorValue::kHealth, "tHea.htmlText" },
					{ RE::ActorValue::kStamina, "tSta.htmlText" } } };
				for (auto& [v, path] : bars) {
					const float cur = av->GetActorValue(v);
					const float max = av->GetPermanentActorValue(v) + pc->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, v);
					Set(a_mv, r + path, Num(cur) + " / " + Num(max));
				}
				Set(a_mv, r + "tPoints.htmlText", std::to_string(Points()));
			}
			void Cards(RE::GFxMovieView* a_mv, const std::string& r = "_root.") {
				auto* pc = PC();
				auto* av = pc->AsActorValueOwner();
				auto* sk = pc->GetInfoRuntimeData().skills;
				for (int i = 0; i < 18; ++i) {
					const auto        a = kOrder[i];
					const std::string c = r + "pageSkills.sk" + std::to_string(i);
					const float       base = av->GetBaseActorValue(static_cast<RE::ActorValue>(a));
					const float       mod = av->GetActorValue(static_cast<RE::ActorValue>(a)) - base;
					std::string       lvl = Num(base);
					if (std::lround(mod) != 0) lvl += std::string(mod > 0 ? "  (+" : "  (") + Num(mod) + ")";
					std::string name = SkillName(a);
					for (auto& ch : name) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
					Set(a_mv, c + ".tName.htmlText", name);
					Set(a_mv, c + ".tLvl.htmlText", lvl);
					double pct = 0.0;
					if (sk && sk->data && a >= 6 && a - 6 < 18) {
						const auto& d = sk->data->skills[a - 6];
						if (d.levelThreshold > 0.f) pct = std::clamp(d.xp / d.levelThreshold, 0.f, 1.f) * 100.0;
					}
					SetNum(a_mv, c + ".bar._xscale", pct);
					Goto(a_mv, c, r == "_root." && g_page == 0 && g_hoverName == "sk" + std::to_string(i) ? 2 : 1);
				}
			}
			void Panel(RE::GFxMovieView* a_mv, int k) {
				std::string title, state, desc;
				if (k < 0) {
					title = SkillName(g_tree);
					desc = g_tree == kOneHanded ?
					           "Every part of the sword is a perk. The ring is where it starts; the blade, the guard arms and the grip grow from it." :
					           "Each mark is a perk; the lines show what leads to what.";
					desc += "<br><br>Hover a perk to read it. Click it to choose it, then click it again to learn it.";
				} else {
					const auto i = Get(g_defs[k].first);
					auto*      shown = i.next ? i.next : i.first;
					title = Name(shown);
					if (i.ranks > 1) title += "   (" + std::to_string(i.owned) + " / " + std::to_string(i.ranks) + ")";
					if (!i.next) state = "Learned";
					else {
						if (i.req > 0.f) state = "Requires " + SkillName(g_tree) + " " + Num(i.req) + "     ";
						if (!i.parentOk) state += "Learn " + (i.needs ? Name(i.needs) : std::string("the perk before it")) + " first";
						else if (!i.condOk) state += "Not yet";
						else if (Points() <= 0) state += "No perk points";
						else state += g_sel == k ? "Click again to learn it" : "Click it to choose it";
					}
					desc = Desc(shown);
					if (auto it = g_parts.find(i.first); it != g_parts.end())
						for (auto* p : it->second) desc += "<br><br><b>" + Name(p) + "</b><br>" + Desc(p);
				}
				Set(a_mv, "_root.pageTree.tTitle.htmlText", title);
				Set(a_mv, "_root.pageTree.tState.htmlText", state);
				Set(a_mv, "_root.pageTree.tDesc.htmlText", desc);
			}
			void Paint(RE::GFxMovieView* a_mv) {
				for (int k = 0; k < static_cast<int>(g_defs.size()); ++k) {
					const double f = Frame(Get(g_defs[k].first)) + ((k == g_hover || k == g_sel) ? 3 : 0);
					for (auto& c : g_defs[k].clips) Goto(a_mv, "_root.pageTree." + c, f);
				}
			}
			void Hook(RE::GFxMovieView* a_mv, RE::GFxValue& a_clip) {   // the swf's own rollover / release reporters
				RE::GFxValue f;
				if (a_mv->GetVariable(&f, "_root.fOver")) a_clip.SetMember("onRollOver", f);
				if (a_mv->GetVariable(&f, "_root.fOut")) a_clip.SetMember("onRollOut", f);
				if (a_mv->GetVariable(&f, "_root.fRel")) a_clip.SetMember("onRelease", f);
			}
			void BuildTree(RE::GFxMovieView* a_mv) {
				g_defs.clear();
				g_byClip.clear();
				RE::GFxValue page, tree;
				a_mv->GetVariable(&page, "_root.pageTree");
				RE::GFxValue mk[2]{ RE::GFxValue("tree"), RE::GFxValue(40.0) };
				page.Invoke("createEmptyMovieClip", &tree, mk, 2);   // a fresh, empty 'tree' (replaces the last one)
				SetBool(a_mv, "_root.pageTree.sword._visible", g_tree == kOneHanded);
				if (g_tree == kOneHanded) {
					for (auto& s : Sword()) {
						auto* f = RE::TESDataHandler::GetSingleton()->LookupForm(s.id, kPlugin);
						Def   d{ f ? f->As<RE::BGSPerk>() : nullptr, {} };
						if (!d.first) continue;
						for (auto& p : s.pieces) {
							d.clips.push_back("sword." + p);
							g_byClip[p] = static_cast<int>(g_defs.size());
						}
						g_defs.push_back(std::move(d));
					}
					return;
				}
				// every other tree: flat from its perk layout (higher grid X is further left, like the stars)
				std::vector<RE::BGSSkillPerkTreeNode*> shown;
				for (auto* n : Nodes(g_tree))
					if (Shown(n)) shown.push_back(n);
				if (shown.empty() || !tree.IsDisplayObject()) return;
				auto pos = [](RE::BGSSkillPerkTreeNode* n) {
					return std::pair<double, double>{ -(static_cast<double>(n->perkGridX) + n->horizontalPosition), static_cast<double>(n->perkGridY) + n->verticalPosition };
				};
				double u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9;
				for (auto* n : shown) {
					auto [u, v] = pos(n);
					u0 = std::min(u0, u);
					u1 = std::max(u1, u);
					v0 = std::min(v0, v);
					v1 = std::max(v1, v);
				}
				const double s = std::min({ 800.0 / std::max(u1 - u0, 0.5), 720.0 / std::max(v1 - v0, 0.5), 150.0 });
				const double cx = 480.0, by = 990.0;
				auto         at = [&](RE::BGSSkillPerkTreeNode* n) {
                    auto [u, v] = pos(n);
                    return std::pair<double, double>{ cx + (u - (u0 + u1) / 2) * s, by - (v - v0) * s };
				};
				std::unordered_map<RE::BGSSkillPerkTreeNode*, int> idx;
				for (int k = 0; k < static_cast<int>(shown.size()); ++k) idx[shown[k]] = k;
				int depth = 1;
				for (auto* n : shown)
					for (auto* c : n->children) {
						if (!idx.contains(c)) continue;
						auto [x0, y0] = at(n);
						auto [x1, y1] = at(c);
						const std::string lname = "l" + std::to_string(depth);
						RE::GFxValue      ln, a[3]{ RE::GFxValue("line"), RE::GFxValue(lname.c_str()), RE::GFxValue(static_cast<double>(depth)) };
						tree.Invoke("attachMovie", &ln, a, 3);
						++depth;
						if (!ln.IsDisplayObject()) continue;
						ln.SetMember("_x", RE::GFxValue(x0));
						ln.SetMember("_y", RE::GFxValue(y0));
						ln.SetMember("_xscale", RE::GFxValue(std::hypot(x1 - x0, y1 - y0)));
						ln.SetMember("_rotation", RE::GFxValue(std::atan2(y1 - y0, x1 - x0) * 57.29577951308232));
					}
				for (int k = 0; k < static_cast<int>(shown.size()); ++k) {
					const std::string name = "n" + std::to_string(k);
					RE::GFxValue      nd, a[3]{ RE::GFxValue("node"), RE::GFxValue(name.c_str()), RE::GFxValue(1000.0 + k) };
					tree.Invoke("attachMovie", &nd, a, 3);
					if (!nd.IsDisplayObject()) continue;
					auto [x, y] = at(shown[k]);
					nd.SetMember("_x", RE::GFxValue(x));
					nd.SetMember("_y", RE::GFxValue(y));
					Hook(a_mv, nd);
					g_byClip[name] = static_cast<int>(g_defs.size());
					g_defs.push_back(Def{ shown[k]->perk, { "tree." + name } });
				}
			}
			void ShowSkills(RE::GFxMovieView* a_mv) {
				g_page = 0;
				g_hover = g_sel = -1;
				SetBool(a_mv, "_root.pageSkills._visible", true);
				SetBool(a_mv, "_root.pageTree._visible", false);
				Cards(a_mv);
				Head(a_mv);
			}
			void ShowTree(RE::GFxMovieView* a_mv, std::uint32_t a_av) {
				g_page = 1;
				g_tree = a_av;
				g_hover = g_sel = -1;
				SetBool(a_mv, "_root.pageSkills._visible", false);
				SetBool(a_mv, "_root.pageTree._visible", true);
				BuildTree(a_mv);
				const float base = PC()->AsActorValueOwner()->GetBaseActorValue(static_cast<RE::ActorValue>(a_av));
				std::string t = SkillName(a_av) + "  " + Num(base);
				for (auto& ch : t) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
				Set(a_mv, "_root.pageTree.tTree.htmlText", t);
				Paint(a_mv);
				Panel(a_mv, -1);
				Head(a_mv);
				logger::info("FlipPerkBook: {} ({} perks)", SkillName(a_av), g_defs.size());
			}
			void Learn(RE::GFxMovieView* a_mv, int k) {
				auto*      pc = PC();
				const auto i = Get(g_defs[k].first);
				if (!CanLearn(i)) return;
				pc->AddPerk(i.next);
				if (!pc->HasPerk(i.next)) { logger::warn("FlipPerkBook: {:08X} wasn't added", i.next->GetFormID()); return; }
				pc->GetGameStatsData().perkCount -= 1;
				RE::PlaySound("UISkillsPerkSelect2D");
				logger::info("FlipPerkBook: learned {} ({:08X})", Name(i.next), i.next->GetFormID());
				RefreshStars();
				Head(a_mv);
			}
			void CloseAll() {
				g_suppress = true;
				RE::UIMessageQueue::GetSingleton()->AddMessage("StatsMenu", RE::UI_MESSAGE_TYPE::kHide, nullptr);   // the book goes once it has closed
			}
			std::string Str(RE::GFxMovieView* a_mv, const char* a_path) {
				RE::GFxValue v;
				if (a_mv->GetVariable(&v, a_path) && v.IsString() && v.GetString()) return v.GetString();
				return {};
			}
			// Dec 10: the page showed zoomed in (only its top-left 1114 x 627 on screen = the upscaler's render size). The
			// menu no longer asks to be the topmost rendered one (that skipped the frame the upscaler works on); if the
			// movie still sees a smaller area than its 1920 x 1080 stage, the page is scaled down to fit it.
			void Fit(RE::GFxMovieView* a_mv) {
				const auto r = a_mv->GetVisibleFrameRect();
				double     x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
				if (w > 8000.0) { x /= 20.0; y /= 20.0; w /= 20.0; h /= 20.0; }   // twips
				logger::info("FlipPerkBook: visible area {}x{} at {},{}", w, h, x, y);
				if (w < 200.0 || h < 200.0) return;
				const double s = std::min(w / 1920.0, h / 1080.0);
				if (s > 0.98) return;
				RE::GFxValue root;
				if (!a_mv->GetVariable(&root, "_root") || !root.IsDisplayObject()) return;
				root.SetMember("_xscale", RE::GFxValue(s * 100.0));
				root.SetMember("_yscale", RE::GFxValue(s * 100.0));
				root.SetMember("_x", RE::GFxValue(x + (w - 1920.0 * s) / 2.0));
				root.SetMember("_y", RE::GFxValue(y + (h - 1080.0 * s) / 2.0));
				logger::info("FlipPerkBook: page scaled to {:.3f}", s);
			}
			void Tick(RE::GFxMovieView* a_mv, bool a_first) {
				if (a_first) {
					Fit(a_mv);
					RE::GFxValue img;
					if (a_mv->GetVariable(&img, "_root.paperImg") && img.IsDisplayObject()) {
						RE::GFxValue url("FLIP_Parchment.dds");   // Interface/FLIP_Parchment.dds
						img.Invoke("loadMovie", nullptr, &url, 1);
					}
					ShowSkills(a_mv);
					return;
				}
				if (g_back.exchange(false)) {
					ShowSkills(a_mv);
					return;
				}
				if (++g_ticks % 20 == 0) {   // a level-up's skills are applied a moment after its window closes
					Head(a_mv);
					if (g_page == 0) Cards(a_mv);
					else Paint(a_mv);
				}
				if (auto* ui = RE::UI::GetSingleton(); ui->IsMenuOpen(kLevelUp) || ui->IsMenuOpen("MessageBoxMenu")) {
					a_mv->SetVariable("_root.clk", "");   // that window is on top: it takes the clicks
					return;
				}
				const auto clk = Str(a_mv, "_root.clk");
				const auto hov = Str(a_mv, "_root.hov");
				if (!clk.empty()) {
					a_mv->SetVariable("_root.clk", "");
					logger::info("FlipPerkBook: click {}", clk);
					if (g_page == 0 && clk.rfind("sk", 0) == 0) {
						const int i = std::atoi(clk.c_str() + 2);
						if (i >= 0 && i < 18) ShowTree(a_mv, kOrder[i]);
						return;
					}
					if (clk == "bBack") {
						ShowSkills(a_mv);
						return;
					}
					if (auto it = g_byClip.find(clk); g_page == 1 && it != g_byClip.end()) {
						if (g_sel == it->second) Learn(a_mv, it->second);
						else g_sel = it->second;
						Paint(a_mv);
						Panel(a_mv, g_sel);
					}
				}
				if (hov == g_hoverName) return;
				g_hoverName = hov;
				if (g_page == 0) {
					Cards(a_mv);
					return;
				}
				Goto(a_mv, "_root.pageTree.bBack", hov == "bBack" ? 2 : 1);
				auto      it = g_byClip.find(hov);
				const int h = it == g_byClip.end() ? -1 : it->second;
				if (h == g_hover) return;
				g_hover = h;
				Paint(a_mv);
				Panel(a_mv, h >= 0 ? h : g_sel);
			}

			class Menu : public RE::IMenu
			{
			public:
				Menu() {
					menuFlags.set(RE::UI_MENU_FLAGS::kPausesGame);
					menuFlags.set(RE::UI_MENU_FLAGS::kUsesCursor);
					menuFlags.set(RE::UI_MENU_FLAGS::kDisablePauseMenu);
					menuFlags.set(RE::UI_MENU_FLAGS::kRequiresUpdate);
					depthPriority = 9;
					if (auto stats = RE::UI::GetSingleton()->GetMenu(RE::StatsMenu::MENU_NAME))
						depthPriority = stats->depthPriority;   // same depth as the skills menu and the level-up window (3): the game keeps
						                                         // re-sorting the stack by depth, so only same-depth menus keep the order we set
					inputContext = Context::kMenuMode;
					g_self = this;
					g_logged = false;
					g_moves = 0;
					g_want = false;
					g_hoverName.clear();
					ok = RE::BSScaleformManager::GetSingleton()->LoadMovie(this, uiMovie, kName, RE::GFxMovieView::ScaleModeType::kShowAll);
					g_open = ok && uiMovie;
					logger::info("FlipPerkBook: open ({})", g_open ? "page loaded" : "Interface/FLIP_PerkBook.swf missing - closing");
				}
				~Menu() override {
					g_open = false;
					if (g_self == this) g_self = nullptr;
				}
				static RE::IMenu* Create() { return new Menu(); }
				void              AdvanceMovie(float a_interval, std::uint32_t a_currentTime) override {
                    RE::IMenu::AdvanceMovie(a_interval, a_currentTime);
                    if (!g_open || !uiMovie) {
                        if (!closing) { closing = true; CloseAll(); }
                        return;
                    }
                    Tick(uiMovie.get(), first);
                    first = false;
				}

			private:
				bool ok = false, first = true, closing = false;
			};

			class Keys : public RE::BSTEventSink<RE::InputEvent*>
			{
			public:
				static Keys* Get() {
					static Keys k;
					return &k;
				}
				Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
					if (!a_ev || !g_open) return Ctl::kContinue;
					if (auto* ui = RE::UI::GetSingleton(); ui->IsMenuOpen(kLevelUp) || ui->IsMenuOpen("MessageBoxMenu")) return Ctl::kContinue;
					for (auto* ev = *a_ev; ev; ev = ev->next) {
						auto* b = ev->AsButtonEvent();
						if (!b || !b->IsDown()) continue;
						const auto dev = b->GetDevice();
						const auto code = b->GetIDCode();
						if ((dev == RE::INPUT_DEVICE::kKeyboard && (code == 1 || code == 15)) || (dev == RE::INPUT_DEVICE::kGamepad && code == 0x2000)) {
							if (g_page == 1) g_back = true;
							else CloseAll();
							break;
						}
					}
					return Ctl::kContinue;
				}
			};

			// the menu stack (drawn bottom to top): the book right above the skills menu, under a level-up window or a message box
			int Index(RE::UI* a_ui, RE::IMenu* a_m) {
				if (!a_m) return -1;
				for (std::uint32_t i = 0; i < a_ui->menuStack.size(); ++i)
					if (a_ui->menuStack[i].get() == a_m) return static_cast<int>(i);
				return -1;
			}
			void MoveTo(RE::UI* a_ui, int a_from, int a_to) {
				auto& st = a_ui->menuStack;
				for (; a_from < a_to; ++a_from) std::swap(st[static_cast<std::uint32_t>(a_from)], st[static_cast<std::uint32_t>(a_from + 1)]);
				for (; a_from > a_to; --a_from) std::swap(st[static_cast<std::uint32_t>(a_from)], st[static_cast<std::uint32_t>(a_from - 1)]);
			}
			void EnsureOrder() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui || !g_self || g_moves > 6) return;   // the order keeps being put back: stop (no blinking)
				int        iB = Index(ui, g_self);
				const auto stats = ui->GetMenu(RE::StatsMenu::MENU_NAME);
				const int  iS = Index(ui, stats.get());
				if (iB < 0) return;
				if (!g_logged) {
					g_logged = true;
					logger::info("FlipPerkBook: menu stack {} (skills menu #{} depth {}, book #{} depth {})", ui->menuStack.size(), iS,
						stats ? static_cast<int>(stats->depthPriority) : -1, iB, static_cast<int>(g_self->depthPriority));
				}
				if (iS >= 0 && iB < iS) {
					MoveTo(ui, iB, iS);
					iB = iS;
					++g_moves;
					logger::info("FlipPerkBook: moved above the skills menu");
				}
				for (const char* name : { kLevelUp, "MessageBoxMenu" }) {
					const auto m = ui->GetMenu(name);
					const int  iL = Index(ui, m.get());
					if (iL >= 0 && iB > iL) {
						MoveTo(ui, iB, iL);
						iB = iL;
						if (++g_moves > 6) logger::warn("FlipPerkBook: the menu order keeps being put back - stopped moving it");
						logger::info("FlipPerkBook: {} moved above the book (its depth {})", name, static_cast<int>(m->depthPriority));
					}
				}
			}
			void Show() {
				g_want = true;
				g_wantAt = Now();
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
			}
			void Hide() {
				if (g_closing) return;
				g_closing = true;
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
			}
			// the moment the skills menu opens, the book opens over it; it closes when the skills menu has closed
			class Opens : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
			{
			public:
				static Opens* Get() {
					static Opens o;
					return &o;
				}
				Ctl ProcessEvent(const RE::MenuOpenCloseEvent* a_ev, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
					if (!a_ev) return Ctl::kContinue;
					if (a_ev->menuName == "StatsMenu") {
						if (a_ev->opening) {
							g_suppress = false;
							if (!g_open && !g_want) Show();
						} else if (g_open) Hide();
					} else if (a_ev->opening && (a_ev->menuName == kName || a_ev->menuName == kLevelUp || a_ev->menuName == "MessageBoxMenu")) {
						if (auto* t = SKSE::GetTaskInterface()) t->AddUITask([] { EnsureOrder(); });
					}
					return Ctl::kContinue;
				}
			};
			// the same, checked on the UI thread every 150 ms (in case an event was missed)
			void Watch() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui) return;
				if (!g_open) g_closing = false;
				if (!ui->IsMenuOpen(RE::StatsMenu::MENU_NAME)) {
					g_suppress = false;
					g_want = false;
					if (g_open) Hide();
					return;
				}
				if (g_open) {
					EnsureOrder();
					return;
				}
				if (g_want && Now() - g_wantAt > 3.0) g_want = false;   // the show didn't come: try again
				if (g_want || g_suppress) return;
				Show();
			}
			struct StatsInput
			{
				static bool thunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_event) {
					if (g_open) return false;
					return func(a_this, a_event);
				}
				static inline REL::Relocation<decltype(thunk)> func;
			};
		}
	}

	void FlipPerkBookInit() {
		Book::LoadParts();
		RE::UI::GetSingleton()->Register(Book::kName, Book::Menu::Create);
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(150));
				if (auto* t = SKSE::GetTaskInterface()) t->AddUITask([] { Book::Watch(); });
			}
		}).detach();
		REL::Relocation<std::uintptr_t> vt1{ RE::VTABLE_StatsMenu[1] };
		Book::StatsInput::func = vt1.write_vfunc(0x1, Book::StatsInput::thunk);
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Book::Keys::Get()));
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Book::Opens::Get());
		logger::info("FlipPerkBook: ready ({} cluster hubs)", Book::g_parts.size());
	}
}

// FlipNative.cpp declares this inside FlipPerkTree::Init; MSVC puts a block-scope declaration in the global namespace
void FlipPerkBookInit() { FlipPerkTree::FlipPerkBookInit(); }
