#pragma once

#include "CoreMinimal.h"

// A normal ground click has one candidate. Near a building, prefer the closest walkable
// side and probe adjacent positions if its first projected polygon is unreachable.
struct FMobaMoveGoal
{
	explicit FMobaMoveGoal(FVector Click) : Point(Click) {}

	bool TryStructure(const FVector& Start, const FVector& Center, double HalfExtent)
	{
		const FVector Offset = Point - Center;
		if (FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)) > HalfExtent + 45.)
			return false;
		Outward = (Offset.Size2D() < HalfExtent * .55 ? Start - Center : Offset).GetSafeNormal2D();
		if (Outward.IsNearlyZero())
			Outward = FVector::ForwardVector;
		const double Axis = FMath::Max(FMath::Abs(Outward.X), FMath::Abs(Outward.Y));
		Point = Center + Outward * ((HalfExtent + 85.) / Axis);
		Point.Z = Start.Z;
		return true;
	}

	bool IsStructure() const { return !Outward.IsNearlyZero(); }
	int32 NumProbes() const { return IsStructure() ? UE_ARRAY_COUNT(Offsets) : 1; }
	FVector Probe(int32 Index) const
	{
		check(Index >= 0 && Index < NumProbes());
		const FVector Tangent(-Outward.Y, Outward.X, 0);
		return Point + Outward * Offsets[Index].X + Tangent * Offsets[Index].Y;
	}

private:
	inline static const FVector2D Offsets[] = {{0, 0}, {65, 0}, {65, 96}, {65, -96}, {150, 0}};
	FVector Point;
	FVector Outward = FVector::ZeroVector;
};
