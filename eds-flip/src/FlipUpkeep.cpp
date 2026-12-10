#include "FlipUpkeep.h"
#include "SimpleIni.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <unordered_map>
#include <unordered_set>

// =====================================================================================================================
// FLIP Dec 10 (user): followers are expensive. Each follower makes food, drinks, raw meat and potions bought in shops cost
// +1x (1 follower = x2, 2 = x3 ...) and the inn room +1x too. Someone who stopped following still counts for 2 days, so
// sending them off at the inn door doesn't dodge it. Lovers share your room: spouses (PlayerMarriedFaction), ORomance
// partners (relationship Lover) and anyone you had sex with in OStim (seen in OStimAnySexMateFaction together with you)
// don't count for the room. They still eat: the food price counts everyone.
//  - Shops: FLIP - Hunting Permits.esp PERK 0x8A2 FLIP_UpkeepPerk (Mod Buy Prices x(k+1) when GLOB 0x8A0
//    FLIP_UpkeepFollowers == k, on items with KYWD 0x8A1 FLIP_UpkeepItem = every ALCH that is not a poison, via KID).
//    The DLL keeps the global at the follower count and gives the player the perk.
//  - Inn room: Realistic Room Rental sets the room price (Skyrim.esm GLOB 0x9CC98) when you walk into an inn; we keep
//    that price as the base and write base x (1 + followers - lovers). Xtended Stay reads it for its 1-7 day prices.
//  - Inn meal: FLIP_InnMealCost (HP 0x896) = half the base room price x (1 + followers); the meal line's text is set
//    here with the price in it ("... (<Global=...> gold)" showed "..." in game).
//  - Food and drink (Dec 10, user): with N followers along right now, what you eat or drink fills you 1/(1+N) as much
//    (they eat from it too). Anything food-type you consume counts (the ALCH Food flag: meals, raw meat, drinks, the
//    waterskin); drinking straight from a river, the inn meal and the inn breakfast don't go through an item, so they
//    stay full. How: on eating, note Survival Mode's hunger (0x81A) and DVS's thirst (0x800); 5 s later give back
//    N/(1+N) of what they dropped.
// Native.ini [Upkeep] Enabled, Days (2), Cap (8, the most followers counted), ShareFood (1).
// =====================================================================================================================
namespace FlipUpkeep {
	namespace {
		struct Seen
		{
			float day;
			bool  lover;
		};
		bool                                    g_on = false;
		float                                   g_days = 2.f;
		int                                     g_cap = 8;
		std::unordered_map<RE::FormID, Seen>    g_seen;    // follower (reference id) -> the last day they followed you
		std::unordered_set<RE::FormID>          g_mates;   // NPCs (base id) you had sex with
		float                                   g_roomBase = -1.f, g_roomSet = -1.f;
		RE::TESGlobal*                          g_room = nullptr;
		RE::TESGlobal*                          g_meal = nullptr;
		RE::TESGlobal*                          g_count = nullptr;
		RE::TESTopic*                           g_mealTopic = nullptr;
		RE::BGSPerk*                            g_perk = nullptr;
		RE::TESFaction*                         g_married = nullptr;
		RE::TESFaction*                         g_sexMate = nullptr;
		RE::BGSKeyword*                         g_npcKw = nullptr;
		RE::BGSKeyword*                         g_undeadKw = nullptr;
		std::chrono::steady_clock::time_point   g_next{};
		int                                     g_lastFood = -1, g_lastRoom = -1;
		std::string                             g_mealText;
		RE::TESGlobal*                          g_hunger = nullptr;   // Survival Mode: 0 = full
		RE::TESGlobal*                          g_thirst = nullptr;   // DVS: 0 = full
		bool                                    g_share = true;
		int                                     g_nowN = 0;           // followers with you right now
		struct Eat
		{
			bool                                  on = false;
			std::chrono::steady_clock::time_point end{};
			float                                 h0 = 0, t0 = 0, hMin = 0, tMin = 0;
		} g_eat;

		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		template <class T>
		T* Lookup(RE::FormID a_local, std::string_view a_plugin) {
			auto* dh = RE::TESDataHandler::GetSingleton();
			auto* f = dh ? dh->LookupForm(a_local, a_plugin) : nullptr;
			return f ? f->As<T>() : nullptr;
		}

