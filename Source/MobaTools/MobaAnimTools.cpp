#include "MobaAnimTools.h"
#include "Hero/MobaHeroDefinition.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_BlendListByBool.h"
#include "AnimGraphNode_Slot.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Components/Button.h"
#include "Components/Widget.h"
#include "Blueprint/UserWidget.h"
#include "Widgets/SWidget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphSchema.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"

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

bool UMobaAnimTools::MapPointer(UUserWidget* MapWidget, FVector2D UV, FName Action)
{
	if (!IsValid(MapWidget) || !MapWidget->IsVisible() || MapWidget->GetWorld()->WorldType != EWorldType::PIE)
		return false;
	const auto Widget = MapWidget->GetCachedWidget();
	if (!Widget.IsValid())
		return false;
	const FGeometry Geo = MapWidget->GetCachedGeometry();
	const FVector2D Screen = Geo.LocalToAbsolute(UV * FVector2D(Geo.GetLocalSize()));
	TSet<FKey> Held;
	if (Action != "Release")
		Held.Add(EKeys::LeftMouseButton);
	if (Action == "Move")
		Held.Add(EKeys::RightMouseButton);
	const FPointerEvent Pointer(0, Screen, Screen, Held,
	                            Action == "Move" ? EKeys::RightMouseButton : EKeys::LeftMouseButton, 0, FModifierKeysState());
	if (Action == "Drag")
		return Widget->OnMouseMove(Geo,Pointer).IsEventHandled();
	if (Action == "Release")
		return Widget->OnMouseButtonUp(Geo,Pointer).IsEventHandled();
	return Widget->OnMouseButtonDown(Geo,Pointer).IsEventHandled();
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
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"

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

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
// Account for the PIE window chrome without cropping or resampling game pixels.
void UMobaAnimTools::SizeShowcase(APlayerController* Player)
{
	auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
	if (!Local || !Local->ViewportClient || Player->GetWorld()->WorldType != EWorldType::PIE)
		return;
	auto Window = Local->ViewportClient->GetWindow();
	auto Viewport = Local->ViewportClient->GetGameViewportWidget();
	if (Window && Viewport)
	{
		const FVector2D Current(Viewport->GetCachedGeometry().GetDrawSize());
		const FVector2D Target(1920, 1080);
		if (Current.X > 0 && Current.Y > 0 && !Current.Equals(Target, .01))
		{
			// Resize() would add the title and border a second time.
			const FVector2D Outer(Window->GetSizeInScreen());
			Window->ReshapeWindow(Window->GetPositionInScreen(), Outer + Target - Current);
		}
	}
}

FVector4 UMobaAnimTools::MeasureWidget(UWidget* Widget)
{
	if (!IsValid(Widget))
		return FVector4(0, 0, 0, 0);

	const FGeometry& Geometry = Widget->GetPaintSpaceGeometry();
	const FVector2D Size(Geometry.GetLocalSize());
	const FVector2D Center(Geometry.LocalToAbsolute(Size * .5));
	const FVector2D Extent(Geometry.GetAbsoluteSize());
	return FVector4(Center.X, Center.Y, Extent.X, Extent.Y);
}

bool UMobaAnimTools::CaptureGame(APlayerController* Player, const FString& Name)
{
	auto* Local = Player ? Player->GetLocalPlayer() : nullptr;
	if (!Local || !Local->ViewportClient || FPaths::GetCleanFilename(Name) != Name)
		return false;
	auto Viewport = Local->ViewportClient->GetGameViewportWidget();
	TArray<FColor> Pixels;
	FIntVector Size;
	if (!Viewport || !FSlateApplication::Get().TakeScreenshot(Viewport.ToSharedRef(), Pixels, Size) ||
	    Pixels.Num() == 0 || Pixels.Num() != Size.X * Size.Y)
		return false;
	for (auto& Pixel : Pixels)
		Pixel.A = 255;
	const FString Path = FPaths::ProjectSavedDir() / "Screenshots/WindowsEditor" / (Name + ".png");
	// Keep PNG compression off the game thread during sub-second movement samples.
	Async(EAsyncExecution::ThreadPool, [Path, Size, Pixels = MoveTemp(Pixels)]() {
		TArray64<uint8> Bytes;
		FImageUtils::PNGCompressImageArray(Size.X, Size.Y, Pixels, Bytes);
		if (!FFileHelper::SaveArrayToFile(Bytes, *Path))
			UE_LOG(LogTemp, Error, TEXT("Cannot save %s"), *Path);
	});
	return true;
}
