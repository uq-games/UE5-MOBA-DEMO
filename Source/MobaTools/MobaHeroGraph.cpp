#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimGraphNode_Inertialization.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_LocalToComponentSpace.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_StateMachine.h"
#include "AnimGraphNode_TransitionResult.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "AnimStateEntryNode.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotify_SendGameplayEvent.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimationStateMachineGraph.h"
#include "AnimationTransitionGraph.h"
#include "Hero/MobaHeroAnimInstance.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MobaAnimTools.h"

namespace MobaGraph {
template <class T, class F>
T *Place(UEdGraph *Graph, int X, int Y, F Configure) {
  FGraphNodeCreator<T> Builder(*Graph);
  T *Node = Builder.CreateNode(false);
  Node->NodePosX = X;
  Node->NodePosY = Y;
  Configure(Node);
  Builder.Finalize();
  return Node;
}

template <class T> T *Place(UEdGraph *Graph, int X, int Y) {
  return Place<T>(Graph, X, Y, [](T *) {});
}

UEdGraphPin *Output(UEdGraphNode *Node) {
  for (auto *Pin : Node->Pins)
    if (Pin->Direction == EGPD_Output)
      return Pin;
  return nullptr;
}

bool Wire(UEdGraphNode *A, UEdGraphNode *B, FName Input) {
  auto *Out = Output(A);
  auto *In = B->FindPin(Input, EGPD_Input);
  if (Out && In && B->GetGraph()->GetSchema()->TryCreateConnection(Out, In))
    return true;
  UE_LOG(LogTemp, Error, TEXT("Hero graph cannot connect %s to %s.%s"),
         *A->GetName(), *B->GetName(), *Input.ToString());
  for (auto *Pin : B->Pins)
    UE_LOG(LogTemp, Display, TEXT("Available %s"), *Pin->PinName.ToString());
  return false;
}

bool Bind(UEdGraphNode *Node, FName Pin, FName Member) {
  auto *Get = Place<UK2Node_VariableGet>(
      Node->GetGraph(), Node->NodePosX - 240, Node->NodePosY + 135,
      [Member](auto *N) { N->VariableReference.SetSelfMember(Member); });
  return Wire(Get, Node, Pin);
}

struct FPose {
  FName Name;
  FName Predicate;
  bool bLoop;
  float Blend;
};

constexpr int Count = 8;
const FPose States[Count] = {{"Idle", "bIdlePose", true, .16f},
                             {"JogStart", "bStarting", false, .09f},
                             {"Run", "bRunPose", true, .14f},
                             {"JogStop", "bStopping", false, .12f},
                             {"StunStart", "bStunEntry", false, .07f},
                             {"StunLoop", "bStunLoop", true, .13f},
                             {"Airborne", "bAirborne", true, .08f},
                             {"Death", "bDead", false, .14f}};

bool Populate(UAnimationStateMachineGraph *Graph,
              const TArray<UAnimSequence *> &Clips) {
  if (!Graph || !Graph->EntryNode)
    return false;
  TArray<UAnimStateNode *> Nodes;
  for (int I = 0; I < Count; ++I) {
    auto *State = Place<UAnimStateNode>(Graph, 300 + I % 4 * 320, I / 4 * 440);
    static_cast<UEdGraphNode *>(State)->OnRenameNode(States[I].Name.ToString());
    State->bAlwaysResetOnEntry = !States[I].bLoop;
    Nodes.Add(State);
    auto *Inner = State->BoundGraph.Get();
    auto Sequence = [Inner](UAnimSequence *Clip, bool Loop, int Y) {
      return Place<UAnimGraphNode_SequencePlayer>(
          Inner, -770, Y, [Clip, Loop](auto *N) {
            N->Node.SetSequence(Clip);
            N->Node.SetLoopAnimation(Loop);
          });
    };
    UEdGraphNode *Pose = Sequence(Clips[I], States[I].bLoop, 0);
    if (I < 4 && Clips.Num() == Count + 2) {
      auto *Hover = Sequence(Clips[Count + (I == 1 || I == 2)], true, -210);
      auto *Forms = Place<UAnimGraphNode_BlendListByBool>(Inner, -375, -75);
      if (!Wire(Hover, Forms, "BlendPose_0") ||
          !Wire(Pose, Forms, "BlendPose_1") ||
          !Bind(Forms, "bActiveValue", "bRangedForm"))
        return false;
      Pose = Forms;
    }
    auto *Sink = State->GetPoseSinkPinInsideState();
    if (!Sink || !Inner->GetSchema()->TryCreateConnection(Output(Pose), Sink))
      return false;
  }
  auto *First = static_cast<UAnimStateNodeBase *>(Nodes[0]);
  if (!Graph->GetSchema()->TryCreateConnection(Output(Graph->EntryNode),
                                               First->GetInputPin()))
    return false;
  // Predicates are mutually exclusive. Include direct interrupts even during a
  // start or stop.
  for (int I = 0; I < Count; ++I)
    for (int J = 0; J < Count; ++J) {
      if (I == J || (I < 4 && J == 5) || (I >= 4 && J == 3) ||
          (I == 0 && J == 3))
        continue;
      auto *Edge = Place<UAnimStateTransitionNode>(
          Graph, Nodes[I]->NodePosX + 160, Nodes[I]->NodePosY + 20 * J);
      Edge->CreateConnections(Nodes[I], Nodes[J]);
      Edge->CrossfadeDuration = States[J].Blend;
      Edge->LogicType = ETransitionLogicType::TLT_Inertialization;
      auto *Result = CastChecked<UAnimationTransitionGraph>(Edge->BoundGraph)
                         ->GetResultNode();
      if (!Bind(Result, "bCanEnterTransition", States[J].Predicate))
        return false;
    }
  return true;
}
} // namespace MobaGraph

