#include "MobaAnimTools.h"
#include "Hero/MobaHeroDefinition.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_Slot.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Components/Button.h"
#include "Blueprint/UserWidget.h"
#include "Widgets/SWidget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl,MobaTools)

void UMobaAnimTools::ClickWidget(UButton* Button)
{
 if(IsValid(Button) && Button->GetIsEnabled()) Button->OnClicked.Broadcast();
}

bool UMobaAnimTools::ConfigureLocomotion(UAnimBlueprint* Blueprint,UAnimSequence* Idle,UAnimSequence* Jog)
{
 if(!Blueprint || !Idle || !Jog || !Blueprint->ParentClass->IsChildOf(UMobaHeroAnimInstance::StaticClass()) ||
  Blueprint->TargetSkeleton!=Idle->GetSkeleton() || Blueprint->TargetSkeleton!=Jog->GetSkeleton()) return false;
 TArray<UEdGraph*> Graphs;
 Blueprint->GetAllGraphs(Graphs);
 for(UEdGraph* Graph:Graphs)
 {
  if(Graph->GetFName()!=TEXT("AnimGraph")) continue;
  UAnimGraphNode_Root* Root=nullptr;
  for(UEdGraphNode* Node:Graph->Nodes)
   if(auto* R=Cast<UAnimGraphNode_Root>(Node)) Root=R;
  if(!Root) return false;
  auto* Result=Root->FindPin(TEXT("Result"),EGPD_Input);
  if(!Result) return false;
  if(!Result->LinkedTo.IsEmpty())
  {
   FKismetEditorUtilities::CompileBlueprint(Blueprint);
   return Blueprint->Status!=BS_Error;
  }
  Blueprint->Modify();
  Graph->Modify();
  auto Sequence=[&](UAnimSequence* Asset,int32 Y)
  {
   FGraphNodeCreator<UAnimGraphNode_SequencePlayer> Create(*Graph);
   auto* Player=Create.CreateNode();
   Player->Node.SetSequence(Asset);
   Player->Node.SetLoopAnimation(true);
   Player->NodePosX=-900;
   Player->NodePosY=Y;
   Create.Finalize();
   return Player;
  };
  auto* Still=Sequence(Idle,160);
  auto* Moving=Sequence(Jog,-110);
  FGraphNodeCreator<UAnimGraphNode_BlendListByBool> BlendCreator(*Graph);
  auto* Blend=BlendCreator.CreateNode();
  Blend->NodePosX=-530;
  BlendCreator.Finalize();
  FGraphNodeCreator<UK2Node_VariableGet> GetCreator(*Graph);
  auto* Get=GetCreator.CreateNode();
  Get->VariableReference.SetSelfMember(GET_MEMBER_NAME_CHECKED(UMobaHeroAnimInstance,bMoving));
  Get->NodePosX=-830;
  Get->NodePosY=-260;
  GetCreator.Finalize();
  FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
  auto* Slot=SlotCreator.CreateNode();
  Slot->Node.SlotName=TEXT("DefaultSlot");
  Slot->NodePosX=-235;
  SlotCreator.Finalize();
  auto Link=[Graph](UEdGraphNode* A,FName Output,UEdGraphNode* B,FName Input)
  {
   auto* From=A->FindPin(Output,EGPD_Output);
   auto* To=B->FindPin(Input,EGPD_Input);
   if(From && To && Graph->GetSchema()->TryCreateConnection(From,To)) return true;
   for(UEdGraphNode* N:{A,B}) for(auto* P:N->Pins) UE_LOG(LogTemp,Warning,TEXT("%s pin %s"),*N->GetName(),*P->PinName.ToString());
   return false;
  };
  if(!Link(Moving,TEXT("Pose"),Blend,TEXT("BlendPose_0")) ||
     !Link(Still,TEXT("Pose"),Blend,TEXT("BlendPose_1")) ||
     !Link(Get,TEXT("bMoving"),Blend,TEXT("bActiveValue")) ||
     !Link(Blend,TEXT("Pose"),Slot,TEXT("Source")) ||
     !Link(Slot,TEXT("Pose"),Root,TEXT("Result"))) return false;
  FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
  FKismetEditorUtilities::CompileBlueprint(Blueprint);
  return Blueprint->Status!=BS_Error;
 }
 return false;
}

bool UMobaAnimTools::ClickMap(UUserWidget* MapWidget, FVector2D UV)
{
	if (!IsValid(MapWidget) || !MapWidget->IsVisible()) return false;
	const auto Widget = MapWidget->GetCachedWidget();
	if (!Widget.IsValid()) return false;
	const FGeometry Geo = MapWidget->GetCachedGeometry();
	const FVector2D Screen = Geo.LocalToAbsolute(UV * FVector2D(Geo.GetLocalSize()));
	TSet<FKey> Held{EKeys::LeftMouseButton};
	const FPointerEvent Down(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	const bool bHandled = Widget->OnMouseButtonDown(Geo, Down).IsEventHandled();
	Held.Reset();
	const FPointerEvent Up(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	return Widget->OnMouseButtonUp(Geo, Up).IsEventHandled() && bHandled;
}