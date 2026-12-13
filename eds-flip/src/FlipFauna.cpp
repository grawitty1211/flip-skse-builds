// FLIP Dec 13 (user): "triple the fauna in the overworld - not caves - especially rabbits, skeevers, wolves; stray cows and
// pheasants; Solstheim too; what's added must match the area (snow hares / snow animals up north)".
// Skyrim places its wild animals as single spawn points: an actor whose base is a regional leveled list (LvlAnimal<Region>
// Prey / Predator: plains, forest, canyon, marsh, hills, mountain snow, coast snow, forest snow) or a fixed one (EncHare,
// EncWolf...). Every time such a spawn point's cell is attached (you come near) and its animal is alive, this places its
// companions right on it (they spread out with their own wander AI):
//   regional prey      -> another of the same list + a hare (stray cow 25% / pheasant 50% on non-snow prey spots)
//   regional predators -> another of the same list + a wolf (ice wolf where the list is a snow one)
//   hare / wolf / skeever / deer / elk / fox / wild goat / Solstheim's lists and boars -> two more of the same
// The same lists = the same region (the game and Dynamic Animal Variants pick the snow / tundra variants by place).
// Only exterior cells. Companions are dynamic actors: when they are out of the loaded area (or 9000+ units from you) they are
// deleted again (nothing piles up in the save); killed ones don't come back for 10 game days (until the next launch at
// most - ponytail: kept in memory only). After a load, companions already standing near a spawn point are counted, not
// doubled. Tamed ones (Fury - Animal Taming: teammates) are left alone.
// Dec 13 crash fix (zzn2): nothing during loading screens, new companions left alone 10 s, removal in two steps.
// Native.ini [Fauna] Enabled (default 1).
// Dec 13 (user): 5x instead of 3x, hares 8x: [Fauna] Copies (companions per spawn point, default 4) and HareCopies (hare
// spawn points, default 7). Regional prey get half more of their list and half hares, predators half wolves.
// Also (user: rabbits can't be caught): hare / rabbit races [Fauna] HareScale (default 2) times bigger and their movement
// type slowed so they end at HareSpeed (default 0.4) of their old speed (an actor's scale also scales its speed).
#include "SimpleIni.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>
#include <chrono>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace FlipFauna {
	namespace {
		struct Rule {
			std::vector<RE::TESBoundObject*> extras;
			bool prey = false;  // cows / pheasants may join (non-snow)
		};
		std::unordered_map<RE::FormID, Rule> g_rules;  // spawn point base -> who joins it
		std::unordered_set<RE::FormID> g_extraBases;   // to recognise companions (also after a load)
		std::unordered_map<RE::FormID, float> g_cleared;  // spawn point ref -> game day its companions were killed
		struct Extra { RE::ObjectRefHandle h; RE::FormID origin = 0; double born = 0; bool off = false; };
		std::vector<Extra> g_extras;
		std::vector<RE::ObjectRefHandle> g_pending;  // spawn points seen attaching, served on the next quiet tick
		RE::TESBoundObject *g_cow = nullptr, *g_pheasant = nullptr;
		int g_placed = 0;
		double g_lastLoad = -100.0;

		double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
		// Dec 13 crash: goats were placed while a save was loading, the load wiped them half-way and the sweep then called
		// Disable on one (no cell, no movement data). Nothing happens during a loading screen or for 5 s after it.
		bool Quiet() {
			auto* ui = RE::UI::GetSingleton();
			if (ui && ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) g_lastLoad = Now();
			auto* pc = RE::PlayerCharacter::GetSingleton();
			return pc && pc->Is3DLoaded() && pc->GetParentCell() && Now() - g_lastLoad > 5.f;
		}

		RE::TESBoundObject* Sky(RE::FormID a_id) { return RE::TESForm::LookupByID<RE::TESBoundObject>(a_id); }
		RE::TESBoundObject* Mod(RE::FormID a_local, const char* a_file) {
			auto* f = RE::TESDataHandler::GetSingleton()->LookupForm(a_local, a_file);
			return f ? f->As<RE::TESBoundObject>() : nullptr;
		}
		float Today() { return RE::Calendar::GetSingleton()->GetDaysPassed(); }

		// the base the spawn point was placed with (a leveled actor's own base is made at run time)
		RE::FormID BaseId(RE::TESObjectREFR* a_ref) {
			if (auto* x = a_ref->extraList.GetByType<RE::ExtraLeveledCreature>(); x && x->originalBase) return x->originalBase->GetFormID();
			auto* b = a_ref->GetBaseObject();
			return b ? b->GetFormID() : 0;
		}
		bool Companion(RE::Actor* a) {
			return a && (a->GetFormID() >> 24) == 0xFF && !a->IsPlayerTeammate() && !a->IsCommandedActor() && !a->extraList.HasQuestObjectAlias() &&
			       g_extraBases.contains(BaseId(a));
		}
		float Roll(RE::FormID a_id, std::uint32_t a_salt) {  // the same answer for a spawn point every time
			return static_cast<float>(((a_id ^ a_salt) * 2654435761u) >> 16 & 0xFFFF) / 65535.0f;
		}

		void Spawn(RE::ObjectRefHandle a_h) {
			auto ref = a_h.get();
			auto* orig = ref ? ref->As<RE::Actor>() : nullptr;
			auto* cell = orig ? orig->GetParentCell() : nullptr;
			if (!orig || !cell || !cell->IsAttached() || !cell->IsExteriorCell() || orig->IsDead() || orig->IsDisabled() || orig->IsDeleted()) return;
			const auto it = g_rules.find(BaseId(orig));
			if (it == g_rules.end()) return;
			if (const auto c = g_cleared.find(orig->GetFormID()); c != g_cleared.end()) {
				if (Today() - c->second < 10.0f) return;
				g_cleared.erase(c);
			}
			std::vector<RE::TESBoundObject*> want = it->second.extras;
			if (it->second.prey) {
				if (g_cow && Roll(orig->GetFormID(), 0xC0) < 0.25f) want.push_back(g_cow);
				if (g_pheasant && Roll(orig->GetFormID(), 0xB1) < 0.5f) want.push_back(g_pheasant);
			}
			int have = 0;  // companions already here (a quick re-attach, or saved with the game)
			if (auto* tes = RE::TES::GetSingleton())
				tes->ForEachReferenceInRange(orig, 2500.f, [&](RE::TESObjectREFR* r) {
					if (auto* a = r ? r->As<RE::Actor>() : nullptr; a && Companion(a)) ++have;
					return RE::BSContainer::ForEachResult::kContinue;
				});
			for (std::size_t i = static_cast<std::size_t>(have); i < want.size(); ++i) {
				if (!want[i]) continue;
				auto made = orig->PlaceObjectAtMe(want[i], false);
				if (!made) continue;
				g_extras.push_back({ made->GetHandle(), orig->GetFormID(), Now() });
				if (++g_placed <= 5 || g_placed % 100 == 0) logger::info("FlipFauna: {} companions placed (latest {} at {})", g_placed, want[i]->GetName(), orig->GetName());
			}
		}

		// companions out of reach go away; killed ones keep their spawn point quiet for 10 days
		// (one tick every 2 s, main thread)
		void Tick() {
			if (!Quiet()) return;
			auto pending = std::move(g_pending);
			g_pending.clear();
			for (auto& h : pending) Spawn(h);
			const auto me = RE::PlayerCharacter::GetSingleton()->GetPosition();
			const double now = Now();
			std::erase_if(g_extras, [&](Extra& e) {
				auto ref = e.h.get();
				auto* a = ref ? ref->As<RE::Actor>() : nullptr;
				if (!a || a->IsDeleted() || a->GetFormID() == 0) return true;
				if (a->IsPlayerTeammate()) return true;  // tamed: yours now
				if (a->IsDead() && e.origin && !g_cleared.contains(e.origin)) g_cleared[e.origin] = Today();
				if (now - e.born < 10.f) return false;  // let a new one finish being made first
				auto* cell = a->GetParentCell();
				if (!cell) return true;  // in limbo: leave it to the game
				if (e.off) {             // disabled on the last tick: now delete
					if (a->IsDisabled()) a->SetDelete(true);
					return true;
				}
				if (cell->IsAttached() && a->GetPosition().GetDistance(me) < 9000.f) return false;
				if (a->Is3DLoaded() && !a->IsDisabled()) {  // still standing somewhere: disable now, delete next tick
					a->Disable();
					e.off = true;
					return false;
				}
				a->SetDelete(true);  // unloaded already: just delete (Disable needs a loaded actor)
				return true;
			});
		}

		class Sink : public RE::BSTEventSink<RE::TESCellAttachDetachEvent> {
		public:
			static Sink* Get() { static Sink s; return &s; }
			RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* e, RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override {
				auto* r = e && e->reference ? e->reference.get() : nullptr;
				auto* a = r ? r->As<RE::Actor>() : nullptr;
				if (!a || !e->attached) return RE::BSEventNotifyControl::kContinue;
				if (Companion(a)) {  // one saved with the game: back under the sweep
					const auto h = a->GetHandle();
					SKSE::GetTaskInterface()->AddTask([h] {
						if (std::none_of(g_extras.begin(), g_extras.end(), [&](const Extra& x) { return x.h == h; })) g_extras.push_back({ h, 0, Now() });
					});
				} else if (g_rules.contains(BaseId(a))) {
					const auto h = a->GetHandle();
					SKSE::GetTaskInterface()->AddTask([h] {
						if (std::find(g_pending.begin(), g_pending.end(), h) == g_pending.end()) g_pending.push_back(h);
					});
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	// hare / rabbit races bigger, their shared movement type (Hare_Default_MT, used by all three) slower: final speed =
	// scale x the new MOVT speed = a_speed x the old one
	// Dec 13 (user: the hares still sprint off at full speed): their movement comes from the animations' own motion, so the
	// movement-type speeds alone changed nothing. Now their animations play at HareSpeed too (the time step handed to
	// Character::UpdateAnimation, the way Precision's hit-stop slows actors), and running is off: run = walk speed.
	std::vector<RE::TESRace*> g_hareRaces;
	float g_hareAnim = 1.0f;
	struct AnimHook {
		static void thunk(RE::Character* a_this, float a_delta) {
			if (g_hareAnim < 0.999f && a_this)
				if (auto* r = a_this->GetRace(); r && std::find(g_hareRaces.begin(), g_hareRaces.end(), r) != g_hareRaces.end()) a_delta *= g_hareAnim;
			func(a_this, a_delta);
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};
	void SlowHares(float a_scale, float a_speed) {
		a_scale = std::clamp(a_scale, 0.5f, 4.0f);
		a_speed = std::clamp(a_speed, 0.05f, 2.0f);
		auto* dh = RE::TESDataHandler::GetSingleton();
		for (auto* f : { RE::TESForm::LookupByID(0x6DC99), dh->LookupForm(0x80F, "ccVSVSSE002-Pets.esl"), dh->LookupForm(0x8F, "Fury - Animal Taming of Skyrim.esl") })
			if (auto* r = f ? f->As<RE::TESRace>() : nullptr) {
				r->data.height[0] *= a_scale;
				r->data.height[1] *= a_scale;
				g_hareRaces.push_back(r);
			}
		auto* mt = RE::TESForm::LookupByID<RE::BGSMovementType>(0x6E27A);  // Hare_Default_MT
		if (mt) {
			auto& sp = mt->movementTypeData.defaultData.speeds;
			for (int d = RE::Movement::SPEED_DIRECTIONS::kLeft; d <= RE::Movement::SPEED_DIRECTIONS::kBack; ++d) {
				sp[d][RE::Movement::MaxSpeeds::kRun] = sp[d][RE::Movement::MaxSpeeds::kWalk];  // Dec 13 (user): no running at all
				for (int k = 0; k < RE::Movement::MaxSpeeds::kTotal; ++k) sp[d][k] *= a_speed / a_scale;
			}
		}
		g_hareAnim = a_speed;
		if (!g_hareRaces.empty() && a_speed < 0.999f) AnimHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_Character[0] }.write_vfunc(0x7D, AnimHook::thunk);
		logger::info("FlipFauna: {} hare races x{:.2f} size, animations x{:.2f}, no running, movement x{:.2f} (forward run now {:.0f})", g_hareRaces.size(), a_scale, a_speed,
			a_speed / a_scale, mt ? mt->movementTypeData.defaultData.speeds[RE::Movement::SPEED_DIRECTIONS::kForward][RE::Movement::MaxSpeeds::kRun] : -1.0f);
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini");
		if (!ini.GetBoolValue("Fauna", "Enabled", true)) {
			logger::info("FlipFauna: off");
			return;
		}
		const int copies = std::clamp(static_cast<int>(ini.GetLongValue("Fauna", "Copies", 4)), 0, 9);
		const int hareCopies = std::clamp(static_cast<int>(ini.GetLongValue("Fauna", "HareCopies", 7)), 0, 12);
		const int half = copies / 2;
		SlowHares(static_cast<float>(ini.GetDoubleValue("Fauna", "HareScale", 2.0)), static_cast<float>(ini.GetDoubleValue("Fauna", "HareSpeed", 0.4)));
		auto* hare = Sky(0x6DC9D);     // EncHare
		auto* wolf = Sky(0x23ABE);     // EncWolf
		auto* wolfIce = Sky(0x23ABF);  // EncWolfIce
		g_cow = Sky(0x23A90);          // EncCow
		g_pheasant = Mod(0x9A1, "BIRDS.esl");  // Edmond's Nature Series EN_EncPheasant
		auto mix = [](RE::TESBoundObject* a_same, int a_n, RE::TESBoundObject* a_other, int a_m, bool a_prey) {
			Rule r;
			r.prey = a_prey;
			for (int i = 0; i < a_n; ++i) r.extras.push_back(a_same);
			for (int i = 0; i < a_m; ++i) r.extras.push_back(a_other);
			return r;
		};
		// regional prey lists: Plains, Forest, Canyon, Marsh / MountainSnow, SnowFields
		for (RE::FormID id : { 0x422B1, 0x422AF, 0x422B4, 0x42478 }) g_rules[id] = mix(Sky(id), half, hare, copies - half, true);
		for (RE::FormID id : { 0x422B2, 0x65A3B }) g_rules[id] = mix(Sky(id), half, hare, copies - half, false);
		// regional predator lists: Forest, Plains, Canyon, Hills, Marsh / MountainSnow, CoastSnow, ForestSnow
		for (RE::FormID id : { 0x1E7A0, 0x1E7A1, 0x422B3, 0xDC5A3, 0x422B7 }) g_rules[id] = mix(Sky(id), half, wolf, copies - half, false);
		for (RE::FormID id : { 0x1E7A3, 0x422B5, 0x422B0 }) g_rules[id] = mix(Sky(id), half, wolfIce, copies - half, false);
		// fixed ones: hare (its own count), wolf, ice wolf, skeever, deer (2), elk (2), fox, arctic fox, wild goat
		g_rules[0x6DC9D] = mix(hare, hareCopies, nullptr, 0, false);
		for (RE::FormID id : { 0x23ABE, 0x23ABF, 0x23AB7, 0xCF89D, 0xABEE0, 0x23A91, 0xABEDF, 0x829B3, 0x829B6, 0x2EBE2 }) g_rules[id] = mix(Sky(id), copies, nullptr, 0, false);
		// Solstheim (Dragonborn.esm): snow / forest predators and prey, wild boars
		for (RE::FormID local : { 0x03A9C1, 0x03A9C2, 0x03A9C3, 0x03A9C4, 0x03284D })
			if (auto* b = Mod(local, "Dragonborn.esm")) g_rules[b->GetFormID()] = mix(b, copies, nullptr, 0, false);
		std::erase_if(g_rules, [](const auto& kv) { return !Sky(kv.first) && !RE::TESForm::LookupByID(kv.first); });
		for (auto& [id, r] : g_rules) {
			std::erase(r.extras, nullptr);
			for (auto* b : r.extras) g_extraBases.insert(b->GetFormID());
		}
		for (auto* b : { g_cow, g_pheasant })
			if (b) g_extraBases.insert(b->GetFormID());
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESCellAttachDetachEvent>(Sink::Get());
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::seconds(2));
				SKSE::GetTaskInterface()->AddTask([] { Tick(); });
			}
		}).detach();
		logger::info("FlipFauna: {} kinds of spawn point get companions ({} each, hares {}; cow {}, pheasant {})", g_rules.size(), copies, hareCopies, g_cow != nullptr, g_pheasant != nullptr);
	}
}

