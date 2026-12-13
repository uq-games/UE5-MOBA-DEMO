#pragma once

#include "UObject/Interface.h"
#include "MobaUnitDeathListener.generated.h"

class AActor;
class AMobaCharacterBase;

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class MOBADEMO_API UMobaUnitDeathListener : public UInterface
{
	GENERATED_BODY()
};

class MOBADEMO_API IMobaUnitDeathListener
{
	GENERATED_BODY()

public:
	virtual void NotifyUnitDamaged(AActor& Victim, AActor* Attacker, float Damage) = 0;
	virtual void HandleUnitDied(AActor& Victim, AActor* KillerActor) = 0;
};
