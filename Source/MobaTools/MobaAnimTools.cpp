#include "MobaAnimTools.h"
#include "Hero/MobaHeroAnimInstance.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_Slot.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"

bool UMobaAnimTools::ConfigureLocomotion(UAnimBlueprint* Blueprint, UAnimSequence* Idle, UAnimSequence* Jog)
{
	if (!Blueprint || !Idle || !Jog || !Blueprint->ParentClass->IsChildOf(UMobaHeroAnimInstance::StaticClass()) ||
	    Blueprint->TargetSkeleton != Idle->GetSkeleton() || Blueprint->TargetSkeleton != Jog->GetSkeleton())
		return false;
	TArray<UEdGraph*> Graphs;
	Blueprint->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		if (Graph->GetFName() != TEXT("AnimGraph"))
			continue;
		UAnimGraphNode_Root* Root = nullptr;
		for (UEdGraphNode* Node : Graph->Nodes)
			if (auto* R = Cast<UAnimGraphNode_Root>(Node))
				Root = R;
		if (!Root)
			return false;
		auto* Result = Root->FindPin(TEXT("Result"), EGPD_Input);
		if (!Result)
			return false;
		if (!Result->LinkedTo.IsEmpty())
		{
			FKismetEditorUtilities::CompileBlueprint(Blueprint);
			return Blueprint->Status != BS_Error;
		}
		Blueprint->Modify();
		Graph->Modify();
		auto Sequence = [&](UAnimSequence* Asset, int32 Y) {
			FGraphNodeCreator<UAnimGraphNode_SequencePlayer> Create(*Graph);
			auto* Player = Create.CreateNode();
			Player->Node.SetSequence(Asset);
			Player->Node.SetLoopAnimation(true);
			Player->NodePosX = -900;
			Player->NodePosY = Y;
			Create.Finalize();
			return Player;
		};
		auto* Still = Sequence(Idle, 160);
		auto* Moving = Sequence(Jog, -110);
		FGraphNodeCreator<UAnimGraphNode_BlendListByBool> BlendCreator(*Graph);
		auto* Blend = BlendCreator.CreateNode();
		Blend->NodePosX = -530;
		BlendCreator.Finalize();
		FGraphNodeCreator<UK2Node_VariableGet> GetCreator(*Graph);
		auto* Get = GetCreator.CreateNode();
		Get->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UMobaHeroAnimInstance, bMoving));
		Get->NodePosX = -830;
		Get->NodePosY = -260;
		GetCreator.Finalize();
		FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
		auto* Slot = SlotCreator.CreateNode();
		Slot->Node.SlotName = TEXT("DefaultSlot");
		Slot->NodePosX = -235;
		SlotCreator.Finalize();
		auto Link = [Graph](UEdGraphNode* A, FName Output, UEdGraphNode* B, FName Input) {
			auto* From = A->FindPin(Output, EGPD_Output);
			auto* To = B->FindPin(Input, EGPD_Input);
			if (From && To && Graph->GetSchema()->TryCreateConnection(From, To))
				return true;
			for (UEdGraphNode* N : {A, B})
				for (auto* P : N->Pins)
					UE_LOG(LogTemp, Warning, TEXT("%s pin %s"), *N->GetName(), *P->PinName.ToString());
			return false;
		};
		if (!Link(Moving, TEXT("Pose"), Blend, TEXT("BlendPose_0")) ||
		    !Link(Still, TEXT("Pose"), Blend, TEXT("BlendPose_1")) ||
		    !Link(Get, TEXT("bMoving"), Blend, TEXT("bActiveValue")) ||
		    !Link(Blend, TEXT("Pose"), Slot, TEXT("Source")) || !Link(Slot, TEXT("Pose"), Root, TEXT("Result")))
			return false;
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		return Blueprint->Status != BS_Error;
	}
	return false;
}

bool UMobaAnimTools::FitDomainRing(UAnimSequence* Original, UAnimSequence* Copy)
{
	// Rebuild from imported keys every time. Never bake adjustments into the Paragon source.
	if (!Original || !Copy || Original == Copy || Original->GetSkeleton() != Copy->GetSkeleton() ||
	    !Copy->GetPathName().StartsWith(TEXT("/Game/Blueprints/Character/Hainuo/AS10_")))
		return false;
	const FName Track(TEXT("outer_ring_base"));
	const auto* Model = Original->GetDataModel();
	if (!Model || !Model->IsValidBoneTrackName(Track) || !Copy->GetDataModel() ||
	    Model->GetNumberOfKeys() != Copy->GetDataModel()->GetNumberOfKeys())
		return false;
	TArray<FTransform> Keys;
	Model->GetBoneTrackTransforms(Track, Keys);
	TArray<FVector> Positions, Scales;
	TArray<FQuat> Rotations;
	for (const auto& Key : Keys)
	{
		// Keep the opening motion, compress only the oversized extension and scale of the accessory.
		Positions.Add(Key.GetTranslation().GetClampedToMaxSize(118.));
		Rotations.Add(Key.GetRotation());
		const FVector Scale = Key.GetScale3D();
		const double Peak = Scale.GetAbsMax();
		Scales.Add(Peak > 1. ? Scale * ((1. + (Peak - 1.) * .2) / Peak) : Scale);
	}
	if (Keys.IsEmpty())
		return false;
	UE_LOG(LogTemp, Display, TEXT("Domain ring %s keys=%d pos=%s -> %s scale=%s -> %s"), *Copy->GetName(),
	       Keys.Num(), *Keys.Last().GetTranslation().ToString(), *Positions.Last().ToString(),
	       *Keys.Last().GetScale3D().ToString(), *Scales.Last().ToString());
	Copy->Modify();
	return Copy->GetController().SetBoneTrackKeys(Track, Positions, Rotations, Scales, false);
}

bool UMobaAnimTools::SequenceMontage(UAnimMontage* Montage, const TArray<UAnimSequence*>& Clips,
                                     const TArray<float>& Times, bool Loop)
{
	if (!Montage || Montage->SlotAnimTracks.IsEmpty() || Clips.IsEmpty() || Clips.Num() != Times.Num())
		return false;
	Montage->Modify();
	auto& Track = Montage->SlotAnimTracks[0].AnimTrack;
	Track.AnimSegments.Reset();
	Montage->CompositeSections.Reset();
	Montage->RateScale = 1;
	float At = 0, Last = 0;
	for (int32 i = 0; i < Clips.Num(); ++i)
	{
		auto* Clip = Clips[i];
		if (!Clip || Clip->GetSkeleton() != Montage->GetSkeleton() || Times[i] <= 0)
			return false;
		auto& Seg = Track.AnimSegments.AddDefaulted_GetRef();
		Seg.SetAnimReference(Clip, true);
		Seg.StartPos = At;
		Seg.AnimPlayRate = Clip->GetPlayLength() / Times[i];
		Last = At;
		At += Times[i];
	}
	Montage->SetCompositeLength(At);
	Montage->BlendIn.SetBlendTime(.045f);
	Montage->BlendOut.SetBlendTime(.065f);
	Montage->AddAnimCompositeSection("Start", 0);
	if (Loop)
	{
		if (Last > 0)
			Montage->AddAnimCompositeSection("Loop", Last);
		Montage->CompositeSections[0].NextSectionName = Last > 0 ? "Loop" : "Start";
		if (Last > 0)
			Montage->CompositeSections.Last().NextSectionName = "Loop";
	}
	Montage->PostEditChange();
	return FMath::IsNearlyEqual(Montage->GetPlayLength(), At, .01f);
}
