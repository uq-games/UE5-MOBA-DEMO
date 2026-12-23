#pragma once
#include "GameFramework/Actor.h"
#include "Templates/PimplPtr.h"
#include "MobaFogOfWarActor.generated.h"

UCLASS()
class MOBADEMO_API AMobaFogOfWarActor : public AActor
{
	GENERATED_BODY()
  public:
	AMobaFogOfWarActor();
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector2D WorldMin = FVector2D(-6200, -1650);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector2D WorldMax = FVector2D(6200, 1650);
	UPROPERTY(EditAnywhere) TObjectPtr<class UMaterialInterface> FogMaterial;
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<class UCanvasRenderTarget2D> VisionMap;
	UFUNCTION(BlueprintPure) FVector2D WorldUV(FVector Location) const;

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> FogInstance;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UPostProcessComponent> PostProcess;
	TPimplPtr<class FCanvasTriangleItem> SightBatch;
	FTimerHandle Timer;
	UFUNCTION() void DrawVision(class UCanvas *Canvas, int32 Width, int32 Height);
	void Refresh();
};
