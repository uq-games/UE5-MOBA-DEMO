#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobaMoveFeedback.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS(Blueprintable, NotPlaceable)
class MOBADEMO_API AMobaMoveFeedback : public AActor
{
	GENERATED_BODY()

public:
	AMobaMoveFeedback();

	void PlayClick(const FVector& Location, const FVector& Normal);
	void ShowCursorPreview(const FVector& Location, const FVector& Normal);
	void ClearCursorPreview();
	void ShowDestination(const FVector& Location, bool bRedirected, float MinGroundNormalZ);
	void ClearDestination();
protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	TObjectPtr<UMaterialInterface> MarkerMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	FName TintParameter = FName(TEXT("Tint"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	FName StrengthParameter = FName(TEXT("Strength"));

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	FLinearColor ClickTint = FLinearColor(0.16f, 0.92f, 0.62f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	FLinearColor DestinationTint = FLinearColor(0.18f, 0.78f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	FLinearColor RedirectedTint = FLinearColor(1.0f, 0.6f, 0.2f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float ClickDuration = 0.34f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float ClickStartScale = 0.62f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float ClickEndScale = 1.30f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float ClickStrength = 0.92f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float CursorPreviewStrength = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move Feedback")
	float DestinationStrength = 0.9f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Move Feedback")
	TObjectPtr<UDecalComponent> ClickDecal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Move Feedback")
	TObjectPtr<UDecalComponent> DestinationDecal;
private:
	void RefreshDestination();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ClickMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DestinationMaterial;

	float ClickElapsed = 0.0f;
	TOptional<FTransform> DestinationTransform;
	bool bDestinationRedirected = false;
	bool bShowingCursorPreview = false;
};
