#include "MobaAnimTools.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "TwoBoneIK.h"

namespace
{
// Paired output and source seconds. Positive secants with harmonic-mean tangents
// keep each cubic monotone. Shared derivatives prevent a kink at the strike.
bool MakeClock(const TArray<float>& Times, int32 Rate, TArray<float>& Clock)
{
	if (Times.Num() < 6 || Times.Num() % 2 || Times[0] != 0 || Times[1] < 0)
		return false;
	TArray<float> Slope;
	for (int32 I = 2; I < Times.Num(); I += 2)
	{
		const float DX = Times[I] - Times[I-2], DY = Times[I+1] - Times[I-1];
		if (!FMath::IsFinite(DX + DY) || DX <= 0 || DY <= 0)
			return false;
		Slope.Add(DY / DX);
	}
	auto Tangent = [&Slope](int32 I)
	{
		const float L = Slope[FMath::Max(0, I-1)], R = Slope[FMath::Min(I, Slope.Num()-1)];
		return 2.f * L * R / (L + R);
	};
	int32 Segment = 0;
	const int32 Last = FMath::RoundToInt(Times.Last(1) * Rate);
	for (int32 Frame = 0; Frame <= Last; ++Frame)
	{
		const float T = float(Frame) / Rate;
		while (Segment+1 < Slope.Num() && T > Times[Segment*2+2])
			++Segment;
		const int32 K = Segment * 2;
		const float DT = Times[K+2] - Times[K];
		const float Alpha = FMath::Clamp((T - Times[K]) / DT, 0.f, 1.f);
		const float Sample = FMath::CubicInterp(Times[K+1], DT * Tangent(Segment),
		                                         Times[K+3], DT * Tangent(Segment+1), Alpha);
		if (!Clock.IsEmpty() && Sample <= Clock.Last())
			return false;
		Clock.Add(Sample);
	}
	return Last > 0;
}

// The slam's first four frames contain the whole two-handed drop. Its original
// prop grows to 7.7 m. Keep the shoulder motion and fit the telescoping sections
// about the grip in component space. The return blends back into the raw track.
bool FitShaft(const UAnimSequence* Clip, const TArray<float>& Clock, float Limit, FName Action,
              TMap<FName, TArray<FTransform>>& Overrides)
{
	const auto& Rig = Clip->GetSkeleton()->GetReferenceSkeleton();
	const auto* Model = Clip->GetDataModel();
	const TArray<FName> Names = {"weapon_r","weapon_B_r","weapon_C_r","weapon_D_r","weapon_B_front_r"};
	const int32 Root = Rig.FindBoneIndex(Names[0]);
	const int32 End = Rig.FindBoneIndex("weapon_D_r");
	const int32 L = Rig.FindBoneIndex("hand_l"), R = Rig.FindBoneIndex("hand_r");
	if (Root < 0 || End < 0 || L < 0 || R < 0)
		return false;
	TArray<FName> Tracks = Names;
	for (int32 Wrist : {L,R})
	{
		const int32 Elbow = Rig.GetParentIndex(Wrist);
		if (Elbow <= 0 || Rig.GetParentIndex(Elbow) <= 0)
			return false;
		for (int32 I : {Wrist, Elbow, Rig.GetParentIndex(Elbow)})
			Tracks.AddUnique(Rig.GetBoneName(I));
	}
	for (auto Name : Tracks)
	{
		if (!Model->IsValidBoneTrackName(Name))
			return false;
		Overrides.Add(Name);
	}
	TArray<FTransform> Pose;
	Pose.SetNum(Rig.GetRawBoneNum());
	const bool bPlant = Action == "AS16_Pillar";
	const bool bVault = Action == "AS16_Advance";
	for (float T : Clock)
	{
		const auto Time = Model->GetFrameRate().AsFrameTime(T);
		for (int32 I = 0; I < Pose.Num(); ++I)
		{
			const FName Bone = Rig.GetBoneName(I);
			Pose[I] = Model->IsValidBoneTrackName(Bone)
			              ? Model->EvaluateBoneTrackTransform(Bone, Time, Clip->Interpolation)
			              : Rig.GetRefBonePose()[I];
			if (I)
				Pose[I] *= Pose[Rig.GetParentIndex(I)];
		}
		auto Fitted = Pose;
		const float Frame = T * 30.f;
		const float Weight = 1.f - FMath::SmoothStep(13.6f, 17.f, Frame);
		const float Stroke = FMath::SmoothStep(bVault ? .65f : 1.05f, 4.f, Frame);
		// Route the butt past the flank as the wielder crouches. Lift the tip
		// through the recovery instead of holding the original vertical plant.
		const float Sweep = bPlant ? 0.f : Stroke;
		const FVector Grip = (Pose[L].GetLocation() + Pose[R].GetLocation()) * .5 + FVector(-24. * Sweep, 0, 0);
		const FVector Original = Pose[Root].GetLocation();
		const FVector Axis = Pose[End].GetLocation() - Original;
		const float Lift = FMath::Lerp(184.f, 137.f, FMath::SmoothStep(.28f, 1.1f, Frame));
		const float Recovery = FMath::SmoothStep(4.2f, 13.f, Frame);
		const float Pitch = bPlant ? FMath::Lerp(117.f, 90.f, Stroke)
		                           : FMath::Lerp(bVault ? Lift : 111.f, -13.f, Stroke) + 23.f * Recovery;
		const double Yaw = FMath::DegreesToRadians(bVault ? -19. * (1.-Stroke) : 0.);
		const double Elevation = FMath::DegreesToRadians(double(Pitch));
		const FVector Direction(FMath::Sin(Yaw)*FMath::Cos(Elevation), FMath::Cos(Yaw)*FMath::Cos(Elevation),
		                        FMath::Sin(Elevation));
		const FQuat Turn = FQuat::FindBetweenNormals(Axis.GetSafeNormal(), Direction);
		const FVector Anchor = Grip + Direction * (bPlant ? 48. : 34.);
		const double Extension = FMath::Lerp(76., double(Limit), Stroke);
		const double Scale = FMath::Min(1., Extension / FMath::Max(1., Axis.Size()));
		for (auto Name : Names)
		{
			const int32 I = Rig.FindBoneIndex(Name);
			const FVector Point = Anchor + Turn.RotateVector(Pose[I].GetLocation() - Original) * Scale;
			Fitted[I].SetLocation(FMath::Lerp(Original + (Pose[I].GetLocation() - Original) * Scale, Point, double(Weight)));
			Fitted[I].SetRotation(FQuat::Slerp(Pose[I].GetRotation(), Turn * Pose[I].GetRotation(), Weight));
		}
		// Follow the new shaft axis with both palms, keeping arm lengths and elbow poles.
		// Bake relative keys so the runtime graph needs no IK or additional state.
		for (int32 Wrist : {L,R})
		{
			const int32 Elbow = Rig.GetParentIndex(Wrist);
			const int32 Shoulder = Rig.GetParentIndex(Elbow);
			const double Side = Wrist == L ? 1. : -1.;
			const FVector Palm = Grip + Direction * (Side * 13.) + FVector(Side * 5., 0., 0.);
			const FVector Target = FMath::Lerp(Pose[Wrist].GetLocation(), Palm, double(Weight));
			AnimationCore::SolveTwoBoneIK(Fitted[Shoulder], Fitted[Elbow], Fitted[Wrist],
			                              Pose[Elbow].GetLocation(), Target, false, 1., 1.);
		}
		for (auto Name : Tracks)
		{
			const int32 I = Rig.FindBoneIndex(Name);
			Overrides[Name].Add(Fitted[I].GetRelativeTransform(Fitted[Rig.GetParentIndex(I)]));
		}
	}
	return true;
}
}

