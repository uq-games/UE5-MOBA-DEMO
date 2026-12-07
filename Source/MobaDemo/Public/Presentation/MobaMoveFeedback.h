#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MobaMoveFeedback.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;

UCLASS()
class MOBADEMO_API AMobaMoveFeedback : public AActor
{
	GENERATED_BODY()

public:
	AMobaMoveFeedback();

	void PlayClick(const FVector& Location, const FVector& Normal);
	void ShowCursorPreview(const FVector& Location, const FVector& Normal);
	void ClearCursorPreview();
	void ShowDestination(const FVector& Location, bool bRedirected);
	void ClearDestination();
	void ShowSkillRange(const FVector& Center, float Radius, bool bReady);
	void HideSkillRange();
	static FVector GetRingProjectionSize(float Radius, float Depth);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void RefreshDestination();

	UPROPERTY(VisibleAnywhere, Category = "Move Feedback")
	TObjectPtr<UDecalComponent> ClickDecal;
	UPROPERTY(VisibleAnywhere, Category = "Move Feedback")
	TObjectPtr<UDecalComponent> DestinationDecal;
	UPROPERTY(VisibleAnywhere, Category = "Combat Feedback")
	TObjectPtr<UDecalComponent> SkillRangeDecal;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ClickMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DestinationMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SkillRangeMaterial;

	float ClickElapsed = 0.0f;
	TOptional<FTransform> DestinationTransform;
	bool bDestinationRedirected = false;
	bool bShowingCursorPreview = false;
};