// Dec 13 (user: Wanderer's Pace makes animals hard to chase down; the first camp broth, Hunter's Delight, should slow the
// animals you hit by 80% - small ones up to bears, not mammoths, not werewolves): while its effect is on, each weapon hit of
// yours (melee or arrow) on a living animal (race ActorTypeAnimal, not a mammoth; werewolves are not animals) casts
// FLIP_HunterSlow (FLIP - Camp Broths.esp 0x860: SpeedMult -80, 10 s, again on every hit). The game keeps an actor's speed
// until its carry weight changes, so that is nudged right after the slow starts and after it ends.
namespace FlipHunt {
	namespace {
		RE::BGSKeyword* g_animal = nullptr;
		RE::EffectSetting* g_broth = nullptr;
		RE::SpellItem* g_slow = nullptr;

		bool SmallAnimal(RE::Actor* a) {
			auto* race = a ? a->GetRace() : nullptr;
			if (!race || !g_animal || !race->HasKeyword(g_animal)) return false;
			const char* n = race->GetFullName();
			return !n || std::string_view(n).find("Mammoth") == std::string_view::npos;
		}
		void Nudge(RE::ActorHandle a_h) {
			SKSE::GetTaskInterface()->AddTask([a_h] {
				if (auto a = a_h.get()) {
					auto* av = a->AsActorValueOwner();
					av->ModActorValue(RE::ActorValue::kCarryWeight, 0.01f);
					av->ModActorValue(RE::ActorValue::kCarryWeight, -0.01f);
				}
			});
		}
		class Sink : public RE::BSTEventSink<RE::TESHitEvent> {
		public:
			static Sink* Get() { static Sink s; return &s; }
			RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent* e, RE::BSTEventSource<RE::TESHitEvent>*) override {
				if (!e || !e->cause || !e->cause->IsPlayerRef() || !e->target) return RE::BSEventNotifyControl::kContinue;
				// Dec 13 (user): any damage of yours counts (weapons, arrows, spells); only our own slow spell doesn't
				if (g_slow && e->source == g_slow->GetFormID()) return RE::BSEventNotifyControl::kContinue;
				auto* a = e->target->As<RE::Actor>();
				if (!a || a->IsDead() || a->IsPlayerTeammate()) return RE::BSEventNotifyControl::kContinue;
				const auto h = a->GetHandle();
				SKSE::GetTaskInterface()->AddTask([h] {
					auto a = h.get();
					auto* pc = RE::PlayerCharacter::GetSingleton();
					if (!a || !pc || a->IsDead() || !SmallAnimal(a.get()) || !pc->AsMagicTarget()->HasMagicEffect(g_broth)) return;
					pc->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant)->CastSpellImmediate(g_slow, false, a.get(), 1.0f, false, 0.0f, pc);
					static int s_n = 0;
					if (s_n++ < 5) logger::info("FlipHunt: {} slowed (Hunter's Delight)", a->GetName());
					std::thread([h] {
						std::this_thread::sleep_for(std::chrono::milliseconds(300));
						Nudge(h);
						std::this_thread::sleep_for(std::chrono::milliseconds(4000));   // Dec 13: the slow lasts 4 s (FLIP_HunterSlow)
						Nudge(h);
					}).detach();
				});
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}
	// Dec 13 (user: cows and goats took no damage from me or my allies, minutes of hitting): Simple Offence Suppression MCM's
	// perk (SPID'd to everyone) zeroes the player's and teammates' attack damage and damaging spells on anyone not hostile
	// to the player. Animals are taken out of that unless they are a teammate, a summon or a player horse: an OR group is
	// appended to the perk's target conditions (Mod Attack Damage and Mod Spell Magnitude, tab 2).
	RE::TESConditionItem* Cond(RE::FUNCTION_DATA::FunctionID a_f, void* a_param, float a_value, bool a_orNext) {
		auto* c = new RE::TESConditionItem();
		c->data.functionData.function = decltype(c->data.functionData.function)(a_f);
		c->data.functionData.params[0] = a_param;
		c->data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kEqualTo;
		c->data.flags.isOR = a_orNext;
		c->data.comparisonValue.f = a_value;
		c->data.object = decltype(c->data.object)(RE::CONDITIONITEMOBJECT::kSelf);
		c->next = nullptr;
		return c;
	}
	void FreeAnimals() {
		using F = RE::FUNCTION_DATA::FunctionID;
		auto* dh = RE::TESDataHandler::GetSingleton();
		auto* perk = dh ? dh->LookupForm<RE::BGSPerk>(0xD63, "Simple Offence Suppression MCM.esp") : nullptr;
		auto* animal = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13798);  // ActorTypeAnimal
		auto* horses = RE::TESForm::LookupByID<RE::TESFaction>(0x68D78);  // PlayerHorseFaction
		if (!perk || !animal || !horses) {
			logger::info("FlipHunt: Simple Offence Suppression perk not here ({}), animals left as they are", perk != nullptr);
			return;
		}
		int done = 0;
		for (auto* e : perk->perkEntries) {
			if (!e || e->GetType() != RE::PERK_ENTRY_TYPE::kEntryPoint) continue;
			auto* ep = static_cast<RE::BGSEntryPointPerkEntry*>(e);
			if (ep->entryData.numArgs < 3 || ep->conditions.size() < 3) continue;
			RE::TESConditionItem** tail = &ep->conditions[2].head;
			while (*tail) tail = &(*tail)->next;
			*tail = Cond(F::kHasKeyword, animal, 0.0f, true);
			(*tail)->next = Cond(F::kGetPlayerTeammate, nullptr, 1.0f, true);
			(*tail)->next->next = Cond(F::kIsCommandedActor, nullptr, 1.0f, true);
			(*tail)->next->next->next = Cond(F::kGetInFaction, horses, 1.0f, false);
			done++;
		}
		logger::info("FlipHunt: Simple Offence Suppression no longer shields animals ({} of its entries)", done);
	}
	void Init() {
		FreeAnimals();
		auto* dh = RE::TESDataHandler::GetSingleton();
		g_animal = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13798);  // ActorTypeAnimal
		g_broth = dh->LookupForm<RE::EffectSetting>(0x810, "FLIP - Camp Broths.esp");  // FLIP_BrothHunterFx
		g_slow = dh->LookupForm<RE::SpellItem>(0x860, "FLIP - Camp Broths.esp");       // FLIP_HunterSlow
		if (!g_animal || !g_broth || !g_slow) {
			logger::info("FlipHunt: off (keyword {}, broth effect {}, slow spell {})", g_animal != nullptr, g_broth != nullptr, g_slow != nullptr);
			return;
		}
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESHitEvent>(Sink::Get());
		logger::info("FlipHunt: Hunter's Delight slows the animals you hit");
	}
}

