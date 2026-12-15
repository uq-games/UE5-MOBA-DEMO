#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "GameFramework/Actor.h"
#include "MobaSkillIndicator.generated.h"

class UDecalComponent;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaIndicatorState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite) FVector HeroLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite) FVector AimCenter = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite) FVector AimDirection = FVector::ForwardVector;
	UPROPERTY(BlueprintReadWrite) FMobaAbilityPreviewInfo Preview;
	UPROPERTY(BlueprintReadWrite) bool bReady = false;
	UPROPERTY(BlueprintReadWrite) bool bOnCooldown = false;
	UPROPERTY(BlueprintReadWrite) bool bCanAffordCost = true;
	UPROPERTY(BlueprintReadWrite) bool bIsCharging = false;
	UPROPERTY(BlueprintReadWrite) bool bTargetLocked = false;
	UPROPERTY(BlueprintReadWrite) float ChargeProgress = 0;
	UPROPERTY(BlueprintReadWrite) bool bUseCustomAccentColor = false;
	UPROPERTY(BlueprintReadWrite) FLinearColor CustomAccentColor = FLinearColor::White;
	UPROPERTY(BlueprintReadWrite) TArray<FVector> SecondaryTargetLocations;
};

UCLASS(Blueprintable, NotPlaceable)
class MOBADEMO_API AMobaSkillIndicator : public AActor
{
	GENERATED_BODY()

public:
	AMobaSkillIndicator();
	UFUNCTION(BlueprintCallable, Category="Skill Preview")
	void ShowPreviewState(const FMobaIndicatorState& State);
	UFUNCTION(BlueprintNativeEvent, Category="Skill Preview")
	void ShowPreview(const FVector& Center, const FVector& Direction, const FMobaAbilityPreviewInfo& Preview,
		bool bReady, bool bOnCooldown, bool bCanAffordCost);
	UFUNCTION(BlueprintNativeEvent, Category="Skill Preview")
	void HidePreview();

protected:
	virtual void BeginPlay() override;
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UDecalComponent> OuterRangeDecal;
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UDecalComponent> AimShapeDecal;
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UDecalComponent> TetherDecal;
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UDecalComponent> TargetLockDecal;
	UPROPERTY(Transient, BlueprintReadOnly) TArray<TObjectPtr<UDecalComponent>> SecondaryLockDecals;

	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> OuterRangeMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LineArrowMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> RectangleMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> TargetAoEMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> SelfAoEMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> TetherMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LockReticleMaterial;
};
