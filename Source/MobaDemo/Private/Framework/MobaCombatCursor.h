#pragma once

#include "CoreMinimal.h"

class AActor;
class AMobaPlayerController;
class APawn;
struct FHitResult;

// A synchronous, stack-only cursor query. No stored actor references survive a click.
struct FMobaCombatCursor
{
	FMobaCombatCursor(const AMobaPlayerController& InController, const APawn& InHero)
	    : Controller(InController), Hero(InHero) {}

	bool Trace(FHitResult& Hit) const;
	bool Resolve(FVector& Point, AActor*& Target, float AssistRange, FVector* OutDirection = nullptr) const;
	FVector Direction() const;

private:
	FVector ResolveDirection(const FHitResult* Sample) const;
	const AMobaPlayerController& Controller;
	const APawn& Hero;
};
