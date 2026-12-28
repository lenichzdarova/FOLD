#pragma once

#include <algorithm>
#include <vector>

// Indices are stable for the lifetime of an encounter. Late arrivals enter next round.
class FFOLDTurnManager
{
public:
	int Active() const { return Cursor < Schedule.size() ? Schedule[Cursor] : -1; }
	int Round() const { return Number; }

	template<class Priority>
	int Advance(int Count, Priority Initiative, int Initiator)
	{
		if (Cursor < Schedule.size()) ++Cursor;
		if (Cursor == Schedule.size())
		{
			++Number;
			Cursor = 0;
			Schedule.clear();
			for (int Index = 0; Index < Count; ++Index) Schedule.push_back(Index);
			std::stable_sort(Schedule.begin(), Schedule.end(), [&](int A, int B)
			{
				if (Number == 1 && (A == Initiator || B == Initiator)) return A == Initiator && A != B;
				return Initiative(A) > Initiative(B);
			});
		}
		return Active();
	}

private:
	std::vector<int> Schedule;
	std::size_t Cursor = 0;
	int Number = 0;
};
