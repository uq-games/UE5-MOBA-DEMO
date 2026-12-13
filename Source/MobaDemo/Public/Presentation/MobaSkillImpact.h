#pragma once

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MobaSkillImpact.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UParticleSystemComponent;
class UParticleSystem;
class UMaterialInterface;

UCLASS(Blueprintable, NotPlaceable)
class MOBADEMO_API AMobaSkillImpact : public AActor
{
	GENERATED_BODY()

public:
	AMobaSkillImpact();
	void PlayImpact(float Radius, bool bHostile, FGameplayTag Cue, bool bEmpowered);

protected:
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill Impact")
	TObjectPtr<UDecalComponent> ImpactRing;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill Impact")
	TObjectPtr<UParticleSystemComponent> ImpactParticles;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	TObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	TObjectPtr<UParticleSystem> ImpactParticleTemplate;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	FLinearColor FriendlyTint = FLinearColor(0.16f, 0.78f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	FLinearColor HostileTint = FLinearColor(1.0f, 0.23f, 0.12f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact", meta = (ClampMin = "0.01"))
	float RingDuration = 0.52f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact", meta = (ClampMin = "0.01"))
	float ImpactLifeSpan = 0.95f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	float DecalDepth = 75.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact", meta = (ClampMin = "0.01"))
	float OuterRadiusFraction = 0.805f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact", meta = (ClampMin = "0.01"))
	float ParticleReferenceRadius = 360.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	FName TintParameter = TEXT("Tint");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Impact")
	FName StrengthParameter = TEXT("Strength");

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicRingMaterial;

	float ImpactElapsed = 0.0f;
};
