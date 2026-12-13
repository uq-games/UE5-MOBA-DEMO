#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "MobaGA_MeleeSweep.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_MeleeSweep : public UMobaTargetedMontageAbility
{
	GENERATED_BODY()

public:
	virtual float GetCastRange() const override { return AttackRange; }

protected:
	virtual void ResolveHit_Implementation(AActor* SourceCharacter) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Melee")
	float AttackRange = 250.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Melee")
	float AttackRadius = 150.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Melee")
	float AttackForwardOffset = 120.0f;
};
