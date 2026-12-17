#pragma once

#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"

inline constexpr ECollisionChannel ECC_MobaCreep = ECC_GameTraceChannel1;

namespace MobaCollision
{
inline FCollisionObjectQueryParams LivingUnitObjects()
{
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_MobaCreep);
	return Objects;
}
inline FCollisionObjectQueryParams CombatUnitObjects()
{
	auto Objects = LivingUnitObjects();
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	return Objects;
}
// Object traces don't consult the pawn's response table. Exclude query-only gameplay volumes.
inline constexpr FMaskFilter TriggerMask = 1;
inline FCollisionObjectQueryParams TerrainAndStructureObjects()
{
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.IgnoreMask = TriggerMask;
	return Objects;
}
} // namespace MobaCollision
