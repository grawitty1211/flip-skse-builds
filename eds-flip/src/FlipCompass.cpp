#include "FlipCompass.h"
#include "SimpleIni.h"
#include <chrono>
#include <cmath>
#include <numbers>

// While the Compass (PlainCompass.esp 0x801) is in your left hand in first person, the needle node PC_Needle of the
// first-person model gets Rz(heading) every frame: north straight up when you face north, left when you face east (the
// same matrix PC_PlayerAlias v4 set, without the 0.1 s steps, the 2 degree threshold or script lag). Swing (seconds,
// 0 = none) lets the needle settle a moment like a real one.
namespace FlipCompass {
	namespace {
		bool g_on = false;
		float g_swing = 0.08f;
		RE::TESForm* g_compass = nullptr;
		bool g_shown = false;
		float g_angle = 0.0f;
		double g_last = 0;

		double Now() {
			using namespace std::chrono;
			return duration<double>(steady_clock::now().time_since_epoch()).count();
		}

		float Wrap(float a) {
			constexpr float pi = std::numbers::pi_v<float>;
			while (a > pi) a -= 2 * pi;
			while (a < -pi) a += 2 * pi;
			return a;
		}
	}

	void Init() {
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile("Data/SKSE/Plugins/EquipmentDurability/Compass.ini") >= 0) {
			g_on = ini.GetBoolValue("Compass", "Enabled", false);
			g_swing = static_cast<float>(ini.GetDoubleValue("Compass", "Swing", 0.08));
		}
		if (g_on) {
			if (auto* dh = RE::TESDataHandler::GetSingleton()) g_compass = dh->LookupForm(0x801, "PlainCompass.esp");
			if (!g_compass) g_on = false;
		}
		logger::info("Compass needle (native): {}", g_on ? "on" : "off");
	}

	void Tick() {
		if (!g_on) return;
		const double now = Now();
		const float dt = static_cast<float>(now - g_last);
		g_last = now;
		auto* pc = RE::PlayerCharacter::GetSingleton();
		auto* cam = RE::PlayerCamera::GetSingleton();
		if (!pc || !cam || !cam->IsInFirstPerson() || pc->GetEquippedObject(true) != g_compass) { g_shown = false; return; }
		auto* root = pc->Get3D(true);
		static const RE::BSFixedString kNeedle{ "PC_Needle" };  // made on first use: the game's string pool is up by then
		auto* needle = root ? root->GetObjectByName(kNeedle) : nullptr;
		if (!needle) { g_shown = false; return; }
		const float heading = pc->GetAngleZ();
		if (!g_shown || g_swing <= 0.0f || dt <= 0.0f || dt > 0.5f) g_angle = heading;  // first frame back: no swing in from an old angle
		else g_angle = Wrap(g_angle + Wrap(heading - g_angle) * (1.0f - std::exp(-dt / g_swing)));
		g_shown = true;
		const float s = std::sin(g_angle), c = std::cos(g_angle);
		auto& r = needle->local.rotate.entry;
		r[0][0] = c; r[0][1] = -s; r[0][2] = 0.0f;
		r[1][0] = s; r[1][1] = c;  r[1][2] = 0.0f;
		r[2][0] = 0.0f; r[2][1] = 0.0f; r[2][2] = 1.0f;
		RE::NiUpdateData ud{};
		needle->Update(ud);
	}
}
