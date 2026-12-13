#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "MobaGA_AreaImpact.generated.h"

class UGameplayEffect;

UCLASS()
class MOBADEMO_API UMobaGA_AreaImpact : public UMobaTargetedMontageAbility
{
	GENERATED_BODY()

public:
	UMobaGA_AreaImpact();
	virtual bool GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& OutInfo) const override;

protected:
	UPROPERTY(EditDefaultsOnly, Category="Ability|Area")
	FGameplayTagContainer AdditionalEffectsBlockedUnitTypes;
	virtual void ResolveHit_Implementation(AActor* SourceCharacter) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area")
	float SkillRadius = 300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area")
	float SkillForwardOffset = 200.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area")
	FGameplayTag ImpactCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area")
	TArray<TSubclassOf<UGameplayEffect>> AdditionalTargetEffects;

	virtual TArray<TSubclassOf<UGameplayEffect>> GetTargetEffectClasses() const;
};
