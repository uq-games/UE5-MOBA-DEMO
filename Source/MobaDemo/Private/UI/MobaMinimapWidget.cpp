#include "UI/MobaMinimapWidget.h"
#include "UI/MobaMinimapProjection.h"
#include "AI/MobaNeutralCamp.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Materials/MaterialInterface.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/MobaCameraControlComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Character/MobaHeroCharacter.h"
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
	ReleaseMap();
	auto* World = GetWorld();
	const auto* PC = GetOwningPlayer();
	if (!World || !PC || !PC->IsLocalController() || World->GetNetMode() == NM_DedicatedServer)
		return;

	BoundWorld = World;
	FTimerManagerTimerParameters Poll;
	Poll.bLoop = Poll.bMaxOncePerFrame = true;
	World->GetTimerManager().SetTimer(Timer, this, &UMobaMinimapWidget::UpdateMarkers, .1f, Poll);
	UpdateMarkers();
}

void UMobaMinimapWidget::ReleaseMap()
{
	if (UWorld* World = BoundWorld.Get())
		World->GetTimerManager().ClearTimer(Timer);
	BoundWorld.Reset();
	EndPeek();
	Markers.Reset();
	Camps.Reset();
	LocalTeam = {};
	CameraUV = AnchorUV = FVector2D::ZeroVector;
	bHasLocalAnchor = false;
}

void UMobaMinimapWidget::NativeDestruct()
{
	ReleaseMap();
	Super::NativeDestruct();
}

FVector2D UMobaMinimapWidget::WorldToMinimapUV(const FVector& P, FGameplayTag Team) const
{
	return FMobaMinimapProjection(WorldMin, WorldMax, Team == MobaTags::Team_Red).ToUV(P);
}

