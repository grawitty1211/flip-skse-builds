#pragma once

// FLIP loot (Dec 4): Auto Loot Plus moved out of Papyrus (ALP_PlayerAlias v18 is now a stub that hands over the spoils
// satchel, old stash marks and lock-bash events), plus Cleared Ground drops without SPID death items:
//  - tokens: alive NPCs with a CGL_Drop_<list> keyword (SPID) roll their satchel list once, as soon as they are near
//    you (pickpocket them, or find them on the body); bodies that start dead get nothing;
//  - guts: rolled once, at the moment of death (no more re-rolls after a game restart).
// Data/SKSE/Plugins/EquipmentDurability/Loot.ini: [AutoLoot] Enabled, [Drops] Enabled (both off when the file is missing).
namespace FlipLoot {
	void Init();
	void OnGameLoaded();
	void Tick();  // main thread, every unpaused frame
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t a_length);
	void Revert();
}
