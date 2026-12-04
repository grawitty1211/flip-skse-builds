#include "FlipNative.h"
#include "FlipFind.h"
#include "SimpleIni.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>

namespace {
	using Ctl = RE::BSEventNotifyControl;
	double Now() {
		using namespace std::chrono;
		return duration<double>(steady_clock::now().time_since_epoch()).count();
	}
	RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
	bool IniOn(const char* a_section) {
		CSimpleIniA ini;
		ini.SetUnicode();
		return ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") >= 0 && ini.GetBoolValue(a_section, "Enabled", false);
	}
	float MaxAV(RE::Actor* a_actor, RE::ActorValue a_av) {
		return a_actor->AsActorValueOwner()->GetPermanentActorValue(a_av) + a_actor->GetActorValueModifier(RE::ACTOR_VALUE_MODIFIER::kTemporary, a_av);
	}
	template <class T>
	T* Lookup(RE::FormID a_local, std::string_view a_plugin) {
		auto* dh = RE::TESDataHandler::GetSingleton();
		auto* f = dh ? dh->LookupForm(a_local, a_plugin) : nullptr;
		if (!f) f = FlipFind::Form(a_local, a_plugin);
		return f ? f->As<T>() : nullptr;
	}
	// a mod event's sender as a reference (ALP / WU / WPC stubs call Form.SendModEvent on the object they hand over)
	class ModSink : public RE::BSTEventSink<SKSE::ModCallbackEvent>
	{
	public:
		using Fn = std::function<void(std::string_view, RE::TESForm*, float)>;
		std::vector<Fn> fns;
		static ModSink* Get() { static ModSink x; return &x; }
		void Add(Fn a_fn) {
			if (fns.empty()) SKSE::GetModCallbackEventSource()->AddEventSink(this);
			fns.push_back(std::move(a_fn));
		}
		Ctl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
			if (!e || !e->sender) return Ctl::kContinue;
			const std::string_view name = e->eventName.c_str() ? e->eventName.c_str() : "";
			if (!name.starts_with("FLIP_")) return Ctl::kContinue;
			for (auto& f : fns) f(name, e->sender, e->numArg);
			return Ctl::kContinue;
		}
	};
}

// =====================================================================================================================
// Wanderer's Pace (port of WPC_PlayerAlias v6.0, Cleared Ground patch build)
// Out of combat on foot: a full bar lasts "sprintseconds" of sprint (topped up here every 0.1 s while you sprint: the
// game ignores a changed fSprintStaminaDrainMult for the player), attacks / bashes / blocking cost "costmult" x, and
// stamina comes back at a flat "flatregen" % of max a second whatever your buffs (base StaminaRate moved by our own
// modifier, cosave 'WPCE'). Riding out of combat: gallops drain the horse's own bar, the horse regenerates like you.
// Leaving a fight: Second Wind (WanderersPace.esp 0x805, 8 s 0x806 at Trail Legs V) first, then the cut.
// Trail Legs (ClearedGround.esp global 0x819): sprint +2 s (I) / +4 s (III), regen share +10 (II) / +20 (IV).
// =====================================================================================================================
namespace FlipPace {
	namespace {
		bool g_on = false;
		struct Cfg { float sprint = 6.0f, cost = 2.0f, regenPct = 20.0f, flat = 0.5f, horseSprint = -1.0f; } g_cfg;
		constexpr const char* kNames[6] = { "fSprintStaminaDrainMult", "fStaminaAttackWeaponBase", "fStaminaAttackWeaponMult",
			"fStaminaBashBase", "fStaminaPowerBashBase", "fStaminaBlockDmgMult" };
		RE::Setting* g_set[6]{};
		float g_normal[6]{};
		RE::SpellItem *g_burst = nullptr, *g_burstLong = nullptr;
		RE::TESGlobal* g_legs = nullptr;
		RE::TESRace *g_wolf = nullptr, *g_bear = nullptr;
		constexpr float kHorseRegen = 2.2f;  // HorseRace's regen (Horse Stamina Regen.esp)

		int g_state = -1;  // 0 fighting, 1 calm on foot, 2 riding out of combat, 3 beast form
		float g_cut = 0.0f;  // what we take off StaminaRate right now (saved, so it's always undone)
		double g_clock = 0, g_last = 0, g_burstUntil = 0, g_nextLevel = 0, g_nextDrain = 0, g_lastT = 0;
		float g_lastSt = -1.0f;
		RE::ObjectRefHandle g_horse;  // the horse you ride / rode last
		RE::Actor* Horse() {
			auto r = g_horse.get();
			return r ? r->As<RE::Actor>() : nullptr;
		}

