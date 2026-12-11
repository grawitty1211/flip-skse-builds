// FLIP Dec 11 (user: a near-empty HUD - your level, health, stamina and magicka only while you hold the compass in your
// off hand; no enemy info): every 0.25 s the HUD's health / magicka / stamina meters are shown only while Plain Compass's
// "Compass" (PlainCompass.esp 0x801, a torch-like light) is in your left hand, held fully visible then; a small
// "Level N  (P%)" line sits just above the health meter at the same time. The vanilla enemy health bar is always hidden.
// TrueHUD's player widget, actor info bars and boss bars are off in FLIP - MCM Settings' TrueHUD.ini.
// Native.ini [StatsHud]: Enabled (1), EnemyHealth (0 = hidden).
#include "SimpleIni.h"
#include <algorithm>
#include <chrono>
#include <format>
#include <string>
#include <thread>

namespace FlipStatsHud {
	namespace {
		RE::TESForm* g_compass = nullptr;
		bool g_enemy = false;

		bool Held() {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			return pc && g_compass && pc->GetEquippedObject(true) == g_compass;
		}

		void Apply() {
			auto* ui = RE::UI::GetSingleton();
			if (!ui) return;
			auto hud = ui->GetMenu(RE::HUDMenu::MENU_NAME);
			RE::GFxMovieView* mv = hud ? hud->uiMovie.get() : nullptr;
			if (!mv) return;
			const bool held = Held();
			const std::string base = "_root.HUDMovieBaseInstance.";
			for (const char* n : { "Health", "Magica", "Stamina" }) {
				mv->SetVariable((base + n + "._visible").c_str(), RE::GFxValue(held));
				if (held) mv->SetVariable((base + n + "._alpha").c_str(), RE::GFxValue(100.0));
			}
			if (!g_enemy) mv->SetVariable((base + "EnemyHealth_mc._visible").c_str(), RE::GFxValue(false));

			// the level line, made once inside the HUD
			const std::string tf = base + "FLIP_Lvl";
			RE::GFxValue t;
			if (!mv->GetVariable(&t, tf.c_str()) || !t.IsDisplayObject()) {
				if (!held) return;
				RE::GFxValue root;
				if (!mv->GetVariable(&root, "_root.HUDMovieBaseInstance") || !root.IsDisplayObject()) return;
				RE::GFxValue args[6] = { RE::GFxValue("FLIP_Lvl"), RE::GFxValue(31001.0), RE::GFxValue(0.0), RE::GFxValue(0.0), RE::GFxValue(320.0),
					RE::GFxValue(32.0) };
				root.Invoke("createTextField", nullptr, args, 6);
				mv->SetVariable((tf + ".embedFonts").c_str(), RE::GFxValue(true));
				mv->SetVariable((tf + ".html").c_str(), RE::GFxValue(true));
				mv->SetVariable((tf + ".selectable").c_str(), RE::GFxValue(false));
			}
			mv->SetVariable((tf + "._visible").c_str(), RE::GFxValue(held));
			if (!held) return;
			auto* pc = RE::PlayerCharacter::GetSingleton();
			int pct = 0;
			if (auto* sk = pc->GetInfoRuntimeData().skills; sk && sk->data && sk->data->levelThreshold > 0.f)
				pct = static_cast<int>(std::clamp(sk->data->xp / sk->data->levelThreshold, 0.f, 1.f) * 100.f);
			RE::GFxValue x, y;
			if (mv->GetVariable(&x, (base + "Health._x").c_str()) && mv->GetVariable(&y, (base + "Health._y").c_str()) && x.IsNumber() && y.IsNumber()) {
				mv->SetVariable((tf + "._x").c_str(), RE::GFxValue(x.GetNumber() - 160.0));
				mv->SetVariable((tf + "._y").c_str(), RE::GFxValue(y.GetNumber() - 40.0));
			}
			const auto text = std::format("<p align='center'><font face='$EverywhereMediumFont' size='18' color='#EBE3D0'>Level {}  ({}%)</font></p>",
				pc->GetLevel(), pct);
			mv->SetVariable((tf + ".htmlText").c_str(), RE::GFxValue(text.c_str()));
		}
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		bool on = true;
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Native.ini") >= 0) {
			on = ini.GetBoolValue("StatsHud", "Enabled", true);
			g_enemy = ini.GetBoolValue("StatsHud", "EnemyHealth", false);
		}
		if (!on) return;
		g_compass = RE::TESDataHandler::GetSingleton()->LookupForm(0x801, "PlainCompass.esp");
		logger::info("FlipStatsHud: meters only with the compass in hand ({}), enemy health bar {}", g_compass != nullptr, g_enemy ? "on" : "hidden");
		if (!g_compass) return;
		std::thread([] {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
				SKSE::GetTaskInterface()->AddUITask([] { Apply(); });
			}
		}).detach();
	}
}

void FlipStatsHudInit() { FlipStatsHud::Init(); }
