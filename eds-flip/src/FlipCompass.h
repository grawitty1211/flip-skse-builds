#pragma once

// FLIP Plain Compass needle (was PC_PlayerAlias's 0.1 s loop, v4). Off unless
// Data/SKSE/Plugins/EquipmentDurability/Compass.ini [Compass] Enabled=1 (install swaps in PC_PlayerAlias v8 without the loop).
namespace FlipCompass {
	void Init();
	void Tick();  // main thread, every unpaused frame
}
