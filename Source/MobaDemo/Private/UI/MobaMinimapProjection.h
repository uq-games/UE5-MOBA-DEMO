#pragma once

#include "CoreMinimal.h"

// The diagonal lane projects onto camera right and negative forward. A team swap rotates
// the map by 180 degrees. Keep the inverse next to the forward projection for drag input.
struct FMobaMinimapProjection
{
	FMobaMinimapProjection(FVector2D Min, FVector2D Max, bool bRedTeam)
	    : WorldMin(Min), WorldMax(Max), Center((Min + Max) * .5),
	      Span(FMath::Max(1., Max.X - Min.X + Max.Y - Min.Y) * (bRedTeam ? -1. : 1.))
	{
	}

	FVector2D ToUV(const FVector& Point) const
	{
		const FVector2D D = FVector2D(Point) - Center;
		return FVector2D(.5, .5) + FVector2D(D.X + D.Y, D.Y - D.X) / Span;
	}

	FVector2D ToWorld(const FVector2D& UV) const
	{
		const FVector2D D = UV - FVector2D(.5, .5);
		const FVector2D Point = Center + FVector2D(D.X - D.Y, D.X + D.Y) * (Span * .5);
		return {FMath::Clamp(Point.X, WorldMin.X, WorldMax.X), FMath::Clamp(Point.Y, WorldMin.Y, WorldMax.Y)};
	}

private:
	FVector2D WorldMin;
	FVector2D WorldMax;
	FVector2D Center;
	double Span;
};
