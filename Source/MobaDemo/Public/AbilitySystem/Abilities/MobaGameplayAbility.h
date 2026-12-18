#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "MobaGameplayAbility.generated.h"

class AActor;
class UGameplayEffect;
UENUM(BlueprintType)
enum class EMobaAbilityPreviewType : uint8
{
	None,
	Circle,
	Line,
	TargetLocationCircle,
	SingleTarget
};

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaAbilityPreviewInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	EMobaAbilityPreviewType Shape = EMobaAbilityPreviewType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	float Radius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	float ForwardOffset = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Width = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float CastRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SecondaryAngleDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRectangle = false;
};

/**
 * MOBA 技能公共基类：提供输入标识 Tag、状态互斥配置与 SetByCaller 伤害下发通道
 */
UCLASS()
class MOBADEMO_API UMobaGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

  public:
	UMobaGameplayAbility();
	static int32 GetSkillRankForHeroLevel(int32 Level, bool bUltimate)
	{
		return bUltimate ? (Level >= 12 ? 3 : (Level >= 8 ? 2 : 1)) : FMath::Clamp((Level + 1) / 2, 1, 6);
	}
	static bool CanApplyCrowdControl(const AActor* Target);
	static int32 HeroLevel(const UAbilitySystemComponent* ASC);
	int32 Rank(const UAbilitySystemComponent* ASC) const;
	int32 Rank() const
	{
		return Rank(GetAbilitySystemComponentFromActorInfo());
	}
	virtual bool CheckCost(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                       FGameplayTagContainer* Tags = nullptr) const override;
	virtual void ApplyCost(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                       FGameplayAbilityActivationInfo Activation) const override;
	virtual void ApplyCooldown(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
	                           FGameplayAbilityActivationInfo Activation) const override;
	UPROPERTY(EditDefaultsOnly)
	float ManaBase = 0;
	UPROPERTY(EditDefaultsOnly)
	float ManaPerRank = 0;
	UPROPERTY(EditDefaultsOnly)
	float CooldownBase = 0;
	UPROPERTY(EditDefaultsOnly)
	float CooldownStep = 0;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> ActivationSound;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") FGameplayTag AlternateSoundTag;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> AlternateSound;
	const TSoftObjectPtr<USoundBase>& CastSound() const;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> ImpactSound;
	UPROPERTY(EditDefaultsOnly, Category = "Audio") TSoftObjectPtr<class USoundBase> CritSound;
	virtual void CommitExecute(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                           FGameplayAbilityActivationInfo ActivationInfo) override;

	/** 技能绑定的初始输入触发 Tag（在 GrantStartupAbilities 时写入 Spec） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Input")
	FGameplayTag StartupInputTag;

	UFUNCTION(BlueprintPure, Category = "Ability|Targeting")
	virtual float GetCastRange() const
	{
		return 0.0f;
	}

	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const
	{
		return GetCastRange();
	}
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
	{
		return GetPreviewInfo(Out);
	}
	virtual bool IsRecastAvailable(const UAbilitySystemComponent& ASC) const { return false; }

	virtual bool StopsClickMove() const
	{
		return false;
	}

	UFUNCTION(BlueprintNativeEvent, Category = "Ability|Targeting")
	bool GetPreviewInfo(FMobaAbilityPreviewInfo& OutInfo) const;
	virtual bool GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& OutInfo) const;

  protected:
	bool ApplyBasicAttackDamage(AActor* Target, float Raw, bool bCanCrit = true, bool* OutWasCrit = nullptr) const;
	bool ApplyBasicAttackDamageWithCrit(AActor* Target, float Raw, bool bForceCrit) const;
	// Presentation marker carried by the damage spec independently of a critical roll.
	virtual bool IsEmpoweredHit() const { return false; }
	bool ApplyTaggedDamage(AActor* Target, float Amount, bool bBasic, bool bCrit, bool bMagic = false) const;
	/** 根据当前攻击力与技能系数计算待结算伤害 */
	UFUNCTION(BlueprintPure, Category = "Ability|Damage")
	float CalculateSkillDamage() const;

	/** 服务端构建 SetByCaller Damage Spec 并应用到目标，同时触发受击 GameplayCue */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Ability|Damage")
	bool ApplyDamageToTarget(AActor* TargetActor, float DamageAmount) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	float BaseDamage = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	float AttackDamageScale = 1.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage")
	float AbilityPowerScale = 0.f;
};
