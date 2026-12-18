#pragma once
#include "Hero/Common/MobaHeroSkill.h"
#include "MobaGA_LiuErBase.generated.h"

UCLASS(Abstract)
class MOBADEMO_API UMobaGA_LiuErBase : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool ReleaseAtContact() const override { return true; }
	virtual bool FollowUpReady(const UAbilitySystemComponent& ASC, FGameplayTag Next) const override;
	void GrantFollowUp(AActor* Source);
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;

  protected:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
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

	TArray<AActor*> ScanRectangle(const FVector& Origin, FVector Direction, float Length, float HalfWidth, float ForwardOffset) const;
	void Slash(class AMobaLiuErCharacter& Hero, bool bVault, FVector Origin, FVector Direction,
	           const FMobaAbilityPreviewInfo& Box);
};