// Dec 13 (user: wild cows, horses, goats - friendly animals no town owns - can't be hunted: in combat my swings pass through
// everyone not hostile to me): FLIP_AttackPace.dll v13 asks this before passing a swing through someone not hostile. An
// animal with no crime faction (no town / farm owns it), not your teammate, summon or horse = the swing lands.
extern "C" DLLEXPORT bool FLIP_WildAnimal(RE::Actor* a_actor)
{
	static auto* animal = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13798);           // ActorTypeAnimal
	static auto* playerHorse = RE::TESForm::LookupByID<RE::TESFaction>(0x68D78);      // PlayerHorseFaction
	auto* race = a_actor ? a_actor->GetRace() : nullptr;
	if (!race || !animal || !race->HasKeyword(animal)) return false;
	if (a_actor->IsPlayerTeammate() || a_actor->IsCommandedActor() || (playerHorse && a_actor->IsInFaction(playerHorse))) return false;
	return a_actor->GetCrimeFaction() == nullptr;
}

// Dec 13 (user): "if there's nothing left to show in a body's inventory (after Hidden Loot hides what it hides, after auto
// loot), we should not even get the option to loot it - ignored like during combat. Same for animals, and also when only
// the hide that needs skinning is left (special / unique hides stay lootable). Shift + F on such an animal skins it
// directly: the loot kneel, the screen fades, time passes, we stand up - no inventory."
// How: every 0.5 s the dead bodies within 1500 units are checked. Shown = playable, named items Hidden Loot does not hide
// on bodies (HiddenLoot.ini: armour, clothing, backpacks, weapons, ammo; jewelry only while worn; REQ_ThrowingKnife; an
// item worth 10000+ always shows); unnamed items and SHO's meat token never count. Nothing shown, or (an animal / creature, not a unique
// one) only pelts from Simple Hunting Overhaul's pelt lists shown: the body's display name becomes "FLIP Nothing Left" and
// Better Third Person Selection's filter "Nothing Left to Loot" (IsDead AND IsDisplayName, No Looting in Combat's
// FLIP_NothingLeft.toml) makes it unselectable. While Shift is held the pelt-only ones get their names back (selectable);
// activating one then (Immersive Interactions kneels and calls the default activation) moves its pelts to you instead of
// opening the inventory: SHO's own pelt handler fades the screen, passes the skinning time and swaps the carcass.
// Names come back as soon as something shows again (or the body gets up: reanimated). Native.ini [Bodies] NothingLeft.
namespace FlipBodies {
	namespace {
		constexpr const char* kName = "FLIP Nothing Left";
		struct Mark { bool had = false; std::string name; };
		std::unordered_map<RE::FormID, Mark> g_marked;  // bodies we renamed -> their old display name
		std::unordered_set<RE::FormID> g_pelts;         // bodies whose only shown loot is pelts
		std::atomic<bool> g_shift{ false };
		RE::BGSListForm* g_lists[3]{};
		RE::TESForm* g_meat = nullptr;
		RE::BGSKeyword *g_npc = nullptr, *g_jewelry = nullptr, *g_vendorJewelry = nullptr, *g_knife = nullptr;
		int g_logged = 0;

