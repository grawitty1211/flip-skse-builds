#include "FlipBrew.h"
#include "SimpleIni.h"
#include <array>
#include <string>

// Same rules as SB_PlayerAlias v12, but checked and booked inside the game's own craft call, so nothing can lag behind:
// - Every potion / poison is brewed into a spirit: Spirit x1 / Potent spirit x2 / Rare spirit x3 (gold value up to 40 /
//   80 / more). Spirits: drinks with an Alcohol* keyword, and Skooma (not the pipe).
// - A brew uses 1 spirit (the cheapest of the kind in use) and 1 Empty Potion Bottle (Alchemy Requires Bottles), and the
//   spirit multiplies what the brew made (Catalysis included); each extra copy takes its own bottle.
// - No bottle / no spirit: the craft is refused (corner note + sound) before the game makes anything. Out of either at the
//   start or after a brew: the menu's own exit runs (you get up), never under an open message box (crash Nov 28).
// - Dec 4: an Alchemist's vial (any item with the keyword FLIP_SB_Vial; the Alchemy perk Alchemist's Vial makes them
//   drop from slain people) is a fourth kind: x5.
// - T = next kind you carry. The menu's button shows "<kind> (<brews left>)" (craftingmenu.swf v9: _root.ALC_*), and its
//   SB_Brew event (sent after each brew) just gets the button back.
// AlchemyMenu::ProcessUserEvent (AE 51377) calls CraftItem (51354) for "XButton"; the mouse Craft button queues the same
// user event, so that one call site sees every craft.
namespace FlipBrew {
	namespace {
		constexpr std::uint32_t kKeyT = 20;
		constexpr int kKinds = 4;
		const char* kLabels[kKinds] = { "Spirit x1", "Potent spirit x2", "Rare spirit x3", "Alchemist's vial x5" };
		constexpr int kMult[kKinds] = { 1, 2, 3, 5 };

		bool g_on = false;
		RE::TESBoundObject* g_bottle = nullptr;  // Alchemy Requires Bottles Redux.esp 0x800 (none: unlimited)
		std::uintptr_t g_alchemyVtbl = 0;
		bool g_session = false, g_gone = false;
		int g_pick = -1;

		struct Stock {
			int bottles = 9999, total = 0;
			std::array<int, kKinds> cnt{};
			std::array<RE::TESBoundObject*, kKinds> cheapest{};
		};

		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }

		bool IsVial(RE::TESBoundObject* a_obj) {
			auto* kf = a_obj ? a_obj->As<RE::BGSKeywordForm>() : nullptr;
			return kf && kf->HasKeywordString("FLIP_SB_Vial");
		}

		int Kind(RE::TESBoundObject* a_obj) {
			if (IsVial(a_obj)) return 3;
			const auto v = a_obj->GetGoldValue();
			return v <= 40 ? 0 : v <= 80 ? 1 : 2;
		}

		bool IsSpirit(RE::TESBoundObject* a_obj) {
			if (IsVial(a_obj)) return a_obj != g_bottle;
			auto* alch = a_obj ? a_obj->As<RE::AlchemyItem>() : nullptr;
			if (!alch || a_obj == g_bottle) return false;
			for (auto* k : { "AlcoholMead", "AlcoholWine", "AlcoholGrain", "AlcoholSpirit", "AlcoholRectifiedSpirit" })
				if (alch->HasKeywordString(k)) return true;
			const std::string_view n = alch->GetName();
			return n.find("Skooma") != std::string_view::npos && n.find("Pipe") == std::string_view::npos;
		}

		Stock Count() {
			Stock s;
			auto* pc = PC();
			if (!pc) return s;
			if (g_bottle) s.bottles = 0;
			for (auto& [obj, n] : pc->GetInventoryCounts()) {
				if (n <= 0) continue;
				if (obj == g_bottle) { s.bottles = n; continue; }
				if (!IsSpirit(obj)) continue;
				const int k = Kind(obj);
				s.cnt[k] += n;
				s.total += n;
				if (!s.cheapest[k] || obj->GetGoldValue() < s.cheapest[k]->GetGoldValue()) s.cheapest[k] = obj;
			}
			return s;
		}

		int NextKind(const Stock& a_s, int a_start) {
			for (int i = 0; i < kKinds; ++i)
				if (const int k = (a_start + i) % kKinds; a_s.cnt[k] > 0) return k;
			return -1;
		}