bool UMobaAnimTools::BuildHeroGraph(UAnimBlueprint *Blueprint,
                                    const TArray<UAnimSequence *> &Poses,
                                    FName Rig) {
  using namespace MobaGraph;
  if (!Blueprint ||
      !Blueprint->ParentClass->IsChildOf(
          UMobaHeroAnimInstance::StaticClass()) ||
      (Poses.Num() != Count && Poses.Num() != Count + 2))
    return false;
  for (auto *Clip : Poses)
    if (!Clip || Clip->GetSkeleton() != Blueprint->TargetSkeleton ||
        Clip->IsValidAdditive())
      return false;
  TArray<UEdGraph *> Graphs;
  Blueprint->GetAllGraphs(Graphs);
  for (UEdGraph *Graph : Graphs) {
    if (Graph->GetFName() != "AnimGraph")
      continue;
    auto Previous = Graph->Nodes;
    UAnimGraphNode_Root *Root = nullptr;
    for (UEdGraphNode *Node : Previous)
      if (auto *Result = Cast<UAnimGraphNode_Root>(Node))
        Root = Result;
    if (!Root)
      return false;
    Blueprint->Modify();
    Graph->Modify();
    for (UEdGraphNode *Node : Previous)
      if (Node != Root)
        Node->DestroyNode();
    auto *Machine = Place<UAnimGraphNode_StateMachine>(Graph, -2750, 0);
    static_cast<UEdGraphNode *>(Machine)->OnRenameNode(TEXT("Locomotion"));
    if (!Populate(Machine->EditorStateMachineGraph, Poses))
      return false;
    auto *Cache = Place<UAnimGraphNode_SaveCachedPose>(
        Graph, -2450, 0, [](auto *N) { N->CacheName = TEXT("Movement"); });
    auto Use = [&](int Y) {
      return Place<UAnimGraphNode_UseCachedPose>(
          Graph, -2180, Y, [Cache](auto *N) { N->SaveCachedPoseNode = Cache; });
    };
    auto *Upper = Place<UAnimGraphNode_Slot>(
        Graph, -1900, 190, [](auto *N) { N->Node.SlotName = "UpperBody"; });
    auto *Layers =
        Place<UAnimGraphNode_LayeredBoneBlend>(Graph, -1630, 0, [](auto *N) {
          auto &Branch =
              N->Node.LayerSetup[0].BranchFilters.AddDefaulted_GetRef();
          Branch.BoneName = "spine_01";
          Branch.BlendDepth = 2;
          N->Node.bMeshSpaceRotationBlend = true;
        });
    auto *Body = Place<UAnimGraphNode_Slot>(Graph, -1300, 0, [](auto *N) {
      N->Node.SlotName = "DefaultSlot";
      N->Node.bAlwaysUpdateSourcePose = true;
    });
    if (!Wire(Machine, Cache, "Pose") || !Wire(Use(190), Upper, "Source") ||
        !Wire(Use(0), Layers, "BasePose") ||
        !Wire(Upper, Layers, "BlendPoses_0") || !Wire(Layers, Body, "Source"))
      return false;
    UEdGraphNode *Final = Body;
    if (Rig == "Milady" || Rig == "LiuEr") {
      auto *Component =
          Place<UAnimGraphNode_LocalToComponentSpace>(Graph, -990, 0);
      if (!Wire(Final, Component, "LocalPose"))
        return false;
      Final = Component;
      auto Modify = [&](FName Bone, FName Property, int X) {
        auto *M =
            Place<UAnimGraphNode_ModifyBone>(Graph, X, 0, [Bone](auto *N) {
              N->Node.BoneToModify.BoneName = Bone;
              N->Node.RotationMode = BMM_Additive;
              N->Node.RotationSpace = BCS_BoneSpace;
            });
        if (!Wire(Final, M, "ComponentPose") || !Bind(M, "Rotation", Property))
          return false;
        Final = M;
        return true;
      };
      if (Rig == "Milady" ? !Modify("robo_arm_02", "ArmMotion", -740)
                          : (!Modify("tail_03", "TailMotion", -740) ||
                             !Modify("shoulder_pad_l", "ShoulderMotion", -390)))
        return false;
      auto *Local = Place<UAnimGraphNode_ComponentToLocalSpace>(Graph, 0, 0);
      if (!Wire(Final, Local, "ComponentPose"))
        return false;
      Final = Local;
    }
    auto *Smooth = Place<UAnimGraphNode_Inertialization>(Graph, 250, 0);
    Root->NodePosX = 550;
    if (!Wire(Final, Smooth, "Source") || !Wire(Smooth, Root, "Result"))
      return false;
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    return Blueprint->Status != BS_Error;
  }
  return false;
}

