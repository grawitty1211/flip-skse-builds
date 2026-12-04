#pragma once

// FLIP Dec 5: three more Papyrus systems done natively. Data/SKSE/Plugins/EquipmentDurability/Native.ini switches each one
// ([Pace] / [Outfits] / [Favorites] Enabled; all off when the file is missing).
//  - FlipPace: Wanderer's Pace (WPC_PlayerAlias v6.0): out-of-combat sprint drain / attack costs / flat regen, the
//    after-fight Second Wind, the ridden horse's regen. WPC_PlayerAlias v7 only hands over its old regen cut.
//  - FlipOutfit: Work Uniforms outfits (Shift+F1-F4 wear, Ctrl+F2-F4 edit). Pieces stay in your pack, can be in several
//    outfits, are hidden from item lists outside the edit pouch. WU_Main v3 only hands over the pouches.
//  - FlipFav: Persistent Favorites without its crashes: what you favorited (yellow) or marked important (red star,
//    Double Favorite As Important's hotkey 0xFA) is favorited the same way again when it comes back to you.
namespace FlipPace {
	void Init();
	void OnGameLoaded();
	void Tick();
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void Revert();
}
namespace FlipOutfit {
	void Init();
	void OnGameLoaded();
	void Tick();
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void Revert();
}
namespace FlipFav {
	void Init();
	void OnGameLoaded();
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void Revert();
}
