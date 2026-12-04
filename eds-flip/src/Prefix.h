#pragma once

// FLIP: Terraria-style prefixes. The prefix lives in the item's own custom name
// ("Savage Iron Sword"), so the engine saves it and EDS still adds "(Fine)".
namespace Prefix {
	bool Enabled();
	void RegisterSerialization();                                  // SKSEPlugin_Load
	void Init();                                                   // kDataLoaded: ini, hooks, event sinks
	void OnGameLoaded();                                           // kPostLoadGame / kNewGame
	void RollList(RE::TESBoundObject* a_obj, RE::ExtraDataList* a_list);  // one instance, only if not rolled yet
	void RollInventory(RE::TESObjectREFR* a_ref, RE::TESBoundObject* a_only = nullptr);  // splits plain stacks
	bool SkipWear(RE::Actor* a_actor, RE::TESForm* a_base);       // carried-over shield care patch
}
