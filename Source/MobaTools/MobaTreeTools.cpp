#include "MobaTreeTools.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/ProgressBar.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Float.h"
#include "AI/MobaNeutralNodes.h"
#include "AI/MobaLaneNodes.h"
#include "AI/MobaHeroBotNodes.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTreeGraph.h"
#include "BehaviorTreeGraphNode_Root.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"

namespace
{
struct FBranch
{
	UClass* Task;
	TArray<FName> Conditions;
	bool bGoal = false;
};

bool AssembleTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild,
                  const TMap<FName, UClass*>& Keys, UClass* Service, const TArray<FBranch>& Branches)
{
	if (!Tree || !Board)
		return false;
	if (bBuild)
	{
		Board->Modify();
		Board->Keys.Reset();
		for (const auto& Key : Keys)
		{
			auto& Entry = Board->Keys.AddDefaulted_GetRef();
			Entry.EntryName = Key.Key;
			Entry.KeyType = NewObject<UBlackboardKeyType>(Board, Key.Value, NAME_None, RF_Transactional);
			if (auto* Object = Cast<UBlackboardKeyType_Object>(Entry.KeyType))
				Object->BaseClass = AActor::StaticClass();
		}
		Board->PostEditChange();
		Tree->Modify();
		Tree->BlackboardAsset = Board;
		auto* Selector = NewObject<UBTComposite_Selector>(Tree);
		Tree->RootNode = Selector;
		Selector->Services.Add(NewObject<UBTService>(Tree, Service));
		for (const auto& Branch : Branches)
		{
			auto& Child = Selector->Children.AddDefaulted_GetRef();
			Child.ChildTask = NewObject<UBTTaskNode>(Tree, Branch.Task);
			for (FName Name : Branch.Conditions)
			{
				auto* Test = NewObject<UMobaBTD_BlackboardBool>(Tree);
				Test->Observe(Name);
				Child.Decorators.Add(Test);
			}
			if (Branch.bGoal)
				Child.Decorators.Add(NewObject<UMobaBTD_HasGoal>(Tree));
		}
		// Let the same graph builder used on first editor open create pins,
		// subnodes and connections from the runtime tree.
		const auto GraphType = UBehaviorTreeGraph::StaticClass();
		auto* Graph = CastChecked<UBehaviorTreeGraph>(FBlueprintEditorUtils::CreateNewGraph(
		    Tree, NAME_None, GraphType, GetDefault<UBehaviorTreeGraph>()->Schema));
		Tree->BTGraph = Graph;
		Graph->LockUpdates();
		Graph->GetSchema()->CreateDefaultNodesForGraph(*Graph);
		// UE picks the first loaded blackboard in PostPlacedNewNode. Bind the intended
		// board before the editor resolves the service and decorator selectors.
		for (UEdGraphNode* Node : Graph->Nodes)
			if (auto* GraphRoot = Cast<UBehaviorTreeGraphNode_Root>(Node))
			{
				GraphRoot->BlackboardAsset = Board;
				GraphRoot->UpdateBlackboard();
			}
		Graph->OnCreated();
		Graph->Initialize();
		Graph->UnlockUpdates();
		Graph->UpdateAsset();
	}
	const auto* Root = Tree->RootNode.Get();
	if (Tree->BlackboardAsset != Board || !Root || !Root->IsA<UBTComposite_Selector>() ||
	    !Tree->BTGraph || Tree->BTGraph->Nodes.Num() != Branches.Num()+2 ||
	    Root->Services.Num() != 1 || !Root->Services[0] || !Root->Services[0]->IsA(Service) ||
	    Root->Children.Num() != Branches.Num())
		return false;
	for (const UEdGraphNode* Node : Tree->BTGraph->Nodes)
		if (const auto* GraphRoot = Cast<UBehaviorTreeGraphNode_Root>(Node); GraphRoot && GraphRoot->BlackboardAsset != Board)
			return false;
	for (const auto& Key : Keys)
	{
		const auto* Entry = Board->GetKey(Board->GetKeyID(Key.Key));
		if (!Entry || !Entry->KeyType || !Entry->KeyType->IsA(Key.Value))
			return false;
		if (const auto* Object = Cast<UBlackboardKeyType_Object>(Entry->KeyType))
			if (Object->BaseClass != AActor::StaticClass())
				return false;
	}
	for (int32 I = 0; I < Branches.Num(); ++I)
	{
		const auto& Spec = Branches[I];
		const auto& Branch = Root->Children[I];
		if (!Branch.ChildTask || !Branch.ChildTask->IsA(Spec.Task) ||
		    Branch.Decorators.Num() != Spec.Conditions.Num() + int32(Spec.bGoal))
			return false;
		for (int32 J = 0; J < Spec.Conditions.Num(); ++J)
		{
			const auto* Test = Cast<UMobaBTD_BlackboardBool>(Branch.Decorators[J]);
			if (!Test || Test->GetSelectedBlackboardKey() != Spec.Conditions[J] || Test->GetFlowAbortMode() != EBTFlowAbortMode::Both)
				return false;
		}
		if (Spec.bGoal && !Cast<UMobaBTD_HasGoal>(Branch.Decorators.Last()))
			return false;
	}
	return true;
}
}

