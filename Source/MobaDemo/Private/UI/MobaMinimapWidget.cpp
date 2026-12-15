#include "UI/MobaMinimapWidget.h"
#include "AI/MobaNeutralCamp.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/MobaCameraControlComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Rendering/DrawElements.h"
#include "Structure/MobaStructureBase.h"
#include "TimerManager.h"
#include "Vision/MobaVision.h"

void UMobaMinimapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (GetOwningPlayer() && GetOwningPlayer()->IsLocalController())
	{
		UpdateMarkers();
		GetWorld()->GetTimerManager().SetTimer(Timer, this, &UMobaMinimapWidget::UpdateMarkers, .1f, true);
	}
}
void UMobaMinimapWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
		World->GetTimerManager().ClearTimer(Timer);
	EndPeek();
	Markers.Reset();
	bHasLocalAnchor = false;
	Super::NativeDestruct();
}

// Project onto camera right and negative forward. The arena fits the square
// without stretching.
FVector2D UMobaMinimapWidget::WorldToMinimapUV(const FVector& P, FGameplayTag Team) const
{
	const FVector2D D = FVector2D(P) - (WorldMin + WorldMax) * .5;
	const double Span = FMath::Max(1., WorldMax.X - WorldMin.X + WorldMax.Y - WorldMin.Y);
	return FVector2D(.5, .5) + FVector2D(D.X + D.Y, D.Y - D.X) * ((Team == MobaTags::Team_Red ? -1. : 1.) / Span);
}
void UMobaMinimapWidget::PanCameraToMinimapUV(const FVector2D& UV)
{
	auto* PC = GetOwningPlayer();
	if (!PC || !PC->IsLocalController() || !LocalTeam.IsValid() || UV.ContainsNaN() ||
	    GetVisibility() != ESlateVisibility::Visible)
		return;
	const FVector2D D = UV - FVector2D(.5, .5);
	const double S = (WorldMax.X - WorldMin.X + WorldMax.Y - WorldMin.Y) * (LocalTeam == MobaTags::Team_Red ? -.5 : .5);
	const FVector2D Point = (WorldMax + WorldMin) * .5 + FVector2D(D.X - D.Y, D.X + D.Y) * S;
	if (auto* Camera = PC->FindComponentByClass<UMobaCameraControlComponent>())
		Camera->BeginMinimapPeek(
		    FVector(FMath::Clamp(Point.X, WorldMin.X, WorldMax.X), FMath::Clamp(Point.Y, WorldMin.Y, WorldMax.Y), 95));
}
void UMobaMinimapWidget::Pan(const FGeometry& Geo, const FPointerEvent& Event)
{
	const FVector2D Size = Geo.GetLocalSize();
	if (Size.X > 0 && Size.Y > 0)
		PanCameraToMinimapUV(Geo.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Size);
}
void UMobaMinimapWidget::EndPeek()
{
	bDragging = false;
	if (auto* PC = GetOwningPlayer())
		if (auto* Camera = PC->FindComponentByClass<UMobaCameraControlComponent>())
			Camera->EndMinimapPeek();
}
void UMobaMinimapWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	EndPeek();
	Super::NativeOnMouseCaptureLost(Event);
}
void UMobaMinimapWidget::NativeOnFocusLost(const FFocusEvent& Event)
{
	EndPeek();
	Super::NativeOnFocusLost(Event);
}
FReply UMobaMinimapWidget::NativeOnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E)
{
	if (bDragging && E.IsMouseButtonDown(EKeys::LeftMouseButton) && E.GetEffectingButton() == EKeys::RightMouseButton)
	{
		if (auto* PC = Cast<AMobaPlayerController>(GetOwningPlayer()))
			PC->MoveWhilePeeking();
		return FReply::Handled();
	}
	if (E.GetEffectingButton() != EKeys::LeftMouseButton)
		return FReply::Unhandled();
	bDragging = true;
	Pan(Geo, E);
	return FReply::Handled().CaptureMouse(TakeWidget());
}
FReply UMobaMinimapWidget::NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& E)
{
	if (!bDragging || !E.IsMouseButtonDown(EKeys::LeftMouseButton))
		return FReply::Unhandled();
	Pan(Geo, E);
	return FReply::Handled();
}
FReply UMobaMinimapWidget::NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton)
		return FReply::Unhandled();
	EndPeek();
	return FReply::Handled().ReleaseMouseCapture();
}
void UMobaMinimapWidget::UpdateMarkers()
{
	Markers.Reset();
	bHasLocalAnchor = false;
	auto* PC = GetOwningPlayer();
	const auto* PS = PC && PC->IsLocalController() ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	auto* System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	if (!PS || !GS || !System || !PS->GetTeamTag().IsValid() || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::Visible);
	LocalTeam = PS->GetTeamTag();
	if (const auto* Sea = Cast<AMobaHainuo>(PC->GetPawn());
	    Sea && Sea->IsLocallyControlled() && IsValid(Sea->Anchor) && !Sea->IsDead())
	{
		bHasLocalAnchor = true;
		AnchorUV = WorldToMinimapUV(Sea->Anchor->GetActorLocation(), LocalTeam);
	}
	if (auto* Rig = PC->GetViewTarget())
		CameraUV = WorldToMinimapUV(Rig->GetActorLocation(), LocalTeam);
	// Same world-local registry and source radii as the fog pass. Buildings
	// remain relevant under fog.
	for (const auto& Weak : System->Units)
	{
		auto* V = Weak.Get();
		auto* A = V ? V->GetOwner() : nullptr;
		if (!IsValid(A) || (!A->IsA<AMobaCharacterBase>() && !A->IsA<AMobaStructureBase>()))
			continue;
		auto* Unit = Cast<IMobaCombatUnitInterface>(A);
		if (!Unit || Unit->IsUnitDead() || !V->Team().IsValid())
			continue;
		const bool Friendly = V->Team() == LocalTeam;
		if (!Friendly && !A->IsA<AMobaStructureBase>() && !UMobaStatusTimeline::Visible(A))
			continue;
		const auto* Hero = Cast<AMobaHeroCharacter>(A);
		if (Hero && !Friendly && (!UMobaStatusTimeline::Visible(A) || !UMobaVisionSubsystem::CanSee(PC->GetPawn(), A)))
			continue;
		auto& M = Markers.AddDefaulted_GetRef();
		M.Source = A;
		if (Hero)
			if (const auto* OwnerPS = Hero->GetPlayerState<AMobaPlayerState>())
				if (const auto* Def = GS->Hero(OwnerPS->SelectedHeroId))
					M.Portrait = Def->HeroPortrait;
		M.UnitType = Unit->GetUnitTypeTag();
		M.Team = V->Team();
		M.bFriendly = Friendly;
		M.UV = WorldToMinimapUV(A->GetActorLocation(), LocalTeam);
	}
	OnMinimapMarkersUpdated(Markers);
	InvalidateLayoutAndVolatility();
}
int32 UMobaMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Clip,
                                      FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style,
                                      bool bEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geo, Clip, Elements, Layer, Style, bEnabled);
	FPaintContext C(Geo, Clip, Elements, Base + 1, Style, bEnabled);
	const FVector2D Size = Geo.GetLocalSize();
	auto Line = [&](FVector2D A, FVector2D B, FLinearColor Color, float W)
	{ UWidgetBlueprintLibrary::DrawLine(C, A, B, Color, true, W); };
	auto Ring = [&](FVector2D Center, double R, FLinearColor Color, int Sides, float Width)
	{
		TArray<FVector2D> Points;
		Points.Reserve(Sides + 1);
		for (int i = 0; i <= Sides; ++i)
		{
			double T = i * UE_TWO_PI / Sides;
			Points.Add(Center + FVector2D(FMath::Cos(T), FMath::Sin(T)) * R);
		}
		UWidgetBlueprintLibrary::DrawLines(C, Points, Color, true, Width);
	};
	const FLinearColor Gold(1, .71f, .24f), Cyan(.1f, .85f, 1), Red(1, .18f, .15f), Ink(.004f, .014f, .028f);
	const FVector2D Pad(10, 10);
	Line(FVector2D(Pad.X, Size.Y - Pad.Y), FVector2D(Size.X - Pad.X, Pad.Y), FLinearColor(.035f, .095f, .12f), 38);
	Line(FVector2D(Pad.X, Size.Y - Pad.Y), FVector2D(Size.X - Pad.X, Pad.Y), FLinearColor(.16f, .29f, .32f), 1.5f);
	auto Arc = [&](FVector2D P, float Radius, float Amount, FLinearColor Tint)
	{
		TArray<FVector2D> Points;
		for (int32 I = 0; I <= 32; ++I)
		{
			const float Angle = -HALF_PI + UE_TWO_PI * Amount * I / 32.f;
			Points.Add(P + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
		}
		if (Amount > 0)
			UWidgetBlueprintLibrary::DrawLines(C, Points, Tint, true, 2.f);
	};
	auto Rect = [&](FVector2D P, FVector2D R, FLinearColor Color)
	{
		const FVector2D D(R.X, -R.Y);
		Line(P - R, P + D, Color, 2);
		Line(P + D, P + R, Color, 2);
		Line(P + R, P - D, Color, 2);
		Line(P - D, P - R, Color, 2);
	};
	Rect(Size * .5f, Size * .5f - FVector2D(2, 2), FLinearColor(.35f, .29f, .16f));
	Rect(CameraUV * Size, Size * FVector2D(.088f, .059f), FLinearColor(1, 1, 1, .68f));
	TArray<FVector2D, TInlineAllocator<10>> Occupied;
	TOptional<FVector2D> Crab;
	for (bool Heroes : {false, true})
		for (const auto& M : Markers)
		{
			if (M.UnitType.MatchesTag(MobaTags::Unit_Hero) != Heroes)
				continue;
			// Relevance can close between the marker timer and paint.
			if (!M.Source.IsValid() || (Heroes && !M.bFriendly && !UMobaStatusTimeline::Visible(M.Source.Get())))
				continue;
			FVector2D P = M.UV * Size;
			const FLinearColor Color = M.Team == MobaTags::Team_Neutral ? Gold : (M.bFriendly ? Cyan : Red);
			if (Heroes && M.Portrait)
			{
				// Keep both faces readable in melee without changing the underlying map
				// coordinates.
				for (const auto& Other : Markers)
					if (&Other != &M && Other.Portrait && Other.Source.IsValid())
					{
						const FVector2D Gap = (M.UV - Other.UV) * Size;
						const FVector2D Axis =
						    Gap.IsNearlyZero() ? FVector2D(M.bFriendly ? -1 : 1, 0) : Gap.GetSafeNormal();
						P += Axis * FMath::Max(0., (29. - Gap.Size()) * .5);
					}
				Occupied.Add(P);
				const FVector2f Extent(26, 26);
				FSlateRoundedBoxBrush Brush(FLinearColor::White, 13.f, Extent);
				Brush.SetResourceObject(M.Portrait);
				FSlateDrawElement::MakeBox(
				    Elements, ++C.MaxLayer,
				    Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2f(P) - Extent * .5f)), &Brush);
				Ring(P, 14, Ink, 32, 4);
				Ring(P, 14, Color, 32, 2);
				continue;
			}
			const bool Building = M.UnitType.MatchesTag(MobaTags::Unit_Structure);
			if (Building)
			{
				const auto* Structure = Cast<AMobaStructureBase>(M.Source.Get());
				if (!Structure || Structure->IsUnitDead())
					continue;
				auto* ASC = Structure->GetAbilitySystemComponent();
				Occupied.Add(P);
				const bool Core = M.UnitType == MobaTags::Unit_Structure_Nexus;
				if (Core)
				{
					Ring(P, 10, Ink, 8, 4);
					Ring(P, 9, Gold, 8, 2);
					Line(P - FVector2D(0, 4), P + FVector2D(0, 4), Color, 10);
					Ring(P, 4, Color, 4, 5);
					Ring(P, 3, FLinearColor::White, 4, 2);
					if (ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Structure_Protected))
						Ring(P, 13, {.75f, 1, .82f}, 32, 1.5f);
				}
				else
				{
					for (bool Border : {true, false})
					{
						const auto Fill = Border ? Gold : Color;
						const float Extra = Border ? 2.5f : 0.f;
						Line(P - FVector2D(0, 4), P + FVector2D(0, 6), Fill, 10 + Extra);
						for (int X : {-5, 0, 5})
							Line(P + FVector2D(X, -7), P + FVector2D(X, -2), Fill, 3 + Extra);
						Line(P + FVector2D(-7, 6), P + FVector2D(7, 6), Fill, 3 + Extra);
					}
					Line(P + FVector2D(0, 1), P + FVector2D(0, 6), Ink, 3);
					if (ASC && (M.bFriendly || UMobaStatusTimeline::Visible(Structure)))
						Arc(P, 11,
						    ASC->GetNumericAttribute(UMobaAttributeSet::GetHealthAttribute()) /
						        FMath::Max(1.f, ASC->GetNumericAttribute(UMobaAttributeSet::GetMaxHealthAttribute())),
						    Color);
				}
				continue;
			}
			if (M.UnitType == MobaTags::Unit_Neutral_Crab)
			{
				if (UMobaStatusTimeline::Visible(M.Source.Get()))
					Crab = P;
				continue;
			}
			const double R = Heroes ? 9. : (M.UnitType.MatchesTag(MobaTags::Unit_Minion) ? 3. : 4.5f);
			const int N = Heroes ? 14 : 4;
			Ring(P, R + 1, Ink, N, 3);
			Ring(P, R * .65f, Color, N, static_cast<float>(R * .83));
			if (Heroes)
				Ring(P, R, FLinearColor::White, N, 1.7f);
		}
	// Keep the real UV for camera controls. Displace overlapping badges only in
	// Slate, with a leader to the underlying location. Never consider hidden
	// units.
	auto Place = [&](FVector2D Origin, FLinearColor Tint)
	{
		auto Free = [&](FVector2D P)
		{
			return P.X > 12 && P.Y > 12 && P.X < Size.X - 12 && P.Y < Size.Y - 12 &&
			       !Occupied.ContainsByPredicate([P](FVector2D Other)
			                                     { return (Other - P).SizeSquared() < 27. * 27.; });
		};
		if (!Free(Origin))
		{
			for (double Radius : {18., 29., 40.})
				for (int32 I = 0; I < 12; ++I)
				{
					const double Angle = (I * 5) * UE_TWO_PI / 12. - UE_PI * .75;
					const FVector2D P = Origin + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
					if (Free(P))
					{
						Line(Origin, P, Ink, 3);
						Line(Origin, P, Tint, 1);
						Occupied.Add(P);
						return P;
					}
				}
		}
		Occupied.Add(Origin);
		return Origin;
	};
	if (Crab.IsSet())
	{
		const auto P = Place(Crab.GetValue(), Gold);
		Ring(P, 6, Ink, 20, 5);
		Ring(P, 3, Gold, 16, 5);
		for (int X : {-1, 1})
		{
			const auto Tip = P + FVector2D(X * 8, -5);
			Line(P + FVector2D(X * 4, 0), Tip, Gold, 2.5f);
			Ring(Tip, 1.6, Gold, 8, 2);
			Line(P + FVector2D(X * 3, 2), P + FVector2D(X * 7, 5), Gold, 2);
		}
	}
	if (const auto* GS = GetWorld()->GetGameState())
		for (TActorIterator<AMobaNeutralCampSpawner> It(GetWorld()); It; ++It)
		{
			const auto* Creep = It->CreepClass.GetDefaultObject();
			const float Left = It->NextSpawnTime - GS->GetServerWorldTimeSeconds();
			if (!Creep || Creep->GetUnitTypeTag() != MobaTags::Unit_Neutral_Crab || Left <= 0)
				continue;
			const auto P = Place(WorldToMinimapUV(It->GetActorLocation(), LocalTeam) * Size, Gold);
			Ring(P, 6, Ink, 24, 4);
			Arc(P, 6,
			    FMath::Clamp(Left / FMath::Max(1.f, It->NextSpawnTime <= It->InitialSpawnDelay + 10
			                                            ? It->InitialSpawnDelay
			                                            : It->RespawnDelay),
			                 0.f, 1.f),
			    Gold);
		}
	if (bHasLocalAnchor)
	{
		const auto* PC = GetOwningPlayer();
		const auto* Sea = PC ? Cast<AMobaHainuo>(PC->GetPawn()) : nullptr;
		if (Sea && Sea->IsLocallyControlled() && IsValid(Sea->Anchor) && !Sea->IsDead())
		{
			const auto Badge = Place(AnchorUV * Size, Cyan);
			Ring(Badge, 7, Ink, 4, 5);
			Ring(Badge, 7, Cyan, 24, 2.5f);
			Ring(Badge, 3, Gold, 4, 2.f);
			Arc(Badge, 10, Sea->Anchor->RemainingFraction(), Gold);
		}
	}
	return C.MaxLayer;
}
