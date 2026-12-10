#pragma once

// FLIP Dec 10 (user): followers cost upkeep. Every follower you have (or had in the last 2 days) makes food, drinks and
// potions in shops cost +1x more, and the inn room +1x - except lovers (spouses, ORomance partners, anyone you slept with
// in OStim), who share your room. Native.ini [Upkeep] Enabled / Days / Cap.
namespace FlipUpkeep {
	void Init();
	void Tick();
	void Save(SKSE::SerializationInterface* a_intfc);
	void Load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void Revert();
}
