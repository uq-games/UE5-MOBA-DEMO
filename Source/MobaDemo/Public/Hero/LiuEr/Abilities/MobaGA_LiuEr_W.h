#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_W.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_W : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual bool UsesStagedMotion() const override { return true; }
	virtual bool UsesCursorData() const override { return true; }
	virtual void DecoratePreview(const AMobaHeroCharacter& Hero, FMobaIndicatorState& State) const override;
	static constexpr float VaultHeight = 130.f;
	static FVector LandingPoint(const AMobaHeroCharacter& Hero, const FMobaAbilityPreviewInfo& Box,
	                            FVector Delta, FVector Heading);
	void ReleaseW(FVector Point);
	virtual bool BeginSequence(AActor* Source) override;
	void Advance();
	enum class EPhase : uint8
	{
		Idle,
		Charging,
		Travelling
	};
	EPhase Phase = EPhase::Idle;
	FActiveGameplayEffectHandle PhaseEffect;
	FTimerHandle SequenceTimer;
	int32 Step = 0;
	virtual void EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled) override;

	virtual float ChargeDuration() const override { return 1.5f; }
	virtual bool TryHandleActiveInputRelease(const FGameplayTag& Input, const FVector& Point) override;
	virtual bool TryHandleCursorRedirect(const FVector& Point) override;
	virtual FVector BotReleasePoint(const FVector& Origin, const FVector& Target) const override;
	virtual bool IsCharging(const UAbilitySystemComponent& ASC) const override;
};