		bool Lover(RE::Actor* a_npc) {
			if (g_married && a_npc->IsInFaction(g_married)) return true;
			auto* b = a_npc->GetActorBase();
			auto* pb = PC()->GetActorBase();
			if (!b || !pb) return false;
			if (g_mates.contains(b->GetFormID())) return true;
			for (auto* r : { RE::BGSRelationship::GetRelationship(b, pb), RE::BGSRelationship::GetRelationship(pb, b) })
				if (r && r->level == RE::BGSRelationship::RELATIONSHIP_LEVEL::kLover) return true;
			return false;
		}

		// people who eat and sleep: NPC races, not undead (thralls), not dead
		bool Person(RE::Actor* a_npc) {
			auto* race = a_npc->GetRace();
			if (!race || a_npc->IsDead()) return false;
			if (g_npcKw && !race->HasKeyword(g_npcKw)) return false;
			return !(g_undeadKw && race->HasKeyword(g_undeadKw));
		}

		void Scan(int& a_n, int& a_l) {
			auto* pc = PC();
			auto* pl = RE::ProcessLists::GetSingleton();
			auto* cal = RE::Calendar::GetSingleton();
			if (!pc || !pl || !cal) return;
			const float now = cal->GetDaysPassed();
			const bool  inSex = g_sexMate && pc->IsInFaction(g_sexMate);
			const auto  at = pc->GetPosition();
			int         here = 0;   // followers with you right now
			for (auto& h : pl->highActorHandles) {
				auto  ptr = h.get();
				auto* a = ptr.get();
				if (!a || a == pc) continue;
				if (inSex && a->IsInFaction(g_sexMate) && a->GetPosition().GetDistance(at) < 400.f)
					if (auto* b = a->GetActorBase(); b && g_mates.insert(b->GetFormID()).second)
						logger::info("FlipUpkeep: {} counts as a lover now (OStim)", a->GetName());
				if (!a->IsPlayerTeammate() || !Person(a)) continue;
				g_seen[a->GetFormID()] = { now, Lover(a) };
				++here;
			}
			a_n = a_l = 0;
			g_nowN = (std::min)(here, g_cap);
			for (auto it = g_seen.begin(); it != g_seen.end();) {
				if (now - it->second.day > g_days || it->second.day > now + 0.05f) {
					it = g_seen.erase(it);
					continue;
				}
				++a_n;
				if (it->second.lover) ++a_l;
				++it;
			}
			a_n = (std::min)(a_n, g_cap);
			a_l = (std::min)(a_l, a_n);
		}

		void Apply(int a_n, int a_l, bool a_quiet) {
			if (g_count && std::fabs(g_count->value - static_cast<float>(a_n)) > 0.01f) g_count->value = static_cast<float>(a_n);
			const int food = 1 + a_n, room = 1 + (a_n - a_l);
			// the inn room: Realistic Room Rental's price stays the base, we write base x room
			if (g_room) {
				const float v = g_room->value;
				if (g_roomSet < 0.f || std::fabs(v - g_roomSet) > 0.5f) g_roomBase = v;   // a new inn / price
				if (g_roomBase > 0.f) {
					const float want = std::round(g_roomBase * static_cast<float>(room));
					if (std::fabs(v - want) > 0.5f) g_room->value = want;
					g_roomSet = want;
				}
			}
			if (g_meal && g_roomBase > 0.f) {
				const int cost = (std::max)(1, static_cast<int>(g_roomBase / 2.f)) * food;
				if (std::fabs(g_meal->value - static_cast<float>(cost)) > 0.5f) g_meal->value = static_cast<float>(cost);
				if (g_mealTopic) {
					auto t = std::format("I'd like a filling meal. ({} gold)", cost);
					if (t != g_mealText) {
						g_mealText = std::move(t);
						g_mealTopic->fullName = g_mealText.c_str();
					}
				}
			}
			if (!a_quiet && g_lastFood >= 0 && (food != g_lastFood || room != g_lastRoom)) {
				if (food == 1) RE::DebugNotification("Followers' upkeep is over: normal prices again.");
				else RE::DebugNotification(std::format("Followers' upkeep: food and potions x{}, inn rooms x{}", food, room).c_str());
				logger::info("FlipUpkeep: {} followers ({} lovers): food x{}, room x{} (room base {})", a_n, a_l, food, room, g_roomBase);
			}
			g_lastFood = food;
			g_lastRoom = room;
		}
	}

