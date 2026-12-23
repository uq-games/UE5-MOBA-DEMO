#pragma once

#include "CoreMinimal.h"

// World-space radii are planar. Each pass copies the values it needs before it calls
// any widget, tag or visibility listeners that might unregister a unit.
struct FMobaSightCircle
{
	FVector Center;
	float Radius;

	bool Contains(const FVector& Point) const
	{
		return FVector::DistSquared2D(Point, Center) <= FMath::Square(Radius);
	}
};

namespace MobaSight
{
inline constexpr uint8 Blue = 1;
inline constexpr uint8 Red = 2;

struct FSource
{
	FMobaSightCircle Circle;
	uint8 TeamBit;
	int32 Bush;
	bool bTrueSight;
};

inline uint8 VisibleTeams(TConstArrayView<FSource> Sources, uint8 OwnTeam, const FVector& Point,
                          int32 Bush, bool bRevealed)
{
	uint8 Mask = OwnTeam;
	for (const FSource& Source : Sources)
	{
		if (Mask & Source.TeamBit)
			continue;
		if (Bush >= 0 && !bRevealed && Source.Bush != Bush && !Source.bTrueSight)
			continue;
		if (!Source.Circle.Contains(Point))
			continue;
		Mask |= Source.TeamBit;
		if (Mask == (Blue | Red))
			break;
	}
	return Mask;
}
}
