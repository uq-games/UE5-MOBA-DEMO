#pragma once

#include "CoreMinimal.h"

class AActor;
class APlayerController;

// All offsets are in local, DPI-scaled viewport units. No movement or widget writes.
namespace MobaOverheadLayout
{
FVector2D Offset(const APlayerController* Viewer, const AActor& Unit, bool bMarked, FVector2D Previous, float Delta);
}
