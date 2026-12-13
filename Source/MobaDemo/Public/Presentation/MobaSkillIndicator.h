#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobaSkillIndicator.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FMobaAbilityPreviewInfo;

UCLASS(Blueprintable, NotPlaceable)
class MOBADEMO_API AMobaSkillIndicator : public AActor
{
	GENERATED_BODY()

public:
	AMobaSkillIndicator();

	UFUNCTION(BlueprintNativeEvent, Category = "Skill Preview")
	void ShowPreview(const FVector& Center, const FVector& Direction, const FMobaAbilityPreviewInfo& Preview,
		bool bReady, bool bOnCooldown, bool bCanAffordCost);
	virtual void ShowPreview_Implementation(const FVector& Center, const FVector& Direction, const FMobaAbilityPreviewInfo& Preview,
		bool bReady, bool bOnCooldown, bool bCanAffordCost);

	UFUNCTION(BlueprintNativeEvent, Category = "Skill Preview")
	void HidePreview();
	virtual void HidePreview_Implementation();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill Preview")
	TObjectPtr<UDecalComponent> RangeDecal;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	TObjectPtr<UMaterialInterface> RingMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FLinearColor ReadyTint = FLinearColor(0.25f, 0.74f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FLinearColor CooldownTint = FLinearColor(0.60f, 0.42f, 0.30f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FLinearColor InsufficientCostTint = FLinearColor(0.48f, 0.30f, 0.68f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FLinearColor BlockedTint = FLinearColor(0.46f, 0.46f, 0.46f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview", meta = (ClampMin = "0.01"))
	float OuterRadiusFraction = 0.805f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview", meta = (ClampMin = "0.0"))
	float GroundTraceHalfHeight = 240.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinGroundNormalZ = 0.55f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	float GroundOffset = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview", meta = (ClampMin = "0.0"))
	float DecalDepth = 80.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FName TintParameter = TEXT("Tint");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	FName StrengthParameter = TEXT("Strength");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill Preview")
	float Strength = 0.85f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynamicRingMaterial;
};
