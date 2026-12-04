#include "FlipHud.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace FlipHud {
	namespace {
		using clock = std::chrono::steady_clock;
		int g_mode = 0, g_key = -1;
		float g_delay = 5.0f, g_opacity = 100.0f;
		bool g_loaded = false, g_shown = true, g_applied = false;
		clock::time_point g_until{}, g_nextCheck{};
		std::filesystem::file_time_type g_mtime{};

		void Load() {
			g_loaded = true;
			g_applied = false;
			std::ifstream f("Data/Interface/DurabilityHUD.txt");
			std::string line;
			while (std::getline(f, line)) {
				if (auto c = line.find(';'); c != std::string::npos) line.resize(c);
				auto eq = line.find('=');
				if (eq == std::string::npos) continue;
				auto trim = [](std::string s) {
					s.erase(0, s.find_first_not_of(" \t\r"));
					s.erase(s.find_last_not_of(" \t\r") + 1);
					return s;
				};
				const std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
				if (v.empty()) continue;
				try {
					if (k == "opacity") g_opacity = std::stof(v);
					else if (k == "mode") g_mode = std::stoi(v);
					else if (k == "hotkey") g_key = std::stoi(v);
					else if (k == "delay") g_delay = std::stof(v);
				} catch (...) {}
			}
		}
	}

	void Reload() { g_loaded = false; }

	void OnKey(std::uint32_t a_scanCode) {
		if (g_mode != 0 && g_key > 0 && a_scanCode == static_cast<std::uint32_t>(g_key))
			g_until = clock::now() + std::chrono::milliseconds(static_cast<int>(g_delay * 1000));
	}

	void Tick(RE::GFxMovieView* a_movie) {
		if (!a_movie) return;
		const auto now = clock::now();
		if (now >= g_nextCheck) {  // the MCM script rewrites the file after a load / a change: pick that up within 2 s
			g_nextCheck = now + std::chrono::seconds(2);
			std::error_code ec;
			const auto mt = std::filesystem::last_write_time("Data/Interface/DurabilityHUD.txt", ec);
			if (!ec && mt != g_mtime) { g_mtime = mt; g_loaded = false; }
		}
		if (!g_loaded) Load();
		bool want = true;
		if (g_mode == 1) {
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (pc && pc->IsInCombat()) g_until = now + std::chrono::milliseconds(static_cast<int>(g_delay * 1000));
			want = now < g_until;
		} else if (g_mode == 2)
			want = now < g_until;
		if (!g_applied) {
			RE::GFxValue op(static_cast<double>(g_opacity));
			a_movie->Invoke("_root.widget.SetOpacity", nullptr, &op, 1);
		}
		if (!g_applied || want != g_shown) {
			g_shown = want;
			RE::GFxValue b(want);
			a_movie->Invoke("_root.widget.SetShown", nullptr, &b, 1);
		}
		g_applied = true;
	}
}
