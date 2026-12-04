#undef GetObject
#include "Prefix.h"
#include <cstring>
#include <chrono>
#include <format>
#include <random>
#include <span>
#include "SimpleIni.h"
#include "Utility.h"

// FLIP prefixes. No Papyrus. The prefix is the first word of the item's custom
// name; "rolled, no prefix" = a custom name equal to the base name.
namespace Prefix {
	namespace {
		struct Mod {
			const char* name;
			float weight;
			float dmg, spec, stag;                        // weapons: % damage, crit % (blades, bows) or pen (blunt, x4 %), % stagger
			float armor, mag, hp, st, mreg, hreg, sreg;   // wearables: flat armor / magicka / health / stamina, % regen
		};

		constexpr float kNoneWeight = 20.0f;

		constexpr Mod kWeapon[] = {
			{ "Damaged", 6, -15, 0, 0 },
			{ "Shoddy", 6, -10, 0, -15 },
			{ "Weak", 6, 0, 0, -20 },
			{ "Dull", 5, -8, 0, -5 },
			{ "Hurtful", 8, 8, 0, 0 },
			{ "Keen", 8, 0, 5, 0 },
			{ "Strong", 8, 0, 0, 15 },
			{ "Savage", 7, 10, 0, 10 },
			{ "Zealous", 6, 0, 8, 0 },
			{ "Forceful", 6, 5, 0, 15 },
			{ "Masterful", 4, 10, 4, 10 },
			{ "Deadly", 3, 12, 6, 0 },
			{ "Demonic", 2, 15, 6, 0 },
			{ "Godly", 1.5f, 15, 6, 15 },
			{ "Mythic", 1, 18, 8, 20 },
		};

		constexpr Mod kWear[] = {
			{ "Worn", 6, 0, 0, 0, -4 },
			{ "Frail", 5, 0, 0, 0, 0, 0, -10 },
			{ "Hard", 10, 0, 0, 0, 4 },
			{ "Guarding", 8, 0, 0, 0, 8 },
			{ "Armored", 5, 0, 0, 0, 12 },
			{ "Warding", 3, 0, 0, 0, 16 },
			{ "Arcane", 8, 0, 0, 0, 0, 20 },
			{ "Mystic", 6, 0, 0, 0, 0, 0, 0, 0, 15 },
			{ "Hearty", 8, 0, 0, 0, 0, 0, 15 },
			{ "Vital", 6, 0, 0, 0, 0, 0, 0, 0, 0, 15 },
			{ "Brisk", 8, 0, 0, 0, 0, 0, 0, 15, 0, 0, 10 },
			{ "Sage", 3, 0, 0, 0, 0, 25, 0, 0, 10 },
			{ "Stalwart", 3, 0, 0, 0, 8, 0, 15 },
			{ "Exalted", 1, 0, 0, 0, 10, 15, 15, 15 },
		};

		struct Gem { const char* name; int tier; };
		constexpr Gem kGems[] = {
			{ "Garnet", 0 }, { "Amethyst", 0 },
			{ "Flawless Garnet", 1 }, { "Flawless Amethyst", 1 },
			{ "Sapphire", 2 }, { "Ruby", 2 },
			{ "Flawless Sapphire", 3 }, { "Flawless Ruby", 3 }, { "Emerald", 3 },
			{ "Flawless Emerald", 4 }, { "Diamond", 4 }, { "Flawless Diamond", 4 },
		};
		constexpr const char* kTierGem[] = { "Garnet or Amethyst", "Flawless Garnet or Amethyst", "Sapphire or Ruby",
			"Flawless Sapphire, Flawless Ruby or Emerald", "Flawless Emerald or Diamond" };

