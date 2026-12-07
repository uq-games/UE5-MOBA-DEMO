#pragma once

#include "GameFramework/Actor.h"
#include "MobaSkillImpact.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UParticleSystemComponent;

UCLASS(NotPlaceable)
class MOBADEMO_API AMobaSkillImpact : public AActor
{
	GENERATED_BODY()

public:
	AMobaSkillImpact();
	void PlayImpact(float Radius, bool bHostile);

protected:
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Skill Impact")
	TObjectPtr<UDecalComponent> ImpactRing;
	UPROPERTY(VisibleAnywhere, Category = "Skill Impact")
	TObjectPtr<UParticleSystemComponent> ImpactParticles;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	float ImpactElapsed = 0.0f;
};
