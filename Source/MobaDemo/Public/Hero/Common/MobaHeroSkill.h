#pragma once
#include "AbilitySystem/Abilities/MobaTargetedMontageAbility.h"
#include "MobaHeroSkill.generated.h"

class AMobaHeroCharacter;

UCLASS(Abstract)
class MOBADEMO_API UMobaHeroSkill : public UMobaTargetedMontageAbility
{
	GENERATED_BODY()
  public:
	UMobaHeroSkill();
	virtual float GetCastRange() const override { return Preview.CastRange; }
	virtual bool GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& Out) const override;

	// Queries may run on a class default object. Never cache per-player state here.
	virtual bool ShouldBypassPreviewOnPress(const UAbilitySystemComponent& ASC) const { return false; }
	virtual bool TryHandlePressedRecast(UAbilitySystemComponent& ASC, const FGameplayTag& Input,
	                                    const FVector& Point) const
	{
		return false;
	}
	virtual bool TryHandleActiveInputRelease(const FGameplayTag& Input, const FVector& Point) { return false; }
	virtual bool TryHandleCursorRedirect(const FVector& Point) { return false; }
	virtual FVector BotReleasePoint(const FVector& Origin, const FVector& Target) const { return Target; }
	virtual bool IsCharging(const UAbilitySystemComponent& ASC) const { return false; }
	virtual void DecoratePreview(const AMobaHeroCharacter& Hero, struct FMobaIndicatorState& State) const {}

  protected:
	UPROPERTY(EditDefaultsOnly) FMobaAbilityPreviewInfo Preview;
	FActiveGameplayEffectHandle Status(AActor* Target, TSubclassOf<UGameplayEffect> Effect) const;
	static FVector SweepDash(const AMobaHeroCharacter& Hero, float MaxTravel, FVector Direction, float ApexHeight = 0.f);
	FVector SafeDash(AMobaHeroCharacter& Hero, float MaxTravel, FVector Direction = FVector::ZeroVector);
	void Travel(AMobaHeroCharacter& Hero, FVector Target, float Duration, float Height, TFunction<void()> Finish,
	            UAnimMontage* LandingClip = nullptr, float ContactTime = 0.f);
	TFunction<void()> PendingLanding;
	bool bContactReached = false;
	virtual void EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled) override;
	bool bTravelling = false;
	void Impact(FGameplayTag Cue, FVector Position, float Radius, FVector Direction = FVector::ZeroVector) const;
	AActor* PickTarget(AActor* Source, float Reach) const;
	static void Consume(UAbilitySystemComponent& ASC, FGameplayTag Tag);
};
