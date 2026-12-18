#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Presentation/MobaGrip.h"
#include "MobaGripTools.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UAnimMontage;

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
	// Independent inspection of the montage and its single cue at the gameplay contact.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static bool CheckMotion(UAnimMontage* Montage, UAnimSequence* Clip, bool bUpper, FName Event,
	                        float Contact, float Duration, float InTime, float OutTime);
	// Read-only check of the active cloth projection. INDEX_NONE means missing or unsupported.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static int32 CapeErrors(USkeletalMesh* Mesh, int32 Lod);
	// Bounds of weighted LOD0 vertices expressed in each requested bone's reference frame.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FVector> SkinExtents(USkeletalMesh* Mesh, const TArray<FName>& Bones);
	// Enforce decompression on the target platform to catch retiming lost during compression.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FTransform> ReadCompressed(UAnimSequence* Clip, const TArray<FName>& Bones, float Time);
	// Component-space reference, or raw sequence pose. Bone translations are centimetres.
	UFUNCTION(BlueprintCallable, Category = "MobaEditor")
	static TArray<FTransform> ReadJoints(UAnimSequence* Clip, const TArray<FName>& Bones, float Time = -1.f);
};