		// player bonus slots
		constexpr RE::ActorValue kAV[] = { RE::ActorValue::kDamageResist, RE::ActorValue::kMagicka, RE::ActorValue::kHealth,
			RE::ActorValue::kStamina, RE::ActorValue::kMagickaRateMult, RE::ActorValue::kHealRateMult, RE::ActorValue::kStaminaRateMult };
		constexpr std::size_t kSlots = std::size(kAV);
		std::array<float, kSlots> g_applied{};

		bool g_enabled = true;
		std::uint32_t g_key = 34;  // G
		bool g_nearBench = false;
		float g_armorScale = 0.12f;
		float g_armorCap = 80.0f;

		enum class Kind { kNone, kBlade, kBlunt, kRanged, kWear };

		std::mt19937& Rng() {
			static std::mt19937 rng{ std::random_device{}() };
			return rng;
		}
		bool Chance(float p) { return std::uniform_real_distribution<float>(0.0f, 1.0f)(Rng()) < p; }

		Kind KindOf(const RE::TESForm* a_form) {
			if (!a_form) return Kind::kNone;
			if (auto* w = a_form->As<RE::TESObjectWEAP>()) {
				if (w->IsBound() || w->IsStaff() || w->IsHandToHandMelee() || !w->GetPlayable()) return Kind::kNone;
				switch (w->GetWeaponType()) {
				case RE::WEAPON_TYPE::kBow:
				case RE::WEAPON_TYPE::kCrossbow:
					return Kind::kRanged;
				case RE::WEAPON_TYPE::kOneHandMace:
					return Kind::kBlunt;
				case RE::WEAPON_TYPE::kTwoHandAxe: {
					auto* kw = Utility::GetSingleton()->keywordWarhammer;
					return kw && w->HasKeyword(kw) ? Kind::kBlunt : Kind::kBlade;
				}
				default:
					return Kind::kBlade;
				}
			}
			if (auto* a = a_form->As<RE::TESObjectARMO>())
				return a->GetPlayable() ? Kind::kWear : Kind::kNone;
			return Kind::kNone;
		}

		std::span<const Mod> TableOf(Kind k) {
			if (k == Kind::kWear) return kWear;
			return kWeapon;
		}

		RE::ExtraTextDisplayData* Text(RE::ExtraDataList* l) { return l ? l->GetByType<RE::ExtraTextDisplayData>() : nullptr; }

		bool IsCustom(const RE::ExtraTextDisplayData* x) {
			return x && x->ownerInstance.get() == RE::ExtraTextDisplayData::DisplayDataType::kCustomName;
		}

		// custom name without the temper suffix
		std::string_view CustomName(const RE::ExtraTextDisplayData* x) {
			std::string_view n = x->displayName.c_str() ? x->displayName.c_str() : "";
			return n.substr(0, (std::min)(static_cast<std::size_t>(x->customNameLength), n.size()));
		}

		// already rolled, or a quest name we must not touch
		bool Rolled(RE::ExtraDataList* l) {
			auto* x = Text(l);
			return x && (IsCustom(x) || x->displayNameText || x->ownerQuest);
		}

		const Mod* FindMod(Kind k, std::string_view a_name) {
			const auto sp = a_name.find(' ');
			if (sp == std::string_view::npos) return nullptr;
			const auto word = a_name.substr(0, sp);
			for (auto& m : TableOf(k))
				if (word == m.name) return &m;
			return nullptr;
		}

		// ponytail: a base name that itself starts with a prefix word ("Hard ...") reads as that prefix
		const Mod* ModOf(Kind k, RE::ExtraDataList* l) {
			auto* x = Text(l);
			return IsCustom(x) ? FindMod(k, CustomName(x)) : nullptr;
		}

		void SetMod(RE::TESBoundObject* a_obj, RE::ExtraDataList* l, Kind k, const Mod* m) {
			auto* x = Text(l);
			if (x && (x->displayNameText || x->ownerQuest)) return;

			std::string base = a_obj->GetName();
			if (IsCustom(x)) {
				std::string_view cur = CustomName(x);
				if (auto* old = FindMod(k, cur)) cur.remove_prefix(std::strlen(old->name) + 1);
				if (!cur.empty()) base = cur;
			}
			const std::string name = m ? std::string(m->name) + " " + base : base;

			if (x)
				x->SetName(name.c_str());
			else
				l->Add(new RE::ExtraTextDisplayData(name.c_str()));
		}

