#pragma once

#include "CoreMinimal.h"
#include "Character/MobaCharacterBase.h"
#include "Character/MobaStagePlayback.h"
#include "MobaHeroCharacter.generated.h"

class AController;
class AMobaPlayerState;
class UGameplayAbility;
class UGameplayEffect;
struct FOnAttributeChangeData;

/**
 * 玩家英雄角色（OwnerActor 为 AMobaPlayerState，AvatarActor 为自身）
 */
UCLASS()
class MOBADEMO_API AMobaHeroCharacter : public AMobaCharacterBase
{
	GENERATED_BODY()

  public:
	AMobaHeroCharacter();
	DECLARE_MULTICAST_DELEGATE(FOnPendingHealChanged);
	FOnPendingHealChanged OnPendingHealChanged;
	float GetPendingHealAmount() const { return PendingHealAmount; }
	void SetPendingHealAmount(float Amount);
	void PlayLocalHitStop(float Duration, float SlowRate = .08f);
	void RestoreAnimationRate();
	FGameplayTag GetWeaponCue() const { return WeaponCue; }
	virtual bool UseSkinnedCapeForActions() const { return false; }
	virtual bool SupportsRecallFlight() const { return false; }
	// Read-only bot policy. The controller applies the chosen inputs through the same GAS entry points.
	virtual void RankBotActions(struct FMobaBotPlan& Plan) const {}
	// A valid input identifies the move and guarantees that Point is available.
	virtual FGameplayTag GetRetreatAction(FVector& Point, float* Remaining = nullptr) const { return {}; }
	bool GetRetreatPoint(FVector& Point, float* Remaining = nullptr) const
	{
		return GetRetreatAction(Point, Remaining).IsValid();
	}
	void SetRecoveryClip(UAnimMontage* Clip);
	void CancelRecovery();
	void EaseMeshHome(FVector Base);
	void FinishMeshEase();
	bool IsInRecovery() const { return RecoveryClip != nullptr; }
	void StartKineticDash(FVector StartLoc, FVector TargetLoc, float DurationSeconds, TFunction<void()> OnComplete,
	                      TFunction<void()> OnInterrupted);
	void StartKineticArcLeap(FVector StartLoc, FVector TargetLoc, float DurationSeconds, float ApexHeight,
	                         TFunction<void()> OnLanded, TFunction<void()> OnInterrupted);
	void StopKinetic(bool bArrived = false);
	bool MovingBySkill() const
	{
		return MotionDuration > 0;
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UPROPERTY(EditDefaultsOnly, Category = "Animation") TObjectPtr<UAnimMontage> RecallMontage;
	void Stage(UAnimMontage* Clip, const FPredictionKey& Activation = FPredictionKey());
	void PredictStage(UAnimMontage* Clip, const FPredictionKey& Activation);
	void CancelPredictedStage(const FPredictionKey& Activation);
	// Returns the current index, advances exactly once and copes with shorter form-specific lists.
	int32 TakeComboIndex(int32 Count);

	//~ Begin APawn / ACharacter Interface
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End APawn / ACharacter Interface

	virtual FGameplayTag GetTeamTag() const override;

  protected:
	// Local WhileActive/Removed cue follows the ASC avatar, including simulated proxies.
	UPROPERTY(EditDefaultsOnly, Category="Presentation", meta=(Categories="GameplayCue.Weapon"))
	FGameplayTag WeaponCue;

	//~ GAS Initial Attributes & Abilities
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Attributes")
	TSubclassOf<UGameplayEffect> DefaultAttributesEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;

  private:
	UPROPERTY(ReplicatedUsing = OnRep_PendingHeal, BlueprintReadOnly, meta=(AllowPrivateAccess="true"))
	float PendingHealAmount = 0.f;
	UFUNCTION() void OnRep_PendingHeal();
	FTimerHandle EaseTimer;
	FVector EaseBase = FVector::ZeroVector;
	UPROPERTY(Replicated,Transient) TObjectPtr<UAnimMontage> RecoveryClip;
	FTimerHandle HitStopTimer;
	float SavedAnimRate = 1.f;
	UPROPERTY(Replicated, Transient) int32 ComboIndex = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Stage) FMobaMontageStage MotionStage;
	UFUNCTION() void OnRep_Stage(const FMobaMontageStage& Previous);
	FMobaStagePlayback Playback;
	FVector MotionStart, MotionTarget;
	float MotionDuration = 0, MotionTime = 0, MotionHeight = 0;
	FTimerHandle MovementFrame;
	FTimerHandle StageExpiry;
	TFunction<void()> Arrived, Interrupted;
	void AdvanceKinetic();
	void FinishKinetic(bool Success);

	void AttachAbilitySystem(AMobaPlayerState* PlayerState);
	void DetachAbilitySystem();
	void BindAttributeCallbacks();
	void OnMoveSpeedChanged(const FOnAttributeChangeData& Data);
	void RefreshMovementSpeed();

	FDelegateHandle MoveSpeedChangedDelegateHandle, HealthChanged, CastCommitted;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaDamageNumber> RecoveryNumber;
	void HealthFeedback(const FOnAttributeChangeData& Data);
	void CastFeedback(UGameplayAbility* Ability);
};
