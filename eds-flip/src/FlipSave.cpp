#include "FlipSave.h"
#include "FlipFind.h"
#include "SimpleIni.h"
#include <chrono>
#include <cmath>
#include <format>
#include <string>

// Rules (same as FLIP_ST_Player v1.4):
// - Saving is locked outside "safe" places (interior, not a dungeon / clearable, a house / inn / store / temple /
//   castle / guild / dwelling / city / town / habitation / settlement / barracks / jail, or inside a town).
// - Save Token: one save anywhere, 2 min (real time) after the last save of any kind, at most one held.
//   F5 waits until things are calm (up to 20 s) and then saves; the journal's Save works while you hold one.
// - Autosaves: area change (door / worldspace), a fight ending, a bed opening the sleep menu, a respawn (Respawn
//   mod: 20 s after going down, somewhere else). Each waits for calm (up to 45 s), at most one per 20 s.
// - The token can't be dropped, sold or stored.
// Native: calm is checked every 0.3 s from the main loop (no Papyrus waits), times are steady-clock seconds that
// restart cleanly every launch (the token's remaining wait is kept in the cosave).
namespace FlipSave {
	namespace {
		constexpr double kTokenDelay = 120.0, kMinGap = 20.0, kStep = 0.3;
		constexpr int kCalmChecks = 6;
		constexpr std::uint32_t kSaveFlags = 0xF0000080;  // what Papyrus Game.RequestSave passes (AE native 0xA0D2B0)

		bool g_on = false;
		RE::TESBoundObject* g_token = nullptr;

		double Now() {
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}

		struct State {
			double tokenAt = 0, lastSave = 0, holdUntil = 0, relockAt = 0, respawnAt = 0;
			bool watching = false; int fightCalm = 0; double nextFight = 0;
			bool safe = false; RE::TESObjectCELL* lastCell = nullptr; RE::TESWorldSpace* lastWorld = nullptr; bool lastInterior = false;
			RE::TESObjectCELL* downCell = nullptr; RE::TESWorldSpace* downWorld = nullptr; float downX = 0, downY = 0;
			// a pending save that waits for calm
			bool pending = false, pendingToken = false; std::string why; double deadline = 0, nextCheck = 0; int quiet = 0;
			bool ourSave = false; double relockAfterSave = 0;
			bool journalUnlocked = false, savedInJournal = false;
			int pendingTake = 0;
			float savedRemaining = -1;  // from the cosave
		} s;

		RE::PlayerCharacter* PC() { return RE::PlayerCharacter::GetSingleton(); }
		void Note(const std::string& a_msg) { RE::DebugNotification(a_msg.c_str()); }

		int TokenCount() {
			auto* pc = PC();
			if (!pc || !g_token) return 0;
			auto counts = pc->GetInventoryCounts([](RE::TESBoundObject& a_obj) { return &a_obj == g_token; });
			auto it = counts.find(g_token);
			return it == counts.end() ? 0 : it->second;
		}