FString UMobaAnimTools::DescribeHeroGraph(UAnimBlueprint *Blueprint) {
  TArray<UEdGraph *> Graphs;
  Blueprint->GetAllGraphs(Graphs);
  FString Summary;
  for (UEdGraph *Graph : Graphs)
    for (UEdGraphNode *Node : Graph->Nodes) {
      if (auto *State = Cast<UAnimStateNode>(Node))
        Summary += State->BoundGraph->GetName() + TEXT(" ");
      if (auto *Slot = Cast<UAnimGraphNode_Slot>(Node))
        Summary += Slot->Node.SlotName.ToString() + TEXT(" ");
      if (Node->IsA<UAnimGraphNode_LayeredBoneBlend>() ||
          Node->IsA<UAnimGraphNode_Inertialization>())
        Summary += Node->GetClass()->GetName() + TEXT(" ");
    }
  return Summary;
}

bool UMobaAnimTools::FitAction(UAnimMontage *Montage,
                               const TArray<UAnimSequence *> &Clips,
                               const TArray<float> &Windows, bool Loop,
                               bool Upper, FName Event, float Contact,
                               float BlendInSeconds, float BlendOutSeconds) {
  if (!Montage || Clips.IsEmpty() || Windows.Num() != Clips.Num() * 3 ||
      Montage->SlotAnimTracks.IsEmpty())
    return false;
  Montage->Modify();
  Montage->CompositeSections.Reset();
  Montage->Notifies.Reset();
  Montage->RateScale = 1;
  auto &Slot = Montage->SlotAnimTracks[0];
  Slot.SlotName = Upper ? "UpperBody" : "DefaultSlot";
  auto *Skeleton = Montage->GetSkeleton();
  if (Upper && !Skeleton->ContainsSlotName(Slot.SlotName)) {
    Skeleton->Modify();
    Skeleton->RegisterSlotNode(Slot.SlotName);
    Skeleton->MarkPackageDirty();
  }
  auto &Segments = Slot.AnimTrack.AnimSegments;
  Segments.Reset();
  float Cursor = 0, Last = 0;
  for (int32 I = 0; I < Clips.Num(); ++I) {
    auto *Clip = Clips[I];
    const float Start = Windows[3 * I], End = Windows[3 * I + 1],
                Time = Windows[3 * I + 2];
    if (!Clip || Clip->GetSkeleton() != Skeleton || Start < 0 || End <= Start ||
        End > Clip->GetPlayLength() + .001f || Time <= 0)
      return false;
    auto &Segment = Segments.AddDefaulted_GetRef();
    Segment.SetAnimReference(Clip, true);
    Segment.StartPos = Last = Cursor;
    Segment.AnimStartTime = Start;
    Segment.AnimEndTime = FMath::Min(End, Clip->GetPlayLength());
    Segment.AnimPlayRate =
        (Segment.AnimEndTime - Start) / (Time * Clip->RateScale);
    Cursor += Time;
  }
  Montage->SetCompositeLength(Cursor);
  Montage->BlendIn.SetBlendTime(BlendInSeconds);
  Montage->BlendOut.SetBlendTime(BlendOutSeconds);
  Montage->BlendModeOut = EMontageBlendMode::Inertialization;
  Montage->AddAnimCompositeSection("Start", 0);
  if (Loop) {
    if (Last > 0)
      Montage->AddAnimCompositeSection("Loop", Last);
    Montage->CompositeSections[0].NextSectionName = Last > 0 ? "Loop" : "Start";
    Montage->CompositeSections.Last().NextSectionName =
        Montage->CompositeSections[0].NextSectionName;
  }
  if (!Event.IsNone()) {
    if (Contact <= 0 || Contact >= Cursor)
      return false;
    auto *Notify = NewObject<UAnimNotify_SendGameplayEvent>(Montage, NAME_None,
                                                            RF_Transactional);
    Notify->SetEventTag(FGameplayTag::RequestGameplayTag(Event));
    auto &Mark = Montage->Notifies.AddDefaulted_GetRef();
    Mark.Notify = Notify;
    Mark.NotifyName = Event;
    Mark.Guid = FGuid::NewGuid();
    Mark.bTriggerOnDedicatedServer = true;
    Mark.Link(Montage, Contact);
  }
  Montage->PostEditChange();
  return FMath::IsNearlyEqual(Montage->GetPlayLength(), Cursor, .01f);
}

