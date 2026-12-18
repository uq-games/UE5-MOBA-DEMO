#pragma once
#include "AI/MobaMinionAIController.h"
#include "Character/MobaSummonCharacter.h"
#include "GameplayEffect.h"
#include "MobaMiladyMechCharacter.generated.h"

UCLASS()
class MOBADEMO_API UMobaMechStats : public UGameplayEffect
{
	GENERATED_BODY()
  public:
	UMobaMechStats();
};
UCLASS()
class MOBADEMO_API AMobaMiladyMechCharacter : public AMobaSummonCharacter
{
	GENERATED_BODY()
  public:
	AMobaMiladyMechCharacter();
	virtual void OnEvictedByCap() override { TriggerMechSelfDestruct(); }
	virtual void OnMatchCleanup() override { bMatchEndingCleanup = true; }
	virtual void LifeSpanExpired() override;
	virtual void HandleDeath(AActor* Killer) override;

  private:
	void TriggerMechSelfDestruct();
	void OnActivationChanged(FGameplayTag Tag, int32 Count);
	FDelegateHandle ActivationChanged;
	bool bKilledByEnemy = false, bMatchEndingCleanup = false, bExploded = false;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};

UCLASS()
class MOBADEMO_API AMobaSummonAIController : public AMobaMinionAIController
{
	GENERATED_BODY()
  public:
	AMobaSummonAIController();
	void FocusNow() { EvaluateLane(); }
	UFUNCTION(BlueprintPure) AActor* FocusEnemy() const { return GetCombatAimTarget(); }

  protected:
	virtual AActor* SelectPriorityTarget() const override;
};
