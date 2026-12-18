#pragma once

#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "MobaCombatUnitInterface.generated.h"

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class MOBADEMO_API UMobaCombatUnitInterface : public UInterface
{
	GENERATED_BODY()
};

class MOBADEMO_API IMobaCombatUnitInterface
{
	GENERATED_BODY()
  public:
	virtual bool IsUnitDead() const = 0;
	virtual void HandleUnitDeath(AActor *Killer) = 0;
	virtual float GetCombatRadius() const = 0;
	virtual FGameplayTag GetUnitTypeTag() const = 0;
	virtual bool IsTargetableForCombat() const = 0;

	static bool CanAttack(const AActor *Source, const AActor *Target);
	// Acquisition requires sight. Keep CanAttack separate for untargeted volumes and existing damage effects.
	static bool CanAcquire(const AActor* Source, const AActor* Target);
	static float EdgeDistance(const AActor &Source, const AActor &Target);
	static AActor *FindTarget(AActor &Source, float Range, bool bTower);
};
