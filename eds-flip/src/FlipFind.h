#pragma once
#include <cstring>
#include <format>
#include <string_view>

// Dec 4: TESDataHandler::LookupForm returned nothing for our ESL-flagged plugins in the user's game (the log said
// "token 0x801 in FLIP - Save Tokens.esp not found" and "bottle none", though both forms load). Fallback: walk the form
// map once and take the form whose first file is that plugin and whose local id matches. Only used at start-up.
namespace FlipFind {
	inline RE::TESForm* Form(RE::FormID a_local, std::string_view a_plugin) {
		if (auto* dh = RE::TESDataHandler::GetSingleton())
			if (auto* f = dh->LookupForm(a_local, a_plugin)) return f;
		const auto [map, lock] = RE::TESForm::GetAllForms();
		if (!map) return nullptr;
		RE::TESForm* hit = nullptr;
		{
			const RE::BSReadLockGuard guard{ lock.get() };
			for (auto& [id, form] : *map) {
				if (!form) continue;
				const RE::FormID local = (id >> 24) == 0xFE ? (id & 0xFFF) : (id & 0xFFFFFF);
				if (local != (a_local & 0xFFFFFF)) continue;
				const auto* file = form->GetFile(0);
				if (file && file->GetFilename().size() == a_plugin.size() &&
					_strnicmp(file->GetFilename().data(), a_plugin.data(), a_plugin.size()) == 0) {
					hit = form;
					break;
				}
			}
		}
		logger::info("FlipFind: {:X} in {} -> {}", a_local, a_plugin, hit ? std::format("{:08X} (form map)", hit->GetFormID()) : "not found");
		return hit;
	}

	template <class T>
	T* As(RE::FormID a_local, std::string_view a_plugin) {
		auto* f = Form(a_local, a_plugin);
		return f ? f->As<T>() : nullptr;
	}
}
