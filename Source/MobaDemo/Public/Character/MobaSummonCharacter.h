#pragma once
#include "Character/MobaMinionCharacter.h"
#include "MobaSummonCharacter.generated.h"

UCLASS()
class MOBADEMO_API AMobaSummonCharacter : public AMobaMinionCharacter
{
	GENERATED_BODY()
  public:
	AMobaSummonCharacter();
	virtual void OnEvictedByCap()
	{
	}
	virtual void OnMatchCleanup()
	{
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
	UPROPERTY(Replicated, BlueprintReadOnly) TWeakObjectPtr<AActor> SummonerActor;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) float InheritedAttackRatio = .45f;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> AppearanceEffect;
	void InitializeSummon(AActor &Summoner, FGameplayTag Type);

  protected:
	virtual void BeginPlay() override;
};
