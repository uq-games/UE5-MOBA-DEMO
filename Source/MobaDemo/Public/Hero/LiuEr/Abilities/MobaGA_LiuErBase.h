#pragma once
#include "Hero/Common/MobaHeroSkill.h"
#include "MobaGA_LiuErBase.generated.h"

UCLASS(Abstract)
class MOBADEMO_API UMobaGA_LiuErBase : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	UMobaGA_LiuErBase();
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;

  protected:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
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

  protected:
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
	void Slash(class AMobaLiuErCharacter& Hero, bool bVault);
	void Complete(bool Cancelled = false);
	virtual void Advance() {}
};
