#pragma once
#include "Animation/AnimInstance.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaHeroDefinition.generated.h"

USTRUCT(BlueprintType)
struct FMobaAbilityDisplayInfo
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UTexture2D> Icon;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaHeroLevelConfig : public UDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly) int32 FirstLevelCost = 120;
	UPROPERTY(EditDefaultsOnly) int32 LevelCostStep = 40;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class UGameplayEffect> GrowthEffect;
};

UCLASS(BlueprintType)
class MOBADEMO_API UMobaHeroDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FName HeroId;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> SelectSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> LockSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> RecallSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> ReviveSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> FirstBloodSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> KillSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> ObjectiveSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> VictorySound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> DefeatSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> LowManaSound;
	UPROPERTY(EditDefaultsOnly, Category = "Feedback") TSoftObjectPtr<class USoundBase> CooldownSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UMobaHeroLevelConfig> LevelGrowthConfig;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) FText RoleTitle;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Economy") FName RecommendedBoots;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class AMobaHeroCharacter> HeroPawnClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class UGameplayEffect> DefaultAttributesEffect;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<TSubclassOf<class UGameplayAbility>> StartupAbilities;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UTexture2D> HeroPortrait;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TMap<FGameplayTag, FMobaAbilityDisplayInfo> AbilityDisplayMap;
};

UCLASS(Transient, Blueprintable)
class MOBADEMO_API UMobaHeroAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
  public:
	UPROPERTY(BlueprintReadOnly, Transient) bool bMoving = false;
	UPROPERTY(BlueprintReadOnly, Transient) float Speed = 0;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStarting = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStopping = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunned = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bAirborne = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bDead = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bRangedForm = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bIdlePose = true;
	UPROPERTY(BlueprintReadOnly, Transient) bool bRunPose = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunEntry = false;
	UPROPERTY(BlueprintReadOnly, Transient) bool bStunLoop = false;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator ArmMotion = FRotator::ZeroRotator;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator TailMotion = FRotator::ZeroRotator;
	UPROPERTY(BlueprintReadOnly, Transient) FRotator ShoulderMotion = FRotator::ZeroRotator;
	virtual void NativeUninitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
  private:
	float GroundTime = 0;
	float StunTime = 0;
	float Phase = 0;
	float Extension = 0;
	FVector PreviousLocation = FVector::ZeroVector;
	bool bTracked = false;
	bool bWasDashing = false;
	bool bPausedForAction = false;
	void UpdateActionCloth(bool bInAction);
};
