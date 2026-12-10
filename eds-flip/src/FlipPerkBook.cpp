// FlipPerkBook (Dec 10, user): One-Handed as a perk book. Zooming into the One-Handed stars opens a parchment page
// (Interface/FLIP_PerkBook.swf) with the user's sword: each part of the sword is a perk (the ring is Weapon Mastery, the
// blade the trunk and Spellsword, the guard arms the Twin perks, the grip Duelist). Hover a part to read its full text
// (no length limit; a hub also lists its parts), click it to choose it, click again to learn it. Esc / Tab / B closes the
// book and leaves the star menu where it was; the book opens again the next time you zoom into One-Handed.
// The swf reports _root.hov / _root.clk (AS2 rollover / release); everything else is done here.
#include <atomic>
#include <chrono>
#include <thread>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace FlipPerkTree {
	void RefreshStars();

	namespace {
		namespace Book {
			using Ctl = RE::BSEventNotifyControl;
			constexpr const char*   kName = "FLIP_PerkBook";
			constexpr const char*   kPlugin = "FLIP - Perk Trees.esp";
			constexpr std::uint32_t kTreeAV = 6;  // One-Handed

			struct Def
			{
				RE::FormID               id;      // first rank, FLIP - Perk Trees.esp
				std::vector<std::string> pieces;  // sprite names in the swf
				std::vector<RE::FormID>  parts;   // cluster parts: their text is listed under the hub
			};
			const std::vector<Def>& Defs() {
				static const std::vector<Def> d{
					{ 0x96E, { "ringB", "ringR", "ringL", "ringT" }, {} },                          // Weapon Mastery
					{ 0x855, { "bladeR1" }, { 0xCB5, 0xCB6, 0xCB7, 0xCB8, 0xCB9, 0xCBA } },         // Weapon Focus
					{ 0xA8A, { "bladeR2" }, {} },                                                   // Thundering Blow
					{ 0x858, { "bladeR3" }, { 0xCBB, 0xCBC, 0xCBD, 0xCBE, 0xCBF, 0xCC0 } },         // Focus Mastery
					{ 0xA8B, { "tipR" }, {} },                                                      // Aftershock
					{ 0x85D, { "tipL" }, {} },                                                      // Relentless
					{ 0xA8C, { "bladeL1" }, {} },                                                   // Spellsword: Spellblade
					{ 0xA8D, { "bladeL2" }, {} },                                                   // Spellsword: Energy Roil
					{ 0xA8E, { "bladeL3" }, {} },                                                   // Spellsword: Rend Resistances
					{ 0x973, { "armL1", "armR1" }, {} },                                            // Twin Blades
					{ 0x975, { "armL2", "armR2" }, {} },                                            // Parrying Blades
					{ 0x976, { "armL3", "armR3" }, {} },                                            // Twin Fang
					{ 0x85B, { "strap1" }, { 0xCC1, 0xCC2, 0xCC3 } },                               // Duelist's Stance
					{ 0x972, { "strap2" }, {} },                                                    // Riposte
					{ 0x85A, { "pommel" }, {} }                                                     // Final Stand
				};
				return d;
			}
			int DefOf(const std::string& a_piece) {
				static std::unordered_map<std::string, int> m;
				if (m.empty())
					for (int k = 0; k < static_cast<int>(Defs().size()); ++k)
						for (auto& p : Defs()[k].pieces) m[p] = k;
				auto it = m.find(a_piece);
				return it == m.end() ? -1 : it->second;
			}

			std::atomic<bool> g_open{ false };  // the book's movie is up: the star menu below takes no input
			bool              g_want = false;   // a show is queued
			bool              g_suppress = false;  // closed while zoomed into One-Handed: wait until the stars leave it
			int               g_hover = -1, g_sel = -1;

			RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
			RE::BGSPerk*         Perk(RE::FormID a_id) {
                auto* dh = RE::TESDataHandler::GetSingleton();
                auto* f = dh ? dh->LookupForm(a_id, kPlugin) : nullptr;
                return f ? f->As<RE::BGSPerk>() : nullptr;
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
			RE::BGSSkillPerkTreeNode* Node(RE::BGSPerk* a_perk) {
				auto* l = RE::ActorValueList::GetSingleton();   // the list's own array (GetActorValueInfo is miswired on 1.6.1170)
				auto* avi = l ? l->actorValues[kTreeAV] : nullptr;
				if (!avi || !avi->perkTree || !a_perk) return nullptr;
				std::vector<RE::BGSSkillPerkTreeNode*>        todo{ avi->perkTree };
				std::unordered_set<RE::BGSSkillPerkTreeNode*> seen;
				while (!todo.empty()) {
					auto* n = todo.back();
					todo.pop_back();
					if (!n || !seen.insert(n).second) continue;
					if (n->perk == a_perk) return n;
					for (auto* c : n->children) todo.push_back(c);
				}
				return nullptr;
			}

			struct Info
			{
				RE::BGSPerk* first = nullptr;
				RE::BGSPerk* next = nullptr;   // the rank you'd learn now (none: all learned)
				RE::BGSPerk* needs = nullptr;  // a part before it that isn't learned yet
				int          ranks = 0, owned = 0;
				bool         parentOk = false, condOk = false;
				float        req = 0.f;
			};
			Info Get(const Def& a_d) {
				Info i;
				auto* pc = PC();
				i.first = Perk(a_d.id);
				for (auto* p = i.first; p && i.ranks < 8; p = p->nextPerk) {
					++i.ranks;
					if (pc->HasPerk(p)) ++i.owned;
					else if (!i.next) i.next = p;
				}
				if (auto* n = Node(i.first)) {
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
							reinterpret_cast<std::uintptr_t>(c->data.functionData.params[0]) == kTreeAV)
							i.req = c->data.comparisonValue.f;
				}
				return i;
			}
			bool CanLearn(const Info& i) { return i.next && i.parentOk && i.condOk && PC()->GetGameStatsData().perkCount > 0; }
			int  Frame(const Info& i) { return i.owned > 0 ? 3 : (i.next && i.parentOk && i.condOk ? 2 : 1); }

			void Head(RE::GFxMovieView* a_mv) {
				auto*             pc = PC();
				const int         lvl = static_cast<int>(pc->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kOneHanded));
				const std::string s = "ONE-HANDED  " + std::to_string(lvl) + "          Perk points: " + std::to_string(static_cast<int>(pc->GetGameStatsData().perkCount));
				a_mv->SetVariable("_root.tHead.htmlText", s.c_str());
			}
			void Panel(RE::GFxMovieView* a_mv, int k) {
				std::string title, state, desc;
				if (k < 0) {
					title = "One-Handed";
					desc = "Every part of the sword is a perk. The ring is where it starts; the blade, the guard arms and the grip grow from it.<br><br>Hover a part to read it. Click it to choose it, then click it again to learn it.";
				} else {
					const auto& d = Defs()[k];
					const auto  i = Get(d);
					auto*       shown = i.next ? i.next : i.first;
					title = Name(shown);
					if (i.ranks > 1) title += "   (" + std::to_string(i.owned) + " / " + std::to_string(i.ranks) + ")";
					if (!i.next) state = "Learned";
					else {
						if (i.req > 0.f) state = "Requires One-Handed " + std::to_string(static_cast<int>(i.req)) + "     ";
						if (!i.parentOk) state += "Learn " + (i.needs ? Name(i.needs) : std::string("the part before it")) + " first";
						else if (!i.condOk) state += "Not yet";
						else if (PC()->GetGameStatsData().perkCount <= 0) state += "No perk points";
						else state += g_sel == k ? "Click again to learn it" : "Click it to choose it";
					}
					desc = Desc(shown);
					for (auto id : d.parts)
						if (auto* p = Perk(id)) desc += "<br><br><b>" + Name(p) + "</b><br>" + Desc(p);
				}
				a_mv->SetVariable("_root.tTitle.htmlText", title.c_str());
				a_mv->SetVariable("_root.tState.htmlText", state.c_str());
				a_mv->SetVariable("_root.tDesc.htmlText", desc.c_str());
			}
			void Paint(RE::GFxMovieView* a_mv) {
				const auto& D = Defs();
				for (int k = 0; k < static_cast<int>(D.size()); ++k) {
					const double f = Frame(Get(D[k])) + ((k == g_hover || k == g_sel) ? 3 : 0);
					for (auto& piece : D[k].pieces) {
						RE::GFxValue mc;
						if (!a_mv->GetVariable(&mc, ("_root." + piece).c_str()) || !mc.IsDisplayObject()) continue;
						RE::GFxValue arg(f);
						mc.Invoke("gotoAndStop", nullptr, &arg, 1);
					}
				}
			}
			void Learn(int k) {
				auto* pc = PC();
				const auto i = Get(Defs()[k]);
				if (!CanLearn(i)) return;
				pc->AddPerk(i.next);
				if (!pc->HasPerk(i.next)) { logger::warn("FlipPerkBook: {:08X} wasn't added", i.next->GetFormID()); return; }
				pc->GetGameStatsData().perkCount -= 1;
				RE::PlaySound("UISkillsPerkSelect2D");
				logger::info("FlipPerkBook: learned {} ({:08X})", Name(i.next), i.next->GetFormID());
				RefreshStars();
			}
			void Close() {
				g_suppress = true;
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kHide, nullptr);
			}
			std::string Str(RE::GFxMovieView* a_mv, const char* a_path) {
				RE::GFxValue v;
				if (a_mv->GetVariable(&v, a_path) && v.IsString() && v.GetString()) return v.GetString();
				return {};
			}
			void Tick(RE::GFxMovieView* a_mv, bool a_first) {
				bool        dirty = a_first;
				const auto  clk = Str(a_mv, "_root.clk");
				const int   h = DefOf(Str(a_mv, "_root.hov"));
				if (!clk.empty()) {
					a_mv->SetVariable("_root.clk", "");
					const int k = DefOf(clk);
					if (k >= 0) {
						if (g_sel == k) Learn(k);
						else g_sel = k;
						dirty = true;
					}
				}
				if (h != g_hover) { g_hover = h; dirty = true; }
				if (!dirty) return;
				Paint(a_mv);
				Panel(a_mv, h >= 0 ? h : g_sel);
				Head(a_mv);
			}

			class Menu : public RE::IMenu
			{
			public:
				Menu() {
					menuFlags.set(RE::UI_MENU_FLAGS::kPausesGame);
					menuFlags.set(RE::UI_MENU_FLAGS::kUsesCursor);
					menuFlags.set(RE::UI_MENU_FLAGS::kDisablePauseMenu);
					menuFlags.set(RE::UI_MENU_FLAGS::kRequiresUpdate);
					menuFlags.set(RE::UI_MENU_FLAGS::kTopmostRenderedMenu);
					depthPriority = 9;
					inputContext = Context::kMenuMode;
					g_want = false;
					g_hover = g_sel = -1;
					ok = RE::BSScaleformManager::GetSingleton()->LoadMovie(this, uiMovie, kName, RE::GFxMovieView::ScaleModeType::kShowAll);
					g_open = ok && uiMovie;
					logger::info("FlipPerkBook: open ({})", g_open ? "page loaded" : "Interface/FLIP_PerkBook.swf missing - closing");
				}
				~Menu() override { g_open = false; }
				static RE::IMenu* Create() { return new Menu(); }
				void              AdvanceMovie(float a_interval, std::uint32_t a_currentTime) override {
                    RE::IMenu::AdvanceMovie(a_interval, a_currentTime);
                    if (!g_open || !uiMovie) {
                        if (!closing) { closing = true; Close(); }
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
					for (auto* ev = *a_ev; ev; ev = ev->next) {
						auto* b = ev->AsButtonEvent();
						if (!b || !b->IsDown()) continue;
						const auto dev = b->GetDevice();
						const auto code = b->GetIDCode();
						if ((dev == RE::INPUT_DEVICE::kKeyboard && (code == 1 || code == 15)) || (dev == RE::INPUT_DEVICE::kGamepad && code == 0x2000)) {
							Close();
							break;
						}
					}
					return Ctl::kContinue;
				}
			};

			// the star menu: open the book when it zooms into One-Handed (checked on the UI thread every 150 ms; the star
			// menu has no per-frame AdvanceMovie of its own to hook); no star input while the book is up
			double g_wantAt = 0.0;
			double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
			void Watch() {
				auto* ui = RE::UI::GetSingleton();
				if (!ui) return;
				auto m = ui->GetMenu<RE::StatsMenu>();
				if (!m) { g_suppress = false; g_want = false; return; }
				auto&                   rd = m->GetRuntimeData();
				static int              lastZoom = -1;
				static std::uint32_t    lastTree = 0xFFFFFFFF;
				if (static_cast<int>(rd.zoomed) != lastZoom || rd.selectedTree != lastTree) {
					lastZoom = rd.zoomed;
					lastTree = rd.selectedTree;
					logger::info("FlipPerkBook: stars zoomed {} tree {}", lastZoom, lastTree);
				}
				if (!rd.zoomed || rd.selectedTree != kTreeAV) { g_suppress = false; return; }
				if (g_want && !g_open && Now() - g_wantAt > 3.0) g_want = false;   // the show didn't come: try again
				if (g_open || g_want || g_suppress) return;
				g_want = true;
				g_wantAt = Now();
				RE::UIMessageQueue::GetSingleton()->AddMessage(kName, RE::UI_MESSAGE_TYPE::kShow, nullptr);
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
		logger::info("FlipPerkBook: ready (One-Handed)");
	}
}

// FlipNative.cpp declares this inside FlipPerkTree::Init; MSVC puts a block-scope declaration in the global namespace
void FlipPerkBookInit() { FlipPerkTree::FlipPerkBookInit(); }
