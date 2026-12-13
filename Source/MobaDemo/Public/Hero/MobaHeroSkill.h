#pragma once
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "Character/MobaHeroCharacter.h"
#include "MobaHeroSkill.generated.h"

UCLASS(Abstract)
class MOBADEMO_API UMobaHeroSkill : public UMobaTargetedMontageAbility
{
	GENERATED_BODY()
  public:
	UMobaHeroSkill();
	virtual float GetCastRange() const override
	{
		return Preview.CastRange;
	}
	virtual bool GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& Out) const override;

  protected:
	UPROPERTY(EditDefaultsOnly) FMobaAbilityPreviewInfo Preview;
	FActiveGameplayEffectHandle Status(AActor* Target, TSubclassOf<UGameplayEffect> Effect) const;
	FVector SafeDash(AMobaHeroCharacter& Hero, float MaxTravel, FVector Direction = FVector::ZeroVector);
	void Travel(AMobaHeroCharacter& Hero, FVector Target, float Duration, float Height, TFunction<void()> Finish);
	virtual void EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled) override;
	bool bTravelling = false;
	void Impact(FGameplayTag Cue, FVector Position, float Radius) const;
	AActor* PickTarget(AActor* Source, float Reach) const;
	static void Consume(UAbilitySystemComponent& ASC, FGameplayTag Tag);
};

UCLASS()
class MOBADEMO_API AMobaLiuErCharacter : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	float GetEnergyRangeScale() const;
	void AddEnergy(float Delta);
	void ConsumeEnergy(float Amount);
};

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	UMobaGA_LiuEr();
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;
	void ReleaseW(FVector Point);
	void Redirect(FVector Point);

  protected:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual bool BeginSequence(AActor* Source) override;
	virtual bool UsesCursorData() const override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled) override;
	UPROPERTY(EditDefaultsOnly)
	TObjectPtr<UAnimMontage> HeavyMontage;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> EnhancedEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> StunEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> SunkEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> SequenceEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> ChannelEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> AirborneEffect;

  private:
	enum class EPhase : uint8
	{
		Idle,
		Combo,
		Charging,
		Travelling,
		Strikes,
		Channel
	};
	EPhase Phase = EPhase::Idle;
	FActiveGameplayEffectHandle PhaseEffect;
	FTimerHandle SequenceTimer;
	int32 Step = 0;
	bool bEnhanced = false, bComboCrit = false, bAwarded = false;
	FVector Heading = FVector::ForwardVector;
	TWeakObjectPtr<AActor> ComboTarget;
	void Advance();
	void Slash(AMobaLiuErCharacter& Hero, bool bVault);
	void FinishRush(AMobaLiuErCharacter& Hero, FVector Start);
	void Complete(bool Cancelled = false);
};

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