		bool Pelt(const RE::TESForm* a_f) {
			for (auto* l : g_lists)
				if (l && l->HasForm(a_f)) return true;
			return false;
		}
		bool Hidden(RE::TESBoundObject* a_o, RE::InventoryEntryData* a_e) {
			if (!a_o || a_o == g_meat) return true;  // (GetPlayable is not used: only weapons / ammo override it, all hidden here)
			if (const char* n = a_o->GetName(); !n || !*n) return true;
			if (a_o->GetGoldValue() >= 10000) return false;
			if (a_o->IsWeapon() || a_o->IsAmmo()) return true;
			if (auto* a = a_o->As<RE::TESObjectARMO>()) {
				const bool jewel = (g_jewelry && a->HasKeyword(g_jewelry)) || (g_vendorJewelry && a->HasKeyword(g_vendorJewelry));
				return !jewel || (a_e && a_e->IsWorn());
			}
			if (auto* kf = a_o->As<RE::BGSKeywordForm>(); kf && g_knife && kf->HasKeyword(g_knife)) return true;
			return false;
		}
		enum class State { kNormal, kEmpty, kPelts };
		State Check(RE::Actor* a_body) {
			int shown = 0, pelts = 0;
			for (auto& [obj, data] : a_body->GetInventory()) {
				if (data.first <= 0 || Hidden(obj, data.second.get())) continue;
				++shown;
				if (Pelt(obj)) ++pelts;
			}
			if (!shown) return State::kEmpty;
			if (pelts < shown) return State::kNormal;
			auto* race = a_body->GetRace();
			auto* base = a_body->GetActorBase();
			if ((race && g_npc && race->HasKeyword(g_npc)) || (base && base->IsUnique())) return State::kNormal;
			return State::kPelts;
		}
		bool Renamed(RE::Actor* a) {
			const char* n = a->GetDisplayFullName();
			return n && std::strcmp(n, kName) == 0;
		}
		void Rename(RE::Actor* a) {
			if (Renamed(a)) return;
			Mark m;
			if (a->extraList.HasType(RE::ExtraDataType::kTextDisplayData)) {
				m.had = true;
				if (const char* n = a->GetDisplayFullName()) m.name = n;
			}
			g_marked[a->GetFormID()] = m;
			a->SetDisplayName(RE::BSFixedString(kName), true);
		}
		void Restore(RE::Actor* a) {
			if (!Renamed(a)) { g_marked.erase(a->GetFormID()); return; }
			auto it = g_marked.find(a->GetFormID());
			if (it != g_marked.end() && it->second.had) a->SetDisplayName(RE::BSFixedString(it->second.name.c_str()), true);
			else a->extraList.RemoveByType(RE::ExtraDataType::kTextDisplayData);  // saved renamed (we don't know more): its own name
			if (it != g_marked.end()) g_marked.erase(it);
		}
		void Apply(RE::Actor* a, State a_s) {
			if (a_s == State::kPelts) g_pelts.insert(a->GetFormID());
			else g_pelts.erase(a->GetFormID());
			if (a_s == State::kEmpty || (a_s == State::kPelts && !g_shift)) Rename(a);
			else Restore(a);
		}
		void Tick() {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* ui = RE::UI::GetSingleton();
			auto* tes = RE::TES::GetSingleton();
			if (!pc || !ui || !tes || !pc->Is3DLoaded() || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME) || ui->GameIsPaused()) return;
			std::vector<RE::Actor*> seen;
			tes->ForEachReferenceInRange(pc, 1500.f, [&](RE::TESObjectREFR* r) {
				if (auto* a = r ? r->As<RE::Actor>() : nullptr; a && a != pc) seen.push_back(a);
				return RE::BSContainer::ForEachResult::kContinue;
			});
			for (auto* a : seen) {
				if (!a->IsDead()) {
					if (g_marked.contains(a->GetFormID()) || Renamed(a)) Restore(a);  // got up again
					g_pelts.erase(a->GetFormID());
					continue;
				}
				const auto s = Check(a);
				if (s != State::kNormal && g_logged < 8) {
					++g_logged;
					logger::info("FlipBodies: {} {:08X} - {}", a->GetName(), a->GetFormID(), s == State::kEmpty ? "nothing left, not selectable" : "only pelts left, Shift + F skins it");
				}
				Apply(a, s);
			}
		}
		void ShiftChanged() {
			for (auto id : std::vector<RE::FormID>(g_pelts.begin(), g_pelts.end()))
				if (auto* a = RE::TESForm::LookupByID<RE::Actor>(id); a && a->IsDead()) {
					if (g_shift) Restore(a);
					else Rename(a);
				}
		}
		// the default activation of a body (after Immersive Interactions' kneel): pelts-only + yours -> skin instead of the menu
		bool Skin(RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_by) {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* a = a_target ? a_target->As<RE::Actor>() : nullptr;
			if (!pc || a_by != pc || !a || !a->IsDead() || Check(a) != State::kPelts) return false;
			std::vector<std::pair<RE::TESBoundObject*, std::int32_t>> take;
			for (auto& [obj, data] : a->GetInventory())
				if (data.first > 0 && !Hidden(obj, data.second.get()) && Pelt(obj)) take.emplace_back(obj, data.first);
			for (auto& [obj, n] : take) a->RemoveItem(obj, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, pc);  // SHO hears it: fade, time, carcass
			SKSE::GetTaskInterface()->AddTask([id = a->GetFormID()] { g_pelts.erase(id); });
			logger::info("FlipBodies: skinned {} ({} kind(s) of pelt) without the inventory", a->GetName(), take.size());
			return true;
		}
		struct ActHook {
			static bool thunk(RE::TESNPC* a_this, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_by, std::uint8_t a_3, RE::TESBoundObject* a_obj, std::int32_t a_n) {
				if (Skin(a_target, a_by)) return true;
				return func(a_this, a_target, a_by, a_3, a_obj, a_n);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
		class Keys : public RE::BSTEventSink<RE::InputEvent*> {
		public:
			static Keys* Get() { static Keys k; return &k; }
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				if (!a_ev) return RE::BSEventNotifyControl::kContinue;
				for (auto* ev = *a_ev; ev; ev = ev->next) {
					auto* b = ev->AsButtonEvent();
					if (!b || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard || (b->GetIDCode() != 42 && b->GetIDCode() != 54)) continue;
					const bool on = b->IsPressed();
					if (on != g_shift.exchange(on)) SKSE::GetTaskInterface()->AddTask([] { ShiftChanged(); });
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini");
		if (!ini.GetBoolValue("Bodies", "NothingLeft", true)) {
			logger::info("FlipBodies: off");
			return;
		}
		auto* dh = RE::TESDataHandler::GetSingleton();
		const char* sho = "Simple Hunting Overhaul.esp";
		int i = 0;
		for (RE::FormID id : { 0x81F, 0x820, 0xBF2 }) g_lists[i++] = dh->LookupForm<RE::BGSListForm>(id, sho);  // _VanillaPelts _BrumaPelts _CustomPelts
		g_meat = dh->LookupForm(0x83F, sho);                                                                       // _MeatTracker
		g_npc = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13794);                                                   // ActorTypeNPC
		g_jewelry = RE::TESForm::LookupByID<RE::BGSKeyword>(0x6BBE9);                                               // ArmorJewelry
		g_vendorJewelry = RE::TESForm::LookupByID<RE::BGSKeyword>(0x8F95A);                                         // VendorItemJewelry
		g_knife = dh->LookupForm<RE::BGSKeyword>(0x8CD, "Requiem - Weapons and Armor Redone.esp");                 // REQ_ThrowingKnife
		ActHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_TESNPC[0] }.write_vfunc(0x37, ActHook::thunk);
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Keys::Get()));
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
				SKSE::GetTaskInterface()->AddTask([] { Tick(); });
			}
		}).detach();
		logger::info("FlipBodies: bodies with nothing left are skipped (pelt lists {}/{}/{}, meat token {}, knife keyword {})", g_lists[0] != nullptr, g_lists[1] != nullptr, g_lists[2] != nullptr, g_meat != nullptr, g_knife != nullptr);
	}
}

void FlipFaunaInit() { FlipHunt::Init(); FlipFauna::Init(); FlipBodies::Init(); }
