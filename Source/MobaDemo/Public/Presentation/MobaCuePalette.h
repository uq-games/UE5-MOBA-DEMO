#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MobaCuePalette.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaCueStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> Ground;
	UPROPERTY(EditAnywhere) TObjectPtr<UMaterialInterface> Ribbon;
	UPROPERTY(EditAnywhere) FLinearColor Tint = FLinearColor::White;
	UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float Height = 0;
	UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float Seconds = 0;
	UPROPERTY(EditAnywhere, meta=(ClampMin="0", ClampMax="1")) float RimScale = 0.9f;
};

// The game state class supplies a shared palette. Each client owns its own instances and clock.
UCLASS(BlueprintType)
class MOBADEMO_API UMobaCuePalette : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere) TObjectPtr<UStaticMesh> Shell;
	UPROPERTY(EditAnywhere) TMap<FGameplayTag, FMobaCueStyle> Styles;

	static void DisplayActorCue(class UAbilitySystemComponent* ASC, const class UGameplayEffect* Cosmetic, bool bActive);
	static const UMobaCuePalette* ForWorld(const UWorld* World);
	UStaticMeshComponent* AddRibbon(AActor& Owner, const FMobaCueStyle& Style, float Radius,
		float BaseZ, FLinearColor Tint, bool bBurst) const;
};