		int Tier() { return g_legs ? static_cast<int>(g_legs->value) : 0; }
		float Bonus(int a_what) {  // 0 sprint seconds, 1 regen share
			const int t = Tier();
			if (a_what == 0) return t >= 3 ? 4.0f : t >= 1 ? 2.0f : 0.0f;
			return t >= 4 ? 20.0f : t >= 2 ? 10.0f : 0.0f;
		}
		bool Beast(RE::Actor* a) {
			auto* r = a->GetRace();
			return r && (r == g_wolf || r == g_bear);
		}
		void SetGmst(int i, float v) {
			if (g_set[i]) g_set[i]->data.f = v;
		}

		void ReadJson() {
			std::ifstream in("Data/SKSE/Plugins/StorageUtilData/WanderersPace.json");
			if (!in) return;
			const auto j = nlohmann::json::parse(in, nullptr, false);
			if (j.is_discarded() || !j.is_object()) return;
			const auto f = j.find("float");
			if (f == j.end() || !f->is_object()) return;
			auto get = [&](const char* k, float d) {
				const auto v = f->find(k);
				return v != f->end() && v->is_number() ? v->get<float>() : d;
			};
			g_cfg.sprint = get("sprintseconds", 6.0f);
			g_cfg.cost = get("costmult", 2.0f);
			g_cfg.regenPct = get("regenpercent", 20.0f);
			g_cfg.flat = get("flatregen", 0.5f);
			g_cfg.horseSprint = get("horsesprintseconds", -1.0f);
		}

