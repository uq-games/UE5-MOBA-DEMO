#include "MobaAnimTools.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"

// Raw authored tracks, including additive sources before conversion to deltas.
// Traverse the reference hierarchy once. Missing tracks use the reference pose.
TArray<FVector> UMobaAnimTools::SampleComponentTracks(UAnimSequence* Clip, const TArray<FName>& Bones,
                                                     const TArray<float>& Seconds)
{
	if (!Clip || !Clip->GetSkeleton() || !Clip->GetDataModel())
		return {};
	const auto* Model = Clip->GetDataModel();
	const auto& Rig = Clip->GetSkeleton()->GetReferenceSkeleton();
	TArray<int32> Indices, Chain;
	for (FName Name : Bones)
	{
		int32 Index = Rig.FindBoneIndex(Name);
		if (Index == INDEX_NONE)
			return {};
		Indices.Add(Index);
		for (; Index != INDEX_NONE; Index = Rig.GetParentIndex(Index))
			Chain.AddUnique(Index);
	}
	Chain.Sort();
	TArray<FTransform> Pose;
	Pose.SetNum(Rig.GetNum());
	TArray<FVector> Result;
	Result.Reserve(Bones.Num() * Seconds.Num());
	for (float Second : Seconds)
	{
		const auto Time = Model->GetFrameRate().AsFrameTime(FMath::Clamp(Second, 0.f, Clip->GetPlayLength()));
		for (int32 Index : Chain)
		{
			const FName Name = Rig.GetBoneName(Index);
			Pose[Index] = Model->IsValidBoneTrackName(Name)
			                  ? Model->EvaluateBoneTrackTransform(Name, Time, Clip->Interpolation)
			                  : Rig.GetRefBonePose()[Index];
			const int32 Parent = Rig.GetParentIndex(Index);
			if (Parent != INDEX_NONE)
				Pose[Index] *= Pose[Parent];
		}
		for (int32 Index : Indices)
			Result.Add(Pose[Index].GetLocation());
	}
	return Result;
}