	// a food item was consumed: watch hunger / thirst drop for 5 s, then hand back the followers' share
	class EquipSink : public RE::BSTEventSink<RE::TESEquipEvent>
	{
	public:
		static EquipSink* Get() { static EquipSink s; return &s; }
		RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* e, RE::BSTEventSource<RE::TESEquipEvent>*) override {
			if (!e || !e->equipped || !e->actor || !e->actor->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
			auto* alch = RE::TESForm::LookupByID<RE::AlchemyItem>(e->baseObject);
			if (!alch || !alch->IsFood() || alch->IsPoison()) return RE::BSEventNotifyControl::kContinue;
			SKSE::GetTaskInterface()->AddTask([] {
				if (!g_eat.on) {
					g_eat.on = true;
					g_eat.h0 = g_eat.hMin = g_hunger ? g_hunger->value : 0.f;
					g_eat.t0 = g_eat.tMin = g_thirst ? g_thirst->value : 0.f;
				}
				g_eat.end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
			});
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	void EatTick(std::chrono::steady_clock::time_point a_now) {
		if (!g_eat.on) return;
		if (g_hunger) g_eat.hMin = (std::min)(g_eat.hMin, g_hunger->value);
		if (g_thirst) g_eat.tMin = (std::min)(g_eat.tMin, g_thirst->value);
		if (a_now < g_eat.end) return;
		g_eat.on = false;
		if (!g_share || g_nowN <= 0) return;
		const float give = static_cast<float>(g_nowN) / static_cast<float>(1 + g_nowN);
		const float dh = g_eat.h0 - g_eat.hMin, dt = g_eat.t0 - g_eat.tMin;
		if (g_hunger && dh > 0.5f) g_hunger->value += dh * give;
		if (g_thirst && dt > 0.5f) g_thirst->value += dt * give;
		if (dh > 0.5f || dt > 0.5f) {
			RE::DebugNotification(std::format("Shared with your {}: you got 1/{} of it.", g_nowN == 1 ? std::string("follower") : std::format("{} followers", g_nowN), 1 + g_nowN).c_str());
			logger::info("FlipUpkeep: ate with {} followers: hunger -{:.1f} -> -{:.1f}, thirst -{:.1f} -> -{:.1f}", g_nowN, dh, dh * (1.f - give), dt, dt * (1.f - give));
		}
	}

	void Tick() {
		if (!g_on) return;
		const auto now = std::chrono::steady_clock::now();
		EatTick(now);
		if (now < g_next) return;
		const bool first = g_next.time_since_epoch().count() == 0 || g_lastFood < 0;
		g_next = now + std::chrono::seconds(2);
		auto* pc = PC();
		if (!pc || !pc->Is3DLoaded()) return;
		if (g_perk && !pc->HasPerk(g_perk)) pc->AddPerk(g_perk);
		int n = 0, l = 0;
		Scan(n, l);
		Apply(n, l, first);
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (!g_on || !a_intfc->OpenRecord('UPKP', 1)) return;
		a_intfc->WriteRecordData(g_roomBase);
		a_intfc->WriteRecordData(g_roomSet);
		a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_seen.size()));
		for (auto& [id, s] : g_seen) {
			a_intfc->WriteRecordData(id);
			a_intfc->WriteRecordData(s.day);
			a_intfc->WriteRecordData(static_cast<std::uint8_t>(s.lover ? 1 : 0));
		}
		a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_mates.size()));
		for (auto id : g_mates) a_intfc->WriteRecordData(id);
	}

	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t) {
		std::uint32_t n = 0;
		if (!a_intfc->ReadRecordData(g_roomBase) || !a_intfc->ReadRecordData(g_roomSet) || !a_intfc->ReadRecordData(n) || n > 10000) return;
		for (std::uint32_t i = 0; i < n; ++i) {
			RE::FormID   id = 0, nid = 0;
			float        day = 0.f;
			std::uint8_t lover = 0;
			if (!a_intfc->ReadRecordData(id) || !a_intfc->ReadRecordData(day) || !a_intfc->ReadRecordData(lover)) return;
			if (a_intfc->ResolveFormID(id, nid)) g_seen[nid] = { day, lover != 0 };
		}
		if (!a_intfc->ReadRecordData(n) || n > 100000) return;
		for (std::uint32_t i = 0; i < n; ++i) {
			RE::FormID id = 0, nid = 0;
			if (!a_intfc->ReadRecordData(id)) return;
			if (a_intfc->ResolveFormID(id, nid)) g_mates.insert(nid);
		}
	}

	void Revert() {
		g_seen.clear();
		g_mates.clear();
		g_roomBase = g_roomSet = -1.f;
		g_lastFood = g_lastRoom = -1;
		g_next = {};
		g_eat = {};
		g_nowN = 0;
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") < 0 || !ini.GetBoolValue("Upkeep", "Enabled", false)) return;
		g_days = static_cast<float>(ini.GetDoubleValue("Upkeep", "Days", 2.0));
		g_cap = (std::clamp)(static_cast<int>(ini.GetLongValue("Upkeep", "Cap", 8)), 1, 8);
		constexpr auto hp = "FLIP - Hunting Permits.esp";
		g_room = Lookup<RE::TESGlobal>(0x9CC98, "Skyrim.esm");
		g_meal = Lookup<RE::TESGlobal>(0x896, hp);
		g_count = Lookup<RE::TESGlobal>(0x8A0, hp);
		g_perk = Lookup<RE::BGSPerk>(0x8A2, hp);
		g_mealTopic = Lookup<RE::TESTopic>(0x891, hp);
		g_married = Lookup<RE::TESFaction>(0xC6472, "Skyrim.esm");
		g_sexMate = Lookup<RE::TESFaction>(0xEC9, "OStim.esp");
		g_npcKw = Lookup<RE::BGSKeyword>(0x13794, "Skyrim.esm");
		g_undeadKw = Lookup<RE::BGSKeyword>(0x13796, "Skyrim.esm");
		g_hunger = Lookup<RE::TESGlobal>(0x81A, "ccQDRSSE001-SurvivalMode.esl");
		g_thirst = Lookup<RE::TESGlobal>(0x800, "DVSsurvivaltweaks.esp");
		g_share = ini.GetBoolValue("Upkeep", "ShareFood", true);
		g_on = g_room && g_count && g_perk;
		if (g_on && g_share) RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(EquipSink::Get());
		logger::info("FlipUpkeep: {} (room {}, meal {}, count {}, perk {}, meal line {}, married {}, OStim {}), {} days, cap {}, share food {} (hunger {}, thirst {})", g_on ? "on" : "OFF",
			g_room != nullptr, g_meal != nullptr, g_count != nullptr, g_perk != nullptr, g_mealTopic != nullptr, g_married != nullptr,
			g_sexMate != nullptr, g_days, g_cap, g_share, g_hunger != nullptr, g_thirst != nullptr);
	}
}