		void Apply(RE::Actor* pc, bool a_calm) {
			const float secs = (std::max)(1.0f, g_cfg.sprint + Bonus(0));
			for (int i = 0; i < 6; ++i) {
				float v = g_normal[i];
				if (a_calm && i == 0) v = (std::max)(MaxAV(pc, RE::ActorValue::kStamina) / secs, g_normal[0]);
				else if (a_calm) v = g_normal[i] * g_cfg.cost;
				SetGmst(i, v);
			}
		}
		void ApplyRide() {  // gallop drain from the horse's own stamina, the other costs as normal
			auto* horse = Horse();
			const float secs = (std::max)(1.0f, g_cfg.horseSprint > 0.0f ? g_cfg.horseSprint : g_cfg.sprint);
			for (int i = 0; i < 6; ++i) {
				float v = g_normal[i];
				if (i == 0 && horse) v = (std::max)(MaxAV(horse, RE::ActorValue::kStamina) / secs, g_normal[0]);
				SetGmst(i, v);
			}
		}
		void SetCut(RE::Actor* pc, bool a_on) {
			auto* av = pc->AsActorValueOwner();
			float want = 0.0f;
			if (a_on) {
				const float pct = std::clamp(g_cfg.regenPct + Bonus(1), 0.0f, 100.0f);
				const float flat = g_cfg.flat * pct / 20.0f;
				const float mult = av->GetActorValue(RE::ActorValue::kStaminaRateMult);
				const float raw = av->GetActorValue(RE::ActorValue::kStaminaRate) + g_cut;  // your rate without our cut
				if (mult > 0.0f) want = raw - flat * 100.0f / mult;
				if (!(want == want)) want = 0.0f;
			}
			if (std::abs(want - g_cut) > 0.001f) {
				av->ModActorValue(RE::ActorValue::kStaminaRate, g_cut - want);
				g_cut = want;
			}
		}
		void HorseRegen(RE::Actor* pc, bool a_slow) {
			auto* horse = Horse();
			if (!horse) return;
			float want = kHorseRegen;
			if (a_slow) {
				float hm = horse->AsActorValueOwner()->GetActorValue(RE::ActorValue::kStaminaRateMult);
				if (!(hm > 0.0f)) hm = 100.0f;
				auto* av = pc->AsActorValueOwner();
				want = av->GetActorValue(RE::ActorValue::kStaminaRate) * av->GetActorValue(RE::ActorValue::kStaminaRateMult) / hm;
				if (!(want >= 0.0f)) want = 0.0f;
			} else if (!pc->IsInCombat())
				return;  // got off out of combat: it stays slow
			auto* hav = horse->AsActorValueOwner();
			if (hav->GetBaseActorValue(RE::ActorValue::kStaminaRate) != want) hav->SetBaseActorValue(RE::ActorValue::kStaminaRate, want);
		}
		void Level(RE::Actor* pc) {
			const bool cutOn = (g_state == 1 || g_state == 2) && g_clock >= g_burstUntil;
			SetCut(pc, cutOn);
			HorseRegen(pc, g_state == 2 && cutOn);
		}
		void Refresh(RE::Actor* pc) {
			if (g_state == 2) ApplyRide();
			else Apply(pc, g_state == 1);
			Level(pc);
		}
		void Drain(RE::Actor* pc) {  // stamina lost since the last check, topped up to a full bar per "sprintseconds"
			auto* av = pc->AsActorValueOwner();
			float cur = av->GetActorValue(RE::ActorValue::kStamina);
			if (g_lastSt >= 0.0f) {
				const float dt = static_cast<float>((std::min)(g_clock - g_lastT, 0.5));
				const float secs = (std::max)(1.0f, g_cfg.sprint + Bonus(0));
				const float extra = MaxAV(pc, RE::ActorValue::kStamina) * dt / secs - (g_lastSt - cur);
				if (extra > 0.0f && cur > 0.0f) {
					av->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kStamina, -extra);
					cur = av->GetActorValue(RE::ActorValue::kStamina);
				}
			}
			g_lastSt = cur;
			g_lastT = g_clock;
		}
	}

	void Init() {
		g_on = IniOn("Pace");
		logger::info("Wanderer's Pace (native): {}", g_on ? "on" : "off");
		if (!g_on) return;
		auto* gs = RE::GameSettingCollection::GetSingleton();
		for (int i = 0; i < 6; ++i) {
			g_set[i] = gs ? gs->GetSetting(kNames[i]) : nullptr;
			g_normal[i] = g_set[i] ? g_set[i]->GetFloat() : 0.0f;
		}
		g_burst = Lookup<RE::SpellItem>(0x805, "WanderersPace.esp");
		g_burstLong = Lookup<RE::SpellItem>(0x806, "WanderersPace.esp");
		g_legs = Lookup<RE::TESGlobal>(0x819, "ClearedGround.esp");
		g_wolf = RE::TESForm::LookupByID<RE::TESRace>(0xCDD84);
		g_bear = Lookup<RE::TESRace>(0x1E17B, "Dragonborn.esm");
		logger::info("Pace: normal drain {} attack {}/{} bash {}/{} block {}; burst {} {}; legs {}", g_normal[0], g_normal[1], g_normal[2],
			g_normal[3], g_normal[4], g_normal[5], g_burst != nullptr, g_burstLong != nullptr, g_legs != nullptr);
		ModSink::Get()->Add([](std::string_view a_name, RE::TESForm*, float a_num) {
			if (a_name == "FLIP_WPC_Cut" && a_num != 0.0f)  // v6.0's cut, handed over once by WPC_PlayerAlias v7
				SKSE::GetTaskInterface()->AddTask([a_num] { g_cut += a_num; logger::info("Pace: took over the script's regen cut {}", a_num); });
		});
	}

	void OnGameLoaded() {
		if (!g_on) return;
		ReadJson();
		g_state = -1;
		g_burstUntil = 0;
		g_lastSt = -1.0f;
		g_last = Now();
	}

	void Tick() {
		if (!g_on) return;
		const double now = Now();
		double dt = now - g_last;
		g_last = now;
		if (dt < 0.0 || dt > 2.0) dt = 0.0;
		g_clock += dt;
		auto* pc = PC();
		if (!pc || !pc->Is3DLoaded()) return;
		const bool fight = pc->IsInCombat();
		const bool mount = pc->IsOnMount();
		const int st = fight ? 0 : mount ? 2 : Beast(pc) ? 3 : 1;
		if (st != g_state) {
			if (g_state == 0 && st == 1) {  // the fight just ended: Second Wind first
				const bool longer = Tier() >= 5;
				if (auto* sp = longer ? g_burstLong : g_burst)
					if (auto* mc = pc->GetMagicCaster(RE::MagicSystem::CastingSource::kInstant))
						mc->CastSpellImmediate(sp, false, pc, 1.0f, false, 0.0f, pc);
				g_burstUntil = g_clock + (longer ? 8.0 : 5.0);
			}
			if (mount) {
				RE::NiPointer<RE::Actor> h;
				if (pc->GetMount(h) && h) g_horse = h->GetHandle();
			}
			g_state = st;
			Refresh(pc);
			g_nextLevel = g_clock + 1.0;
		}
		if ((st == 1 || st == 2) && g_clock >= g_nextLevel) {  // a buff may have started or ended: keep the regen flat
			g_nextLevel = g_clock + 1.0;
			Level(pc);
		}
		if (st == 1 && pc->AsActorState()->IsSprinting()) {
			if (g_clock >= g_nextDrain) {
				g_nextDrain = g_clock + 0.1;
				Drain(pc);
			}
		} else
			g_lastSt = -1.0f;
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (g_on && a_intfc->OpenRecord('WPCE', 1)) a_intfc->WriteRecordData(g_cut);
	}
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length) {
		float v = 0.0f;
		if (a_length == sizeof(v) && a_intfc->ReadRecordData(v)) g_cut = v;
	}
	void Revert() {
		g_cut = 0.0f;
		g_state = -1;
		g_horse = {};
	}
}

