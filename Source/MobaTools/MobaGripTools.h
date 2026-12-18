#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Presentation/MobaGrip.h"
#include "MobaGripTools.generated.h"

class UAnimSequence;
class USkeletalMesh;

UCLASS()
class MOBATOOLS_API UMobaGripTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
  public:
	// Source key count and the exact sample-rate numerator and denominator.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static FIntVector TrackClock(UAnimSequence* Clip);
	// One value or one per key. Targets are wrist offsets from the shoulder in mesh space.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool BakeGrip(UAnimSequence* Copy, const FMobaGrip& Grip, const TArray<FVector>& Targets,
	                     const TArray<FVector>& Directions, const TArray<float>& Roll, float Weight);
	// Bounds of weighted LOD0 vertices expressed in each requested bone's reference frame.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FVector> SkinExtents(USkeletalMesh* Mesh, const TArray<FName>& Bones);
	// Component-space reference, or raw sequence pose. Bone translations are centimetres.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FTransform> ReadJoints(UAnimSequence* Clip, const TArray<FName>& Bones, float Time = -1.f);
};