// Only write local sequence copies. Keep all tracks on the same time curve.
bool UMobaAnimTools::ShapePose(UAnimSequence* Source, UAnimSequence* Copy, bool bPole)
{
	if (!Source || !Copy || Source == Copy || Source->GetSkeleton() != Copy->GetSkeleton() ||
	    !Copy->GetName().StartsWith("AS13_"))
		return false;
	const auto* Model = Source->GetDataModel();
	if (!Model || Model->GetNumberOfKeys() < 2)
		return false;
	TArray<FName> Names;
	Model->GetBoneTrackNames(Names);
	auto& Controller = Copy->GetController();
	Controller.OpenBracket(FText::FromString("Fit single action"), false);
	bool bOK = true;
	const int32 Frames = bPole ? Model->GetNumberOfKeys()-1 : 54;
	Controller.SetNumberOfFrames(FFrameNumber(Frames), false);
	for (FName Name : Names)
	{
		const bool bShaft = Name == "weapon_B_r" || Name == "weapon_C_r" || Name == "weapon_D_r";
		if (bPole && !bShaft)
			continue;
		TArray<FTransform> Keys;
		Model->GetBoneTrackTransforms(Name, Keys);
		if (Keys.IsEmpty())
			continue;
		TArray<FVector3f> Pos, Scale;
		TArray<FQuat4f> Rot;
		for (int32 I = 0; I <= Frames; ++I)
		{
			// The cue supplies the shaft. Keep the mesh's telescoping extension retracted.
			// The cast reaches 90% in the first quarter and eases through the last 10%.
			const float Time = bPole ? 0.f : 1.f - FMath::Pow(1.f - float(I)/Frames, 8.f);
			const float Index = Time * (Keys.Num()-1);
			const int32 K = FMath::FloorToInt(Index);
			FTransform T;
			T.Blend(Keys[K], Keys[FMath::Min(K+1, Keys.Num()-1)], Index-K);
			Pos.Add(FVector3f(T.GetTranslation()));
			Scale.Add(FVector3f(T.GetScale3D()));
			Rot.Add(FQuat4f(T.GetRotation()));
		}
		bOK &= Controller.SetBoneTrackKeys(Name, Pos, Rot, Scale, false);
	}
	Controller.CloseBracket(false);
	Copy->MarkPackageDirty();
	return bOK;
}

bool UMobaAnimTools::CheckStrike(UAnimMontage* Montage, UAnimSequence* Clip, FName Event, float Strike,
                                 float Duration, float InTime, float OutTime)
{
	if (!Montage || !Clip || Montage->SlotAnimTracks.Num() != 1 || Montage->Notifies.Num() != 1 ||
	    !FMath::IsNearlyEqual(Montage->BlendIn.GetBlendTime(), InTime) ||
	    !FMath::IsNearlyEqual(Montage->BlendOut.GetBlendTime(), OutTime) ||
	    !FMath::IsNearlyEqual(Montage->GetPlayLength(), Duration, .001f))
		return false;
	const auto& Track = Montage->SlotAnimTracks[0];
	const auto& Mark = Montage->Notifies[0];
	return Track.SlotName == "DefaultSlot" && Track.AnimTrack.AnimSegments.Num() == 1 &&
	       Track.AnimTrack.AnimSegments[0].GetAnimReference() == Clip &&
	       FMath::IsNearlyEqual(Track.AnimTrack.AnimSegments[0].AnimPlayRate, 1.f, .001f) &&
	       Mark.Notify && Mark.Notify->IsA<UAnimNotify_SendGameplayEvent>() && Mark.NotifyName == Event &&
	       Mark.bTriggerOnDedicatedServer && FMath::IsNearlyEqual(Mark.GetTime(), Strike, .0001f);
}
