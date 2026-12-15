#pragma once
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "GameplayEffectTypes.h"
#include "MobaHainuoAnchor.generated.h"

UCLASS()
class MOBADEMO_API AMobaHainuoAnchor : public AActor, public IMobaTeamAgentInterface, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	AMobaHainuoAnchor();
	virtual bool IsNetRelevantFor(const AActor* Viewer, const AActor* Target, const FVector& Location) const override;
	virtual FGameplayTag GetMobaTeamTag_Implementation() const override { return Team; }
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(Replicated) FGameplayTag Team;
	UPROPERTY(BlueprintReadOnly) float RecordedHealth = 0;
	UPROPERTY(EditDefaultsOnly, Category="Anchor", meta=(ClampMin="1")) float Duration = 60.f;
	UFUNCTION(BlueprintPure) float RemainingFraction() const;
	UPROPERTY(Replicated, BlueprintReadOnly) double RecordedTimestamp = 0;
	FVector RecordedLocation;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAbilitySystemComponent> ASC;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UMobaVisionComponent> Sight;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class UGameplayEffect> BeaconEffect;
};
