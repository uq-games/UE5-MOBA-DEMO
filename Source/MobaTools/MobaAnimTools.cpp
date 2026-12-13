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

IMPLEMENT_MODULE(FDefaultModuleImpl, MobaTools)

void UMobaAnimTools::ClickWidget(UButton* Button)
{
	if (IsValid(Button) && Button->GetIsEnabled())
		Button->OnClicked.Broadcast();
}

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

bool UMobaAnimTools::ClickMap(UUserWidget* MapWidget, FVector2D UV)
{
	if (!IsValid(MapWidget) || !MapWidget->IsVisible())
		return false;
	const auto Widget = MapWidget->GetCachedWidget();
	if (!Widget.IsValid())
		return false;
	const FGeometry Geo = MapWidget->GetCachedGeometry();
	const FVector2D Screen = Geo.LocalToAbsolute(UV * FVector2D(Geo.GetLocalSize()));
	TSet<FKey> Held{EKeys::LeftMouseButton};
	const FPointerEvent Down(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	const bool bHandled = Widget->OnMouseButtonDown(Geo, Down).IsEventHandled();
	Held.Reset();
	const FPointerEvent Up(0, Screen, Screen, Held, EKeys::LeftMouseButton, 0, FModifierKeysState());
	return Widget->OnMouseButtonUp(Geo, Up).IsEventHandled() && bHandled;
}
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Framework/MobaGameMode.h"
#include "Engine/World.h"

void UMobaAnimTools::ConfigureProbe(AActor* Unit, FName Field, float Value)
{
	if (!IsValid(Unit) || !Unit->HasAuthority() || Unit->GetWorld()->WorldType != EWorldType::PIE)
		return;
	auto* ASC = Cast<UMobaAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Unit));
	if (!ASC)
		return;
#if !UE_BUILD_SHIPPING
	if (Field == "Crit")
	{
		using Mode = UMobaAbilitySystemComponent::ECritOverride;
		ASC->CritOverride = Value > 0 ? Mode::ForceCrit : (Value < 0 ? Mode::ForceNoCrit : Mode::None);
	}
	if (Field == "ChargeScale")
		if (auto* Stock = Unit->FindComponentByClass<UMobaAbilityCharges>())
			Stock->TestTimeScale = Value;
#endif
	if (Field == "Energy")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetEnergyAttribute(), Value);
	if (Field == "LifeSteal")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetLifeStealAttribute(), Value);
	if (Field == "MaxHealth")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetMaxHealthAttribute(), Value);
	if (Field == "Health")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetHealthAttribute(), Value);
	if (Field == "Mana")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetManaAttribute(), Value);
	if (Field == "Armor")
		ASC->SetNumericAttributeBase(UMobaAttributeSet::GetArmorAttribute(), Value);
	ASC->ForceReplication();
}
FVector UMobaAnimTools::SkillProbe(AActor* Unit, FName Input)
{
	auto* ASC = Cast<UMobaAbilitySystemComponent>(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Unit));
	FGameplayTag Key = FGameplayTag::RequestGameplayTag(Input, false);
	auto* Skill = ASC ? ASC->GetAbilityByInputTag(Key) : nullptr;
	if (!Skill)
		return FVector::ZeroVector;
	float Left, Duration;
	ASC->GetAbilityCooldown(Key, Left, Duration);
	return FVector(Skill->GetCastRangeFor(*ASC), Left, Duration);
}
TArray<float> UMobaAnimTools::DamageProbe(AActor* Unit, bool Reset)
{
	static TWeakObjectPtr<AMobaGameMode> Listening;
	static TMap<TWeakObjectPtr<AActor>, TArray<float>> Samples;
	if (!IsValid(Unit) || Unit->GetWorld()->WorldType != EWorldType::PIE || !Unit->HasAuthority())
		return {};
	auto* GM = Unit->GetWorld()->GetAuthGameMode<AMobaGameMode>();
	if (!GM)
		return {};
	if (Listening.Get() != GM)
	{
		Samples.Reset();
		Listening = GM;
		GM->OnUnitDamaged.AddLambda([](AActor& Victim, AActor*, float Loss) {
			if (auto* Events = Samples.Find(&Victim); Events && Events->Num() < 256)
				Events->Add(Loss);
		});
	}
	auto& Values = Samples.FindOrAdd(Unit);
	if (Reset)
		Values.Reset();
	return Values;
}

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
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

#include "Editor.h"
#include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"
#include "Settings/LevelEditorPlaySettings.h"
void UMobaAnimTools::PlayShowcase(ULevelEditorPlaySettings* Settings)
{
	if (!Settings || !GUnrealEd)
		return;
	Settings->NewWindowWidth = 1920;
	Settings->NewWindowHeight = 1080;
	Settings->SetClientWindowSize(FIntPoint(1920, 1080));
	FRequestPlaySessionParams Params;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.EditorPlaySettings = Settings;
	GUnrealEd->RequestPlaySession(Params);
}
