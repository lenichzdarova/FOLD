#pragma once

#include <algorithm>
#include <cstdint>

namespace FOLDCombat
{
	struct FFactors
	{
		int Skill = 0;
		int Accuracy = 0;
		int ArmorClass = 0;
		int Distance = 0;
		int Perception = 0;
		int StrengthDeficit = 0;
		int CriticalChance = 0;
		int Luck = 0;
		int Threshold = 0;
		int Resistance = 0;
		int DamagePercent = 100;
	};

	struct FWeights
	{
		int Minimum = 5;
		int Maximum = 95;
		int PerCell = 4;
		int PerStrength = 10;
		int CriticalPercent = 200;
		int FailureRisk = 10;
	};

	struct FOutcome
	{
		int Damage = 0;
		bool Hit = false;
		bool Critical = false;
	};

	inline int Chance(const FFactors& Input, const FWeights& Rules)
	{
		const auto Beyond = std::max<std::int64_t>(0, std::int64_t(Input.Distance) - Input.Perception);
		const auto Value = std::int64_t(Input.Skill) + Input.Accuracy - Input.ArmorClass
			- Beyond * std::clamp(Rules.PerCell, 0, 100)
			- std::int64_t(Input.StrengthDeficit) * std::clamp(Rules.PerStrength, 0, 100);
		const int Ceiling = std::clamp(Rules.Maximum, 0, 100);
		return static_cast<int>(std::clamp<std::int64_t>(Value, std::clamp(Rules.Minimum, 0, Ceiling), Ceiling));
	}

	// All rolls supplied by the caller. A preview never advances the random stream.
	inline FOutcome Resolve(const FFactors& Input, const FWeights& Rules, int HitRoll, int CriticalRoll, int Damage)
	{
		const bool Hit = HitRoll <= Chance(Input, Rules);
		if (!Hit) return {0, false, CriticalRoll <= std::int64_t(Rules.FailureRisk) - Input.Luck};
		const bool Critical = CriticalRoll <= Input.CriticalChance;
		std::int64_t Amount = std::int64_t(std::max(0, Damage)) * std::clamp(Input.DamagePercent, 0, 1000) / 100;
		if (Critical) Amount = Amount * std::clamp(Rules.CriticalPercent, 100, 1000) / 100;
		Amount = std::max<std::int64_t>(0, Amount - std::max(0, Input.Threshold));
		Amount = Amount * (100 - std::clamp(Input.Resistance, -100, 100)) / 100;
		return {static_cast<int>(std::min<std::int64_t>(Amount, 1000000)), true, Critical};
	}
}