// =====================================================================================================================
// Outfits (Work Uniforms v3). Shift+F2-F4 wear outfit 2-4, Shift+F1 your own clothes, Ctrl+F2-F4 edit (Ctrl+F1 is
// HDT-SMP's window). An outfit is a list of pieces you carry (base + custom name, so prefixed copies stay apart). They
// never leave your pack and one piece can be in several outfits. Pieces that belong to an outfit are hidden from item
// lists (their filterFlag set to 0), except while you edit one. Wearing one takes off only what sits in its slots
// (remembered, put back by Shift+F1) and equips its pieces, body piece first, then checks twice more that each is on.
// Editing: the outfit's pieces go into its pouch (Work Uniforms.esp, placed by WU_Main) so they show on that side;
// move armor in or out; when the menu closes the pouch is the outfit and everything comes back to you.
// =====================================================================================================================
namespace FlipOutfit {
	namespace {
		struct Key {
			RE::FormID id = 0;
			std::string name;  // custom name (prefix included), "" for a plain copy
			bool operator==(const Key&) const = default;
		};
		struct Inst {
			RE::TESBoundObject* obj = nullptr;
			RE::ExtraDataList* list = nullptr;
		};
		bool g_on = false;
		std::array<std::vector<Key>, 5> g_sets;  // 2..4
		std::vector<Key> g_replaced;              // what the outfit on now pushed off you
		int g_active = 1, g_editing = 0;
		std::array<RE::ObjectRefHandle, 5> g_pouch;
		bool g_shift = false, g_ctrl = false;
		std::mutex g_hideLock;
		std::vector<Key> g_hidden;  // for the menu thread
		RE::TESRace *g_wolf = nullptr, *g_vamp = nullptr;
		std::vector<Key> g_verify;
		int g_verifyLeft = 0;
		double g_verifyAt = 0, g_clock = 0, g_last = 0;

		std::string Name(int k) { return k == 1 ? "Your own clothes" : "Outfit " + std::to_string(k); }

		std::string CustomName(RE::ExtraDataList* l) {
			auto* x = l ? l->GetByType<RE::ExtraTextDisplayData>() : nullptr;
			if (!x || x->ownerInstance.get() != RE::ExtraTextDisplayData::DisplayDataType::kCustomName || !x->displayName.c_str()) return {};
			const std::string_view n = x->displayName.c_str();
			return std::string(n.substr(0, (std::min)(static_cast<std::size_t>(x->customNameLength), n.size())));
		}
		bool Worn(RE::ExtraDataList* l) { return l && (l->HasType(RE::ExtraDataType::kWorn) || l->HasType(RE::ExtraDataType::kWornLeft)); }
		std::uint32_t Slots(RE::TESBoundObject* a_obj) {
			auto* a = a_obj ? a_obj->As<RE::TESObjectARMO>() : nullptr;
			return a ? static_cast<std::uint32_t>(a->GetSlotMask()) : 0;
		}

		// every instance you carry: (base, list) per extra list, plus (base, nullptr) when plain copies are left over
		template <class F>
		void ForEachInst(RE::TESObjectREFR* a_ref, F&& a_fn) {
			auto inv = a_ref->GetInventory();
			for (auto& [obj, data] : inv) {
				auto& [count, entry] = data;
				if (!obj || count <= 0) continue;
				std::int32_t listed = 0;
				if (entry && entry->extraLists)
					for (auto* l : *entry->extraLists)
						if (l) {
							listed += l->GetCount();
							a_fn(obj, l);
						}
				if (count > listed) a_fn(obj, static_cast<RE::ExtraDataList*>(nullptr));
			}
		}

		Inst Find(const Key& k) {
			Inst exact, any;
			ForEachInst(PC(), [&](RE::TESBoundObject* o, RE::ExtraDataList* l) {
				if (o->GetFormID() != k.id) return;
				if (!any.obj) any = { o, l };
				if (!exact.obj && CustomName(l) == k.name) exact = { o, l };
			});
			return exact.obj ? exact : any;
		}
		bool InSet(int k, const Key& key) { return std::find(g_sets[k].begin(), g_sets[k].end(), key) != g_sets[k].end(); }

		void SetHidden() {
			std::vector<Key> h;
			if (!g_editing)
				for (int k = 2; k <= 4; ++k) h.insert(h.end(), g_sets[k].begin(), g_sets[k].end());
			std::lock_guard l(g_hideLock);
			g_hidden = std::move(h);
		}

		// item lists (inventory, barter, containers): an outfit piece gets filterFlag 0, which no tab shows
		void OnItem(RE::GFxMovieView*, RE::GFxValue* a_obj, RE::InventoryEntryData* a_item) {
			if (!a_obj || !a_item || !a_item->object) return;
			std::lock_guard l(g_hideLock);
			if (g_hidden.empty()) return;
			const auto id = a_item->object->GetFormID();
			std::string name;
			if (a_item->extraLists)
				for (auto* x : *a_item->extraLists)
					if (auto n = CustomName(x); !n.empty()) { name = std::move(n); break; }
			for (auto& k : g_hidden)
				if (k.id == id && k.name == name) {
					a_obj->SetMember("filterFlag", RE::GFxValue(0.0));
					return;
				}
		}

