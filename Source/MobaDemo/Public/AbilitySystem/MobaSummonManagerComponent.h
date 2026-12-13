#pragma once
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "MobaSummonManagerComponent.generated.h"
class AMobaSummonCharacter;
UCLASS()
class MOBADEMO_API UMobaSummonManagerComponent : public UActorComponent
{
	GENERATED_BODY()
  public:
	AMobaSummonCharacter *SpawnTrackedSummon(TSubclassOf<AMobaSummonCharacter> Class, FTransform Transform,
											 AActor *Summoner, FGameplayTag Type, int32 Limit, float LifeSeconds);
	void Clear();
	TArray<TWeakObjectPtr<AMobaSummonCharacter>> Active;

  protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
