#include "FlipLoot.h"
#include "SimpleIni.h"
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <random>
#include <unordered_map>
#include <unordered_set>

// Port of ALP_PlayerAlias v17 (Auto Loot Plus). Same rules and the same MCM: settings.json written by ALP_Config is read
// here (re-read when the file changes). New on the native side: looting also runs during fights (into the spoils
// satchel, handed over when the fight ends) and also looks for bodies around your followers; kills by summons count.
namespace FlipLoot {
	namespace {
		using Ctl = RE::BSEventNotifyControl;
		constexpr const char* kSettings = "Data/SKSE/Plugins/StorageUtilData/AutoLootPlus/settings.json";
		constexpr const char* kDir = "Data/SKSE/Plugins/StorageUtilData/AutoLootPlus/";
		constexpr const char* kCG = "ClearedGround - Satchel Loot.esp";
		constexpr float kBonus = 10000.0f, kSortTime = 60.0f;

		bool g_lootOn = false, g_dropsOn = false;
		double g_last = 0, g_clock = 0, g_next = 0, g_cfgCheck = 0;
		std::mt19937 g_rng{ std::random_device{}() };
		int Rand(int a_lo, int a_hi) { return std::uniform_int_distribution<int>(a_lo, a_hi)(g_rng); }

		double Now() {
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		std::string Lower(std::string a_s) {
			for (auto& c : a_s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return a_s;
		}
		template <class T>
		RE::TESObjectREFR* Ptr(T&& a_ref) {
			if constexpr (std::is_pointer_v<std::remove_cvref_t<T>>) return a_ref;
			else return &a_ref;
		}

		// ---------------------------------------------------------------- forms
		// "0x800|Some Plugin.esp" -> form. LookupForm first; misses (ESL plugins, see FlipFind) in ONE walk of the form map.
		std::vector<RE::TESForm*> Resolve(const std::vector<std::string>& a_keys) {
			std::vector<RE::TESForm*> out(a_keys.size(), nullptr);
			std::unordered_map<RE::FormID, std::vector<std::pair<std::string, std::size_t>>> miss;
			auto* dh = RE::TESDataHandler::GetSingleton();
			for (std::size_t i = 0; i < a_keys.size(); ++i) {
				const auto bar = a_keys[i].find('|');
				if (bar == std::string::npos) continue;
				RE::FormID local = 0;
				try { local = static_cast<RE::FormID>(std::stoul(a_keys[i].substr(0, bar), nullptr, 16)); } catch (...) { continue; }
				const auto plugin = a_keys[i].substr(bar + 1);
				if (auto* f = dh ? dh->LookupForm(local, plugin) : nullptr) out[i] = f;
				else miss[local & 0xFFFFFF].emplace_back(Lower(plugin), i);
			}
			if (miss.empty()) return out;
			const auto [map, lock] = RE::TESForm::GetAllForms();
			if (!map) return out;
			const RE::BSReadLockGuard guard{ lock.get() };
			for (auto& [id, form] : *map) {
				if (!form) continue;
				const RE::FormID local = (id >> 24) == 0xFE ? (id & 0xFFF) : (id & 0xFFFFFF);
				const auto it = miss.find(local);
				if (it == miss.end()) continue;
				const auto* file = form->GetFile(0);
				if (!file) continue;
				const auto name = Lower(std::string(file->GetFilename()));
				for (auto& [plugin, idx] : it->second)
					if (!out[idx] && plugin == name) out[idx] = form;
			}
			return out;
		}

		nlohmann::json ReadJson(const std::string& a_path) {
			std::ifstream in(a_path);
			if (!in) return {};
			auto j = nlohmann::json::parse(in, nullptr, false);
			return j.is_discarded() ? nlohmann::json{} : j;
		}
		std::vector<std::string> Strings(const nlohmann::json& a_j, const char* a_list) {
			std::vector<std::string> v;
			if (!a_j.is_object()) return v;
			const auto fl = a_j.find("formList");
			if (fl == a_j.end() || !fl->is_object()) return v;
			const auto l = fl->find(a_list);
			if (l == fl->end() || !l->is_array()) return v;
			for (auto& s : *l)
				if (s.is_string()) v.push_back(s.get<std::string>());
			return v;
		}

		struct Forms {
			RE::TESForm *gold = nullptr, *lockpick = nullptr, *bee = nullptr;
			RE::BGSKeyword *gem = nullptr, *ore = nullptr, *hide = nullptr, *part = nullptr, *jewelry = nullptr, *armorJewelry = nullptr,
			               *house = nullptr, *horse = nullptr, *daedric = nullptr;
			std::unordered_set<RE::FormID> vendorChests, vendorBases, grab;
			std::array<std::unordered_set<RE::FormID>, 12> salvageClass;
		} g;
		RE::BGSKeyword* Kw(const char* a_edid) { return RE::TESForm::LookupByEditorID<RE::BGSKeyword>(a_edid); }
		bool HasKw(RE::TESForm* a_form, RE::BGSKeyword* a_kw) {
			auto* k = a_kw && a_form ? a_form->As<RE::BGSKeywordForm>() : nullptr;
			return k && k->HasKeyword(a_kw);
		}

		// ---------------------------------------------------------------- settings (ALP_Config's settings.json)
		struct Cfg {
			bool enabled = true, kills = true, bodies = true, containers = true, leaveWorn = true, stopHeavy = true, pack = true, notify = false;
			float radius = 200.0f, interval = 1.5f;
			bool potions = true, poisons = true;
			float potionVpw = 0.0f, poisonVpw = 0.0f;
			std::array<bool, 17> itemOn{};
			std::array<float, 17> itemVpw{};
			std::array<bool, 20> potOn{};
			std::unordered_set<RE::FormID> always, never;
		} g_cfg;
		std::filesystem::file_time_type g_cfgTime{};

		void LoadSettings() {
			std::error_code ec;
			const auto t = std::filesystem::last_write_time(kSettings, ec);
			if (ec || t == g_cfgTime) return;
			g_cfgTime = t;
			const auto j = ReadJson(kSettings);
			if (!j.is_object()) { logger::warn("Auto loot: can't read {}", kSettings); return; }
			auto num = [&](const char* a_sec, const std::string& a_key, double a_def) {
				const auto s = j.find(a_sec);
				if (s == j.end() || !s->is_object()) return a_def;
				const auto v = s->find(a_key);
				return v != s->end() && v->is_number() ? v->get<double>() : a_def;
			};
			auto on = [&](const std::string& a_key, bool a_def) { return num("int", a_key, a_def ? 1.0 : 0.0) != 0.0; };
			auto fl = [&](const std::string& a_key, float a_def) { return static_cast<float>(num("float", a_key, a_def)); };
			Cfg c;
			c.enabled = on("enabled", true);
			c.kills = on("lootkills", true);
			c.bodies = on("lootbodies", true);
			c.containers = on("lootcontainers", true);
			c.leaveWorn = on("leaveworn", true);
			c.stopHeavy = on("stopwhenheavy", true);
			c.pack = on("battlepack", true);
			c.notify = on("notify", false);
			c.radius = fl("radius", 200.0f);
			c.interval = fl("interval", 1.5f);
			c.potions = on("pot.potions", true);
			c.poisons = on("pot.poisons", true);
			c.potionVpw = fl("pot.potionvpw", 0.0f);
			c.poisonVpw = fl("pot.poisonvpw", 0.0f);
			for (int i = 0; i < 17; ++i) {
				c.itemOn[i] = on("item.on." + std::to_string(i), true);
				c.itemVpw[i] = fl("item.vpw." + std::to_string(i), 0.0f);
			}
			for (int i = 0; i < 20; ++i) c.potOn[i] = on("pot.on." + std::to_string(i), true);
			for (auto* f : Resolve(Strings(j, "always"))) if (f) c.always.insert(f->GetFormID());
			for (auto* f : Resolve(Strings(j, "never"))) if (f) c.never.insert(f->GetFormID());
			g_cfg = std::move(c);
			logger::info("Auto loot: settings read (on {}, radius {}, every {} s, always {}, never {})", g_cfg.enabled, g_cfg.radius,
				g_cfg.interval, g_cfg.always.size(), g_cfg.never.size());
		}

		// ---------------------------------------------------------------- what to take (ALP Wanted / Category / PotionWanted)
		bool Playable(RE::TESBoundObject* a_obj) {
			switch (a_obj->GetFormType()) {
			case RE::FormType::Armor:
			case RE::FormType::Misc:
				return (a_obj->GetFormFlags() & 0x4) == 0;
			case RE::FormType::Weapon:
				return (a_obj->GetFormFlags() & 0x4) == 0 &&
				       !a_obj->As<RE::TESObjectWEAP>()->weaponData.flags.any(RE::TESObjectWEAP::Data::Flag::kNonPlayable);
			case RE::FormType::Ammo:
				return (a_obj->GetFormFlags() & 0x4) == 0 &&
				       !a_obj->As<RE::TESAmmo>()->GetRuntimeData().data.flags.any(RE::AMMO_DATA::Flag::kNonPlayable);
			default:
				return true;
			}
		}

		bool Satchel(RE::TESBoundObject* a_obj) {  // every loot satchel / Saint / Seducer Token: always taken
			if (a_obj->Is(RE::FormType::Armor) || a_obj->Is(RE::FormType::Weapon)) return false;
			const std::string_view n = a_obj->GetName() ? a_obj->GetName() : "";
			return n.find("Satchel") != std::string_view::npos || n.starts_with("Saint Token (") || n.starts_with("Seducer Token (");
		}

		int Category(RE::TESBoundObject* a_obj) {
			if (a_obj == g.gold) return 0;
			if (a_obj == g.lockpick) return 1;
			switch (a_obj->GetFormType()) {
			case RE::FormType::AlchemyItem: return 7;  // food (potions are handled before)
			case RE::FormType::SoulGem: return 3;
			case RE::FormType::Ingredient: return 6;
			case RE::FormType::Scroll: return 8;
			case RE::FormType::Book: return a_obj->As<RE::TESObjectBOOK>()->TeachesSpell() ? 9 : 10;
			case RE::FormType::Weapon: return 11;
			case RE::FormType::Ammo: return 14;
			case RE::FormType::KeyMaster: return 15;
			case RE::FormType::Armor: return HasKw(a_obj, g.jewelry) || HasKw(a_obj, g.armorJewelry) ? 13 : 12;
			case RE::FormType::Misc:
				if (HasKw(a_obj, g.gem)) return 2;
				if (HasKw(a_obj, g.ore)) return 4;
				if (HasKw(a_obj, g.hide) || HasKw(a_obj, g.part)) return 5;
				return 16;
			default: return -1;
			}
		}

		bool Has(std::string_view a_s, std::initializer_list<std::string_view> a_any) {
			for (auto x : a_any)
				if (a_s.find(x) != std::string_view::npos) return true;
			return false;
		}
		int TypeOf(std::string_view s) {  // which potion group a stat / effect name belongs to (ALP TypeOf)
			if (s.empty() || s == "None") return 19;
			if (Has(s, { "Resist", "resist" })) return 3;
			if (Has(s, { "OneHanded", "One-handed", "One-Handed", "One Handed", "one-handed" })) return 4;
			if (Has(s, { "TwoHanded", "Two-handed", "Two-Handed", "Two Handed", "two-handed" })) return 5;
			if (Has(s, { "Marksman", "Archery", "archery" })) return 6;
			if (Has(s, { "Block", "block" })) return 7;
			if (Has(s, { "HeavyArmor", "Heavy Armor", "Heavy armor" })) return 8;
			if (Has(s, { "LightArmor", "Light Armor", "Light armor" })) return 9;
			if (Has(s, { "Destruction", "destruction" })) return 10;
			if (Has(s, { "Conjuration", "conjuration" })) return 11;
			if (Has(s, { "Restoration", "restoration" })) return 12;
			if (Has(s, { "Alteration", "alteration" })) return 13;
			if (Has(s, { "Illusion", "illusion" })) return 14;
			if (Has(s, { "Sneak", "sneak" })) return 15;
			if (Has(s, { "Lockpicking", "Pickpocket", "lockpicking", "pickpocket" })) return 16;
			if (Has(s, { "Smithing", "Enchanting", "Alchemy", "smithing", "enchanting", "alchemy" })) return 17;
			if (Has(s, { "Speech", "Barter", "speech", "barter", "Persuasion" })) return 18;
			if (Has(s, { "Magicka", "magicka" })) return 1;
			if (Has(s, { "Stamina", "stamina" })) return 2;
			if (Has(s, { "Heal", "Health", "health", "heal" })) return 0;
			return 19;
		}
		// the stat's name ("OneHanded", "HealRate"...), as po3's GetPrimaryActorValue gives it (the lookup's name differs
		// between CommonLib versions: whichever exists is used; none -> the effect's own name decides)
		template <class L>
		const char* AVName(L* a_list, RE::ActorValue a_av) {
			if constexpr (requires { a_list->GetActorValueInfo(a_av)->enumName; }) {
				auto* i = a_list->GetActorValueInfo(a_av);
				return i ? i->enumName : nullptr;
			} else if constexpr (requires { a_list->GetActorValue(a_av)->enumName; }) {
				auto* i = a_list->GetActorValue(a_av);
				return i ? i->enumName : nullptr;
			} else
				return nullptr;
		}
		int PotionType(RE::EffectSetting* a_m) {
			if (!a_m) return 19;
			int t = 19;
			if (const auto av = a_m->data.primaryAV; av != RE::ActorValue::kNone)
				if (const char* name = AVName(RE::ActorValueList::GetSingleton(), av)) t = TypeOf(name);
			if (t == 19) t = TypeOf(a_m->GetFullName() ? a_m->GetFullName() : "");
			return t;
		}
		bool PotionWanted(RE::AlchemyItem* a_p, float a_w) {
			const float vpw = a_w > 0.0f ? static_cast<float>(a_p->GetGoldValue()) / a_w : 999999.0f;
			if (a_p->IsPoison()) return g_cfg.poisons && vpw >= g_cfg.poisonVpw;
			if (!g_cfg.potions || vpw < g_cfg.potionVpw) return false;
			if (a_p->effects.empty()) return g_cfg.potOn[19];
			for (auto* e : a_p->effects)
				if (e && g_cfg.potOn[PotionType(e->baseEffect)]) return true;
			return false;
		}

		bool Wanted(RE::TESBoundObject* a_obj, bool a_worn) {
			if (!Playable(a_obj)) return false;
			const auto t = a_obj->GetFormType();
			if (a_worn && g_cfg.leaveWorn && (t == RE::FormType::Armor || t == RE::FormType::Weapon || t == RE::FormType::Ammo)) return false;
			const auto id = a_obj->GetFormID();
			if (g_cfg.never.contains(id)) return false;  // your own marks win over every category
			if (g_cfg.always.contains(id) || Satchel(a_obj)) return true;
			const float w = a_obj->GetWeight();
			if (t == RE::FormType::AlchemyItem)
				if (auto* p = a_obj->As<RE::AlchemyItem>(); p && !p->IsFood()) return PotionWanted(p, w);
			const int cat = Category(a_obj);
			if (cat < 0 || !g_cfg.itemOn[cat]) return false;
			return w <= 0.0f || static_cast<float>(a_obj->GetGoldValue()) / w >= g_cfg.itemVpw[cat];
		}

		// ---------------------------------------------------------------- where it may take from
		std::unordered_set<RE::FormID> g_stash;  // containers you put things in (cosave 'ALPK', old StorageUtil marks sent by the stub)
		RE::ObjectRefHandle g_spoils;           // the hidden spoils satchel (sent by ALP_PlayerAlias on load)

		bool Mount(RE::Actor* a_actor) { return g.horse && a_actor->HasKeyword(g.horse); }

		bool NotOwned(RE::TESObjectREFR* a_ref) {
			auto* me = PC()->GetActorBase();
			if (auto* o = a_ref->GetOwner(); o && o != me) return false;
			auto* cell = a_ref->GetParentCell();
			auto* co = cell ? cell->GetOwner() : nullptr;
			return !co || co == me;
		}

		bool CanLootContainer(RE::TESObjectREFR* a_c) {
			if (!a_c || a_c->IsDisabled() || a_c->IsLocked()) return false;
			const auto id = a_c->GetFormID();
			if (g_stash.contains(id) || g.vendorChests.contains(id)) return false;
			if (auto* b = a_c->GetBaseObject(); b && g.vendorBases.contains(b->GetFormID())) return false;
			if (a_c->GetPositionZ() < PC()->GetPositionZ() - 300.0f) return false;  // buried under the floor / map
			if (a_c->GetOwner()) return false;                                     // taking it would be stealing (or it is yours)
			if (auto* cell = a_c->GetParentCell(); cell && cell->GetOwner()) return false;
			auto* loc = a_c->GetCurrentLocation();
			return !(loc && g.house && loc->HasKeyword(g.house));  // never empty your own storage
		}

		bool Hive(RE::TESObjectREFR* a_c) {  // beehives / apiaries keep their bees (Immersive Apiary)
			auto* b = a_c->GetBaseObject();
			const std::string_view n = b && b->GetName() ? b->GetName() : "";
			return Has(n, { "hive", "Hive", "piary" });
		}

		// ---------------------------------------------------------------- seen cache: skipped until the item count changes
		std::unordered_map<RE::FormID, std::int32_t> g_seen;
		std::int32_t Total(RE::TESObjectREFR* a_ref) {
			std::int32_t n = 0;
			for (auto& [obj, c] : a_ref->GetInventoryCounts())
				if (c > 0) n += c;
			return n;
		}
		bool Fresh(RE::TESObjectREFR* a_ref) {
			const auto n = Total(a_ref);
			if (n == 0) return false;
			const auto it = g_seen.find(a_ref->GetFormID());
			return it == g_seen.end() || it->second != n;
		}
		void Mark(RE::TESObjectREFR* a_ref) {
			if (g_seen.size() > 4096) g_seen.clear();
			g_seen[a_ref->GetFormID()] = Total(a_ref);
		}

		// ---------------------------------------------------------------- moving items (extra data kept: tempering, enchantments)
		void Move(RE::TESObjectREFR* a_src, RE::TESBoundObject* a_obj, RE::InventoryEntryData* a_entry, std::int32_t a_count, RE::TESObjectREFR* a_dest) {
			std::vector<std::pair<RE::ExtraDataList*, std::int32_t>> lists;
			if (a_entry && a_entry->extraLists)
				for (auto* xl : *a_entry->extraLists)
					if (xl) lists.emplace_back(xl, xl->GetCount());
			for (auto& [xl, n] : lists) {
				if (a_count <= 0) return;
				const auto k = (std::min)(n, a_count);
				a_src->RemoveItem(a_obj, k, RE::ITEM_REMOVE_REASON::kStoreInContainer, xl, a_dest);
				a_count -= k;
			}
			if (a_count > 0) a_src->RemoveItem(a_obj, a_count, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, a_dest);
		}

		struct Tally {
			int gold = 0, count = 0, named = 0;
			std::string names;
			void Add(RE::TESBoundObject* a_obj, int a_n) {
				if (a_obj == g.gold) { gold += a_n; return; }
				count += a_n;
				if (named >= 3) return;
				if (!names.empty()) names += ", ";
				names += a_obj->GetName() ? a_obj->GetName() : "";
				if (a_n > 1) names += " x" + std::to_string(a_n);
				++named;
			}
			void Show(const char* a_head, bool a_full) const {
				if (!gold && !count) return;
				std::string m = a_head;
				if (gold) { m += std::to_string(gold) + " gold"; if (count) m += ", "; }
				m += names;
				if (count > named && named > 0) m += " +more";
				if (a_full) m += " (full)";
				RE::DebugNotification(m.c_str());
			}
		};

		// ---------------------------------------------------------------- battle pack: no carry limit until a minute after the fight
		bool g_packOn = false, g_packFight = false, g_packWarned = false;
		float g_packLeft = 0.0f;
		float Room() {
			auto* pc = PC();
			auto* ch = pc->GetInventoryChanges();
			return pc->AsActorValueOwner()->GetActorValue(RE::ActorValue::kCarryWeight) - (ch ? ch->GetInventoryWeight() : 0.0f);
		}
		void PackStart() {
			auto* pc = PC();
			pc->AsActorValueOwner()->ModActorValue(RE::ActorValue::kCarryWeight, kBonus);
			g_packOn = true;
			g_packLeft = kSortTime;
			g_packFight = pc->IsInCombat();
			g_packWarned = false;
			RE::DebugNotification("No carry limit (fight)");
			if (!g_packFight) RE::DebugNotification("1 min to sort bags");
		}
		void PackUpdate(float a_dt) {
			if (PC()->IsInCombat()) {  // the minute only starts once the fighting stops
				g_packLeft = kSortTime;
				g_packFight = true;
				g_packWarned = false;
				return;
			}
			if (g_packFight) { g_packFight = false; RE::DebugNotification("1 min to sort bags"); }
			g_packLeft -= a_dt;
			if (g_packLeft <= 10.0f && !g_packWarned) { g_packWarned = true; RE::DebugNotification("10 s left"); }
			if (g_packLeft <= 0.0f) {
				PC()->AsActorValueOwner()->ModActorValue(RE::ActorValue::kCarryWeight, -kBonus);
				g_packOn = false;
				RE::DebugNotification("Carry limit back");
			}
		}

		// ---------------------------------------------------------------- looting
		void LootFrom(RE::TESObjectREFR* a_src, RE::Actor* a_body, bool a_fromKill) {
			auto* pc = PC();
			const auto n = Total(a_src);
			if (n == 0) return;
			if (const auto it = g_seen.find(a_src->GetFormID()); it != g_seen.end() && it->second == n) return;
			auto spoils = g_spoils.get();
			const bool fight = pc->IsInCombat() && spoils;  // mid-fight everything goes into the spoils satchel
			const bool battle = a_fromKill || pc->IsInCombat();
			float room = Room();
			if (g_packOn && !battle) room -= kBonus;  // out of combat the pack bonus never piles on more
			bool full = false;
			const bool hive = !a_body && Hive(a_src);
			Tally t;
			auto inv = a_src->GetInventory();
			for (auto& [obj, data] : inv) {
				auto& [count, entry] = data;
				if (!obj || count <= 0 || (hive && obj == g.bee)) continue;
				if (!Wanted(obj, a_body && entry && entry->IsWorn())) continue;
				std::int32_t c = count;
				const float w = obj->GetWeight();
				if (!fight && w > 0.0f && c * w > room && !g_cfg.always.contains(obj->GetFormID()) && !Satchel(obj)) {
					if (battle && g_cfg.pack) {
						if (!g_packOn) PackStart();
						room += kBonus;
					} else if (g_cfg.stopHeavy) {
						c = static_cast<std::int32_t>(room / w);
						full = true;
					}
				}
				if (c <= 0) continue;
				if (w > 0.0f) room -= c * w;
				Move(a_src, obj, entry.get(), c, fight ? spoils.get() : pc);
				t.Add(obj, c);
			}
			if (!full) Mark(a_src);  // when the bag was full, look again next time in case you made room
			if (g_cfg.notify && !fight) t.Show("Looted ", full);
		}

		void Grab(RE::TESObjectREFR* a_src) {  // grablist.json items (e.g. the Pale Blade): straight into your bags, fights too
			if (g.grab.empty()) return;
			auto inv = a_src->GetInventory();
			for (auto& [obj, data] : inv)
				if (obj && data.first > 0 && g.grab.contains(obj->GetFormID())) {
					Move(a_src, obj, data.second.get(), data.first, PC());
					RE::DebugNotification(("Picked up " + std::string(obj->GetName() ? obj->GetName() : "")).c_str());
				}
		}

		void HandOver() {  // the fight is over: everything looted during it comes to you at once
			auto sp = g_spoils.get();
			auto* pc = PC();
			if (!sp) return;
			auto inv = sp->GetInventory();
			float weight = 0.0f;
			Tally t;
			for (auto& [obj, data] : inv)
				if (obj && data.first > 0) { weight += data.first * obj->GetWeight(); t.Add(obj, data.first); }
			if (!t.gold && !t.count) return;
			if (g_cfg.pack && !g_packOn && weight > Room()) PackStart();
			for (auto& [obj, data] : inv)
				if (obj && data.first > 0) Move(sp.get(), obj, data.second.get(), data.first, pc);
			if (g_cfg.notify) t.Show("Spoils: ", false);
		}

		void Scan() {
			auto* pc = PC();
			auto* tes = RE::TES::GetSingleton();
			if (!pc || !tes) return;
			std::vector<RE::ObjectRefHandle> conts, bodies, loose;
			auto add = [&](RE::TESObjectREFR* a_r, bool a_mine) {
				if (!a_r || a_r == pc || a_r->IsDisabled()) return;
				if (auto* a = a_r->As<RE::Actor>()) {
					if (g_cfg.bodies && a->IsDead() && !a->IsPlayerTeammate() && !Mount(a)) bodies.push_back(a_r->GetHandle());
					return;
				}
				if (!a_mine) return;  // around followers: bodies only
				auto* b = a_r->GetBaseObject();
				if (!b) return;
				if (b->Is(RE::FormType::Container)) conts.push_back(a_r->GetHandle());
				else if ((b->Is(RE::FormType::Weapon) || b->Is(RE::FormType::Armor)) && g.grab.contains(b->GetFormID())) loose.push_back(a_r->GetHandle());
			};
			const float r = g_cfg.radius > 0.0f ? g_cfg.radius : 200.0f;
			tes->ForEachReferenceInRange(pc, r, [&](auto&& a_ref) { add(Ptr(a_ref), true); return RE::BSContainer::ForEachResult::kContinue; });
			if (auto* pl = RE::ProcessLists::GetSingleton())
				for (auto& h : pl->highActorHandles) {  // bodies near your followers too
					auto f = h.get();
					if (f && f->IsPlayerTeammate() && !f->IsDead())
						tes->ForEachReferenceInRange(f.get(), r, [&](auto&& a_ref) { add(Ptr(a_ref), false); return RE::BSContainer::ForEachResult::kContinue; });
				}
			for (auto& h : loose)
				if (auto x = h.get(); x && !x->IsDisabled() && NotOwned(x.get())) {
					const std::string name = x->GetBaseObject()->GetName() ? x->GetBaseObject()->GetName() : "";
					pc->PickUpObject(x.get(), 1, false, true);
					RE::DebugNotification(("Picked up " + name).c_str());
				}
			for (auto& h : conts) {
				auto c = h.get();
				if (!c || !Fresh(c.get())) continue;  // empty or unchanged since last time
				if (CanLootContainer(c.get())) {
					Grab(c.get());
					if (g_cfg.containers) LootFrom(c.get(), nullptr, false);
				} else if (!c->IsLocked())
					Mark(c.get());  // owned, your stash or in your house: not asked again until its contents change
			}
			for (auto& h : bodies) {
				auto b = h.get();
				auto* a = b ? b->As<RE::Actor>() : nullptr;
				if (a && Fresh(a)) {
					Grab(a);
					LootFrom(a, a, false);
				}
			}
		}

		// ---------------------------------------------------------------- kills (+ salvage)
		bool Ours(RE::Actor* a_killer) {  // you, a follower, or something you / a follower summoned
			if (!a_killer) return false;
			if (a_killer->IsPlayerRef() || a_killer->IsPlayerTeammate()) return true;
			if (!a_killer->IsCommandedActor()) return false;
			auto boss = a_killer->GetCommandingActor();
			return boss && (boss->IsPlayerRef() || boss->IsPlayerTeammate());
		}

		struct SalvKw { const char* edid; RE::FormID to, alt; int pct; RE::BGSKeyword* kw = nullptr; };
		std::array<SalvKw, 15> g_salvKw{ { { "WeapMaterialIron", 0x71CF3, 0, 5 }, { "WeapMaterialSteel", 0x71CF3, 0x5ACDB, 30 },
			{ "WeapMaterialImperial", 0x71CF3, 0x5ACDB, 5 }, { "WeapMaterialDraugr", 0x5ACDB, 0, 7 }, { "WeapMaterialDraugrHoned", 0x5ACDB, 0, 9 },
			{ "WeapMaterialSilver", 0x5ACDF, 0, 8 }, { "WeapMaterialDwarven", 0xDB8A2, 0, 10 }, { "WeapMaterialElven", 0x5ACE0, 0, 13 },
			{ "WeapMaterialOrcish", 0x5ACDD, 0, 11 }, { "WeapMaterialGlass", 0x5ACE1, 0, 18 }, { "WeapMaterialEbony", 0x5ACDC, 0, 22 },
			{ "WeapMaterialDaedric", 0x3AD5B, 0x5ACDC, 25 }, { "WeapMaterialFalmer", 0x3AD57, 0, 9 }, { "WeapMaterialFalmerHoned", 0x3AD57, 0, 12 },
			{ "DLC2WeaponMaterialNordic", 0x5ACE2, 0, 16 } } };
		struct SalvCls { RE::FormID to, alt; int pct; };
		constexpr std::array<SalvCls, 12> kClass{ { { 0x71CF3, 0, 5 }, { 0x71CF3, 0x5ACDB, 30 }, { 0x5ACDB, 0, 7 }, { 0x5ACDF, 0, 8 },
			{ 0x5ACDE, 0, 8 }, { 0xDB8A2, 0, 10 }, { 0x5ACDD, 0, 11 }, { 0x5ACE0, 0, 13 }, { 0x5ACE2, 0, 16 }, { 0x5ACE1, 0, 18 },
			{ 0x5ACDC, 0, 22 }, { 0x3AD57, 0, 9 } } };
		constexpr int kSalvageMax = 30;

		void SalvageDrop(RE::Actor* a_victim, RE::FormID a_to, RE::FormID a_alt) {
			const auto id = a_alt && Rand(0, 1) == 1 ? a_alt : a_to;
			if (auto* f = RE::TESForm::LookupByID<RE::TESBoundObject>(id)) a_victim->AddObjectToContainer(f, nullptr, 1, nullptr);
		}
		// a kill by you / a follower may also drop an ore of the weapon's material (rolled once, at the moment of death)
		void Salvage(RE::Actor* a_victim) {
			const int roll = Rand(1, 100);
			if (roll > kSalvageMax) return;
			auto* w = a_victim->GetEquippedObject(false);
			if (!w || !w->Is(RE::FormType::Weapon)) w = a_victim->GetEquippedObject(true);
			if (!w || !w->Is(RE::FormType::Weapon)) return;
			if (!HasKw(w, g.daedric))  // the ore follows what the weapon is tempered with (salvage.json c0..c11)
				for (std::size_t c = 0; c < kClass.size(); ++c)
					if (g.salvageClass[c].contains(w->GetFormID())) {
						if (roll <= kClass[c].pct) SalvageDrop(a_victim, kClass[c].to, kClass[c].alt);
						return;
					}
			for (auto& s : g_salvKw)
				if (s.kw && HasKw(w, s.kw)) {
					if (roll <= s.pct) SalvageDrop(a_victim, s.to, s.alt);
					return;
				}
		}

		struct Pending { RE::ObjectRefHandle h; double at; };
		std::vector<Pending> g_pending;
		std::unordered_set<RE::FormID> g_dying;

		// ---------------------------------------------------------------- drops (Cleared Ground)
		struct Drop { RE::BGSKeyword* kw = nullptr; RE::TESLevItem* list = nullptr; };
		constexpr std::array<RE::FormID, 6> kSatchelLists{ 0x9B4, 0x9BE, 0x9CB, 0x9D8, 0x9E1, 0x9E9 };       // boss, Solstheim, goblin, draugr, rare, anyone
		constexpr std::array<RE::FormID, 8> kGutLists{ 0x9EB, 0x9EC, 0x9ED, 0x9EE, 0x9EF, 0x9F0, 0x9F1, 0x9F2 };
		std::vector<Drop> g_satchels, g_guts;
		RE::TESBoundObject* g_marker = nullptr;  // CGL_RollToken (0xF25): non-playable, "this one has rolled"
		int g_rolls = 0, g_gave = 0;

		std::int32_t Give(RE::Actor* a_actor, RE::TESLevItem* a_list) {
			RE::BSScrapArray<RE::CALCED_OBJECT> out;
			a_list->CalculateCurrentFormList(PC()->GetLevel(), 1, out, 0, true);
			std::int32_t n = 0;
			for (auto& c : out)
				if (auto* b = c.form ? c.form->As<RE::TESBoundObject>() : nullptr) {
					a_actor->AddObjectToContainer(b, nullptr, c.count, nullptr);
					n += c.count;
				}
			return n;
		}
		bool HasMarker(RE::Actor* a_actor) {
			auto* ch = a_actor->GetInventoryChanges();
			if (!ch || !ch->entryList) return false;
			for (auto* e : *ch->entryList)
				if (e && e->object == g_marker && e->countDelta > 0) return true;
			return false;
		}
		template <class A>
		bool Vendor(A* a_actor) {  // merchants left out: what they carry could turn up for sale in their barter menu
			if constexpr (requires { a_actor->GetVendorFaction(); }) return a_actor->GetVendorFaction() != nullptr;
			else return false;
		}
		// alive people near you with a satchel keyword roll their list once: the token is in their pockets before any fight
		void PreAssign() {
			auto* pl = RE::ProcessLists::GetSingleton();
			if (!g_marker || g_satchels.empty() || !pl) return;
			for (auto& h : pl->highActorHandles) {
				auto p = h.get();
				auto* a = p.get();
				if (!a || a->IsPlayerRef() || a->IsDead() || a->IsDisabled() || a->IsPlayerTeammate() || a->IsCommandedActor()) continue;
				const Drop* d = nullptr;
				for (auto& s : g_satchels)
					if (s.kw && a->HasKeyword(s.kw)) { d = &s; break; }
				if (!d || HasMarker(a) || Vendor(a)) continue;
				a->AddObjectToContainer(g_marker, nullptr, 1, nullptr);
				const auto n = d->list ? Give(a, d->list) : 0;
				++g_rolls;
				if (n > 0) ++g_gave;
				if (g_rolls <= 5 || g_rolls % 50 == 0) logger::info("Drops: {} people rolled, {} carry a token", g_rolls, g_gave);
			}
		}
		void Guts(RE::Actor* a_actor) {  // once, at the moment of death
			for (auto& d : g_guts)
				if (d.kw && d.list && a_actor->HasKeyword(d.kw)) { Give(a_actor, d.list); return; }
		}

		void OnDeath(RE::ObjectRefHandle a_victim, RE::ObjectRefHandle a_killer, bool a_dead) {
			auto v = a_victim.get();
			auto* victim = v ? v->As<RE::Actor>() : nullptr;
			if (!victim || victim->IsPlayerRef()) return;
			auto k = a_killer.get();
			const bool ours = !victim->IsPlayerTeammate() && Ours(k ? k->As<RE::Actor>() : nullptr);
			const auto id = victim->GetFormID();
			if (ours && g_lootOn && !g_dying.contains(id)) {  // before looting, so the ore is looted with the rest
				if (g_dying.size() > 512) g_dying.clear();
				g_dying.insert(id);
				Salvage(victim);
			}
			if (!a_dead) return;
			if (g_dropsOn) Guts(victim);
			if (ours && g_lootOn && g_cfg.enabled && g_cfg.kills && !Mount(victim)) g_pending.push_back({ a_victim, g_clock + 0.5 });
		}

		void RunPending() {
			const auto due = std::partition(g_pending.begin(), g_pending.end(), [](const Pending& p) { return p.at > g_clock; });
			std::vector<Pending> run(due, g_pending.end());
			g_pending.erase(due, g_pending.end());
			for (auto& p : run)
				if (auto r = p.h.get())
					if (auto* a = r->As<RE::Actor>()) {
						Grab(a);
						LootFrom(a, a, true);
					}
		}

		void LockBroken(RE::ObjectRefHandle a_h, bool a_autoOpen) {  // Lock Bashing broke a chest's lock: loot it now (fights too)
			auto c = a_h.get();
			if (!c) return;
			if (g_cfg.enabled && g_cfg.containers && CanLootContainer(c.get())) {
				g_seen.erase(c->GetFormID());
				Grab(c.get());
				LootFrom(c.get(), nullptr, false);
			} else if (a_autoOpen)
				c->ActivateRef(PC(), 0, nullptr, 0, false);
		}

		// ---------------------------------------------------------------- events
		class Sinks :
			public RE::BSTEventSink<RE::TESDeathEvent>,
			public RE::BSTEventSink<RE::TESContainerChangedEvent>,
			public RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
		public:
			static Sinks* Get() { static Sinks x; return &x; }

			Ctl ProcessEvent(const RE::TESDeathEvent* e, RE::BSTEventSource<RE::TESDeathEvent>*) override {
				if (!e || !e->actorDying) return Ctl::kContinue;
				const auto victim = e->actorDying->GetHandle();
				const auto killer = e->actorKiller ? e->actorKiller->GetHandle() : RE::ObjectRefHandle{};
				const bool dead = e->dead;
				SKSE::GetTaskInterface()->AddTask([victim, killer, dead] { OnDeath(victim, killer, dead); });
				return Ctl::kContinue;
			}
			// anything you put items into is your stash: never auto looted
			Ctl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (!e || e->oldContainer != 0x14 || !e->newContainer || e->itemCount <= 0) return Ctl::kContinue;
				const auto to = e->newContainer;
				SKSE::GetTaskInterface()->AddTask([to] {
					if (g_stash.contains(to)) return;
					auto* r = RE::TESForm::LookupByID<RE::TESObjectREFR>(to);
					auto sp = g_spoils.get();
					if (r && !r->As<RE::Actor>() && (!sp || sp.get() != r)) g_stash.insert(to);
				});
				return Ctl::kContinue;
			}
			// from ALP_PlayerAlias v18: Spoils.SendModEvent("FLIP_ALP_Spoils"), c.SendModEvent("FLIP_ALP_Stash"),
			// c.SendModEvent("FLIP_ALP_Lock", "", abAutoOpen)
			Ctl ProcessEvent(const SKSE::ModCallbackEvent* e, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override {
				if (!e || !e->sender) return Ctl::kContinue;
				const std::string_view name = e->eventName.c_str() ? e->eventName.c_str() : "";
				if (!name.starts_with("FLIP_ALP_")) return Ctl::kContinue;
				auto* ref = e->sender->As<RE::TESObjectREFR>();
				if (!ref) return Ctl::kContinue;
				const auto h = ref->GetHandle();
				const auto id = ref->GetFormID();
				const bool open = e->numArg != 0.0f;
				if (name == "FLIP_ALP_Spoils") SKSE::GetTaskInterface()->AddTask([h] { g_spoils = h; logger::info("Auto loot: spoils satchel {:08X}", h.get() ? h.get()->GetFormID() : 0); });
				else if (name == "FLIP_ALP_Stash") SKSE::GetTaskInterface()->AddTask([id] { g_stash.insert(id); });
				else if (name == "FLIP_ALP_Lock") SKSE::GetTaskInterface()->AddTask([h, open] { LockBroken(h, open); });
				return Ctl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Loot.ini") >= 0) {
			g_lootOn = ini.GetBoolValue("AutoLoot", "Enabled", false);
			g_dropsOn = ini.GetBoolValue("Drops", "Enabled", false);
		}
		logger::info("Auto loot (native): {}; drops before fights (native): {}", g_lootOn ? "on" : "off", g_dropsOn ? "on" : "off");
		if (!g_lootOn && !g_dropsOn) return;

		// one resolve (one form map walk at most) for every "0x...|plugin" list
		std::vector<std::string> keys;
		std::vector<std::pair<std::size_t, std::size_t>> spans;
		auto group = [&](std::vector<std::string> a_v) {
			spans.emplace_back(keys.size(), keys.size() + a_v.size());
			keys.insert(keys.end(), a_v.begin(), a_v.end());
		};
		std::vector<std::string> drops;
		for (auto id : kSatchelLists) drops.push_back(std::format("0x{:X}|{}", id, kCG));
		for (auto id : kGutLists) drops.push_back(std::format("0x{:X}|{}", id, kCG));
		drops.push_back(std::format("0x{:X}|{}", 0xF25, kCG));
		group(drops);                                                                    // 0
		const auto vendor = ReadJson(std::string(kDir) + "vendorchests.json");
		group(Strings(vendor, "chests"));                                                // 1
		group(Strings(vendor, "bases"));                                                 // 2
		group(Strings(ReadJson(std::string(kDir) + "grablist.json"), "items"));          // 3
		const auto salvage = ReadJson(std::string(kDir) + "salvage.json");
		for (int c = 0; c < 12; ++c) group(Strings(salvage, ("c" + std::to_string(c)).c_str()));  // 4..15
		const auto forms = Resolve(keys);
		auto ids = [&](std::size_t a_g) {
			std::unordered_set<RE::FormID> s;
			for (auto i = spans[a_g].first; i < spans[a_g].second; ++i)
				if (forms[i]) s.insert(forms[i]->GetFormID());
			return s;
		};

		g.gold = RE::TESForm::LookupByID(0xF);
		g.lockpick = RE::TESForm::LookupByID(0xA);
		g.bee = RE::TESForm::LookupByID(0xA9195);
		g.gem = Kw("VendorItemGem");
		g.ore = Kw("VendorItemOreIngot");
		g.hide = Kw("VendorItemAnimalHide");
		g.part = Kw("VendorItemAnimalPart");
		g.jewelry = Kw("VendorItemJewelry");
		g.armorJewelry = Kw("ArmorJewelry");
		g.house = Kw("LocTypePlayerHouse");
		g.horse = Kw("ActorTypeHorse");
		g.daedric = Kw("WeapMaterialDaedric");
		for (auto& s : g_salvKw) s.kw = Kw(s.edid);
		g.vendorChests = ids(1);
		g.vendorBases = ids(2);
		g.grab = ids(3);
		std::size_t classed = 0;
		for (int c = 0; c < 12; ++c) { g.salvageClass[c] = ids(4 + c); classed += g.salvageClass[c].size(); }

		std::size_t i = spans[0].first;
		int kws = 0, lists = 0;
		auto drop = [&](RE::FormID a_id) {
			Drop d{ Kw(std::format("CGL_Drop_{:X}", a_id).c_str()), forms[i] ? forms[i]->As<RE::TESLevItem>() : nullptr };
			++i;
			kws += d.kw != nullptr;
			lists += d.list != nullptr;
			return d;
		};
		for (auto id : kSatchelLists) g_satchels.push_back(drop(id));
		for (auto id : kGutLists) g_guts.push_back(drop(id));
		g_marker = forms[i] ? forms[i]->As<RE::TESBoundObject>() : nullptr;
		logger::info("Auto loot: {} vendor chests, {} vendor bases, {} grab items, {} salvage weapons; drops: {}/14 keywords, {}/14 lists, marker {}",
			g.vendorChests.size(), g.vendorBases.size(), g.grab.size(), classed, kws, lists, g_marker ? "ok" : "MISSING");
		if (g_dropsOn && (!g_marker || kws == 0)) logger::warn("Drops: keywords / marker missing (old ClearedGround - Satchel Loot.esp?)");

		auto* src = RE::ScriptEventSourceHolder::GetSingleton();
		src->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
		if (g_lootOn) {
			src->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
			SKSE::GetModCallbackEventSource()->AddEventSink(Sinks::Get());
		}
	}

	void OnGameLoaded() {
		g_seen.clear();
		g_pending.clear();
		g_dying.clear();
		g_cfgTime = {};
		g_last = Now();
		if (g_lootOn) SKSE::GetTaskInterface()->AddTask([] { LoadSettings(); });
	}

	void Tick() {
		if (!g_lootOn && !g_dropsOn) return;
		const double now = Now();
		double dt = now - g_last;
		g_last = now;
		if (dt < 0.0 || dt > 2.0) dt = 0.0;  // the first frame after a load or a long menu
		g_clock += dt;
		auto* pc = PC();
		if (!pc || !pc->Is3DLoaded()) return;
		if (g_lootOn && g_packOn) PackUpdate(static_cast<float>(dt));
		if (g_lootOn && !g_pending.empty()) RunPending();
		if (g_clock < g_next) return;
		if (g_lootOn && g_clock >= g_cfgCheck) {
			g_cfgCheck = g_clock + 5.0;
			LoadSettings();  // MCM closed / an item marked: the file changed
		}
		g_next = g_clock + std::clamp(g_cfg.interval, 0.5f, 5.0f);
		if (g_dropsOn) PreAssign();
		if (!g_lootOn || !g_cfg.enabled) return;
		if (!pc->IsInCombat()) HandOver();
		Scan();
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (!g_lootOn || !a_intfc->OpenRecord('ALPK', 1)) return;
		const std::uint8_t on = g_packOn ? 1 : 0;
		const auto n = static_cast<std::uint32_t>(g_stash.size());
		a_intfc->WriteRecordData(on);
		a_intfc->WriteRecordData(g_packLeft);
		a_intfc->WriteRecordData(n);
		for (auto id : g_stash) a_intfc->WriteRecordData(id);
	}

	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t, std::uint32_t a_length) {
		std::uint8_t on = 0;
		float left = 0.0f;
		std::uint32_t n = 0;
		if (a_length < 9 || !a_intfc->ReadRecordData(on) || !a_intfc->ReadRecordData(left) || !a_intfc->ReadRecordData(n)) return;
		for (std::uint32_t k = 0; k < n; ++k) {
			RE::FormID id = 0, now = 0;
			if (!a_intfc->ReadRecordData(id)) break;
			if (a_intfc->ResolveFormID(id, now)) g_stash.insert(now);
		}
		g_packOn = on != 0;
		g_packLeft = left;
	}

	void Revert() {
		g_packOn = false;
		g_packLeft = 0.0f;
		g_stash.clear();
		g_seen.clear();
		g_pending.clear();
		g_spoils = {};
	}
}