void UMobaMinimapWidget::PanCameraToMinimapUV(const FVector2D& UV)
{
	auto* PC = GetOwningPlayer();
	if (!PC || !PC->IsLocalController() || PC->GetWorld() != BoundWorld.Get() || !LocalTeam.IsValid() ||
	    UV.ContainsNaN() ||
	    GetVisibility() != ESlateVisibility::Visible || WorldMax.X <= WorldMin.X || WorldMax.Y <= WorldMin.Y)
		return;
	if (auto* Camera = PC->FindComponentByClass<UMobaCameraControlComponent>())
	{
		const FMobaMinimapProjection Projection(WorldMin, WorldMax, LocalTeam == MobaTags::Team_Red);
		if (PeekCamera.IsValid() && PeekCamera.Get() != Camera)
			PeekCamera->EndMinimapPeek();
		PeekCamera = Camera;
		Camera->BeginMinimapPeek(FVector(Projection.ToWorld(UV), 95.));
	}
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
	if (auto* Camera = PeekCamera.Get())
		Camera->EndMinimapPeek();
	PeekCamera.Reset();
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
	Camps.Reset();
	bHasLocalAnchor = false;
	auto* World = BoundWorld.Get();
	auto* PC = GetOwningPlayer();
	const auto* PS =
	    PC && PC->GetWorld() == World && PC->IsLocalController() ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	const auto* GS = World ? World->GetGameState<AMobaGameState>() : nullptr;
	const auto* System = World ? World->GetSubsystem<UMobaVisionSubsystem>() : nullptr;
	if (!PS || !GS || !System || !PS->GetTeamTag().IsValid() || GS->MatchResult.Phase != EMobaMatchPhase::InProgress)
	{
		EndPeek();
		LocalTeam = {};
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::Visible);
	LocalTeam = PS->GetTeamTag();
	const FMobaMinimapProjection Projection(WorldMin, WorldMax, LocalTeam == MobaTags::Team_Red);
	FVector ReturnPoint;
	if (const auto* Hero = Cast<AMobaHeroCharacter>(PC->GetPawn());
	    Hero && Hero->IsLocallyControlled() && !Hero->IsDead() && Hero->GetRetreatPoint(ReturnPoint))
	{
		bHasLocalAnchor = true;
		AnchorUV = Projection.ToUV(ReturnPoint);
	}
	if (auto* Rig = PC->GetViewTarget())
		CameraUV = Projection.ToUV(Rig->GetActorLocation());
	// Same world-local registry and source radii as the fog pass. Buildings
	// remain relevant under fog.
	for (const auto& Weak : System->Units)
	{
		auto* V = Weak.Get();
		auto* A = V ? V->GetOwner() : nullptr;
		if (!IsValid(A) || (!A->IsA<AMobaCharacterBase>() && !A->IsA<AMobaStructureBase>()))
			continue;
		auto* Unit = Cast<IMobaCombatUnitInterface>(A);
		const FGameplayTag Team = V->Team();
		if (!Unit || Unit->IsUnitDead() || !Team.IsValid())
			continue;
		const bool Friendly = Team == LocalTeam;
		if (!Friendly && !A->IsA<AMobaStructureBase>() && !UMobaStatusTimeline::Visible(A))
			continue;
		const auto* Hero = Cast<AMobaHeroCharacter>(A);
		if (Hero && !Friendly && !UMobaVisionSubsystem::CanSee(PC->GetPawn(), A))
			continue;
		auto& M = Markers.AddDefaulted_GetRef();
		M.Source = A;
		if (Hero)
			if (const auto* OwnerPS = Hero->GetPlayerState<AMobaPlayerState>())
				if (const auto* Def = GS->Hero(OwnerPS->SelectedHeroId))
					M.Portrait = Def->HeroPortrait;
		M.UnitType = Unit->GetUnitTypeTag();
		M.Team = Team;
		M.bFriendly = Friendly;
		M.UV = Projection.ToUV(A->GetActorLocation());
	}
	// Discover the camp with the marker snapshot. Painting only interpolates the server clock.
	const double Now = GS->GetServerWorldTimeSeconds();
	for (TActorIterator<AMobaNeutralCampSpawner> It(World); It; ++It)
	{
		if (It->NextSpawnTime <= Now)
			continue;
		const auto* Creep = It->CreepClass.GetDefaultObject();
		if (!Creep || Creep->GetUnitTypeTag() != MobaTags::Unit_Neutral_Crab)
			continue;
		const float Duration = It->NextSpawnTime <= It->InitialSpawnDelay + 10 ? It->InitialSpawnDelay : It->RespawnDelay;
		Camps.Add({Projection.ToUV(It->GetActorLocation()), It->NextSpawnTime, FMath::Max(1.f, Duration)});
	}
	OnMinimapMarkersUpdated(Markers);
	InvalidateLayoutAndVolatility();
}
int32 UMobaMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Clip,
                                      FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style,
                                      bool bEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geo, Clip, Elements, Layer, Style, bEnabled);
	int32 Z = Base;
	const FVector2D Size = Geo.GetLocalSize();
	auto Sprite = [&](UObject* Resource, FVector2D P, FVector2D Dimensions, float Angle = 0.f)
	{
		if (!Resource)
			return;
		FSlateBrush Brush;
		Brush.SetResourceObject(Resource);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		FSlateDrawElement::MakeRotatedBox(
		    Elements, ++Z,
		    Geo.ToPaintGeometry(FVector2f(Dimensions), FSlateLayoutTransform(FVector2f(P - Dimensions * .5))), &Brush,
		    ESlateDrawEffect::None, Angle);
	};
	Sprite(Terrain, Size * .5, Size, LocalTeam == MobaTags::Team_Red ? PI : 0.f);
	auto Box = [&](FVector2D P, FVector2D Extent, FLinearColor Fill, FLinearColor Outline, float Width, float Radius)
	{
		FSlateRoundedBoxBrush Brush(Fill, Radius, Outline, Width, FVector2f(Extent));
		Brush.OutlineSettings.bUseBrushTransparency = false;
		FSlateDrawElement::MakeBox(
		    Elements, ++Z, Geo.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(P - Extent * .5))),
		    &Brush, ESlateDrawEffect::None, Fill);
	};
	const FLinearColor Gold(1, .71f, .24f), Cyan(.1f, .85f, 1), Red(1, .18f, .15f), Ink(.004f, .014f, .028f);
	auto Arc = [&](FVector2D P, float Radius, float Amount, FLinearColor Tint)
	{
		if (Amount <= 0.f)
			return;
		TArray<FVector2f> Points;
		Points.Reserve(33);
		for (int32 I = 0; I <= 32; ++I)
		{
			const float Angle = -HALF_PI + UE_TWO_PI * Amount * I / 32.f;
			Points.Emplace(FVector2f(P + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius));
		}
		FSlateDrawElement::MakeLines(Elements, ++Z, Geo.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
		                             Tint, true, 1.6f);
	};
	Box(CameraUV * Size, Size * FVector2D(.176, .118), FLinearColor::Transparent, FLinearColor(1, 1, 1, .72f), 1.3f,
	    1.f);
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
				    Elements, ++Z, Geo.ToPaintGeometry(Extent, FSlateLayoutTransform(FVector2f(P) - Extent * .5f)),
				    &Brush);
				Box(P, {30, 30}, FLinearColor::Transparent, Color, 2, 15);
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
				const bool Blue = M.Team == MobaTags::Team_Blue;
				Sprite(Core ? (Blue ? BlueCrystal : RedCrystal) : (Blue ? BlueTower : RedTower), P,
				       Core ? FVector2D(26, 26) : FVector2D(22, 22));
				if (Core && ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Structure_Protected))
					Arc(P, 13, 1, {.75f, 1, .82f});
				if (!Core && ASC && (M.bFriendly || UMobaStatusTimeline::Visible(Structure)))
					Arc(P, 12,
					    ASC->GetNumericAttribute(UMobaAttributeSet::GetHealthAttribute()) /
					        FMath::Max(1.f, ASC->GetNumericAttribute(UMobaAttributeSet::GetMaxHealthAttribute())),
					    Color);
				continue;
			}
			if (M.UnitType == MobaTags::Unit_Neutral_Crab)
			{
				if (UMobaStatusTimeline::Visible(M.Source.Get()))
					Crab = P;
				continue;
			}
			const double R = Heroes ? 9. : (M.UnitType.MatchesTag(MobaTags::Unit_Minion) ? 3. : 4.5f);
			Box(P, {R * 2, R * 2}, Color, Ink, 1.f, R);
		}
	// Keep overlapping special badges near their true positions. Input always uses the real UV.
	auto Place = [&](FVector2D Origin)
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
						Box(Origin, {5, 5}, Gold, Ink, 1.f, 2.5f);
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
		Sprite(CrabIcon, Place(Crab.GetValue()), {25, 25});
	}
	const auto* World = BoundWorld.Get();
	if (const auto* GS = World ? World->GetGameState() : nullptr)
	{
		const double Now = GS->GetServerWorldTimeSeconds();
		for (const FCampMarker& Camp : Camps)
		{
			const float Left = Camp.NextSpawn - Now;
			if (Left <= 0.f)
				continue;
			const auto P = Place(Camp.UV * Size);
			Box(P, {14, 14}, Ink, Gold, 1, 7);
			Arc(P, 6, FMath::Clamp(Left / Camp.Duration, 0.f, 1.f), Gold);
		}
	}
	if (bHasLocalAnchor)
	{
		const auto* PC = GetOwningPlayer();
		const auto* Hero = PC ? Cast<AMobaHeroCharacter>(PC->GetPawn()) : nullptr;
		FVector Point;
		float Remaining = 0.f;
		if (Hero && Hero->IsLocallyControlled() && !Hero->IsDead() && Hero->GetRetreatPoint(Point, &Remaining))
		{
			const auto Badge = Place(AnchorUV * Size);
			Sprite(AnchorIcon, Badge, {22, 22});
			Arc(Badge, 10, Remaining, Gold);
		}
	}
	return Z;
}
