#pragma once
#include "GameFramework/Actor.h"
#include "MobaActionFX.generated.h"

// Short-lived, local-only geometry spawned by cues or replicated scan pulses.
UCLASS(Transient)
class MOBADEMO_API AMobaActionFX : public AActor
{
	GENERATED_BODY()
  public:
	AMobaActionFX();
	static void Clone(AActor* Source, FVector Point, int32 Index);
	static void Blade(AActor* Source);
	static void Beam(AActor* Source, FVector Point, FLinearColor Color);
	virtual void Tick(float Delta) override;

  private:
	static AMobaActionFX* Begin(AActor* Source, FVector Point, FLinearColor Color, float Life);
	void Segment(FVector A, FVector B, float Radius);
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Glow;
	float LifeSeconds = 0;
	bool bOrbit = false;
};
