#pragma once
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "MobaMinimapWidget.generated.h"

USTRUCT(BlueprintType)
struct MOBADEMO_API FMobaMinimapMarker
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FGameplayTag UnitType;
	UPROPERTY(BlueprintReadOnly) FGameplayTag Team;
	UPROPERTY(BlueprintReadOnly) FVector2D UV = FVector2D::ZeroVector;
	UPROPERTY(BlueprintReadOnly) bool bFriendly = false;
	UPROPERTY(BlueprintReadOnly) bool bAlive = true;
	UPROPERTY(BlueprintReadOnly) TObjectPtr<class UTexture2D> Portrait;
	TWeakObjectPtr<AActor> Source;
};

UCLASS(Abstract, Blueprintable)
class MOBADEMO_API UMobaMinimapWidget : public UUserWidget
{
	GENERATED_BODY()
  public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	FVector2D WorldMin = FVector2D(-6200, -1650);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	FVector2D WorldMax = FVector2D(6200, 1650);
	UPROPERTY(EditDefaultsOnly) TObjectPtr<class UMaterialInterface> Terrain;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> BlueTower;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> RedTower;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> BlueCrystal;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> RedCrystal;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> CrabIcon;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> AnchorIcon;
	UPROPERTY(BlueprintReadOnly, Transient) TArray<FMobaMinimapMarker> Markers;
	UPROPERTY(BlueprintReadOnly, Transient) bool bHasLocalAnchor = false;
	UPROPERTY(BlueprintReadOnly, Transient)
	FVector2D AnchorUV = FVector2D::ZeroVector;
	UFUNCTION(BlueprintPure)
	FVector2D WorldToMinimapUV(const FVector& WorldPos, FGameplayTag LocalTeamTag) const;
	UFUNCTION(BlueprintCallable)
	void PanCameraToMinimapUV(const FVector2D& NormalizedUV);
	UFUNCTION(BlueprintImplementableEvent)
	void OnMinimapMarkersUpdated(const TArray<FMobaMinimapMarker>& Snapshot);

  protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Clip,
	                          FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style,
	                          bool bEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;

  private:
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;
	virtual void NativeOnFocusLost(const FFocusEvent& Event) override;
	void EndPeek();
	void ReleaseMap();
	bool bDragging = false;
	void UpdateMarkers();
	void Pan(const FGeometry& Geometry, const FPointerEvent& Event);
	TWeakObjectPtr<UWorld> BoundWorld;
	TWeakObjectPtr<class UMobaCameraControlComponent> PeekCamera;
	struct FCampMarker
	{
		FVector2D UV;
		double NextSpawn;
		float Duration;
	};
	TArray<FCampMarker, TInlineAllocator<2>> Camps;
	FTimerHandle Timer;
	FGameplayTag LocalTeam;
	FVector2D CameraUV = FVector2D::ZeroVector;
};
