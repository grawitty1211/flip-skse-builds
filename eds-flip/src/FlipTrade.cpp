// FLIP Dec 11 (user): turn-in odd jobs, one list per kind of vendor. Every vendor of a kind shows the SAME 5 wanted items
// this week (one of them pays BonusMult); selling an item to any of them takes it off that kind's list for everyone until
// the list rolls again 7 days after it was made. Each sale takes at most Max of it (what you carry, minus what you bought).
//   0 fish -> food vendors        1 hunting trophies -> general goods stores (with that hold's hunting permit)
//   2 smithing goods -> smiths     3 drink -> innkeepers         4 arrows and firewood -> fletchers
//   5 horse feed -> stable masters 6 cloth and furs -> tailors   7 ingredients -> apothecaries
// FLIP - Odd Jobs.esp, kind c at base B = 0xC00 + 0x40 c: GLOB B Vendor (1 = the NPC you look at / talk to is one),
// B+1 Ok (trophies: you hold the hold's permit), B+2..6 Slot0-4 (0 none on you, 1 you carry it, 2 gone / empty: hidden),
// B+7 Seed, B+8 Day, B+9 Sold (bits) - the week's state lives in these globals, so it is in the save. DIAL B+13..17 are
// the five lines (named here); their INFOs' fragments send the mod event "FLIP_TR_Sell" (number = 10 c + slot).
// Native.ini [Trade<c>]: Enabled, Factions / Named (0xID~Plugin, comma list), Food, Merchant, Permit, BonusMult,
// SellKinds, What (corner note word), Prices (another section to read items from, e.g. Fish), items "0xID~Plugin = price,max".
#include "SimpleIni.h"
#include <algorithm>
#include <cstdlib>
#include <chrono>
#include <array>
#include <format>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace FlipTrade {
	namespace {
		constexpr const char* kPlugin = "FLIP - Odd Jobs.esp";
		constexpr int kSlots = 5;
		struct Item { RE::FormID id = 0; float price = 0.f; int max = 10; };
		struct Cat {
			int idx = 0;
			std::string what;
			std::vector<Item> pool;
			std::vector<RE::FormID> factions, named;
			bool food = false, merchant = false, permit = false, store = false;
			float bonus = 2.f;
			int kinds = 5;
			RE::TESGlobal *vendor = nullptr, *ok = nullptr, *seed = nullptr, *day = nullptr, *sold = nullptr;
			std::array<RE::TESGlobal*, kSlots> slots{};
			std::array<RE::TESTopic*, kSlots> topics{};
			std::unordered_map<RE::FormID, std::int32_t> bought;   // ponytail: in memory only (a reload forgets what you bought)
		};
		std::vector<Cat> g_cats;
		RE::BGSKeyword* g_foodKw = nullptr;
		RE::TESBoundObject* g_gold = nullptr;
		std::vector<RE::TESFaction*> g_notGeneral;   // a "general goods" merchant is none of these
		RE::ActorHandle g_last;
		// Dec 13 (user: "every npc should get only one option"): an NPC takes the FIRST kind in this order that fits them
		// (Native.ini [Trade] Priority); default trophies (named general stores), ingredients, smithing, arrows, cloth, feed,
		// fish (innkeepers), drink (food stalls)
		std::vector<int> g_order;
		RE::BGSKeyword* g_storeKw = nullptr;  // LocTypeStore: a shop with its own name (Belethor's General Goods, Riverwood Trader...)

		// Dec 9c (FlipTrophy): a vendor in this hold takes trophies only with this hold's permit (Simple Hunting Overhaul)
		constexpr RE::FormID kHolds[] = { 0x16772, 0x16770, 0x1676A, 0x1676C, 0x16769, 0x1676F, 0x1676E, 0x1676D, 0x1676B };
		constexpr RE::FormID kPermits[] = { 0x870, 0x875, 0x873, 0x879, 0x878, 0x874, 0x876, 0x877, 0x87A };

		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		RE::TESForm* Parse(std::string s) {
			auto trim = [](std::string& x) { x.erase(0, x.find_first_not_of(" \t")); x.erase(x.find_last_not_of(" \t\r") + 1); };
			trim(s);
			const auto t = s.find('~');
			if (t == std::string::npos) return nullptr;
			const auto local = static_cast<RE::FormID>(std::strtoul(s.substr(0, t).c_str(), nullptr, 16));
			return RE::TESDataHandler::GetSingleton()->LookupForm(local, s.substr(t + 1));
		}
		template <class T> T* Mine(RE::FormID a_local) {
			auto* f = RE::TESDataHandler::GetSingleton()->LookupForm(a_local, kPlugin);
			return f ? f->As<T>() : nullptr;
		}
		std::int32_t Carried(RE::FormID a_id) {
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(a_id);
			auto* pc = PC();
			if (!obj || !pc) return 0;
			std::int32_t n = 0;
			for (auto& [o, cnt] : pc->GetInventoryCounts([&](RE::TESBoundObject& x) { return &x == obj; })) n += cnt;
			return n;
		}
		std::int32_t Sellable(Cat& c, RE::FormID a_id) {
			const auto it = c.bought.find(a_id);
			return (std::max)(0, Carried(a_id) - (it == c.bought.end() ? 0 : it->second));
		}
		std::string Name(RE::FormID a_id) {
			auto* f = RE::TESForm::LookupByID(a_id);
			std::string n = f && f->GetName() ? f->GetName() : "";
			if (auto b = n.find(" ["); b != std::string::npos) n.resize(b);   // Cooking Recipes' "[Weak]" tags
			return n;
		}

		bool FoodVendor(RE::Actor* a) {
			auto* f = a->GetVendorFaction();
			auto* l = f ? f->vendorData.vendorSellBuyList : nullptr;
			if (!f || !g_foodKw) return false;
			const bool listed = l && l->HasForm(g_foodKw);
			return f->vendorData.vendorValues.notBuySell ? !listed : listed;
		}
		bool IsVendor(const Cat& c, RE::Actor* a) {
			if (!a || a->IsPlayerRef() || a->IsDead() || a->IsChild()) return false;
			if (c.store) {  // only inside a named shop (stall sellers and townsfolk merchants stand in the town itself)
				auto* loc = a->GetCurrentLocation();
				if (!loc || !g_storeKw || !loc->HasKeyword(g_storeKw)) return false;
			}
			if (c.food && FoodVendor(a)) return true;
			if (auto* b = a->GetActorBase(); b && std::find(c.named.begin(), c.named.end(), b->GetFormID()) != c.named.end()) return true;
			for (auto id : c.factions)
				if (auto* f = RE::TESForm::LookupByID<RE::TESFaction>(id); f && a->IsInFaction(f)) {
					if (!c.merchant) return true;
					return std::none_of(g_notGeneral.begin(), g_notGeneral.end(), [&](RE::TESFaction* x) { return x && a->IsInFaction(x); });
				}
			return false;
		}
		bool PermitOK(RE::Actor* a) {
			auto has = [](RE::FormID local) {
				auto* f = RE::TESDataHandler::GetSingleton()->LookupForm(local, "Simple Hunting Overhaul.esp");
				return f && Carried(f->GetFormID()) > 0;
			};
			for (auto* loc = a ? a->GetCurrentLocation() : nullptr; loc; loc = loc->parentLoc)
				for (std::size_t h = 0; h < std::size(kHolds); ++h)
					if (loc->GetFormID() == kHolds[h]) return has(kPermits[h]);
			return std::any_of(std::begin(kPermits), std::end(kPermits), has);
		}

		// this kind's list this week: rolled once, the same for every vendor of the kind; [0] is the hot one
		std::vector<int> Week(Cat& c) {
			const float now = RE::Calendar::GetSingleton()->GetDaysPassed();
			if (c.seed->value < 1.f || now - c.day->value >= 7.f || now < c.day->value) {
				static std::mt19937 rng{ std::random_device{}() };
				c.seed->value = static_cast<float>(rng() % 16000000u + 1u);
				c.day->value = now;
				c.sold->value = 0.f;
				logger::info("FlipTrade: kind {} rolled a new week (day {:.1f})", c.idx, now);
			}
			std::vector<int> idx(c.pool.size());
			for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = static_cast<int>(i);
			std::mt19937 r(static_cast<std::uint32_t>(c.seed->value));
			std::shuffle(idx.begin(), idx.end(), r);
			if (static_cast<int>(idx.size()) > c.kinds) idx.resize(c.kinds);
			return idx;
		}
		bool Sold(const Cat& c, int i) { return (static_cast<int>(c.sold->value) >> i) & 1; }

		int KindOf(RE::Actor* a) {
			for (int k : g_order)
				for (const auto& c : g_cats)
					if (c.idx == k && IsVendor(c, a)) return k;
			return -1;
		}

		void Refresh(Cat& c, RE::Actor* a, int a_kind) {
			const bool v = a_kind == c.idx;
			if (c.vendor) c.vendor->value = v ? 1.f : 0.f;
			if (!v) return;
			if (c.ok) c.ok->value = !c.permit || PermitOK(a) ? 1.f : 0.f;
			const auto w = Week(c);
			for (int i = 0; i < kSlots; ++i) {
				const bool there = i < static_cast<int>(w.size()) && !Sold(c, i);
				if (c.topics[i]) {
					const std::string t = there ? Name(c.pool[w[i]].id) + (i == 0 ? std::format(" [Hot x{}]", static_cast<int>(c.bonus)) : "") : "-";
					c.topics[i]->fullName = t.c_str();
				}
				if (c.slots[i]) c.slots[i]->value = !there ? 2.f : (Sellable(c, c.pool[w[i]].id) > 0 ? 1.f : 0.f);
			}
		}
		void RefreshAll(RE::Actor* a) {
			if (a) g_last = a->GetHandle();
			const int kind = KindOf(a);
			for (auto& c : g_cats) Refresh(c, a, kind);
		}
		RE::Actor* Speaker() {
			auto* mtm = RE::MenuTopicManager::GetSingleton();
			auto ref = mtm ? mtm->speaker.get() : RE::NiPointer<RE::TESObjectREFR>();
			return ref ? ref->As<RE::Actor>() : nullptr;
		}

		// Dec 13 (user: no money sound when turning anything in): the coin jingle (Gold001's own pick-up sound) whenever gold
		// arrives from nowhere - our trades, odd jobs, quest rewards - not in barter / containers, not twice within 0.3 s
		void GoldSound() {
			static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(1);
			const auto now = std::chrono::steady_clock::now();
			if (now - last < std::chrono::milliseconds(300)) return;
			last = now;
			auto* misc = g_gold ? g_gold->As<RE::TESObjectMISC>() : nullptr;
			auto* pc = PC();
			if (!misc || !misc->pickupSound || !pc) return;
			RE::BSSoundHandle h;
			if (!RE::BSAudioManager::GetSingleton()->BuildSoundDataFromDescriptor(h, misc->pickupSound)) return;
			if (auto* n = pc->Get3D()) h.SetObjectToFollow(n);
			h.Play();
		}

		// Dec 13 (user: Danica's healing list is empty): FLIP - Odd Jobs' player alias is empty after a load (the same
		// thing happens to every FLIP alias here), so its hourly tick never ran. The dll now runs it: Tick once a game hour
		// (and right after a load) when you look at someone / open a dialogue, and the potion check before you talk.
		void OddJobs(const char* a_fn) {
			auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			if (!vm) return;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			vm->DispatchStaticCall("FLIP_OddJobs", a_fn, RE::MakeFunctionArguments(), cb);  // the vm owns the arguments
		}
		void OddJobsTick() {
			static float s_last = -1.0f;
			const float now = RE::Calendar::GetSingleton()->GetHoursPassed();
			if (s_last >= 0.0f && now - s_last < 1.0f && now >= s_last) return;
			s_last = now;
			// a hold's list that says N people but names nobody (its people were lost) gets a fresh list now (Papyrus
			// FLIP_OddJobs.Refresh); otherwise the normal weekly check
			auto* qs = Mine<RE::BGSListForm>(0x810);
			bool fixed = false;
			for (std::uint32_t h = 0; qs && h < qs->forms.size(); ++h) {
				auto* q = qs->forms[h] ? qs->forms[h]->As<RE::TESQuest>() : nullptr;
				auto* cnt = Mine<RE::TESGlobal>(0x840 + h);
				if (!q || !cnt || cnt->value < 1.0f || !q->IsRunning()) continue;
				const auto it = q->refAliasMap.find(2);  // R0
				if (it == q->refAliasMap.end() || !it->second.get()) {
					auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
					RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
					if (vm) vm->DispatchStaticCall("FLIP_OddJobs", "Refresh", RE::MakeFunctionArguments(std::move(q), static_cast<std::int32_t>(h)), cb);
					fixed = true;
					logger::info("FlipTrade: odd jobs - {} said {} hurt but named nobody, new list", q->GetName(), cnt->value);
				}
			}
			if (!fixed) OddJobs("Tick");
		}

		void Sell(int a_cat, int a_slot) {
			auto* npc = Speaker();
			auto* pc = PC();
			if (!npc || !pc || a_cat < 0 || a_cat >= static_cast<int>(g_cats.size()) || a_slot < 0 || a_slot >= kSlots) return;
			auto& c = g_cats[a_cat];
			if (KindOf(npc) != c.idx || (c.permit && !PermitOK(npc))) return;
			const auto w = Week(c);
			if (a_slot >= static_cast<int>(w.size()) || Sold(c, a_slot)) return;
			const auto& it = c.pool[w[a_slot]];
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(it.id);
			const auto n = (std::min)(Sellable(c, it.id), it.max);
			if (!obj) return;
			if (n <= 0) {
				RE::DebugNotification(std::format("You have no {} to sell.", Name(it.id)).c_str());
				return;
			}
			pc->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			const auto gold = static_cast<std::int32_t>(std::lround(it.price * n * (a_slot == 0 ? c.bonus : 1.f)));
			if (gold > 0 && g_gold) {
				pc->AddObjectToContainer(g_gold, nullptr, gold, nullptr);
				GoldSound();
			}
			c.sold->value = static_cast<float>(static_cast<int>(c.sold->value) | (1 << a_slot));
			RE::DebugNotification(std::format("Sold {} {} for {} gold.", n, Name(it.id), gold).c_str());
			logger::info("FlipTrade: kind {} sold {} x{} to {} for {}", c.idx, Name(it.id), n, npc->GetName(), gold);
			Refresh(c, npc, c.idx);
		}

		class Sink :
			public RE::BSTEventSink<SKSE::CrosshairRefEvent>,
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::TESContainerChangedEvent>,
			public RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
		public:
			static Sink* Get() { static Sink s; return &s; }
			RE::BSEventNotifyControl ProcessEvent(const SKSE::CrosshairRefEvent* e, RE::BSTEventSource<SKSE::CrosshairRefEvent>*) override {
				if (e && e->crosshairRef)
					if (auto* a = e->crosshairRef->As<RE::Actor>()) {
						RefreshAll(a);
						OddJobsTick();
						if (auto* hurt = Mine<RE::TESFaction>(0x801); hurt && a->IsInFaction(hurt)) OddJobs("Check");  // potion on you?
					}
				return RE::BSEventNotifyControl::kContinue;
			}
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (e && e->opening && e->menuName == RE::DialogueMenu::MENU_NAME) {
					SKSE::GetTaskInterface()->AddTask([] { RefreshAll(Speaker()); });
					OddJobs("Check");
				}
				return RE::BSEventNotifyControl::kContinue;
			}
			RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (!e || (e->newContainer != 0x14 && e->oldContainer != 0x14)) return RE::BSEventNotifyControl::kContinue;
				if (e->baseObj == 0xF && e->newContainer == 0x14 && e->oldContainer == 0 && !e->reference && e->itemCount > 0) {
					auto* ui = RE::UI::GetSingleton();
					if (!ui->IsMenuOpen(RE::BarterMenu::MENU_NAME) && !ui->IsMenuOpen(RE::ContainerMenu::MENU_NAME) && !ui->IsMenuOpen(RE::GiftMenu::MENU_NAME))
						SKSE::GetTaskInterface()->AddTask([] { GoldSound(); });
				}
				if (RE::UI::GetSingleton()->IsMenuOpen(RE::BarterMenu::MENU_NAME))
					for (auto& c : g_cats)
						if (std::any_of(c.pool.begin(), c.pool.end(), [&](const Item& x) { return x.id == e->baseObj; })) {
							auto& b = c.bought[e->baseObj];
							if (e->newContainer == 0x14) b += e->itemCount;
							else b = (std::max)(0, b - e->itemCount);
						}
				return RE::BSEventNotifyControl::kContinue;
			}
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
				const std::string_view name = e && e->eventName.c_str() ? e->eventName.c_str() : "";
				if (name == "FLIP_TR_Sell") {
					const int v = static_cast<int>(std::lround(e->numArg));
					SKSE::GetTaskInterface()->AddTask([v] { Sell(v / 10, v % 10); });
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") < 0) return;
		g_foodKw = RE::TESForm::LookupByID<RE::BGSKeyword>(0x8CDEA);
		g_gold = RE::TESForm::LookupByID<RE::TESBoundObject>(0xF);
		g_storeKw = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1CB86);
		{
			std::string pr = ini.GetValue("Trade", "Priority", "1,7,2,4,6,5,0,3");
			for (std::size_t a = 0; a < pr.size();) {
				auto b = pr.find(',', a);
				if (b == std::string::npos) b = pr.size();
				g_order.push_back(std::atoi(pr.substr(a, b - a).c_str()));
				a = b + 1;
			}
		}
		for (RE::FormID id : { 0x5091D, 0x5091C, 0x5091B, 0x51592, 0x806A8, 0x50921, 0x51593, 0x806A9, 0x806AA, 0x7F6BE })
			g_notGeneral.push_back(RE::TESForm::LookupByID<RE::TESFaction>(id));
		for (int k = 0; k < 8; ++k) {
			const std::string sec = "Trade" + std::to_string(k);
			if (!ini.GetBoolValue(sec.c_str(), "Enabled", false)) continue;
			Cat c;
			c.idx = k;
			c.what = ini.GetValue(sec.c_str(), "What", "goods");
			c.food = ini.GetBoolValue(sec.c_str(), "Food", false);
			c.merchant = ini.GetBoolValue(sec.c_str(), "Merchant", false);
			c.permit = ini.GetBoolValue(sec.c_str(), "Permit", false);
			c.store = ini.GetBoolValue(sec.c_str(), "Store", false);
			c.bonus = static_cast<float>(ini.GetDoubleValue(sec.c_str(), "BonusMult", 2.0));
			c.kinds = static_cast<int>(ini.GetLongValue(sec.c_str(), "SellKinds", 5));
			const int defMax = static_cast<int>(ini.GetLongValue(sec.c_str(), "Max", 10));
			auto list = [&](const char* key, std::vector<RE::FormID>& out) {
				std::string s = ini.GetValue(sec.c_str(), key, "");
				std::size_t a = 0;
				while (a < s.size()) {
					auto b = s.find(',', a);
					if (b == std::string::npos) b = s.size();
					if (auto* f = Parse(s.substr(a, b - a))) out.push_back(f->GetFormID());
					a = b + 1;
				}
			};
			list("Factions", c.factions);
			list("Named", c.named);
			auto items = [&](const char* from, bool priced) {
				CSimpleIniA::TNamesDepend keys;
				ini.GetAllKeys(from, keys);
				keys.sort(CSimpleIniA::Entry::LoadOrder());
				for (auto& key : keys) {
					auto* f = Parse(key.pItem);
					if (!f) continue;
					const std::string v = ini.GetValue(from, key.pItem, "0");
					Item it{ f->GetFormID(), std::strtof(v.c_str(), nullptr), defMax };
					if (auto comma = v.find(','); comma != std::string::npos) it.max = std::atoi(v.c_str() + comma + 1);
					if ((!priced || it.price > 0.f) && std::none_of(c.pool.begin(), c.pool.end(), [&](const Item& x) { return x.id == it.id; }))
						c.pool.push_back(it);
				}
			};
			if (const char* from = ini.GetValue(sec.c_str(), "Prices", nullptr); from && *from) items(from, true);
			items(sec.c_str(), false);
			const RE::FormID B = 0xC00 + 0x40 * k;
			c.vendor = Mine<RE::TESGlobal>(B);
			c.ok = Mine<RE::TESGlobal>(B + 1);
			for (int i = 0; i < kSlots; ++i) {
				c.slots[i] = Mine<RE::TESGlobal>(B + 2 + i);
				c.topics[i] = Mine<RE::TESTopic>(B + 13 + i);
			}
			c.seed = Mine<RE::TESGlobal>(B + 7);
			c.day = Mine<RE::TESGlobal>(B + 8);
			c.sold = Mine<RE::TESGlobal>(B + 9);
			if (!c.vendor || !c.seed || !c.day || !c.sold || c.pool.empty()) {
				logger::info("FlipTrade: kind {} skipped (esp records {}, {} items)", k, c.vendor != nullptr, c.pool.size());
				continue;
			}
			logger::info("FlipTrade: kind {} ({}) - {} items, {} factions, {} named, food {}, permit {}, store {}", k, c.what, c.pool.size(), c.factions.size(),
				c.named.size(), c.food, c.permit, c.store);
			g_cats.push_back(std::move(c));
		}
		if (g_cats.empty()) return;
		SKSE::GetCrosshairRefEventSource()->AddEventSink(Sink::Get());
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sink::Get());
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(Sink::Get());
		SKSE::GetModCallbackEventSource()->AddEventSink(Sink::Get());
	}
}

void FlipTradeInit() { FlipTrade::Init(); }
