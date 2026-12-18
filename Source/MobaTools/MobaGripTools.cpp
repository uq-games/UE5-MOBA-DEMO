#include "MobaGripTools.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "TwoBoneIK.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotify_SendGameplayEvent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"

namespace
{
void EvaluatePose(const UAnimSequence& Clip, const FReferenceSkeleton& Rig, float Time, TArray<FTransform>& Pose)
{
	const auto* Model = Clip.GetDataModel();
	const FFrameTime Frame = Model->GetFrameRate().AsFrameTime(FMath::Clamp(Time, 0.f, Clip.GetPlayLength()));
	Pose.SetNumUninitialized(Rig.GetNum());
	for (int32 I = 0; I < Rig.GetNum(); ++I)
	{
		const FName Name = Rig.GetBoneName(I);
		Pose[I] = Time >= 0 && Model->IsValidBoneTrackName(Name)
		              ? Model->EvaluateBoneTrackTransform(Name, Frame, Clip.Interpolation)
		              : Rig.GetRefBonePose()[I];
		const int32 Parent = Rig.GetParentIndex(I);
		if (Parent != INDEX_NONE)
			Pose[I] *= Pose[Parent];
	}
}
}

FIntVector UMobaGripTools::TrackClock(UAnimSequence* Clip)
{
	const auto* Model = Clip ? Clip->GetDataModel() : nullptr;
	if (!Model)
		return FIntVector::ZeroValue;
	const auto Rate = Model->GetFrameRate();
	return FIntVector(Model->GetNumberOfKeys(), Rate.Numerator, Rate.Denominator);
}

TArray<FTransform> UMobaGripTools::ReadJoints(UAnimSequence* Clip, const TArray<FName>& Bones, float Time)
{
	if (!Clip || !Clip->GetDataModel() || !Clip->GetSkeleton() || !FMath::IsFinite(Time))
		return {};
	const auto& Rig = Clip->GetSkeleton()->GetReferenceSkeleton();
	TArray<FTransform> Pose, Result;
	EvaluatePose(*Clip, Rig, Time, Pose);
	for (FName Bone : Bones)
	{
		const int32 I = Rig.FindBoneIndex(Bone);
		if (I == INDEX_NONE)
			return {};
		Result.Add(Pose[I]);
	}
	return Result;
}

TArray<FVector> UMobaGripTools::SkinExtents(USkeletalMesh* Mesh, const TArray<FName>& Bones)
{
	if (!Mesh || !Mesh->GetImportedModel() || Mesh->GetImportedModel()->LODModels.IsEmpty())
		return {};
	const auto& Rig = Mesh->GetRefSkeleton();
	auto Pose = Rig.GetRefBonePose();
	TMap<int32,FBox> Boxes;
	for (FName Bone : Bones)
	{
		const int32 I = Rig.FindBoneIndex(Bone);
		if (I != INDEX_NONE)
			Boxes.Add(I, FBox(ForceInit));
	}
	for (int32 I = 1; I < Pose.Num(); ++I)
		Pose[I] *= Pose[Rig.GetParentIndex(I)];
	for (const auto& Section : Mesh->GetImportedModel()->LODModels[0].Sections)
		for (const auto& Vertex : Section.SoftVertices)
		{
			const int32 Influence = Vertex.InfluenceBones[0];
			if (!Section.BoneMap.IsValidIndex(Influence))
				continue;
			const int32 Index = Section.BoneMap[Influence];
			if (FBox* Box = Boxes.Find(Index))
				*Box += Pose[Index].InverseTransformPosition(FVector(Vertex.Position));
		}
	TArray<FVector> Result;
	for (FName Bone : Bones)
	{
		const auto* Box = Boxes.Find(Rig.FindBoneIndex(Bone));
		Result.Add(Box && Box->IsValid ? Box->Min : FVector::ZeroVector);
		Result.Add(Box && Box->IsValid ? Box->Max : FVector::ZeroVector);
	}
	return Result;
}