		void Equip(const Inst& a_in) {
			if (a_in.obj) RE::ActorEquipManager::GetSingleton()->EquipObject(PC(), a_in.obj, a_in.list, 1, nullptr, false, false, false, true);
		}
		void Unequip(const Inst& a_in) {
			if (a_in.obj) RE::ActorEquipManager::GetSingleton()->UnequipObject(PC(), a_in.obj, a_in.list, 1, nullptr, false, false, false, true);
		}
		// body piece first (a chest piece put on after the rest could get dropped), then the rest; checked again later
		void Dress(const std::vector<Key>& a_keys) {
			for (const int body : { 1, 0 })
				for (auto& k : a_keys)
					if (auto in = Find(k); in.obj && ((Slots(in.obj) & 0x4) != 0) == (body == 1) && !Worn(in.list)) Equip(in);
			g_verify = a_keys;
			g_verifyLeft = 3;
			g_verifyAt = g_clock + 0.3;
		}

		void TakeOff(int k) {
			for (auto& key : g_sets[k])
				if (auto in = Find(key); in.obj && Worn(in.list)) Unequip(in);
		}
		void Restore() {
			auto back = std::move(g_replaced);
			g_replaced.clear();
			Dress(back);
		}
		void PutOn(int k) {
			std::uint32_t mask = 0;
			for (auto& key : g_sets[k])
				if (auto in = Find(key); in.obj) mask |= Slots(in.obj);
			std::vector<Inst> off;
			ForEachInst(PC(), [&](RE::TESBoundObject* o, RE::ExtraDataList* l) {
				if (Worn(l) && (Slots(o) & mask) && !InSet(k, { o->GetFormID(), CustomName(l) })) off.push_back({ o, l });
			});
			for (auto& in : off) {
				g_replaced.push_back({ in.obj->GetFormID(), CustomName(in.list) });
				Unequip(in);
			}
			Dress(g_sets[k]);
		}

		bool Wear(int n) {
			auto* pc = PC();
			if (!pc || g_editing) return false;
			if (n == g_active) {
				RE::DebugNotification(n == 1 ? "You're already in your own clothes" : (Name(n) + " is already on").c_str());
				return false;
			}
			if (n > 1 && g_sets[n].empty()) {
				RE::DebugNotification((Name(n) + " is empty: Ctrl+F" + std::to_string(n) + " to fill it").c_str());
				return false;
			}
			if (pc->IsInCombat()) {
				RE::DebugNotification("Not during a fight");
				return false;
			}
			if (auto* r = pc->GetRace(); r && (r == g_wolf || r == g_vamp)) return false;
			if (g_active > 1) {
				TakeOff(g_active);
				Restore();  // your own clothes first, so the next outfit takes off exactly what it covers
			}
			if (n > 1) PutOn(n);
			g_active = n;
			RE::DebugNotification(n == 1 ? "Back in your own clothes" : (Name(n) + " on").c_str());
			return true;
		}

		void Move(RE::TESObjectREFR* a_from, const Inst& a_in, RE::TESObjectREFR* a_to) {
			if (a_in.obj) a_from->RemoveItem(a_in.obj, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, a_in.list, a_to);
		}

		void Edit(int k) {
			auto* pc = PC();
			if (!pc || g_editing || k < 2 || k > 4) return;
			auto pouch = g_pouch[k].get();
			if (!pouch) {
				RE::DebugNotification("Outfit pouches aren't ready yet");
				return;
			}
			if (g_active > 1) {
				RE::DebugNotification("Back into your own clothes to sort your outfits");
				if (!Wear(1)) return;
			}
			g_editing = k;
			SetHidden();
			for (auto& key : g_sets[k])
				if (auto in = Find(key); in.obj) Move(pc, in, pouch.get());  // shown on the pouch's side
			pouch->ActivateRef(pc, 0, nullptr, 0, false);
		}

		// the pouch is the outfit now; everything in it comes back to you
		void Absorb(int k, bool a_note) {
			auto pouch = g_pouch[k].get();
			auto* pc = PC();
			if (!pouch || !pc) return;
			std::vector<Key> keys;
			std::vector<Inst> all;
			ForEachInst(pouch.get(), [&](RE::TESBoundObject* o, RE::ExtraDataList* l) {
				keys.push_back({ o->GetFormID(), CustomName(l) });
				all.push_back({ o, l });
			});
			if (all.empty() && !a_note) return;
			for (auto& in : all) pouch->RemoveItem(in.obj, in.list ? in.list->GetCount() : 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, in.list, pc);
			// anything still left (plain stacks): all of it
			auto left = pouch->GetInventory();
			for (auto& [obj, data] : left)
				if (obj && data.first > 0) pouch->RemoveItem(obj, data.first, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, pc);
			if (k >= 2) {
				g_sets[k] = std::move(keys);
				if (a_note)
					RE::DebugNotification(g_sets[k].empty() ? (Name(k) + " is empty").c_str()
					                                        : std::format("{}: {} piece(s). Shift+F{} to wear it", Name(k), g_sets[k].size(), k).c_str());
				else
					logger::info("Outfits: {} taken over from the old pouch ({} pieces)", Name(k), g_sets[k].size());
			}
		}

