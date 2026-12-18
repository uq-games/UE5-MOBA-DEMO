#pragma once
#include "GameFramework/Actor.h"
#include "MobaVolumeFX.generated.h"

class UInstancedStaticMeshComponent;
class UMobaCuePalette;

// One transient actor per event. Persistent instances are owned and torn down by their cue.
UCLASS(Transient, NotBlueprintable)
class MOBADEMO_API AMobaVolumeFX : public AActor
{
	GENERATED_BODY()
  public:
	AMobaVolumeFX();
	static AMobaVolumeFX *Create(AActor *Source, FName Style, FVector Point, FRotator Orientation, float Life,
	                             float Extent = 0);
	virtual void Tick(float DeltaSeconds) override;
	void SetCharge(float Value, float Angle, FVector Core);
	float Intensity = 1.f;

  private:
	void Draw(float Age);
	void Earth(float Age);
	void TimeMagic(float Age);
	void Machine(float Age);
	void Add(FName Layer, FName Shape, FName Shade, FVector Point, FVector Dimensions,
	         FRotator Rotation = FRotator::ZeroRotator);
	void Line(FName Shade, FVector A, FVector B, float Width);
	void Orbit(FName Shade, FVector Point, float Radius, FRotator Rotation, float Thickness = 3);
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> Batches;
	UPROPERTY(Transient) TObjectPtr<const UMobaCuePalette> Palette;
	TMap<FName, TArray<FTransform>> Frames;
	FName Kind;
	float Reach = 0;
	float Heat = 0;
	float Spin = 0;
	FVector Center = FVector::ZeroVector;
	FVector LaunchOrigin = FVector::ZeroVector;
	FVector LaunchOffset = FVector::ZeroVector;
	bool bFollow = false;
	bool bReleased = false;
};
