#pragma once

// FLIP Spirit Brewing, native version (was SB_PlayerAlias.pex). Off unless
// Data/SKSE/Plugins/EquipmentDurability/SpiritBrewing.ini [SpiritBrewing] Enabled=1 (install swaps the pex for a stub).
namespace FlipBrew {
	void Init();  // kDataLoaded: ini, the craft hook, event sinks
}
