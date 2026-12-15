#pragma once
#include "Combat/MobaProjectileBase.h"
#include "MobaSignalDevice.generated.h"

UCLASS()
class MOBADEMO_API AMobaSignalDevice : public AMobaProjectileBase
{
	GENERATED_BODY()
  protected:
	virtual bool IsSignal() const override { return true; }
	virtual void OnServerHit(AActor& Target, float Damage) override;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Slow;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> StunEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Frenzy;
};
