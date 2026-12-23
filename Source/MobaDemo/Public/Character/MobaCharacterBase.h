#pragma once

#include "CoreMinimal.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "GameplayEffectTypes.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "GameFramework/Character.h"
#include "MobaCharacterBase.generated.h"

class UAbilitySystemComponent;
class UAnimMontage;
class UGameplayEffect;
class UMobaAbilitySystemComponent;
class UMobaAttributeSet;
class UWidgetComponent;

/**
 * 英雄与小兵的公共角色基类，统一对外提供 IAbilitySystemInterface、阵营判断与头顶血条挂载入口
 */
UCLASS()
class MOBADEMO_API AMobaCharacterBase : public ACharacter,
                                        public IAbilitySystemInterface,
                                        public IMobaTeamAgentInterface,
                                        public IMobaCombatUnitInterface
{
	GENERATED_BODY()

  public:
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UMobaStatusTimeline> StatusTimeline;
	AMobaCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UWidgetComponent* GetHealthBarComponent() const { return OverheadHealthBarComponent.Get(); }

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "AbilitySystem")
	UMobaAttributeSet* GetAttributeSet() const;

	UFUNCTION(BlueprintPure, Category = "Team")
	virtual FGameplayTag GetTeamTag() const;
	virtual FGameplayTag GetMobaTeamTag_Implementation() const override
	{
		return GetTeamTag();
	}

	UFUNCTION(BlueprintPure, Category = "Team")
	bool IsHostileTo(const AActor* OtherActor) const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	virtual bool IsDead() const;

	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget,
	                              const FVector& SrcLocation) const override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vision") TObjectPtr<class UMobaVisionComponent> Vision;
	UFUNCTION(BlueprintImplementableEvent) void OnBushStateChanged(bool bInBush);
	bool IsHardMovementBlocked() const;
	bool IsMoveCommandBlocked() const;

	virtual bool IsUnitDead() const override
	{
		return IsDead();
	}
	virtual void HandleUnitDeath(AActor* Killer) override
	{
		HandleDeath(Killer);
	}
	void FlashHit(class UMaterialInterface* Material);
	void ClearFlash();
	FTimerHandle FlashTimer;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Flash;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> PreviousOverlay;
	virtual float GetCombatRadius() const override;
	virtual FGameplayTag GetUnitTypeTag() const override
	{
		return UnitTypeTag;
	}
	virtual bool IsTargetableForCombat() const override;
	virtual void HandleDeath(AActor* KillerActor);
	bool RespawnAt(const AActor& Start);

  protected:
	void ConfigureBody(bool bCreep);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	FGameplayTag UnitTypeTag;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void BindCombatStateCallbacks();
	void RefreshBush(FGameplayTag Tag, int32 Count);
	FDelegateHandle BushHandle;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> BeforeBush;
	bool bBushOverlay = false;
	void UnbindCombatStateCallbacks();
	void BindHealthBarWidget();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<UWidgetComponent> OverheadHealthBarComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|State")
	TSubclassOf<UGameplayEffect> DeathEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|State")
	TSubclassOf<UGameplayEffect> RespawnRestoreEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Movement")
	FGameplayTagContainer HardMovementBlockedTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Movement")
	FGameplayTagContainer AdditionalMoveCommandBlockedTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Presentation")
	TObjectPtr<UAnimMontage> DeathMontage;
	UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<class USoundBase> DeathSound;

	// 使用弱引用指向实际所属的 ASC / AttributeSet：
	// - 英雄由 AMobaPlayerState 持有强引用
	// - 非玩家单位（小兵等）由子类自身持有强引用
	TWeakObjectPtr<UMobaAbilitySystemComponent> AbilitySystemComponent;
	TWeakObjectPtr<UMobaAttributeSet> AttributeSet;

  private:
	bool HasExternalDeathTag(const UMobaAbilitySystemComponent& ASC) const;
	void OnDeadTagChanged(const FGameplayTag Tag, int32 Count);
	void OnStunTagChanged(const FGameplayTag Tag, int32 Count);
	void ApplyDeathPresentation();
	void ResetDeathPresentation();

	FDelegateHandle DeadTagChangedHandle;
	FDelegateHandle AirborneHandle;
	FDelegateHandle StunTagChangedHandle;
	FActiveGameplayEffectHandle ActiveDeathEffect;
	bool bCreepBody = false;
	ECollisionResponse CapsuleCreepResponse = ECR_Ignore;
	ECollisionResponse MeshCreepResponse = ECR_Ignore;
	ECollisionResponse CapsulePawnResponse = ECR_Block;
	ECollisionResponse CapsuleVisibilityResponse = ECR_Ignore;
	ECollisionResponse MeshPawnResponse = ECR_Ignore;
	ECollisionResponse MeshVisibilityResponse = ECR_Ignore;
	bool bHandlingDeath = false;
	bool bRespawning = false;
	bool bDeathPresentationApplied = false;
	bool bAddedLooseDeadTag = false;
};
