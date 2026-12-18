#pragma once
#include "GameFramework/Actor.h"
#include "MobaVolumeFX.generated.h"

class UInstancedStaticMeshComponent;
class UMobaCuePalette;

// The ISM and its reusable transform scratch space share one key and one lifetime.
USTRUCT()
struct FMobaVolumeBatch
{
	GENERATED_BODY()

	void Reset() { Poses.Reset(); }
	void Add(AActor& Owner, const UMobaCuePalette& Palette, FName Layer, FName Shape, FName Shade,
	         FVector Point, FVector Dimensions, FRotator Rotation);
	void Flush();

private:
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Component;
	TArray<FTransform> Poses;
	FVector Pivot = FVector::ZeroVector;
	FVector Extent = FVector::OneVector;
};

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
	void SetIntensity(float Value) { Intensity = FMath::Clamp(Value, 0.f, 1.f); }

  private:
	float Intensity = 1.f;
	void Draw(float Age);
	void Earth(float Age);
	void TimeMagic(float Age);
	void Machine(float Age);
	void Add(FName Layer, FName Shape, FName Shade, FVector Point, FVector Dimensions,
	         FRotator Rotation = FRotator::ZeroRotator);
	void Line(FName Shade, FVector A, FVector B, float Width);
	void Orbit(FName Shade, FVector Point, float Radius, FRotator Rotation, float Thickness = 3);
	UPROPERTY(Transient) TMap<FName, FMobaVolumeBatch> Batches;
	UPROPERTY(Transient) TObjectPtr<const UMobaCuePalette> Palette;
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
