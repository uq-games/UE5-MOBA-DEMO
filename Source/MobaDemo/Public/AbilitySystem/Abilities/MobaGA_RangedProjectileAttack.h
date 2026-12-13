#pragma once

#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "MobaGA_RangedProjectileAttack.generated.h"

class AMobaProjectileBase;
UCLASS()
class MOBADEMO_API UMobaGA_RangedProjectileAttack : public UMobaTargetedMontageAbility
{
	GENERATED_BODY()
  public:
	virtual float GetCastRange() const override
	{
		return AttackRange;
	}

  protected:
	virtual void ResolveHit_Implementation(AActor *Source) override;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TSubclassOf<AMobaProjectileBase> ProjectileClass;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float AttackRange = 520.f;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	FVector MuzzleOffset = FVector(36, 0, 45);
};
