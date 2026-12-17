#pragma once

#include "Character/MobaCharacterBase.h"
#include "MobaMinionCharacter.generated.h"

class UAnimSequence;
class UGameplayAbility;
UCLASS()
class MOBADEMO_API AMobaMinionCharacter : public AMobaCharacterBase
{
	GENERATED_BODY()
  public:
	AMobaMinionCharacter();
	UPROPERTY(EditDefaultsOnly, Category="AI") TObjectPtr<class UBehaviorTree> BehaviorTreeAsset;
	virtual void HandleDeath(AActor *Killer) override;
	virtual FGameplayTag GetTeamTag() const override
	{
		return TeamTag;
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &Out) const override;
	void InitializeLane(FGameplayTag Team, const TArray<TObjectPtr<AActor>> &Route);
	void PlayAttack();
	const TArray<TObjectPtr<AActor>> &GetRoute() const
	{
		return Waypoints;
	}

  protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS")
	TObjectPtr<UMobaAbilitySystemComponent> OwnedASC;
	UPROPERTY()
	TObjectPtr<UMobaAttributeSet> OwnedAttributes;
	UPROPERTY(EditDefaultsOnly, Category = "GAS")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;
	UPROPERTY(EditDefaultsOnly, Category = "GAS")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_TeamTag, Category = "Team")
	FGameplayTag TeamTag;
	UPROPERTY(EditDefaultsOnly, Category = "Appearance")
	TObjectPtr<USkeletalMesh> RedMesh;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> IdleAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> ActivatingAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> RunAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> AttackAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> DeathAnimation;
	UPROPERTY(EditDefaultsOnly, Category = "Animation")
	float CorpseLifeSpan = 2.5f;
	UFUNCTION(BlueprintImplementableEvent)
	void OnTeamTagUpdated(FGameplayTag Team);

  private:
	UPROPERTY()
	TArray<TObjectPtr<AActor>> Waypoints;
	UPROPERTY(ReplicatedUsing = OnRep_Attack)
	uint8 AttackSequence = 0;
	UFUNCTION()
	void OnRep_Attack();
	UFUNCTION()
	void OnRep_TeamTag();
	void UpdateAnimation();
	FTimerHandle AnimationTimer;
	double AttackEndTime = 0;
};
