#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UMobaVisionSubsystem;

// Local commands only. A chosen actor is a preference, never authorization to hit.
namespace MobaLocalTargeting
{
bool CanSelect(const APawn& Hero, const AActor* Unit);
AActor* Assist(const APawn& Hero, FVector Point, AActor* Direct, float Range);
AActor* Prioritize(const APawn& Hero, const UMobaVisionSubsystem& Sight, float Range);
}