		const Mod* Pick(Kind k, bool a_allowNone, const Mod* a_avoid) {
			auto table = TableOf(k);
			float total = a_allowNone ? kNoneWeight : 0.0f;
			for (auto& m : table)
				if (&m != a_avoid) total += m.weight;
			float r = std::uniform_real_distribution<float>(0.0f, total)(Rng());
			for (auto& m : table) {
				if (&m == a_avoid) continue;
				if ((r -= m.weight) < 0.0f) return &m;
			}
			return a_allowNone ? nullptr : &table[0];
		}

		// --- stacks ------------------------------------------------------------------
		RE::ExtraDataList* ConstructList(void* a_this) {
			using func_t = decltype(&ConstructList);
			REL::Relocation<func_t> func{ RELOCATION_ID(11437, 11583) };
			return func(a_this);
		}

		RE::ExtraDataList* NewList() {
			auto* mem = RE::MemoryManager::GetSingleton()->Allocate(0x20, 0, false);
			return mem ? ConstructList(mem) : nullptr;
		}

		// ponytail: a split-off copy keeps owner (stolen flag) and temper only
		RE::ExtraDataList* CloneList(RE::ExtraDataList* a_src) {
			auto* l = NewList();
			if (!l) return nullptr;
			if (auto* owner = a_src->GetOwner()) l->SetOwner(owner);
			if (auto* h = a_src->GetByType<RE::ExtraHealth>()) l->Add(new RE::ExtraHealth(h->health));
			return l;
		}

		bool IsWornList(RE::ExtraDataList* l) {
			return l && (l->HasType(RE::ExtraDataType::kWorn) || l->HasType(RE::ExtraDataType::kWornLeft));
		}

		// the list of the instance in that hand (falls back to the first prefixed list)
		RE::ExtraDataList* HandList(RE::InventoryEntryData* a_entry, bool a_left) {
			if (!a_entry || !a_entry->extraLists) return nullptr;
			RE::ExtraDataList* any = nullptr;
			for (auto* l : *a_entry->extraLists) {
				if (!l) continue;
				if (l->HasType(a_left ? RE::ExtraDataType::kWornLeft : RE::ExtraDataType::kWorn)) return l;
				if (!any && IsCustom(Text(l))) any = l;
			}
			return any;
		}

		template <class F>
		void ForEachWorn(RE::Actor* a_actor, F&& a_fn) {
			auto* changes = a_actor ? a_actor->GetInventoryChanges() : nullptr;
			if (!changes || !changes->entryList) return;
			for (auto* entry : *changes->entryList) {
				if (!entry || !entry->object || !entry->extraLists || !entry->object->IsArmor()) continue;
				for (auto* l : *entry->extraLists)
					if (IsWornList(l)) a_fn(entry->object, l);
			}
		}