		// one piece per slot, armor / clothing / jewelry only
		void Check(RE::FormID a_base) {
			auto pouch = g_editing ? g_pouch[g_editing].get() : RE::NiPointer<RE::TESObjectREFR>{};
			auto* pc = PC();
			auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(a_base);
			if (!pouch || !pc || !obj) return;
			auto* a = obj->As<RE::TESObjectARMO>();
			const char* why = nullptr;
			if (!a || (a->GetFormFlags() & 0x4)) why = "Outfits take clothing, armor and jewelry only";
			else {
				std::int32_t same = 0;
				bool clash = false;
				for (auto& [o, c] : pouch->GetInventoryCounts()) {
					if (c <= 0) continue;
					if (o == obj) same += c;
					else if (Slots(o) & Slots(obj)) clash = true;
				}
				if (clash || same > 1) why = "This outfit already has something for that slot";
			}
			if (!why) return;
			std::vector<Inst> back;
			ForEachInst(pouch.get(), [&](RE::TESBoundObject* o, RE::ExtraDataList* l) { if (o == obj) back.push_back({ o, l }); });
			if (back.size() > 1 && a) back.erase(back.begin());  // a second copy: keep the first
			for (auto& in : back) pouch->RemoveItem(in.obj, in.list ? in.list->GetCount() : 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, in.list, pc);
			RE::DebugNotification(why);
		}

		class Sinks :
			public RE::BSTEventSink<RE::InputEvent*>,
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::TESContainerChangedEvent>
		{
		public:
			static Sinks* Get() { static Sinks x; return &x; }
			Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				if (!a_ev) return Ctl::kContinue;
				for (auto* ev = *a_ev; ev; ev = ev->next) {
					auto* b = ev->AsButtonEvent();
					if (!b || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard) continue;
					const auto code = b->GetIDCode();
					if (code == 42 || code == 54) g_shift = b->IsPressed();
					else if (code == 29 || code == 157) g_ctrl = b->IsPressed();
					else if (code >= 59 && code <= 62 && b->IsDown() && (g_shift || g_ctrl)) {
						auto* ui = RE::UI::GetSingleton();
						if (!ui || ui->GameIsPaused()) continue;
						const int n = static_cast<int>(code) - 58;
						if (g_shift) SKSE::GetTaskInterface()->AddTask([n] { Wear(n); });
						else if (n > 1) SKSE::GetTaskInterface()->AddTask([n] { Edit(n); });
					}
				}
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (e && !e->opening && e->menuName == RE::ContainerMenu::MENU_NAME)
					SKSE::GetTaskInterface()->AddTask([] {
						if (!g_editing) return;
						const int k = g_editing;
						g_editing = 0;
						Absorb(k, true);
						SetHidden();
					});
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (!e || e->oldContainer != 0x14 || !e->newContainer || e->itemCount <= 0) return Ctl::kContinue;
				const auto to = e->newContainer;
				const auto base = e->baseObj;
				SKSE::GetTaskInterface()->AddTask([to, base] {
					if (!g_editing) return;
					auto pouch = g_pouch[g_editing].get();
					if (pouch && pouch->GetFormID() == to) Check(base);
				});
				return Ctl::kContinue;
			}
		};