		RE::GPtr<RE::IMenu> Menu() { return RE::UI::GetSingleton()->GetMenu(RE::CraftingMenu::MENU_NAME); }

		RE::CraftingSubMenus::CraftingSubMenu* Alchemy() {
			auto menu = Menu();
			auto* sub = menu ? static_cast<RE::CraftingMenu*>(menu.get())->GetCraftingSubMenu() : nullptr;
			return sub && *reinterpret_cast<std::uintptr_t*>(sub) == g_alchemyVtbl ? sub : nullptr;
		}

		void Say(const char* a_msg) {
			RE::BSAudioManager::GetSingleton()->Play(0x3AD50);  // UIInventoryOpen, as before
			RE::DebugNotification(a_msg);
		}

		void Show(const Stock& a_s) {
			auto menu = Menu();
			if (!g_session || g_gone || !menu || !menu->uiMovie || g_pick < 0) return;
			const int n = (std::min)(a_s.cnt[g_pick], a_s.bottles);
			menu->uiMovie->SetVariable("_root.ALC_Base", RE::GFxValue(kLabels[g_pick]));
			menu->uiMovie->SetVariable("_root.ALC_Left", RE::GFxValue(static_cast<double>(n)));
			menu->uiMovie->SetVariable("_root.ALC_Ready", RE::GFxValue(true));
			menu->uiMovie->Invoke("_root.Menu.UpdateButtonText", nullptr, nullptr, 0);
		}

		// the menu's own exit (like Tab: you get up), on a later frame and never under an open message box
		void Leave(int a_frames) {
			SKSE::GetTaskInterface()->AddTask([a_frames] {
				auto* ui = RE::UI::GetSingleton();
				auto menu = Menu();
				if (!menu) return;
				if (ui->IsMenuOpen(RE::MessageBoxMenu::MENU_NAME) && a_frames < 600) { Leave(a_frames + 1); return; }
				if (a_frames < 1000 && menu->uiMovie) {
					menu->uiMovie->Invoke("_root.Menu.onExitButtonPress", nullptr, nullptr, 0);
					Leave(1000);  // check once more on the next frames
				} else if (a_frames >= 1000 && a_frames < 1015) {
					Leave(a_frames + 1);
				} else if (a_frames >= 1015) {
					RE::UIMessageQueue::GetSingleton()->AddMessage(RE::BSFixedString(RE::CraftingMenu::MENU_NAME), RE::UI_MESSAGE_TYPE::kHide, nullptr);
				}
			});
		}

		void SendAway(const char* a_note) {
			if (g_gone) return;
			g_gone = true;
			if (auto menu = Menu(); menu && menu->uiMovie) menu->uiMovie->SetVariable("_root.ALC_Ready", RE::GFxValue(false));
			Say(a_note);
			Leave(0);
		}

		// after a count: out of bottles / spirits -> leave; this kind used up -> the next one
		bool Settle(const Stock& a_s, bool a_start) {
			if (a_s.bottles < 1) { SendAway(a_start ? "No empty bottle" : "Out of bottles"); return false; }
			if (a_s.total < 1) { SendAway(a_start ? "No spirit" : "Out of spirits"); return false; }
			if (g_pick < 0 || a_s.cnt[g_pick] < 1) g_pick = NextKind(a_s, 0);
			return true;
		}

		void Start(int a_tries) {
			if (!Menu()) return;
			if (!Alchemy()) {  // the sub menu may come a frame late; smithing / enchanting never match
				if (a_tries < 10) SKSE::GetTaskInterface()->AddTask([a_tries] { Start(a_tries + 1); });
				return;
			}
			g_session = true; g_gone = false; g_pick = -1;
			const auto s = Count();
			if (Settle(s, true)) Show(s);
		}

		RE::TESObjectREFR::InventoryCountMap Potions() {
			return PC()->GetInventoryCounts([](RE::TESBoundObject& a_obj) { return a_obj.Is(RE::FormType::AlchemyItem); });
		}

		// ------------------------------------------------------------------ the craft
		using CraftItem_t = void (*)(void*);
		REL::Relocation<CraftItem_t> _CraftItem;

