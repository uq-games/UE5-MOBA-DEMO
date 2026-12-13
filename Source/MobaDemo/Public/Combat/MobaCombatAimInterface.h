#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MobaCombatAimInterface.generated.h"

class APawn;

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class MOBADEMO_API UMobaCombatAimInterface : public UInterface
{
	GENERATED_BODY()
};

class MOBADEMO_API IMobaCombatAimInterface
{
	GENERATED_BODY()

public:
	virtual AActor* GetCombatAimTarget() const { return nullptr; }
	virtual FVector GetCombatAimDirection(const APawn& Avatar) const = 0;
};
