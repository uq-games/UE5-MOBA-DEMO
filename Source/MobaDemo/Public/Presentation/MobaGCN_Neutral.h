#pragma once

#include "GameplayCueNotify_Actor.h"
#include "MobaGCN_Neutral.generated.h"

UCLASS()
class MOBADEMO_API AMobaGCN_Neutral : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()
  public:
	AMobaGCN_Neutral(const FObjectInitializer& Init);
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Params) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UParticleSystemComponent> Aura;
};