		void WriteKeys(SKSE::SerializationInterface* a_intfc, const std::vector<Key>& a_keys) {
			const auto n = static_cast<std::uint32_t>(a_keys.size());
			a_intfc->WriteRecordData(n);
			for (auto& k : a_keys) {
				const auto len = static_cast<std::uint16_t>((std::min)(k.name.size(), std::size_t{ 512 }));
				a_intfc->WriteRecordData(k.id);
				a_intfc->WriteRecordData(len);
				if (len) a_intfc->WriteRecordData(k.name.data(), len);
			}
		}
		bool ReadKeys(SKSE::SerializationInterface* a_intfc, std::vector<Key>& a_keys) {
			std::uint32_t n = 0;
			if (!a_intfc->ReadRecordData(n) || n > 4096) return false;
			a_keys.clear();
			for (std::uint32_t i = 0; i < n; ++i) {
				Key k;
				std::uint16_t len = 0;
				if (!a_intfc->ReadRecordData(k.id) || !a_intfc->ReadRecordData(len) || len > 512) return false;
				k.name.resize(len);
				if (len && !a_intfc->ReadRecordData(k.name.data(), len)) return false;
				RE::FormID now = 0;
				if (a_intfc->ResolveFormID(k.id, now)) {
					k.id = now;
					a_keys.push_back(std::move(k));
				}
			}
			return true;
		}
	}

	void Init() {
		g_on = IniOn("Outfits");
		logger::info("Outfits (native): {}", g_on ? "on" : "off");
		if (!g_on) return;
		g_wolf = RE::TESForm::LookupByID<RE::TESRace>(0xCDD84);
		g_vamp = Lookup<RE::TESRace>(0x283A, "Dawnguard.esm");
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Sinks::Get()));
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sinks::Get());
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
		SKSE::GetScaleformInterface()->Register(OnItem);
		ModSink::Get()->Add([](std::string_view a_name, RE::TESForm* a_sender, float a_num) {
			if (a_name != "FLIP_WU_Pouch") return;  // WU_Main v3, every load: pouch k (1-4)
			auto* ref = a_sender->As<RE::TESObjectREFR>();
			const int k = static_cast<int>(a_num);
			if (!ref || k < 1 || k > 4) return;
			const auto h = ref->GetHandle();
			SKSE::GetTaskInterface()->AddTask([h, k] {
				g_pouch[k] = h;
				if (!g_editing) {  // something in it outside an edit: v2's outfit (or an edit a crash cut short)
					Absorb(k, false);
					SetHidden();
				}
			});
		});
	}

	void OnGameLoaded() {
		if (!g_on) return;
		g_editing = 0;
		g_shift = g_ctrl = false;
		g_verifyLeft = 0;
		g_last = Now();
		SetHidden();
	}

	void Tick() {
		if (!g_on) return;
		const double now = Now();
		double dt = now - g_last;
		g_last = now;
		if (dt < 0.0 || dt > 2.0) dt = 0.0;
		g_clock += dt;
		if (g_verifyLeft <= 0 || g_clock < g_verifyAt) return;
		int missing = 0;
		for (auto& k : g_verify)
			if (auto in = Find(k); in.obj && !Worn(in.list)) {
				++missing;
				Equip(in);
				if (g_verifyLeft == 1) logger::info("Outfits: {} {:08X} still not on after 3 tries", k.name, k.id);
			}
		if (missing == 0 || --g_verifyLeft <= 0) {
			g_verifyLeft = 0;
			g_verify.clear();
		} else
			g_verifyAt = g_clock + 0.3;
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (!g_on || !a_intfc->OpenRecord('WUOS', 1)) return;
		const std::int32_t active = g_active;
		a_intfc->WriteRecordData(active);
		for (int k = 2; k <= 4; ++k) WriteKeys(a_intfc, g_sets[k]);
		WriteKeys(a_intfc, g_replaced);
	}
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t) {
		std::int32_t active = 1;
		if (!a_intfc->ReadRecordData(active)) return;
		g_active = std::clamp(active, 1, 4);
		for (int k = 2; k <= 4; ++k)
			if (!ReadKeys(a_intfc, g_sets[k])) return;
		ReadKeys(a_intfc, g_replaced);
	}
	void Revert() {
		for (auto& s : g_sets) s.clear();
		g_replaced.clear();
		g_active = 1;
		g_editing = 0;
		for (auto& p : g_pouch) p = {};
		SetHidden();
	}
}

// =====================================================================================================================
// Favorites (instead of Persistent Favorites.dll). After any item menu closes, what you carry favorited is remembered by
// base item with its mark: 0xFF a plain favorite (yellow star), 0xFA "important" (red star, Double Favorite As
// Important), 0-7 a hotkey slot. Carried and not favorited any more = forgotten. When an item comes back to you without a
// mark, it gets the remembered one (the hotkey slot only if nothing else holds it). Runs on the main thread (PF walked
// the inventory on the menu thread, which is what crashed). Cosave 'FAVS'.
// ponytail: an item un-favorited and given away in the same menu visit is still remembered.
// =====================================================================================================================
namespace FlipFav {
	namespace {
		bool g_on = false;
		std::unordered_map<RE::FormID, std::uint8_t> g_marks;

		std::optional<std::uint8_t> MarkOf(RE::InventoryEntryData* e) {
			if (e && e->extraLists)
				for (auto* l : *e->extraLists)
					if (auto* h = l ? l->GetByType<RE::ExtraHotkey>() : nullptr) return static_cast<std::uint8_t>(h->hotkey.underlying());
			return std::nullopt;
		}

		// An item that left and came back (outfit pouch, a container, dropped and picked up) is favorited again the
		// way it was. If something else favorites it first as a plain favorite (yellow), an important one (red, 0xFA)
		// or a slot is put back over that; it is checked again 1 s and 3 s later, and a menu-close Sync within 15 s
		// of the return does not save such a downgrade.
		std::unordered_map<RE::FormID, double> g_back;  // returned lately -> when

