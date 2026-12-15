#pragma once
#include "Hero/Milady/Abilities/MobaGA_MiladyBase.h"
#include "MobaGA_Milady_Attack.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Milady_Attack : public UMobaGA_MiladyBase
{
	GENERATED_BODY()
  public:
	virtual float GetCastRange() const override { return AttackRange; }

  protected:
	virtual void ResolveHit_Implementation(AActor* Source) override;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TSubclassOf<class AMobaProjectileBase> ProjectileClass;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float AttackRange = 520.f;
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	FVector MuzzleOffset = FVector(36, 0, 45);
};