		void Lock(bool a_lock) {
			if (auto* pc = PC()) {
				auto& f = pc->GetGameStatsData().byCharGenFlag;  // = Game.SetInChargen(lock, false, false)
				if (a_lock) f.set(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
				else f.reset(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
			}
		}
		void ApplyLock() { Lock(!s.safe); }

		bool HasAnyKw(const RE::BGSLocation* a_loc, std::initializer_list<const char*> a_kws) {
			if (!a_loc) return false;
			for (auto* k : a_kws)
				if (a_loc->HasKeywordString(k)) return true;
			return false;
		}

		bool SafeHere() {
			auto* pc = PC();
			auto* cell = pc ? pc->GetParentCell() : nullptr;
			if (!cell || !cell->IsInteriorCell()) return false;
			auto* loc = pc->GetCurrentLocation();
			if (!loc || HasAnyKw(loc, { "LocTypeDungeon", "LocTypeClearable" })) return false;
			if (HasAnyKw(loc, { "LocTypePlayerHouse", "LocTypeInn", "LocTypeStore", "LocTypeHouse", "LocTypeTemple", "LocTypeCastle",
					"LocTypeGuild", "LocTypeDwelling", "LocTypeCity", "LocTypeTown", "LocTypeHabitation", "LocTypeSettlement",
					"LocTypeBarracks", "LocTypeJail" }))
				return true;
			return HasAnyKw(loc->parentLoc, { "LocTypeCity", "LocTypeTown", "LocTypeHabitation", "LocTypeSettlement", "LocTypeHabitationHasInn" });
		}

		bool CanSave() {
			auto* pc = PC();
			auto* ui = RE::UI::GetSingleton();
			auto* cm = RE::ControlMap::GetSingleton();
			if (!pc || !ui || !cm) return false;
			if (pc->IsInCombat() || pc->AsActorState()->IsBleedingOut() || pc->IsDead(false) || ui->GameIsPaused() || Now() < s.holdUntil) return false;
			if (!cm->IsMovementControlsEnabled() || !cm->IsActivateControlsEnabled()) return false;
			return pc->AsActorState()->GetKnockState() == RE::KNOCK_STATE_ENUM::kNormal && !pc->IsInKillMove();
		}

		void RequestSave() {
			using func_t = void (*)(RE::BGSSaveLoadManager*, std::uint32_t);
			static REL::Relocation<func_t> queue{ REL::ID(35769) };  // AE only (Init checks): what the RequestSave native jumps to
			if (auto* mgr = RE::BGSSaveLoadManager::GetSingleton()) queue(mgr, kSaveFlags);
		}

		void DoSave(const std::string& a_why) {
			Lock(false);
			s.ourSave = true;
			RequestSave();
			s.relockAfterSave = Now() + 3.0;  // fallback if the save message never comes
			Note(std::format("Saved ({}).", a_why));
		}

		void Begin(const std::string& a_why, double a_limit, bool a_token) {
			s.pending = true; s.pendingToken = a_token; s.why = a_why;
			s.deadline = Now() + a_limit; s.nextCheck = 0; s.quiet = 0;
		}

		void AutoSave(const std::string& a_why) {
			if (s.pending || Now() - s.lastSave < kMinGap) return;
			Begin("autosave: " + a_why, 45.0, false);
		}

		void Spend(const std::string& a_why) {
			auto* pc = PC();
			if (pc && g_token && TokenCount() > 0) {
				s.pendingTake += 1;
				pc->RemoveItem(g_token, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			}
			s.lastSave = Now();
			s.tokenAt = s.lastSave + kTokenDelay;
			ApplyLock();
			Note(std::format("Save Token used ({}).", a_why));
		}

		void Watch() {
			if (!s.watching) { s.watching = true; s.fightCalm = 0; s.nextFight = Now() + 2.0; }
		}

		bool Respawned() {
			auto* pc = PC();
			if (!pc) return false;
			if (pc->AsActorState()->IsBleedingOut()) { s.respawnAt = Now() + 5.0; return false; }
			if (pc->GetWorldspace() != s.downWorld || (!s.downWorld && pc->GetParentCell() != s.downCell)) return true;
			const float dx = pc->GetPositionX() - s.downX, dy = pc->GetPositionY() - s.downY;
			return dx * dx + dy * dy > 1500.0f * 1500.0f;
		}

		void Setup() {
			auto* pc = PC();
			if (!pc) return;
			if (auto* ini = RE::INISettingCollection::GetSingleton())
				if (auto* st = ini->GetSetting("fAutosaveEveryXMins:SaveGame")) st->data.f = 99999.0f;  // no timed autosaves
			const double now = Now();
			s.lastSave = now; s.holdUntil = now + 3.0; s.relockAt = 0; s.respawnAt = 0;
			s.watching = false; s.pending = false; s.ourSave = false; s.journalUnlocked = false; s.savedInJournal = false;
			s.lastCell = pc->GetParentCell(); s.lastWorld = pc->GetWorldspace(); s.lastInterior = s.lastCell && s.lastCell->IsInteriorCell();
			s.safe = SafeHere();
			if (TokenCount() > 0) s.tokenAt = 0;
			else s.tokenAt = now + (s.savedRemaining >= 0 ? s.savedRemaining : kTokenDelay);
			ApplyLock();
		}

		// Dec 5 (user: F5 saved at once, no token): the game's own quicksave no longer runs at all while this is on. The
		// keyboard sink below decides: free in a safe place, else a Save Token and a calm moment. Locking saves with the
		// chargen flag alone wasn't enough (anything that calls Game.SetInChargen(false...) opens it again).
		struct QuickSaveHook {
			static bool thunk(RE::MenuEventHandler* a_this, RE::InputEvent* a_ev) {
				if (g_on && a_ev)
					if (auto* b = a_ev->AsButtonEvent())
						if (auto* ue = RE::UserEvents::GetSingleton(); ue && b->QUserEvent() == ue->quicksave) return false;
				return func(a_this, a_ev);
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};

		// ------------------------------------------------------------------ events
		class Sinks :
			public RE::BSTEventSink<RE::TESHitEvent>,
			public RE::BSTEventSink<RE::TESDeathEvent>,
			public RE::BSTEventSink<RE::TESEnterBleedoutEvent>,
			public RE::BSTEventSink<RE::TESActorLocationChangeEvent>,
			public RE::BSTEventSink<RE::TESCellFullyLoadedEvent>,
			public RE::BSTEventSink<RE::TESContainerChangedEvent>,
			public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
			public RE::BSTEventSink<RE::InputEvent*>
		{
		public:
			static Sinks* Get() { static Sinks x; return &x; }
			using Ctl = RE::BSEventNotifyControl;

			Ctl ProcessEvent(const RE::TESHitEvent* e, RE::BSTEventSource<RE::TESHitEvent>*) override {
				if (e && e->target && e->target->IsPlayerRef() && (!e->cause || !e->cause->IsPlayerRef()))
					SKSE::GetTaskInterface()->AddTask([] { Watch(); });
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESDeathEvent* e, RE::BSTEventSource<RE::TESDeathEvent>*) override {
				if (e && e->dead && e->actorKiller && e->actorKiller->IsPlayerRef())
					SKSE::GetTaskInterface()->AddTask([] { Watch(); });
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESEnterBleedoutEvent* e, RE::BSTEventSource<RE::TESEnterBleedoutEvent>*) override {
				if (e && e->actor && e->actor->IsPlayerRef())
					SKSE::GetTaskInterface()->AddTask([] {
						auto* pc = PC();
						if (!pc) return;
						const double now = Now();
						s.relockAt = now + 17.0;   // Respawn turns saving back on after a bleedout
						s.holdUntil = now + 15.0;  // Respawn: down, fade, move, push-away ragdoll
						s.respawnAt = now + 20.0;
						s.downCell = pc->GetParentCell(); s.downWorld = pc->GetWorldspace();
						s.downX = pc->GetPositionX(); s.downY = pc->GetPositionY();
					});
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESActorLocationChangeEvent* e, RE::BSTEventSource<RE::TESActorLocationChangeEvent>*) override {
				if (e && e->actor && e->actor->IsPlayerRef())
					SKSE::GetTaskInterface()->AddTask([] { s.safe = SafeHere(); ApplyLock(); });  // no save: walking past places outdoors
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESCellFullyLoadedEvent*, RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) override {
				SKSE::GetTaskInterface()->AddTask([] {
					auto* pc = PC();
					if (!pc) return;
					auto* c = pc->GetParentCell();
					auto* w = pc->GetWorldspace();
					const bool inside = c && c->IsInteriorCell();
					const bool moved = inside != s.lastInterior || w != s.lastWorld || (inside && c != s.lastCell);
					s.lastInterior = inside; s.lastWorld = w; s.lastCell = c;
					s.holdUntil = (std::max)(s.holdUntil, Now() + 2.0);
					if (moved) { s.safe = SafeHere(); ApplyLock(); AutoSave("new area"); }
				});
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::TESContainerChangedEvent* e, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
				if (!e || !g_token || e->baseObj != g_token->GetFormID() || e->oldContainer != 0x14 || e->itemCount <= 0) return Ctl::kContinue;
				const auto to = e->newContainer; const auto n = e->itemCount; const auto ref = e->reference;
				SKSE::GetTaskInterface()->AddTask([to, n, ref] {
					if (s.pendingTake > 0) { s.pendingTake = (std::max)(0, s.pendingTake - n); return; }
					auto* pc = PC();
					if (!pc) return;
					if (auto* dest = to ? RE::TESForm::LookupByID<RE::TESObjectREFR>(to) : nullptr)
						dest->RemoveItem(g_token, n, RE::ITEM_REMOVE_REASON::kStoreInContainer, nullptr, pc);
					else if (auto dropped = RE::TESObjectREFR::LookupByHandle(ref.native_handle()); dropped)
						pc->PickUpObject(dropped.get(), n, false, false);
					else
						pc->AddObjectToContainer(g_token, nullptr, n, nullptr);
				});
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
				if (!e) return Ctl::kContinue;
				if (e->menuName == RE::SleepWaitMenu::MENU_NAME && e->opening) {
					SKSE::GetTaskInterface()->AddTask([] {
						auto* pc = PC();
						if (pc && pc->AsActorState()->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal && !s.pending) DoSave("autosave: bed");
					});
				} else if (e->menuName == RE::JournalMenu::MENU_NAME) {
					const bool opening = e->opening;
					SKSE::GetTaskInterface()->AddTask([opening] {
						if (opening) {
							s.savedInJournal = false;
							s.journalUnlocked = !s.safe && TokenCount() > 0;
							Lock(!s.safe && !s.journalUnlocked);  // Save works while the journal is open and you hold a token
						} else {
							if (s.journalUnlocked && s.savedInJournal) Spend("manual save");
							s.journalUnlocked = false;
							ApplyLock();
						}
					});
				}
				return Ctl::kContinue;
			}
			Ctl ProcessEvent(RE::InputEvent* const* a_ev, RE::BSTEventSource<RE::InputEvent*>*) override {
				if (!a_ev) return Ctl::kContinue;
				for (auto* ev = *a_ev; ev; ev = ev->next) {
					auto* b = ev->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					auto* ue = RE::UserEvents::GetSingleton();
					if (!ue || b->QUserEvent() != ue->quicksave) continue;
					SKSE::GetTaskInterface()->AddTask([] {
						auto* pc = PC();
						if (!pc || RE::UI::GetSingleton()->GameIsPaused()) return;
						logger::info("Save Tokens: F5 (safe {}, tokens {}, combat {}, pending {})", s.safe, TokenCount(), pc->IsInCombat(), s.pending);
						if (s.safe) {  // inn, house, temple, town interior...: free
							if (!s.pending) DoSave("quicksave, safe place");
							return;
						}
						if (TokenCount() <= 0) { Note("No Save Token: you can't save here yet."); ApplyLock(); return; }
						if (pc->IsInCombat()) { Note("Can't save in combat: token kept."); return; }
						if (s.pending) return;
						Note("Saving once things are calm...");
						Begin("Save Token used", 20.0, true);
					});
				}
				return Ctl::kContinue;
			}
		};
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/SaveTokens.ini") >= 0)
			g_on = ini.GetBoolValue("SaveTokens", "Enabled", false);
		logger::info("Save Tokens (native): {}", g_on ? "on" : "off (the Papyrus version runs)");
		if (g_on && !REL::Module::IsAE()) { logger::warn("Save Tokens: AE only, off"); g_on = false; }
		if (!g_on) return;
		g_token = FlipFind::As<RE::TESBoundObject>(0x801, "FLIP - Save Tokens.esp");
		if (!g_token) { logger::warn("Save Tokens: token 0x801 in FLIP - Save Tokens.esp not found, off"); g_on = false; return; }
		auto* src = RE::ScriptEventSourceHolder::GetSingleton();
		src->AddEventSink<RE::TESHitEvent>(Sinks::Get());
		src->AddEventSink<RE::TESDeathEvent>(Sinks::Get());
		src->AddEventSink<RE::TESEnterBleedoutEvent>(Sinks::Get());
		src->AddEventSink<RE::TESActorLocationChangeEvent>(Sinks::Get());
		src->AddEventSink<RE::TESCellFullyLoadedEvent>(Sinks::Get());
		src->AddEventSink<RE::TESContainerChangedEvent>(Sinks::Get());
		RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(Sinks::Get());
		RE::BSInputDeviceManager::GetSingleton()->AddEventSink(static_cast<RE::BSTEventSink<RE::InputEvent*>*>(Sinks::Get()));
		QuickSaveHook::func = REL::Relocation<std::uintptr_t>{ RE::VTABLE_QuickSaveLoadHandler[0] }.write_vfunc(0x1, QuickSaveHook::thunk);
		logger::info("Save Tokens: the game's own quicksave is off; F5 goes through the token rules");
	}

	void OnGameLoaded() {
		if (g_on) SKSE::GetTaskInterface()->AddTask([] { Setup(); });
	}

	void OnSaved() {
		if (!g_on) return;
		SKSE::GetTaskInterface()->AddTask([] {
			const double now = Now();
			if (RE::UI::GetSingleton()->IsMenuOpen(RE::JournalMenu::MENU_NAME) && !s.ourSave) s.savedInJournal = true;
			s.ourSave = false;
			s.lastSave = now;
			if (TokenCount() <= 0 && !s.savedInJournal) s.tokenAt = now + kTokenDelay;  // the 2 minutes restart from any save
			s.relockAfterSave = now + 1.0;  // let the save finish, then lock again
		});
	}

	void Tick() {
		if (!g_on) return;
		const double now = Now();
		if (s.relockAfterSave > 0 && now >= s.relockAfterSave) {
			s.relockAfterSave = 0;
			if (!s.journalUnlocked) ApplyLock();
		}
		if (s.tokenAt > 0 && now >= s.tokenAt) {
			s.tokenAt = 0;
			if (TokenCount() <= 0 && PC()) {
				PC()->AddObjectToContainer(g_token, nullptr, 1, nullptr);
				Note("Save Token ready: you can save once.");
			}
		}
		if (s.relockAt > 0 && now >= s.relockAt) { s.relockAt = 0; ApplyLock(); }
		if (s.respawnAt > 0 && now >= s.respawnAt) {
			s.respawnAt = 0;
			if (Respawned()) AutoSave("respawned");
		}
		if (s.watching && now >= s.nextFight) {
			s.nextFight = now + 2.0;
			if (PC() && PC()->IsInCombat()) s.fightCalm = 0;
			else if (++s.fightCalm >= 2) { s.watching = false; AutoSave("fight over"); }
		}
		if (s.pending && now >= s.nextCheck) {
			s.nextCheck = now + kStep;
			if (now > s.deadline) {
				s.pending = false;
				if (s.pendingToken) Note("Never calm enough to save: token kept.");
				else logger::info("Save Tokens: autosave skipped ({}): never calm", s.why);
			} else if (!CanSave()) s.quiet = 0;
			else if (++s.quiet >= kCalmChecks) {
				s.pending = false;
				if (s.pendingToken) {
					if (TokenCount() <= 0) return;
					s.pendingTake += 1;
					PC()->RemoveItem(g_token, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
				}
				DoSave(s.why);
			}
		}
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (!g_on) return;
		const float remaining = s.tokenAt > 0 ? static_cast<float>((std::max)(0.0, s.tokenAt - Now())) : -1.0f;
		if (a_intfc->OpenRecord('STOK', 1)) a_intfc->WriteRecordData(&remaining, sizeof(remaining));
	}

	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t, std::uint32_t a_length) {
		float r = -1;
		if (a_length == sizeof(r) && a_intfc->ReadRecordData(&r, sizeof(r))) s.savedRemaining = r;
	}

	void Revert() { s.savedRemaining = -1; }
}
