#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaTargetedMontageAbility.generated.h"

class AActor;
class AMobaProjectileBase;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UAnimMontage;
class UGameplayEffect;
struct FOverlapResult;

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API UMobaTargetedMontageAbility : public UMobaGameplayAbility
{
	GENERATED_BODY()

  public:
	virtual bool UsesStagedMotion() const { return false; }
	virtual float ChargeDuration() const { return 0.f; }
	virtual bool ReleaseAtContact() const { return false; }
	bool CanRetreatBeforeContact() const;

	// Owner-only scheduling. No hit, montage termination, movement or GE is predicted by this clock.
	double LocalChainContact() const { return PredictedContact; }
	void NoteChargeRelease();
	virtual bool FollowUpReady(const UAbilitySystemComponent& ASC, FGameplayTag Next) const { return true; }

	UMobaTargetedMontageAbility();
	virtual bool StopsClickMove() const override
	{
		return bStopMovementOnActivate;
	}

  protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Targeting")
	bool bCanHitStructures = true;
	TWeakObjectPtr<AActor> RequestedTarget;
	FVector CursorLocation = FVector::ZeroVector;
	virtual bool UsesCursorData() const
	{
		return false;
	}
	virtual bool ValidateCursor(AActor* Source)
	{
		return true;
	}
	virtual bool BeginSequence(AActor* Source)
	{
		return false;
	}
	virtual UAnimMontage* PrepareAttack(AActor* Source)
	{
		return NextAttack(Source);
	}
	virtual float ChainContactDelay() const { return ReleaseAtContact() ? StrikeTime : 0.f; }
	UPROPERTY(EditDefaultsOnly, Category = "Ability|Montage") float StrikeTime = 0.f;
	FTimerHandle StrikeTimer;
	UPROPERTY(EditDefaultsOnly) TArray<TObjectPtr<UAnimMontage>> Attacks;
	UPROPERTY(EditDefaultsOnly) TArray<TObjectPtr<UAnimMontage>> Stages;
	UAnimMontage* NextAttack(AActor* Source);
	void Stage(int32 Index);
	// A staged action need not use the ASC montage task (charge, travel, domain).
	void ArmContact(UAnimMontage* Clip, float ContactSeconds, TFunction<void()> OnContact = {});

	FVector GetAttackDirection() const
	{
		return AimDirection;
	}
	// Aimed selections require sight. Area contacts can resolve without disclosing a target.
	bool CanHit(const AActor* Source, const AActor* Candidate) const;
	bool CanSelect(const AActor* Source, const AActor* Candidate) const;
	void LaunchBasicProjectile(AActor* Source, TSubclassOf<AMobaProjectileBase> Class, float Range,
	                           const FVector& Offset) const;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

	UFUNCTION(BlueprintNativeEvent, Category = "Ability|Targeting")
	void ResolveHit(AActor* SourceCharacter);
	virtual void ResolveHit_Implementation(AActor* SourceCharacter);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	bool bStopMovementOnActivate = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	bool bOrientToAimDirection = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Targeting", meta = (ClampMin = "0.01"))
	float AimDataTimeoutSeconds = 1.0f;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Ability|Targeting")
	TArray<AActor*> FindActorsInAimSphere(float ForwardOffset, float Radius) const;

	FVector GetAttackCenter(const AActor& SourceCharacter, float ForwardOffset) const;
	void FindPawnOverlaps(const AActor& SourceCharacter, float ForwardOffset, float Radius,
	                      TArray<FOverlapResult>& OutOverlaps) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	FGameplayTag HitEventTag;

  private:
	void OnAimDataReceived(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ApplicationTag);
	void OnAimDataTimeout();
	void ClearAimWait(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActivationInfo& ActivationInfo);
	void StartAttack(const FVector& Direction);
  protected:
	void ResolveHitOnce();
  private:
	void FinishAttack(bool bWasCancelled);

	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	// GAS owns task lifetime. These non-owning references identify the exact emitters for teardown.
	void UnbindContact();
	TWeakObjectPtr<UAbilityTask_PlayMontageAndWait> Playback;
	TWeakObjectPtr<UAbilityTask_WaitGameplayEvent> HitListener;
	FDelegateHandle AimDataDelegateHandle;
	FTimerHandle AimDataTimeoutHandle;
	FTimerHandle MontageTimeoutHandle;
	FVector AimDirection = FVector::ForwardVector;
	double SwingStart = 0;
	double PredictedContact = 0;
	bool bHitResolved = false;
	TWeakObjectPtr<UAnimMontage> ExpectedClip;
	TFunction<void()> ContactAction;
};
