#pragma once

// FLIP Save Tokens, native version (was FLIP_ST_Player.pex). Off unless
// Data/SKSE/Plugins/EquipmentDurability/SaveTokens.ini [SaveTokens] Enabled=1 (install swaps the pex for a stub).
namespace FlipSave {
	void Init();                                          // kDataLoaded
	void OnGameLoaded();                                  // kPostLoadGame / kNewGame
	void OnSaved();                                       // SKSE kSaveGame (any save)
	void Tick();                                          // main thread, every frame (Events OnUpdate hook)
	void Save(SKSE::SerializationInterface* a_intfc);     // cosave record 'STOK'
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t a_length);
	void Revert();
}
