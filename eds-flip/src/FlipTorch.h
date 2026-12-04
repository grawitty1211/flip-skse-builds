#pragma once

// FLIP torch burn (was Worthwhile Fishing's WF_PlayerAlias OnUpdate, v7.7). Off unless
// Data/SKSE/Plugins/EquipmentDurability/Torch.ini [Torch] Enabled=1 (install swaps in WF_PlayerAlias v7.8 without it).
namespace FlipTorch {
	void Init();
	void Tick();  // main thread, every unpaused frame
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void Revert();
}