		// --- player bonuses (actor values, saved in our cosave record) ------------------
		void Recalc() {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) return;
			std::array<float, kSlots> want{};
			if (g_enabled) {
				ForEachWorn(pc, [&](RE::TESBoundObject*, RE::ExtraDataList* l) {
					if (auto* m = ModOf(Kind::kWear, l)) {
						const float v[kSlots] = { m->armor, m->mag, m->hp, m->st, m->mreg, m->hreg, m->sreg };
						for (std::size_t i = 0; i < kSlots; ++i) want[i] += v[i];
					}
				});
			}
			auto* av = pc->AsActorValueOwner();
			for (std::size_t i = 0; i < kSlots; ++i) {
				const float d = want[i] - g_applied[i];
				if (std::abs(d) > 0.0001f) av->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, kAV[i], d);  // vfunc 06 = adds to that modifier
			}
			g_applied = want;
		}

		// --- hits ------------------------------------------------------------------------
		float Reduction(float a_armor) { return std::clamp(a_armor * g_armorScale / 100.0f, 0.0f, g_armorCap / 100.0f); }

		void OnHit(RE::HitData* a_hit, RE::Actor* a_target, RE::InventoryEntryData* a_weap, bool a_left) {
			if (!g_enabled || !a_hit || !a_target) return;
			float mult = 1.0f;
			float pen = 0.0f;

			if (a_weap && a_weap->object) {
				const Kind k = KindOf(a_weap->object);
				if (k != Kind::kNone && k != Kind::kWear) {
					if (auto* m = ModOf(k, HandList(a_weap, a_left))) {
						mult *= 1.0f + m->dmg / 100.0f;
						a_hit->stagger *= (std::max)(0.0f, 1.0f + m->stag / 100.0f);
						if (k == Kind::kBlunt)
							pen = m->spec * 4.0f / 100.0f;
						else if (m->spec > 0.0f && !a_hit->flags.any(RE::HitData::Flag::kPredictDamage) && Chance(m->spec / 100.0f)) {
							mult *= 1.5f;
							a_hit->flags.set(RE::HitData::Flag::kCritical);
						}
					}
				}
			}

			// NPC armor prefixes act here; the player's are already an actor value
			float bonus = 0.0f;
			if (!a_target->IsPlayerRef())
				ForEachWorn(a_target, [&](RE::TESBoundObject*, RE::ExtraDataList* l) {
					if (auto* m = ModOf(Kind::kWear, l)) bonus += m->armor;
				});

			if (pen > 0.0f || bonus != 0.0f) {
				// ponytail: armor = CalcArmorRating + DamageResist; if the game already folds one into the other, pen runs a bit strong
				const float armor = a_target->CalcArmorRating() + a_target->AsActorValueOwner()->GetActorValue(RE::ActorValue::kDamageResist);
				const float keep = 1.0f - Reduction(armor);
				if (keep > 0.001f) mult *= (1.0f - Reduction((std::max)(0.0f, (armor + bonus) * (1.0f - pen)))) / keep;
			}

			// shield prefix armor also counts as % blocked while blocking
			// ponytail: applies to any hit while blocking, even from behind
			if (a_target->IsBlocking()) {
				auto* left = a_target->GetEquippedEntryData(true);
				auto* arm = left && left->object ? left->object->As<RE::TESObjectARMO>() : nullptr;
				if (arm && arm->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kShield))
					if (auto* m = ModOf(Kind::kWear, HandList(left, true)); m && m->armor > 0.0f)
						mult *= 1.0f - (std::min)(m->armor, 50.0f) / 100.0f;
			}

			a_hit->totalDamage *= mult;
		}

		// HitData::Populate call sites (AE 1.6.1170, checked in the exe: all five call the same function)
		template <std::size_t I>
		struct PopulateHook {
			static void thunk(RE::HitData* a_hit, RE::Actor* a_aggressor, RE::Actor* a_target, RE::InventoryEntryData* a_weapon, bool a_left) {
				func(a_hit, a_aggressor, a_target, a_weapon, a_left);
				OnHit(a_hit, a_target, a_weapon, a_left);  // callers write the 5th arg (isLeftHand) at [rsp+20]
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install(REL::ID a_id, std::ptrdiff_t a_off) {
				REL::Relocation<std::uintptr_t> site{ a_id, a_off };
				if (*reinterpret_cast<std::uint8_t*>(site.address()) != 0xE8) {
					logger::warn("Prefixes: hit site {} +{:X} is not a call, skipped", a_id.id(), a_off);
					return;
				}
				func = SKSE::GetTrampoline().write_call<5>(site.address(), thunk);
			}
		};

		// Ranged hits fill HitData through a second function (AE 44002, called from 38627 / 44123 / 44204) that
		// gets a projectile, not the weapon entry: use the shooter's right-hand entry when the hit weapon is a bow.
		template <std::size_t I>
		struct RangedHook {
			static void thunk(RE::HitData* a_hit, void* a_2, void* a_3, void* a_4, void* a_5) {
				func(a_hit, a_2, a_3, a_4, a_5);
				if (!a_hit || !a_hit->weapon || !(a_hit->weapon->IsBow() || a_hit->weapon->IsCrossbow())) return;
				auto aggressor = a_hit->aggressor.get();
				auto target = a_hit->target.get();
				if (aggressor && target) OnHit(a_hit, target.get(), aggressor->GetEquippedEntryData(false), false);
			}
			static inline REL::Relocation<decltype(thunk)> func;

			static void Install(REL::ID a_id, std::ptrdiff_t a_off) {
				REL::Relocation<std::uintptr_t> site{ a_id, a_off };
				if (*reinterpret_cast<std::uint8_t*>(site.address()) != 0xE8) {
					logger::warn("Prefixes: ranged site {} +{:X} is not a call, skipped", a_id.id(), a_off);
					return;
				}
				func = SKSE::GetTrampoline().write_call<5>(site.address(), thunk);
			}
		};

		// --- menus -----------------------------------------------------------------------
		void RollVendor(RE::Actor* a_vendor) {
			if (!a_vendor) return;
			RollInventory(a_vendor);
			if (auto* faction = a_vendor->GetVendorFaction(); faction && faction->vendorData.merchantContainer)
				RollInventory(faction->vendorData.merchantContainer);
		}

		struct ContainerMenuHook {
			static RE::UI_MESSAGE_RESULTS thunk(RE::ContainerMenu* a_menu, RE::UIMessage& a_msg) {
				if (g_enabled && a_msg.type.get() == RE::UI_MESSAGE_TYPE::kShow)
					if (auto ref = RE::TESObjectREFR::LookupByHandle(RE::ContainerMenu::GetTargetRefHandle()); ref && !ref->IsPlayerRef())
						RollInventory(ref.get());
				return func(a_menu, a_msg);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		struct BarterMenuHook {
			static RE::UI_MESSAGE_RESULTS thunk(RE::BarterMenu* a_menu, RE::UIMessage& a_msg) {
				if (g_enabled && a_msg.type.get() == RE::UI_MESSAGE_TYPE::kShow)
					if (auto ref = RE::TESObjectREFR::LookupByHandle(RE::BarterMenu::GetTargetRefHandle()); ref)
						RollVendor(ref->As<RE::Actor>());
				return func(a_menu, a_msg);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		bool NearBench() {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto* tes = RE::TES::GetSingleton();
			if (!pc || !tes) return false;
			bool found = false;
			tes->ForEachReferenceInRange(pc, 400.0f, [&](RE::TESObjectREFR* a_ref) {
				auto* base = a_ref ? a_ref->GetBaseObject() : nullptr;
				auto* furn = base ? base->As<RE::TESFurniture>() : nullptr;
				if (furn) {
					using BT = RE::TESFurniture::WorkBenchData::BenchType;
					const auto bt = furn->workBenchData.benchType.get();
					const bool smith = bt == BT::kSmithingWeapon || bt == BT::kSmithingArmor ||
						(bt == BT::kCreateObject && furn->workBenchData.usesSkill.get() == RE::ActorValue::kSmithing);
					if (smith) {
						found = true;
						return RE::BSContainer::ForEachResult::kStop;
					}
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			return found;
		}

		void Note(const std::string& a_msg, const char* a_sound = nullptr) { RE::DebugNotification(a_msg.c_str(), a_sound); }

		int TierOf(const RE::TESBoundObject* a_obj) {
			const auto v = a_obj->GetGoldValue();
			return v < 100 ? 0 : v < 300 ? 1 : v < 700 ? 2 : v < 1500 ? 3 : 4;
		}

		RE::TESBoundObject* FindGem(RE::PlayerCharacter* a_pc, int a_tier) {
			RE::TESBoundObject* best = nullptr;
			int bestTier = 99;
			for (auto& [obj, data] : a_pc->GetInventory([](RE::TESBoundObject& a_obj) { return a_obj.Is(RE::FormType::Misc); })) {
				if (data.first <= 0) continue;
				const std::string_view name = obj->GetName();
				for (auto& g : kGems)
					if (name == g.name && g.tier >= a_tier && g.tier < bestTier) {
						best = obj;
						bestTier = g.tier;
					}
			}
			return best;
		}

		std::string Describe(Kind k, const Mod* m) {
			std::string s;
			auto add = [&](float v, const char* what, bool pct) {
				if (v == 0.0f) return;
				if (!s.empty()) s += ", ";
				s += std::format("{:+g}{} {}", v, pct ? "%" : "", what);
			};
			if (k == Kind::kWear) {
				add(m->armor, "armor", false);
				add(m->mag, "magicka", false);
				add(m->hp, "health", false);
				add(m->st, "stamina", false);
				add(m->mreg, "magicka regen", true);
				add(m->hreg, "health regen", true);
				add(m->sreg, "stamina regen", true);
			} else {
				add(m->dmg, "damage", true);
				add(k == Kind::kBlunt ? m->spec * 4.0f : m->spec, k == Kind::kBlunt ? "armor pierce" : "crit chance", true);
				add(m->stag, "stagger", true);
			}
			return s;
		}

		void Reforge() {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			auto menu = RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>();
			if (!pc || !menu || !menu->GetRuntimeData().itemList) return;
			auto* item = menu->GetRuntimeData().itemList->GetSelectedItem();
			auto* entry = item ? item->data.objDesc : nullptr;
			auto* obj = entry ? entry->GetObject() : nullptr;
			const Kind k = KindOf(obj);
			if (k == Kind::kNone) return;
			if (!g_nearBench) {
				Note("Reforge at a forge, grindstone or workbench.");
				return;
			}
			auto* list = entry->extraLists && !entry->extraLists->empty() ? entry->extraLists->front() : nullptr;
			if (!list || list->GetCount() > 1 || !Rolled(list)) {
				// ponytail: an unrolled stack gets split and rolled first; press again to reforge
				RollInventory(pc, obj);
				SKSE::GetTaskInterface()->AddUITask([] {
					if (auto m = RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>(); m && m->GetRuntimeData().itemList) m->GetRuntimeData().itemList->Update();
				});
				return;
			}
			if (auto* x = Text(list); (x && (x->displayNameText || x->ownerQuest)) || list->HasQuestObjectAlias()) {
				Note("Quest items can't be reforged.");
				return;
			}
			const int tier = TierOf(obj);
			auto* gem = FindGem(pc, tier);
			if (!gem) {
				Note(std::format("Reforging this needs a {} (or better).", kTierGem[tier]));
				return;
			}
			pc->RemoveItem(gem, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			const Mod* m = Pick(k, false, ModOf(k, list));
			SetMod(obj, list, k, m);
			Note(std::format("{}: {}", m->name, Describe(k, m)), "UIMenuOK");
			if (IsWornList(list)) Recalc();
			SKSE::GetTaskInterface()->AddUITask([] {
				if (auto m = RE::UI::GetSingleton()->GetMenu<RE::InventoryMenu>(); m && m->GetRuntimeData().itemList) m->GetRuntimeData().itemList->Update();
			});
		}

		// --- event sinks ---------------------------------------------------------------
		class Sinks :
			public RE::BSTEventSink<RE::TESContainerChangedEvent>,
			public RE::BSTEventSink<RE::TESEquipEvent>,
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			static Sinks* Get() {
				static Sinks s;
				return &s;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_ev, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (a_ev && a_ev->newContainer == 0x14 && a_ev->itemCount > 0) {
					auto* base = RE::TESForm::LookupByID(a_ev->baseObj);
					if (KindOf(base) != Kind::kNone) {
						const auto id = a_ev->baseObj;
						SKSE::GetTaskInterface()->AddTask([id] {
							auto* obj = RE::TESForm::LookupByID<RE::TESBoundObject>(id);
							if (!obj) return;
							RollInventory(RE::PlayerCharacter::GetSingleton(), obj);
							Recalc();
						});
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_ev, RE::BSTEventSource<RE::TESEquipEvent>*) override {
				if (a_ev && a_ev->actor && a_ev->actor->IsPlayerRef())
					SKSE::GetTaskInterface()->AddTask([] { Recalc(); });
				return RE::BSEventNotifyControl::kContinue;
			}

			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_ev, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (a_ev && a_ev->opening && a_ev->menuName == RE::InventoryMenu::MENU_NAME) {
					g_nearBench = NearBench();
					static auto last = std::chrono::steady_clock::time_point{};
					const auto now = std::chrono::steady_clock::now();
					if (g_nearBench && now - last > std::chrono::minutes(5)) {
						last = now;
						Note("Press G on gear to reforge it with a gem.");
					}
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				if (!a_ev) return RE::BSEventNotifyControl::kContinue;
				for (auto* e = *a_ev; e; e = e->next) {
					auto* b = e->AsButtonEvent();
					if (!b || !b->IsDown() || b->GetDevice() != RE::INPUT_DEVICE::kKeyboard || b->GetIDCode() != g_key) continue;
					if (RE::UI::GetSingleton()->IsMenuOpen(RE::InventoryMenu::MENU_NAME))
						SKSE::GetTaskInterface()->AddTask([] { Reforge(); });
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		// --- cosave ------------------------------------------------------------------------
		constexpr std::uint32_t kRecord = 'PAPL';

		void Save(SKSE::SerializationInterface* a_intfc) {
			if (a_intfc->OpenRecord(kRecord, 1)) a_intfc->WriteRecordData(g_applied.data(), sizeof(g_applied));
		}

		void Load(SKSE::SerializationInterface* a_intfc) {
			std::uint32_t type, version, length;
			while (a_intfc->GetNextRecordInfo(type, version, length))
				if (type == kRecord && length == sizeof(g_applied)) a_intfc->ReadRecordData(g_applied.data(), sizeof(g_applied));
		}

		void Revert(SKSE::SerializationInterface*) { g_applied = {}; }
	}

	bool Enabled() { return g_enabled; }

	void RegisterSerialization() {
		auto* s = SKSE::GetSerializationInterface();
		s->SetUniqueID('FPFX');
		s->SetSaveCallback(Save);
		s->SetLoadCallback(Load);
		s->SetRevertCallback(Revert);
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Prefixes.ini") >= 0) {
			g_enabled = ini.GetBoolValue("Prefixes", "Enabled", true);
			g_key = static_cast<std::uint32_t>(ini.GetLongValue("Prefixes", "ReforgeKey", 34));
		}
		if (auto* gmst = RE::GameSettingCollection::GetSingleton()) {
			if (auto* s = gmst->GetSetting("fArmorScalingFactor")) g_armorScale = s->GetFloat();
			if (auto* s = gmst->GetSetting("fMaxArmorRating")) g_armorCap = s->GetFloat();
		}
		logger::info("Prefixes: enabled {}, key {}, armor scale {} cap {}", g_enabled, g_key, g_armorScale, g_armorCap);

		// equip sink always runs so turning prefixes off removes old bonuses
		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESEquipEvent>(Sinks::Get());
		if (!g_enabled) return;

		RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sinks::Get());
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Sinks::Get()));

		ContainerMenuHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_ContainerMenu[0] }.write_vfunc(0x4, ContainerMenuHook::thunk);
		BarterMenuHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_BarterMenu[0] }.write_vfunc(0x4, BarterMenuHook::thunk);

		if (REL::Module::IsAE()) {
			PopulateHook<0>::Install(REL::ID(38559), 0xB6);
			PopulateHook<1>::Install(REL::ID(38627), 0x1C6);
			PopulateHook<2>::Install(REL::ID(38628), 0x110);
			PopulateHook<3>::Install(REL::ID(43999), 0x83);
			PopulateHook<4>::Install(REL::ID(44007), 0x11D);
			RangedHook<0>::Install(REL::ID(44123), 0x25D);
			RangedHook<1>::Install(REL::ID(44204), 0x386);
			RangedHook<2>::Install(REL::ID(38627), 0x1B7);
		} else
			logger::warn("Prefixes: hit effects need AE 1.6.x, names still work");
		logger::info("Prefixes: hooks installed");
	}

	void OnGameLoaded() {
		SKSE::GetTaskInterface()->AddTask([] {
			if (g_enabled) RollInventory(RE::PlayerCharacter::GetSingleton());
			Recalc();
		});
	}

	void RollList(RE::TESBoundObject* a_obj, RE::ExtraDataList* a_list) {
		if (!g_enabled || !a_obj || !a_list) return;
		const Kind k = KindOf(a_obj);
		if (k == Kind::kNone || Rolled(a_list) || a_list->HasQuestObjectAlias()) return;
		SetMod(a_obj, a_list, k, Pick(k, true, nullptr));
	}

	void RollInventory(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_only) {
		if (!g_enabled || !a_ref) return;
		auto* changes = a_ref->GetInventoryChanges();
		if (!changes || !changes->entryList) return;
		bool changed = false;
		for (auto* entry : *changes->entryList) {
			if (!entry || !entry->object) continue;
			auto* obj = entry->GetObject();
			if ((a_only && obj != a_only) || KindOf(obj) == Kind::kNone) continue;

			auto* cont = a_ref->GetContainer();
			const std::int32_t total = (cont ? cont->CountObjectsInContainer(obj) : 0) + entry->countDelta;
			std::int32_t listed = 0;
			std::vector<RE::ExtraDataList*> lists;
			if (entry->extraLists)
				for (auto* l : *entry->extraLists)
					if (l) lists.push_back(l);

			for (auto* l : lists) {
				const auto n = (std::max)(l->GetCount(), 0);
				listed += n;
				if (Rolled(l) || l->HasQuestObjectAlias()) continue;
				std::int32_t made = 0;
				if (n > 1 && !IsWornList(l)) {
					for (; made < n - 1; ++made) {
						auto* c = CloneList(l);
						if (!c) break;
						c->SetCount(1);
						RollList(obj, c);
						entry->AddExtraList(c);
					}
					l->SetCount(static_cast<std::uint16_t>(n - made));
				}
				if (n - made == 1) RollList(obj, l);  // a leftover stack (clone failed) stays plain
				changed = true;
			}

			for (std::int32_t i = listed; i < total; ++i) {
				auto* l = NewList();
				if (!l) break;
				entry->AddExtraList(l);
				RollList(obj, l);
				changed = true;
			}
		}
		if (changed) changes->changed = true;
	}

	bool SkipWear(RE::Actor* a_actor, RE::TESForm* a_base) {
		// Experienced Blocking sets Variable10 = 1 while a shield is worn:
		// other armor skips 1 in 2 wear hits, weapons 1 in 4, the shield itself wears normally
		if (!a_actor || !a_base || a_actor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kVariable10) != 1.0f) return false;
		if (auto* arm = a_base->As<RE::TESObjectARMO>())
			return !arm->HasPartOf(RE::BGSBipedObjectForm::BipedObjectSlot::kShield) && Chance(0.5f);
		return a_base->IsWeapon() && Chance(0.25f);
	}
}