bool UMobaAnimTools::RetargetTiming(UAnimSequence* Source, UAnimSequence* Copy, const TArray<float>& Times,
                                    float ShaftLimit)
{
	if (!Source || !Copy || Source == Copy || !Source->GetSkeleton() || Source->GetSkeleton() != Copy->GetSkeleton() ||
	    !Source->GetDataModel() || !Copy->GetDataModel() || Copy->IsValidAdditive())
		return false;
	// Only editor-created local copies may be changed. Gadget's Q has additive metadata.
	// Sample its raw model into the cleared, non-additive destination.
	const FString From = Source->GetPathName(), To = Copy->GetPathName();
	const bool bStaff = From.StartsWith("/Game/Assets/Heroes/ParagonSunWukong/") &&
	                    To.StartsWith("/Game/Blueprints/Character/LiuEr/AS16_") && !Source->IsValidAdditive();
	const bool bFate = From.StartsWith("/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Animations/") &&
	                   To.StartsWith("/Game/Blueprints/Character/Hainuo/AS19_");
	const bool bScepter = From.StartsWith("/Game/ParagonGadget/Characters/Heroes/Gadget/Animations/") &&
	                      To.StartsWith("/Game/Blueprints/Character/Milady/AS19_");
	if (!bStaff && (ShaftLimit != 0.f || !(bFate || bScepter)))
		return false;
	const auto* Model = Source->GetDataModel();
	// A multiple of 30 Hz and 50 Hz keeps every 20 ms contact on an integer key.
	const int32 Rate = 150;
	TArray<float> Clock;
	if (!MakeClock(Times, Rate, Clock) || Clock.Last() > Source->GetPlayLength() + .0001f)
		return false;
	TMap<FName, TArray<FTransform>> Overrides;
	if (ShaftLimit > 0 && !FitShaft(Source, Clock, ShaftLimit, Copy->GetFName(), Overrides))
		return false;
	TArray<FName> Names;
	Model->GetBoneTrackNames(Names);
	Copy->Modify();
	Copy->Notifies.Reset();
	Copy->RateScale = 1;
	Copy->bEnableRootMotion = false;
	auto& Controller = Copy->GetController();
	Controller.OpenBracket(FText::FromString("Fit local staff action"), false);
	// The imported 27.692307 and 28.928571 Hz models do not divide 150 Hz.
	// Rebuild only the local action model. Every bone is sampled from Source below.
	if (!bStaff)
		Controller.ResetModel(false);
	Controller.SetFrameRate(FFrameRate(Rate,1), false);
	Controller.SetNumberOfFrames(FFrameNumber(Clock.Num()-1), false);
	bool OK = true;
	for (FName Name : Names)
	{
		if (!bStaff)
			OK &= Controller.AddBoneCurve(Name, false);
		const auto* Override = Overrides.Find(Name);
		TArray<FVector3f> Positions, Scales;
		TArray<FQuat4f> Rotations;
		for (int32 I = 0; I < Clock.Num(); ++I)
		{
			const FTransform Key = Override ? (*Override)[I] : Model->EvaluateBoneTrackTransform(
			    Name, Model->GetFrameRate().AsFrameTime(Clock[I]), Source->Interpolation);
			Positions.Add(FVector3f(Key.GetLocation()));
			Rotations.Add(FQuat4f(Key.GetRotation().GetNormalized()));
			Scales.Add(FVector3f(Key.GetScale3D()));
		}
		OK &= Controller.SetBoneTrackKeys(Name, Positions, Rotations, Scales, false);
	}
	// Refresh the per-platform sampling rate before the editor compresses this copy.
	Controller.NotifyPopulated();
	Controller.CloseBracket(false);
	Copy->MarkPackageDirty();
	return OK && Copy->GetSamplingFrameRate() == FFrameRate(Rate, 1) && FMath::IsNearlyEqual(Copy->GetPlayLength(), Times.Last(1), .0001f);
}