bool UMobaTreeTools::LaneTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild)
{
	using namespace MobaBB;
	return AssembleTree(Tree, Board, bBuild,
	        {{Target, UBlackboardKeyType_Object::StaticClass()}, {Goal, UBlackboardKeyType_Object::StaticClass()},
	         {Destination, UBlackboardKeyType_Vector::StaticClass()}, {Blocked, UBlackboardKeyType_Bool::StaticClass()},
	         {InRange, UBlackboardKeyType_Bool::StaticClass()}}, UMobaBTS_MinionEvaluate::StaticClass(),
	        {{UMobaBTT_Blocked::StaticClass(), {Blocked}}, {UMobaBTT_MinionAttack::StaticClass(), {Target, InRange}},
	         {UMobaBTT_MinionAdvance::StaticClass(), {}, true}});
}

bool UMobaTreeTools::NeutralTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild)
{
	using namespace MobaBB;
	return AssembleTree(Tree, Board, bBuild,
	        {{Target, UBlackboardKeyType_Object::StaticClass()}, {Home, UBlackboardKeyType_Vector::StaticClass()},
	         {Patrol, UBlackboardKeyType_Vector::StaticClass()}, {Returning, UBlackboardKeyType_Bool::StaticClass()},
	         {InRange, UBlackboardKeyType_Bool::StaticClass()}, {Blocked, UBlackboardKeyType_Bool::StaticClass()},
	         {Patience, UBlackboardKeyType_Float::StaticClass()}}, UMobaBTS_NeutralEvaluate::StaticClass(),
	        {{UMobaBTT_NeutralReturnHome::StaticClass(), {Returning}}, {UMobaBTT_Blocked::StaticClass(), {Blocked}},
	         {UMobaBTT_NeutralAttack::StaticClass(), {Target, InRange}}, {UMobaBTT_ChaseTarget::StaticClass(), {Target}},
	         {UMobaBTT_PatrolOrIdle::StaticClass(), {}}});
}

bool UMobaTreeTools::HeroTree(UBehaviorTree* Tree, UBlackboardData* Board, bool bBuild)
{
	using namespace MobaBB;
	const auto Bool = UBlackboardKeyType_Bool::StaticClass();
	return AssembleTree(Tree, Board, bBuild,
	    {{Target, UBlackboardKeyType_Object::StaticClass()}, {Destination, UBlackboardKeyType_Vector::StaticClass()},
	     {Pack, UBlackboardKeyType_Object::StaticClass()}, {Mode, UBlackboardKeyType_Int::StaticClass()},
	     {Blocked, Bool}, {Recovery, Bool}, {Recall, Bool}, {Health, UBlackboardKeyType_Float::StaticClass()},
	     {Emergency, Bool}, {Sustain, Bool}}, UMobaBTS_HeroBotEvaluate::StaticClass(),
	    {{UMobaBTT_Blocked::StaticClass(), {Blocked}}, {UMobaBTT_HeroBotRetreat::StaticClass(), {Emergency}},
	     {UMobaBTT_HeroBotSustain::StaticClass(), {Sustain}}, {UMobaBTT_HeroBotCombat::StaticClass(), {}}});
}

bool UMobaTreeTools::PatienceStyle(UProgressBar* Bar, bool bBuild)
{
	if (!Bar)
		return false;
	if (bBuild)
	{
		Bar->Modify();
		FProgressBarStyle Style;
		Style.SetBackgroundImage(FSlateColorBrush(FLinearColor(.034f,.018f,.011f,1.f)));
		Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
		Bar->SetWidgetStyle(Style);
		Bar->SetBorderPadding(FVector2D::ZeroVector);
		Bar->SetFillColorAndOpacity(FLinearColor::FromSRGBColor(FColor(245,176,39)));
		Bar->SetVisibility(ESlateVisibility::Collapsed);
		Bar->SetPercent(1.f);
	}
	return Bar->GetVisibility() == ESlateVisibility::Collapsed &&
	       Bar->GetFillColorAndOpacity().Equals(FLinearColor::FromSRGBColor(FColor(245,176,39)));
}
