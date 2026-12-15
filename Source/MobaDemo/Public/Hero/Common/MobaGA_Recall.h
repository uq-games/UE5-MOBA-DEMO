#pragma once
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "MobaGA_Recall.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Recall : public UMobaGameplayAbility
{
	GENERATED_BODY()
  public:
	UMobaGA_Recall();
	void RideCloud();

  protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                             FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Data) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled) override;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> RecallEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> CloudEffect;

  private:
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> RecallClip;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> CloudClip;
	void ReturnHome();
	void Fly();
	bool SetState(TSubclassOf<UGameplayEffect> Effect);
	FTimerHandle Timer;
	FActiveGameplayEffectHandle State;
	FVector Home = FVector::ZeroVector;
	TArray<FVector> Route;
	int32 Node = 0;
};
