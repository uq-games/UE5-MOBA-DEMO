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
	virtual bool GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo &Out) const override;

  protected:
	UPROPERTY(EditDefaultsOnly) FMobaAbilityPreviewInfo Preview;
	FActiveGameplayEffectHandle Status(AActor *Target, TSubclassOf<UGameplayEffect> Effect) const;
	void SafeDash(AMobaHeroCharacter &Hero, float MaxTravel);
	void Impact(FGameplayTag Cue, FVector Position, float Radius) const;
	AActor *PickTarget(AActor *Source, float Reach) const;
	static void Consume(UAbilitySystemComponent &ASC, FGameplayTag Tag);
};

UCLASS()
class MOBADEMO_API AMobaLiuErCharacter : public AMobaHeroCharacter
{
	GENERATED_BODY()
  public:
	void GrantGuard(FActiveGameplayEffectHandle Effect);
	virtual void HandleDeath(AActor *KillerActor) override;

  protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> CounterEffect;

  private:
	UFUNCTION() void Absorbed(AActor *Victim, AActor *Attacker, float Amount);
	void ReleaseGuard();
	FActiveGameplayEffectHandle Guard;
	float RemainingGuard = 0;
	bool bCounterUsed = false;
};

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual float GetCastRangeFor(const UAbilitySystemComponent &ASC) const override;

  protected:
	virtual UAnimMontage *PrepareAttack(AActor *Source) override;
	virtual void ResolveHit_Implementation(AActor *Source) override;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> HeavyMontage;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> EnhancedEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> GuardEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> StunEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MarkEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaSummonCharacter> CloneClass;

  private:
	void Dash(AMobaLiuErCharacter &Hero);
	bool bEnhanced = false;
};
