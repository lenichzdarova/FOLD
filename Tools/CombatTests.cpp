// Run without an Unreal installation. Includes the same scheduling and damage code as the game.
#include "Combat/FOLDCombatMath.h"
#include "Combat/FOLDTurnManager.h"
#include <cassert>
#include <random>
#include <set>

int main()
{
	std::mt19937 Random(1234);
	for (int Trial = 0; Trial < 1000; ++Trial)
	{
		FFOLDTurnManager Turns;
		std::vector<int> Priorities(2 + Random() % 30);
		const int First = static_cast<int>(Random() % Priorities.size());
		for (int Round = 1; Round <= 5; ++Round)
		{
			for (auto& Priority : Priorities) Priority = Random() % 5;
			std::set<int> Seen;
			int Previous = -1;
			const int Count = static_cast<int>(Priorities.size());
			for (int Index = 0; Index < Count; ++Index)
			{
				auto Rank = [&](int Entry) { return Priorities.at(Entry); };
				const int Next = Turns.Advance(static_cast<int>(Priorities.size()), Rank, First);
				assert(Turns.Round() == Round && Next < Count && Seen.insert(Next).second);
				if (!Index) Priorities.push_back(100);
				if (!Index && Round == 1) { assert(Next == First); continue; }
				if (Previous >= 0)
					assert(Rank(Previous) > Rank(Next) || (Rank(Previous) == Rank(Next) && Previous < Next));
				Previous = Next;
			}
		}
	}

	using namespace FOLDCombat;
	const FWeights Rules;
	FFactors Input;
	Input.Skill = 75;
	Input.CriticalChance = 10;
	Input.Resistance = 20;
	Input.Threshold = 2;
	assert(Chance(Input, Rules) == 75);
	assert(Resolve(Input, Rules, 75, 11, 12).Damage == 8);
	assert(Resolve(Input, Rules, 75, 10, 12).Damage == 17);
	assert(Resolve(Input, Rules, 76, 1, 12).Critical);
	for (int Index = 0; Index < 100000; ++Index)
	{
		Input.Skill = static_cast<int>(Random());
		Input.Distance = static_cast<int>(Random());
		Input.Resistance = static_cast<int>(Random());
		const int Hit = Chance(Input, Rules);
		assert(Hit >= Rules.Minimum && Hit <= Rules.Maximum);
		const auto Result = Resolve(Input, Rules, 1 + Random() % 100, 1 + Random() % 100, Random() % 100000);
		assert(Result.Damage >= 0 && (Result.Hit || !Result.Damage));
	}
}