namespace
{
// Wrap each phalanx around a common cylinder. The joints keep their bind-pose
// spacing. A two-circle intersection gives the next radial angle. The thumb
// opposes the other four digits, with extra room over the forefinger.
bool FingerPose(const FReferenceSkeleton& Rig, const TArray<FTransform>& Bind, const FMobaGrip& Grip,
                int32 Hand, TMap<int32, FTransform>& Result)
{
	const FVector Axis = Grip.Axis.GetSafeNormal();
	for (FString Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb")})
	{
		const bool Thumb = Digit == TEXT("thumb");
		const bool Small = Digit == TEXT("pinky");
		FTransform Original[3];
		int32 Chain[3];
		for (int32 I = 0; I < 3; ++I)
		{
			const FName Name(*FString::Printf(TEXT("%s_0%d_r"), *Digit, I + 1));
			const int32 Joint = Rig.FindBoneIndex(Name);
			if (Joint == INDEX_NONE || Rig.GetParentIndex(Joint) != (I == 0 ? Hand : Chain[I-1]))
				return false;
			Chain[I] = Joint;
			Original[I] = Bind[Joint].GetRelativeTransform(Bind[Hand]);
		}
		FVector Current = Original[0].GetTranslation();
		FQuat Parent = FQuat::Identity;
		for (int32 I = 0; I < 3; ++I)
		{
			const FVector Raw = I < 2 ? Original[I+1].GetTranslation() - Original[I].GetTranslation()
			                           : Original[I].TransformVector(FVector(Small ? -2.05 : -2.85, 0, 0));
			const FVector Delta = Current - Grip.Center;
			const FVector Radial = FVector::VectorPlaneProject(Delta, Axis);
			const double R = Radial.Length();
			const double NextR = Grip.Radius + (Thumb ? (I == 0 ? 2.6 : 2.15) :
			                                     (I == 0 ? 1.93 : 1.37) - (Small ? .3 : 0.));
			const double Advance = Thumb ? (I == 0 ? 1.12 : -1.24) : 0.0;
			if (R < .01 || NextR < .01)
				return false;
			const double Cos = (R * R + NextR * NextR - Raw.SizeSquared() + Advance * Advance) / (2 * R * NextR);
			const double Angle = FMath::Acos(FMath::Clamp(Cos, -1., 1.)) * (Thumb ? 1. : -1.);
			const FVector NewRadial = FQuat(Axis, Angle).RotateVector(Radial * (NextR / R));
			const FVector Dir = (NewRadial - Radial + Axis * Advance).GetSafeNormal();
			FQuat Turn = FQuat::FindBetweenNormals(Raw.GetSafeNormal(), Dir) * Original[I].GetRotation();
			FTransform Local = Rig.GetRefBonePose()[Chain[I]];
			Local.SetRotation((Parent.Inverse() * Turn).GetNormalized());
			Result.Add(Chain[I], Local);
			Parent = Turn;
			Current += Raw.Length() * Dir;
		}
	}
	return true;
}
}

bool UMobaGripTools::BakeGrip(UAnimSequence* Copy, const FMobaGrip& Grip, const TArray<FVector>& Targets,
                              const TArray<FVector>& Directions, const TArray<float>& Roll, float Weight)
{
	if (!Copy || !Copy->GetSkeleton() || !Copy->GetDataModel() || Copy->IsValidAdditive() ||
	    (!Copy->GetPathName().StartsWith("/Game/Blueprints/Character/Hainuo/AS19_") &&
	     !Copy->GetPathName().StartsWith("/Game/Blueprints/Character/Milady/AS19_")) ||
	    !FMath::IsWithinInclusive(Weight, 0.f, 1.f) || Grip.Center.ContainsNaN() || Grip.Axis.ContainsNaN() ||
	    Grip.Axis.IsNearlyZero() || !FMath::IsWithinInclusive(Grip.Radius, .8f, 3.f))
		return false;
	const auto& Rig = Copy->GetSkeleton()->GetReferenceSkeleton();
	const int32 Hand = Rig.FindBoneIndex(TEXT("hand_r"));
	const int32 Elbow = Hand > 0 ? Rig.GetParentIndex(Hand) : INDEX_NONE;
	const int32 Shoulder = Elbow > 0 ? Rig.GetParentIndex(Elbow) : INDEX_NONE;
	const auto* Model = Copy->GetDataModel();
	const int32 Frames = Model->GetNumberOfKeys();
	auto Valid = [Frames](int32 N) { return N == 1 || N == Frames; };
	if (Shoulder <= 0 || !Valid(Targets.Num()) || !Valid(Directions.Num()) || !Valid(Roll.Num()) || Frames < 2)
		return false;
	TArray<FTransform> Pose;
	EvaluatePose(*Copy, Rig, -1.f, Pose);
	TMap<int32, FTransform> Fingers;
	if (!FingerPose(Rig, Pose, Grip, Hand, Fingers))
		return false;
	TMap<int32, TArray<FTransform>> Tracks;
	for (const auto& Pair : Fingers)
		Tracks.Add(Pair.Key).Init(Pair.Value, Frames);
	const FQuat FromHandle = Grip.LocalFrame().GetRotation().Inverse();
	for (int32 I = 0; I < Frames; ++I)
	{
		EvaluatePose(*Copy, Rig, Model->GetFrameRate().AsSeconds(FFrameNumber(I)), Pose);
		const FVector Goal = Targets[Targets.Num() == 1 ? 0 : I];
		const FVector Axis = Directions[Directions.Num() == 1 ? 0 : I].GetSafeNormal();
		const float Degrees = Roll[Roll.Num() == 1 ? 0 : I];
		if (Goal.ContainsNaN() || Axis.ContainsNaN() || Axis.IsNearlyZero() || !FMath::IsFinite(Degrees))
			return false;
		const FVector Origin = Pose[Shoulder].GetTranslation();
		const FVector Wrist = FMath::Lerp(Pose[Hand].GetTranslation(), Origin + Goal, double(Weight));
		// In both imported characters +Y faces forward, and the right elbow opens towards -X.
		const FVector Pole = FMath::Lerp(Pose[Elbow].GetLocation(), Origin + FVector(-37, -8, -43), .68);
		if (Weight > 0)
			AnimationCore::SolveTwoBoneIK(Pose[Shoulder], Pose[Elbow], Pose[Hand], Pole, Wrist, false, 1., 1.);
		const FQuat Aim = FQuat::FindBetweenNormals(FVector::UpVector, Axis);
		const FQuat Twist(FVector::UpVector, FMath::DegreesToRadians(90. + Degrees));
		Pose[Hand].SetRotation((Aim * Twist * FromHandle).GetNormalized());
		for (int32 Bone : {Shoulder, Elbow, Hand})
		{
			const auto Local = Pose[Bone].GetRelativeTransform(Pose[Rig.GetParentIndex(Bone)]);
			if (Local.ContainsNaN())
				return false;
			Tracks.FindOrAdd(Bone).Add(Local);
		}
	}

	Copy->Modify();
	auto& Controller = Copy->GetController();
	Controller.OpenBracket(FText::FromString("Bake weapon hand on local motion"), false);
	bool OK = true;
	for (auto& Pair : Tracks)
	{
		const FName Bone = Rig.GetBoneName(Pair.Key);
		TArray<FVector3f> P, S;
		TArray<FQuat4f> R;
		for (const FTransform& Key : Pair.Value)
		{
			P.Emplace(Key.GetTranslation());
			R.Emplace(Key.GetRotation().GetNormalized());
			S.Emplace(Key.GetScale3D());
		}
		if (!Model->IsValidBoneTrackName(Bone))
			OK &= Controller.AddBoneCurve(Bone, false);
		OK &= Controller.SetBoneTrackKeys(Bone, P, R, S, false);
	}
	Controller.NotifyPopulated();
	Controller.CloseBracket(false);
	Copy->MarkPackageDirty();
	return OK;
}

bool UMobaGripTools::CheckMotion(UAnimMontage* Montage, UAnimSequence* Clip, bool bUpper, FName Event,
                                  float Contact, float Duration, float InTime, float OutTime)
{
	if (!Montage || !Clip || !Clip->GetDataModel() || Montage->GetSkeleton() != Clip->GetSkeleton() ||
	    Montage->SlotAnimTracks.Num() != 1 || Clip->GetSamplingFrameRate() != FFrameRate(150, 1) ||
	    !FMath::IsNearlyEqual(Montage->BlendIn.GetBlendTime(), InTime) ||
	    !FMath::IsNearlyEqual(Montage->BlendOut.GetBlendTime(), OutTime) ||
	    !FMath::IsNearlyEqual(Montage->GetPlayLength(), Duration, .001f))
		return false;
	const auto& Track = Montage->SlotAnimTracks[0];
	const auto& Segments = Track.AnimTrack.AnimSegments;
	if (Track.SlotName != (bUpper ? FName("UpperBody") : FName("DefaultSlot")) || Segments.Num() != 1 ||
	    Segments[0].GetAnimReference() != Clip || !FMath::IsNearlyZero(Segments[0].AnimStartTime) ||
	    !FMath::IsNearlyEqual(Segments[0].AnimEndTime, Duration, .001f) ||
	    !FMath::IsNearlyEqual(Segments[0].AnimPlayRate, 1.f, .001f))
		return false;
	if (Event.IsNone())
		return Montage->Notifies.IsEmpty();
	if (Montage->Notifies.Num() != 1)
		return false;
	const auto& Mark = Montage->Notifies[0];
	return Mark.Notify && Mark.Notify->IsA<UAnimNotify_SendGameplayEvent>() && Mark.NotifyName == Event &&
	       Mark.bTriggerOnDedicatedServer && FMath::IsNearlyEqual(Mark.GetTime(), Contact, .0001f);
}

TArray<FTransform> UMobaGripTools::ReadCompressed(UAnimSequence* Clip, const TArray<FName>& Bones, float Time)
{
	if (!Clip || !Clip->GetSkeleton() || !FMath::IsFinite(Time) || Time < 0.f)
		return {};
	if (!Clip->IsCompressedDataValid())
		Clip->WaitOnExistingCompression();
	if (!Clip->IsCompressedDataValid())
		return {};
	const auto& Rig = Clip->GetSkeleton()->GetReferenceSkeleton();
	FAnimExtractContext Clock(static_cast<double>(Time));
	Clock.bEnforceCompressedDataSampling = true;
	TArray<FTransform> Result;
	for (FName Bone : Bones)
	{
		int32 I = Rig.FindBoneIndex(Bone);
		if (I == INDEX_NONE)
			return {};
		FTransform Pose = FTransform::Identity;
		while (I != INDEX_NONE)
		{
			FTransform Local = Rig.GetRefBonePose()[I];
			Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(I), Clock, false);
			Pose *= Local;
			I = Rig.GetParentIndex(I);
		}
		Result.Add(Pose);
	}
	return Result;
}
