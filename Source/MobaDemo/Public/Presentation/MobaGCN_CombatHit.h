#pragma once

#include "Presentation/MobaCombatCueSprite.h"
#include "MobaGCN_CombatHit.generated.h"

class AMobaDamageNumber;
class UParticleSystem;

UCLASS(Blueprintable)
class MOBADEMO_API AMobaGCN_CombatHit : public AMobaCombatCueSprite
{
	GENERATED_BODY()

  protected:
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> HitSound;
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat Hit")
	TSubclassOf<AMobaDamageNumber> DamageNumberClass;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> FlashMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat Hit")
	FVector DamageNumberOffset = FVector(0.0, 0.0, 248.0);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat Hit")
	TObjectPtr<UParticleSystem> HitParticles;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat Hit")
	FVector HitParticleOffset = FVector(0.0, 0.0, 36.0);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat Hit")
	FVector HitParticleScale = FVector(0.55);
};
