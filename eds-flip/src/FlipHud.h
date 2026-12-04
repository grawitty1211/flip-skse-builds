#pragma once

// FLIP Durability HUD (was DH_PlayerAlias.pex): overall opacity and when the icon row shows
// (0 Always / 1 In combat / 2 Hotkey only), read from Data/Interface/DurabilityHUD.txt, which the
// Durability HUD MCM page writes. Runs inside the HUD's own update, so no script and no lag.
namespace FlipHud {
	void Tick(RE::GFxMovieView* a_movie);  // DurabilityMenu::AdvanceMovie, ~6 times a second
	void OnKey(std::uint32_t a_scanCode);   // a key went down (no menu open)
	void Reload();                          // settings may have changed (MCM closed, game loaded)
}
