#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "GameFramework/Actor.h"
#include "MobaSkillIndicator.generated.h"

class UMaterialInterface;

USTRUCT()
struct FMobaGroundLayer
{
	GENERATED_BODY()

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Surface;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Outline;
	void Hide() const;
};

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaIndicatorState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite) FVector HeroLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite) FVector AimCenter = FVector::ZeroVector;
	UPROPERTY(BlueprintReadWrite) FVector AimDirection = FVector::ForwardVector;
	UPROPERTY(BlueprintReadWrite) FMobaAbilityPreviewInfo Preview;
	bool bShowLanding = false;
	FVector Landing = FVector::ZeroVector;
	bool bGuideOnly = false;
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
	UPROPERTY(Transient) FMobaGroundLayer OuterRange;
	UPROPERTY(Transient) FMobaGroundLayer AimShape;
	UPROPERTY(Transient) FMobaGroundLayer LandingRing;
	UPROPERTY(Transient) FMobaGroundLayer LandingPath;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LandingRingMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LandingPathMaterial;
	UPROPERTY(Transient) FMobaGroundLayer Tether;
	UPROPERTY(Transient) FMobaGroundLayer TargetLock;
	UPROPERTY(Transient) TArray<FMobaGroundLayer> SecondaryLocks;

	UPROPERTY(EditDefaultsOnly) TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY(EditDefaultsOnly) TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> OutlineMaterials;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> OuterRangeMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LineArrowMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> RectangleMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> TargetAoEMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> SelfAoEMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> TetherMaterial;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UMaterialInterface> LockReticleMaterial;
};