		void CraftItem(void* a_menu) {
			auto* pc = PC();
			const bool ready = *reinterpret_cast<void**>(static_cast<std::byte*>(a_menu) + 0x170) != nullptr;  // resultPotionEntry
			if (!g_on || !pc || !ready || *reinterpret_cast<std::uintptr_t*>(a_menu) != g_alchemyVtbl) return _CraftItem(a_menu);
			if (!g_session) { g_session = true; g_gone = false; g_pick = -1; }
			if (g_gone) return;  // leaving: no more brews
			auto s = Count();
			if (!Settle(s, false)) return;  // refused before anything is made
			const int kind = g_pick;
			auto* spirit = s.cheapest[kind];

			const auto before = Potions();
			_CraftItem(a_menu);
			RE::TESBoundObject* potion = nullptr;
			int made = 0;
			for (auto& [obj, n] : Potions()) {
				auto it = before.find(obj);
				const int d = n - (it == before.end() ? 0 : it->second);
				if (d > made) { made = d; potion = obj; }
			}
			if (!potion || made <= 0) return;  // nothing was brewed (no new potion)

			pc->RemoveItem(spirit, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			const int extra = (std::min)((kMult[kind] - 1) * made, s.bottles - 1);
			if (g_bottle) pc->RemoveItem(g_bottle, 1 + extra, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			if (extra > 0) pc->AddObjectToContainer(potion, nullptr, extra, nullptr);
			logger::info("[SB] brew {} x{} ({} -> {} extra, spirit {:X})", made, kMult[kind], potion->GetName(), extra, spirit->GetFormID());

			s = Count();
			if (Settle(s, false)) Show(s);
		}

		// ------------------------------------------------------------------ events
		class Sinks :
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::InputEvent*>,
			public RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
		public:
			static Sinks* Get() { static Sinks x; return &x; }
			using Ctl = RE::BSEventNotifyControl;

			Ctl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (!e || e->menuName != RE::CraftingMenu::MENU_NAME) return Ctl::kContinue;
				if (e->opening) SKSE::GetTaskInterface()->AddTask([] { Start(0); });
				else { g_session = false; g_gone = false; g_pick = -1; }
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				if (!a_ev || !g_session || g_gone) return Ctl::kContinue;
				for (auto* ev = *a_ev; ev; ev = ev->next) {
					auto* b = ev->AsButtonEvent();
					if (!b || !b->IsDown() || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard || b->GetIDCode() != kKeyT) continue;
					SKSE::GetTaskInterface()->AddTask([] {  // T: next kind you carry
						if (!g_session || g_gone || g_pick < 0 || !Alchemy()) return;
						const auto s = Count();
						if (const int k = NextKind(s, g_pick + 1); k >= 0) { g_pick = k; Show(s); }
					});
				}
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
				if (e && e->eventName == "SB_Brew")  // the menu locked itself after a brew: give the button back
					SKSE::GetTaskInterface()->AddTask([] {
						if (!g_session || g_gone || !Alchemy()) return;
						const auto s = Count();
						if (Settle(s, false)) Show(s);
					});
				return Ctl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/SpiritBrewing.ini") >= 0)
			g_on = ini.GetBoolValue("SpiritBrewing", "Enabled", false);
		logger::info("Spirit Brewing (native): {}", g_on ? "on" : "off (the Papyrus version runs)");
		if (g_on && !REL::Module::IsAE()) { logger::warn("Spirit Brewing: AE only, off"); g_on = false; }
		if (!g_on) return;
		REL::Relocation<std::uintptr_t> site{ REL::ID(51377), 0x3B };  // AlchemyMenu::ProcessUserEvent: call CraftItem
		if (*reinterpret_cast<std::uint8_t*>(site.address()) != 0xE8) { logger::warn("Spirit Brewing: craft call not found, off"); g_on = false; return; }
		REL::Relocation<std::uintptr_t> vt{ RE::VTABLE_CraftingSubMenus__AlchemyMenu[0] };
		g_alchemyVtbl = vt.address();
		if (auto* dh = RE::TESDataHandler::GetSingleton())
			g_bottle = dh->LookupForm<RE::TESBoundObject>(0x800, "Alchemy Requires Bottles Redux.esp");
		_CraftItem = SKSE::GetTrampoline().write_call<5>(site.address(), CraftItem);
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sinks::Get());
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Sinks::Get()));
		SKSE::GetModCallbackEventSource()->AddEventSink(static_cast<RE::BSTEventSink<SKSE::ModCallbackEvent>*>(Sinks::Get()));
		logger::info("Spirit Brewing: craft hook installed (bottle {})", g_bottle ? "Alchemy Requires Bottles" : "none");
	}
}
