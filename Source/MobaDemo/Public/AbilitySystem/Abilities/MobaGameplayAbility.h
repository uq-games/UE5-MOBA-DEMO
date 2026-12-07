#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "MobaGameplayAbility.generated.h"

class AActor;
class AMobaCharacterBase;
class UAnimMontage;
class UGameplayEffect;
struct FOverlapResult;

/**
 * MOBA 技能公共基类：提供输入标识 Tag、状态互斥配置与 SetByCaller 伤害下发通道
 */
UCLASS()
class MOBADEMO_API UMobaGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UMobaGameplayAbility();

	/** 技能绑定的初始输入触发 Tag（在 GrantStartupAbilities 时写入 Spec） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Input")
	FGameplayTag StartupInputTag;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual void ResolveHit(AMobaCharacterBase& SourceCharacter);
	FVector GetAttackCenter(const AMobaCharacterBase& SourceCharacter, float ForwardOffset) const;
	void FindPawnOverlaps(const AMobaCharacterBase& SourceCharacter, float ForwardOffset, float Radius,
		TArray<FOverlapResult>& OutOverlaps) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	TObjectPtr<UAnimMontage> AttackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Montage")
	FGameplayTag HitEventTag;

	/** 根据当前攻击力与技能系数计算待结算伤害 */
	UFUNCTION(BlueprintPure, Category = "Ability|Damage")
	float CalculateSkillDamage() const;

	/** 服务端构建 SetByCaller Damage Spec 并应用到目标，同时触发受击 GameplayCue */
	bool ApplyDamageToTarget(AActor* TargetActor, float DamageAmount) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	float BaseDamage = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	float AttackDamageScale = 1.0f;

private:
	void OnAimDataReceived(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ApplicationTag);
	void OnAimDataTimeout();
	void ClearAimWait(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActivationInfo& ActivationInfo);
	void StartAttack(const FVector& Direction);
	void ResolveHitOnce();
	void FinishAttack(bool bWasCancelled);

	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	FDelegateHandle AimDataDelegateHandle;
	FTimerHandle AimDataTimeoutHandle;
	FTimerHandle MontageTimeoutHandle;
	FVector AimDirection = FVector::ForwardVector;
	bool bHitResolved = false;
};