		void Refav(RE::FormID a_id, bool a_liftOnly = false) {
			const auto it = g_marks.find(a_id);
			auto* pc = PC();
			auto* ch = pc ? pc->GetInventoryChanges() : nullptr;
			if (it == g_marks.end() || !ch || !ch->entryList) return;
			RE::InventoryEntryData* entry = nullptr;
			bool slotTaken = false;
			const std::uint8_t want = it->second;
			for (auto* e : *ch->entryList) {
				if (!e || !e->object) continue;
				if (e->object->GetFormID() == a_id) entry = e;
				else if (auto m = MarkOf(e); m && *m == want) slotTaken = true;
			}
			if (!entry) return;
			const auto have = MarkOf(entry);
			if (have && (*have == want || *have != 0xFF)) return;  // already right, or marked some other way on purpose
			if (!have) {
				if (a_liftOnly) return;  // unfavorited since: leave it
				RE::ExtraDataList* first = nullptr;
				if (entry->extraLists)
					for (auto* l : *entry->extraLists)
						if (l) { first = l; break; }
				ch->SetFavorite(entry, first);
			}
			if (want == 0xFF || (want < 8 && slotTaken)) return;
			if (entry->extraLists)
				for (auto* l : *entry->extraLists)
					if (auto* h = l ? l->GetByType<RE::ExtraHotkey>() : nullptr) {
						h->hotkey = static_cast<RE::ExtraHotkey::Hotkey>(want);
						break;
					}
		}

		void Sync() {
			auto* pc = PC();
			auto* ch = pc ? pc->GetInventoryChanges() : nullptr;
			if (!ch || !ch->entryList) return;
			const double now = Now();
			std::erase_if(g_back, [now](const auto& b) { return now - b.second > 15.0; });
			const auto counts = pc->GetInventoryCounts();
			for (auto* e : *ch->entryList) {
				if (!e || !e->object) continue;
				const auto id = e->object->GetFormID();
				if (auto m = MarkOf(e)) {
					const auto old = g_marks.find(id);
					if (*m == 0xFF && old != g_marks.end() && old->second != 0xFF && g_back.contains(id)) {
						Refav(id, true);  // came back as a plain favorite: put the red star / slot back, keep the record
						continue;
					}
					g_marks[id] = *m;
				} else if (auto it = counts.find(e->object); it != counts.end() && it->second > 0)
					g_marks.erase(id);
			}
		}

		void Later(RE::FormID a_id) {
			std::thread([a_id] {
				for (int s : { 1, 2 }) {  // at +1 s and +3 s
					std::this_thread::sleep_for(std::chrono::seconds(s));
					SKSE::GetTaskInterface()->AddTask([a_id] { Refav(a_id, true); });
				}
			}).detach();
		}

		class Sinks :
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::TESContainerChangedEvent>
		{
		public:
			static Sinks* Get() { static Sinks x; return &x; }
			Ctl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (e && !e->opening &&
					(e->menuName == RE::InventoryMenu::MENU_NAME || e->menuName == RE::ContainerMenu::MENU_NAME ||
						e->menuName == RE::BarterMenu::MENU_NAME || e->menuName == RE::FavoritesMenu::MENU_NAME || e->menuName == RE::GiftMenu::MENU_NAME))
					SKSE::GetTaskInterface()->AddTask([] { Sync(); });
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (e && e->newContainer == 0x14 && e->itemCount > 0) {
					const auto id = e->baseObj;
					SKSE::GetTaskInterface()->AddTask([id] {  // main thread: g_marks / g_back are only touched there
						if (!g_marks.contains(id)) return;
						g_back[id] = Now();
						Refav(id);
						Later(id);
					});
				}
				return Ctl::kContinue;
			}
		};
	}

	void Init() {
		g_on = IniOn("Favorites");
		logger::info("Persistent favorites (native): {}", g_on ? "on" : "off");
		if (!g_on) return;
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sinks::Get());
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
	}
	void OnGameLoaded() {
		if (g_on) SKSE::GetTaskInterface()->AddTask([] { Sync(); });
	}
	void Save(SKSE::SerializationInterface* a_intfc) {
		if (!g_on || !a_intfc->OpenRecord('FAVS', 1)) return;
		const auto n = static_cast<std::uint32_t>(g_marks.size());
		a_intfc->WriteRecordData(n);
		for (auto& [id, m] : g_marks) {
			a_intfc->WriteRecordData(id);
			a_intfc->WriteRecordData(m);
		}
	}
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t) {
		std::uint32_t n = 0;
		if (!a_intfc->ReadRecordData(n) || n > 100000) return;
		for (std::uint32_t i = 0; i < n; ++i) {
			RE::FormID id = 0, now = 0;
			std::uint8_t m = 0;
			if (!a_intfc->ReadRecordData(id) || !a_intfc->ReadRecordData(m)) return;
			if (a_intfc->ResolveFormID(id, now)) g_marks[now] = m;
		}
	}
	void Revert() { g_marks.clear(); }
}
