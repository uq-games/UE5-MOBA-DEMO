#pragma once

#include "Components/ActorComponent.h"
#include "Framework/MobaComboWindow.h"
#include "GameplayTagContainer.h"
#include "MobaAbilityInputComponent.generated.h"

class AMobaHeroCharacter;
class AMobaPlayerController;
class AMobaSkillIndicator;
class UEnhancedInputComponent;
class UInputAction;
class UMobaAbilitySystemComponent;
class UMobaInputConfig;
struct FMobaAbilityInputBinding;

// The controller owns the connection. This nonreplicated component only interprets local commands.
UCLASS()
class UMobaAbilityInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void CreateIndicator(TSubclassOf<AMobaSkillIndicator> IndicatorClass);
	void BindManualStrike(UEnhancedInputComponent& Input, const UInputAction* Action);
	void BindActions(UEnhancedInputComponent& Input, const UMobaInputConfig& Config);
	void OnMove();
	void UpdateSkillPreview();
	void ResetCommands();
	bool HasPreview() const { return bHoldingCharge || ActivePreviewInputTag.IsValid(); }
	bool HasRequest() const { return Buffered.Tag.IsValid(); }
	bool CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const;
	FVector AimDirection(const APawn& Hero) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	AMobaPlayerController& Controller() const;
	UMobaAbilitySystemComponent* GetLocalASC(AMobaHeroCharacter*& OutHero) const;
	void CheckSkillFeedback(FGameplayTag InputTag);
	double NextSkillFeedback = 0;
	void BindAbilityInput(UEnhancedInputComponent& Input, const FMobaAbilityInputBinding& Binding);
	void ActivateAbilityInput(FGameplayTag InputTag);
	void StartPreview(FGameplayTag InputTag);
	void BeginHeldCharge();
	void ReleaseCharge(FVector Point, FGameplayTag InputTag);
	void CommitPreview(FGameplayTag InputTag);
	void CancelPreview(FGameplayTag InputTag);
	void ClearPreview();
	FTimerHandle ChargeRetry;
	bool bHoldingCharge = false;
	double ChargePreviewStart = 0;
	float CommittingLockRange = 0;
	UPROPERTY(Transient)
	TObjectPtr<AMobaSkillIndicator> SkillIndicator;
	FGameplayTag ActivePreviewInputTag;
	TWeakObjectPtr<const APawn> PreviewPawn;

	struct FComboRequest
	{
		FGameplayTag Tag;
		FVector Direction = FVector::ZeroVector;
		FVector Point = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<APawn> Pawn;
		FMobaComboWindow Window;
		TWeakObjectPtr<class UMobaTargetedMontageAbility> Predecessor;
		bool bInterruptedBasic = false;
	};
	FComboRequest Buffered;
	FTimerHandle BufferTimer;
	bool bPlayingRequest = false;
	void ManualStrike();
	void QueueCombo(FGameplayTag Tag);
	void TryCombo();
	void ClearCombo();
};
