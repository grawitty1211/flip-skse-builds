#include "FlipTorch.h"
#include "SimpleIni.h"
#include <chrono>

// A torch burns Seconds (240) in all, counted only while it is in your left hand and the game runs (menus pause it).
// What is left is kept when you put it away, drop it or save (cosave 'TRCH'). WarnAt (30) s left: "Your torch is
// burning low". Zero: that torch is used up ("Your torch burned out") and the next one starts fresh.
namespace FlipTorch {
	namespace {
		bool g_on = false;
		float g_total = 240.0f, g_warn = 30.0f;
		float g_left = -1.0f;  // seconds left on the torch you're burning; < 0 = a fresh one
		double g_last = 0;

		double Now() {
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Torch.ini") >= 0) {
			g_on = ini.GetBoolValue("Torch", "Enabled", false);
			g_total = static_cast<float>(ini.GetDoubleValue("Torch", "Seconds", 240.0));
			g_warn = static_cast<float>(ini.GetDoubleValue("Torch", "WarnAt", 30.0));
		}
		if (g_total < 1.0f) g_total = 240.0f;
		logger::info("Torch burn (native): {} ({} s, warn at {} s)", g_on ? "on" : "off", g_total, g_warn);
	}

	void Tick() {
		if (!g_on) return;
		const double now = Now();
		const double dt = now - g_last;
		g_last = now;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* held = pc ? pc->GetEquippedObject(true) : nullptr;
		auto* torch = held && held->Is(RE::FormType::Light) ? held->As<RE::TESBoundObject>() : nullptr;
		if (!torch || dt <= 0.0 || dt > 0.5) return;  // no torch, or the first frame after a pause / load: the gap doesn't count
		if (g_left <= 0.0f) g_left = g_total;
		const float before = g_left;
		g_left -= static_cast<float>(dt);
		if (g_left <= 0.0f) {
			g_left = g_total;
			pc->RemoveItem(torch, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			RE::DebugNotification("Your torch burned out");
		} else if (before > g_warn && g_left <= g_warn) {
			RE::DebugNotification("Your torch is burning low");
		}
	}

	void Save(SKSE::SerializationInterface* a_intfc) {
		if (g_on && a_intfc->OpenRecord('TRCH', 1)) a_intfc->WriteRecordData(&g_left, sizeof(g_left));
	}

	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length) {
		float v = -1.0f;
		if (a_length == sizeof(v) && a_intfc->ReadRecordData(&v, sizeof(v))) g_left = v;
	}

	void Revert() { g_left = -1.0f; }
}
