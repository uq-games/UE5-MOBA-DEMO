#include "UI/MobaMinimapWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/MobaCameraControlComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Structure/MobaStructureBase.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/MobaHeroDefinition.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Engine/Texture2D.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"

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
	if (UWorld *World = GetWorld())
		World->GetTimerManager().ClearTimer(Timer);
	Markers.Reset();
	bHasLocalAnchor = false;
	Super::NativeDestruct();
}

// Project onto camera right and negative forward. The arena fits the square without stretching.
FVector2D UMobaMinimapWidget::WorldToMinimapUV(const FVector &P, FGameplayTag Team) const
{
	const FVector2D D = FVector2D(P) - (WorldMin + WorldMax) * .5;
	const double Span = FMath::Max(1., WorldMax.X - WorldMin.X + WorldMax.Y - WorldMin.Y);
	return FVector2D(.5, .5) + FVector2D(D.X + D.Y, D.Y - D.X) * ((Team == MobaTags::Team_Red ? -1. : 1.) / Span);
}
void UMobaMinimapWidget::PanCameraToMinimapUV(const FVector2D &UV)
{
	auto *PC = GetOwningPlayer();
	if (!PC || !PC->IsLocalController() || !LocalTeam.IsValid() || UV.ContainsNaN() ||
		GetVisibility() != ESlateVisibility::Visible)
		return;
	const FVector2D D = UV - FVector2D(.5, .5);
	const double S = (WorldMax.X - WorldMin.X + WorldMax.Y - WorldMin.Y) * (LocalTeam == MobaTags::Team_Red ? -.5 : .5);
	const FVector2D Point = (WorldMax + WorldMin) * .5 + FVector2D(D.X - D.Y, D.X + D.Y) * S;
	if (auto *Camera = PC->FindComponentByClass<UMobaCameraControlComponent>())
		Camera->FocusGround(
			FVector(FMath::Clamp(Point.X, WorldMin.X, WorldMax.X), FMath::Clamp(Point.Y, WorldMin.Y, WorldMax.Y), 95));
}
void UMobaMinimapWidget::Pan(const FGeometry &Geo, const FPointerEvent &Event)
{
	const FVector2D Size = Geo.GetLocalSize();
	if (Size.X > 0 && Size.Y > 0)
		PanCameraToMinimapUV(Geo.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Size);
}
FReply UMobaMinimapWidget::NativeOnMouseButtonDown(const FGeometry &Geo, const FPointerEvent &E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton)
		return FReply::Unhandled();
	Pan(Geo, E);
	return FReply::Handled().CaptureMouse(TakeWidget());
}
FReply UMobaMinimapWidget::NativeOnMouseMove(const FGeometry &Geo, const FPointerEvent &E)
{
	if (!HasMouseCapture() || !E.IsMouseButtonDown(EKeys::LeftMouseButton))
		return FReply::Unhandled();
	Pan(Geo, E);
	return FReply::Handled();
}
FReply UMobaMinimapWidget::NativeOnMouseButtonUp(const FGeometry &Geo, const FPointerEvent &E)
{
	if (E.GetEffectingButton() != EKeys::LeftMouseButton)
		return FReply::Unhandled();
	return FReply::Handled().ReleaseMouseCapture();
}
void UMobaMinimapWidget::UpdateMarkers()
{
	Markers.Reset();
	bHasLocalAnchor = false;
	auto *PC = GetOwningPlayer();
	const auto *PS = PC && PC->IsLocalController() ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto *GS = GetWorld()->GetGameState<AMobaGameState>();
	auto *System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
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
	if (auto *Rig = PC->GetViewTarget())
		CameraUV = WorldToMinimapUV(Rig->GetActorLocation(), LocalTeam);
	// Same world-local registry and source radii as the fog pass. Buildings remain relevant under fog.
	for (const auto &Weak : System->Units)
	{
		auto *V = Weak.Get();
		auto *A = V ? V->GetOwner() : nullptr;
		if (!IsValid(A) || (!A->IsA<AMobaCharacterBase>() && !A->IsA<AMobaStructureBase>()))
			continue;
		auto *Unit = Cast<IMobaCombatUnitInterface>(A);
		if (!Unit || Unit->IsUnitDead() || !V->Team().IsValid())
			continue;
		const bool Friendly = V->Team() == LocalTeam;
		if (!Friendly && A->IsA<AMobaStructureBase>())
		{
			bool Visible = false;
			for (const auto &Candidate : System->Units)
			{
				auto *Source = Candidate.Get();
				if (Source && Source->Team() == LocalTeam && Source->ProvidesVision() &&
					FVector::DistSquared2D(A->GetActorLocation(), Source->GetOwner()->GetActorLocation()) <=
						FMath::Square(Source->VisionRadius))
				{
					Visible = true;
					break;
				}
			}
			if (!Visible)
				continue;
		}
		const auto* Hero = Cast<AMobaHeroCharacter>(A);
		if (Hero && !Friendly && (!UMobaStatusTimeline::Visible(A) || !UMobaVisionSubsystem::CanSee(PC->GetPawn(), A)))
			continue;
		auto &M = Markers.AddDefaulted_GetRef();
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
int32 UMobaMinimapWidget::NativePaint(const FPaintArgs &Args, const FGeometry &Geo, const FSlateRect &Clip,
									  FSlateWindowElementList &Elements, int32 Layer, const FWidgetStyle &Style,
									  bool bEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geo, Clip, Elements, Layer, Style, bEnabled);
	FPaintContext C(Geo, Clip, Elements, Base + 1, Style, bEnabled);
	const FVector2D Size = Geo.GetLocalSize();
	auto Line = [&](FVector2D A, FVector2D B, FLinearColor Color, float W) {
		UWidgetBlueprintLibrary::DrawLine(C, A, B, Color, true, W);
	};
	auto Ring = [&](FVector2D Center, double R, FLinearColor Color, int Sides, float Width) {
		TArray<FVector2D> Points;
		Points.Reserve(Sides+1);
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
	for (double X : {-1370., 1370.})
		Ring(WorldToMinimapUV(FVector(0, X, 0), LocalTeam) * Size, 8, FLinearColor(.42f, .32f, .13f), 4, 2);
	auto Rect = [&](FVector2D P, FVector2D R, FLinearColor Color) {
		const FVector2D D(R.X, -R.Y);
		Line(P - R, P + D, Color, 2);
		Line(P + D, P + R, Color, 2);
		Line(P + R, P - D, Color, 2);
		Line(P - D, P - R, Color, 2);
	};
	Rect(Size * .5f, Size * .5f - FVector2D(2, 2), FLinearColor(.35f, .29f, .16f));
	Rect(CameraUV * Size, Size * FVector2D(.088f, .059f), FLinearColor(1, 1, 1, .68f));
	for (bool Heroes : {false, true})
		for (const auto &M : Markers)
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
				// Keep both faces readable in melee without changing the underlying map coordinates.
				for (const auto& Other : Markers)
					if (&Other != &M && Other.Portrait && Other.Source.IsValid())
					{
						const FVector2D Gap = (M.UV - Other.UV) * Size;
						const FVector2D Axis = Gap.IsNearlyZero() ? FVector2D(M.bFriendly ? -1 : 1, 0) : Gap.GetSafeNormal();
						P += Axis * FMath::Max(0., (29. - Gap.Size()) * .5);
					}
				const FVector2f Extent(26, 26);
				FSlateRoundedBoxBrush Brush(FLinearColor::White, 13.f, Extent);
				Brush.SetResourceObject(M.Portrait);
				FSlateDrawElement::MakeBox(Elements, ++C.MaxLayer,
				    Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2f(P) - Extent * .5f)), &Brush);
				Ring(P, 14, Ink, 32, 4);
				Ring(P, 14, Color, 32, 2);
				continue;
			}
			const bool Building = M.UnitType.MatchesTag(MobaTags::Unit_Structure);
			const double R = Heroes ? 9. : (Building ? 7. : (M.UnitType.MatchesTag(MobaTags::Unit_Minion) ? 3. : 4.5f));
			const int N = Heroes ? 14 : 4;
			Ring(P, R + 1, Ink, N, 3);
			Ring(P, R * .65f, Color, N, static_cast<float>(R * .83));
			if (Heroes)
				Ring(P, R, FLinearColor::White, N, 1.7f);
		}
	if (bHasLocalAnchor)
	{
		const auto* PC = GetOwningPlayer();
		const auto* Sea = PC ? Cast<AMobaHainuo>(PC->GetPawn()) : nullptr;
		if (Sea && Sea->IsLocallyControlled() && IsValid(Sea->Anchor) && !Sea->IsDead())
		{
			Ring(AnchorUV * Size, 7, Ink, 4, 5);
			Ring(AnchorUV * Size, 7, Cyan, 4, 2.5f);
		}
	}
	return C.MaxLayer;
}
