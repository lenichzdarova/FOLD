#pragma once

#include "CoreMinimal.h"
#include "FNavGraph.h"
#include "FNavPath.h"

class PathBuilder
{
public:
	PathBuilder(const FNavGraph* Graph, FNavPathQuery Query);
	bool Success() const { return Path.IsValid(); }
	FNavPath GetPath() const { return Path; }

private:
	FNavPath Path;
};
