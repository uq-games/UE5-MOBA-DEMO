#include "Presentation/MobaDamageNumber.h"
#include "Components/WidgetComponent.h"
#include "UI/MobaDamageNumberWidget.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Vision/MobaVision.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace
{
FVector2D ViewSize(const UObject* Context)
{
	return UWidgetLayoutLibrary::GetViewportSize(Context) /
	       FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Context));
}

// Positions are in DPI-adjusted Slate units. Reserve the score, minimap and lower
// skill dock for the whole ascent, including the width of a four-digit critical hit.
FVector2D SafePoint(const FVector2D& P, const FVector2D& Size)
{
	const double Center = FMath::Abs(P.X - Size.X * .5);
	const double Top = P.X < 350. ? 324. : (Center < 366. ? 108. : 26.);
	const double Bottom = Size.Y - (Center < 535. ? 216. : 26.);
	return FVector2D(FMath::Clamp(P.X, 52., FMath::Max(52., Size.X - 52.)),
	                 FMath::Clamp(P.Y, FMath::Min(Top, Bottom), Bottom));
}
}

AMobaDamageNumber::AMobaDamageNumber()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	NumberWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("NumberWidget"));
	SetRootComponent(NumberWidget);
	NumberWidget->SetWidgetSpace(EWidgetSpace::Screen);
	NumberWidget->SetDrawAtDesiredSize(true);
	NumberWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AMobaDamageNumber::ShowDamage(float Damage, EMobaNumberStyle Style)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		Destroy();
		return;
	}

	if (DamageWidgetClass)
	{
		NumberWidget->SetWidgetClass(DamageWidgetClass);
	}
	NumberWidget->InitWidget();
	if (UMobaDamageNumberWidget* Widget = Cast<UMobaDamageNumberWidget>(NumberWidget->GetUserWidgetObject()))
	{
		Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		Widget->Present(Damage, Style);
		// Choose a lane only on spawn. Parallel hits keep their own value and colour.
		const auto* PC = GetWorld()->GetFirstPlayerController();
		FVector2D Origin;
		FVector2D Offset(134, 0);
		if (PC && PC->IsLocalController() &&
		    UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, GetActorLocation(), Origin, true))
		{
			TArray<FVector2D, TInlineAllocator<12>> Busy;
			for (TActorIterator<AMobaDamageNumber> It(GetWorld()); It; ++It)
			{
				if (*It == this || !IsValid(It->NumberWidget))
					continue;
				const auto* Other = It->NumberWidget->GetUserWidgetObject();
				FVector2D Point;
				if (IsValid(Other) && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
				                          PC, It->GetActorLocation(), Point, true))
					Busy.Add(Point - Origin + Other->GetRenderTransform().Translation);
			}
			// Reserve the name, mark and health strip in the same DPI space as the
			// number. Read only already-presented units, once per spawn, never per tick.
			TArray<FVector2D, TInlineAllocator<12>> Plates;
			const auto* Vision = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
			if (Vision)
				for (const auto& Weak : Vision->Units)
				{
					const auto* Unit = Weak.IsValid() ? Weak->GetOwner() : nullptr;
					if (!UMobaStatusTimeline::Visible(Unit))
						continue;
					const auto* Bar = Unit->FindComponentByClass<UWidgetComponent>();
					const auto* Plate = Bar ? Bar->GetUserWidgetObject() : nullptr;
					FVector2D Position;
					if (IsValid(Plate) && Plate->IsVisible() &&
					    UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Bar->GetComponentLocation(), Position, true))
					{
						Position += Plate->GetRenderTransform().Translation - Origin;
						if (FMath::Abs(Position.X) < 410. && FMath::Abs(Position.Y) < 235.)
							Plates.Add(Position);
					}
				}
			const auto Size = ViewSize(this);
			FVector2D End;
			const bool bProjected = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
			    PC, GetActorLocation() + FVector(0., 0., RiseDistance), End, true);
			const FVector2D Drift = bProjected ? End - Origin : FVector2D::ZeroVector;
			int32 Best = MAX_int32;
			for (int32 Lane = 0; Lane < 24; ++Lane)
			{
				const double X = (Lane % 2 ? -1 : 1) * (134 + 66 * ((Lane / 2) % 3));
				const auto Start = Origin + FVector2D(X, 0.);
				const auto Lift = SafePoint(Start + Drift, Size) - Drift;
				const double Step = (Start.Y > Size.Y * .65 ? -44. : 44.) * (Lane / 6);
				const auto Shift = SafePoint(Lift + FVector2D(0., Step), Size) - Origin;
				int32 Cost = FMath::Abs(Shift.X) < 100. ? 3 : 0;
				for (const FVector2D& Point : Busy)
					if (FMath::Abs(Point.X - Shift.X) < 66 && FMath::Abs(Point.Y - Shift.Y) < 40)
						Cost += 5;
				for (const FVector2D& Point : Plates)
					if (FMath::Abs(Point.X - Shift.X) < 130 && Shift.Y > Point.Y - 106 && Shift.Y + Drift.Y < Point.Y + 85)
						Cost += 2;
				if (Cost < Best)
				{
					Offset = Shift;
					Best = Cost;
					if (Best == 0)
						break;
				}
			}
		}
		LaneOffset = Offset;
		Widget->SetRenderTranslation(Offset);
		SetLifeSpan(FMath::Max(DisplayDuration, 0.01f));
		SetActorTickEnabled(true);
	}
	else
	{
		Destroy();
	}
}

void AMobaDamageNumber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Duration = FMath::Max(DisplayDuration, 0.01f);
	const float Left = FMath::Clamp(GetLifeSpan() / Duration, 0.0f, 1.0f);
	const float PreviousLeft = FMath::Min(1.0f, Left + DeltaSeconds / Duration);
	if (!FMath::IsNearlyZero(RiseDistance))
		AddActorWorldOffset(FVector(0.0, 0.0, RiseDistance * (FMath::Square(PreviousLeft) - FMath::Square(Left))));

	// The camera may move after the hit. Keep the chosen lane, never scan other units here.
	auto* Widget = NumberWidget->GetUserWidgetObject();
	const auto* PC = GetWorld()->GetFirstPlayerController();
	FVector2D Origin;
	if (!IsValid(Widget) || !PC || !PC->IsLocalController() ||
	    !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, GetActorLocation(), Origin, true))
		return;
	const FVector2D Size = ViewSize(this);
	const FVector2D At = Origin + LaneOffset;
	// Do not pin numbers from a different, off-camera fight to the viewport boundary.
	const bool bNear = Origin.X > -48. && Origin.X < Size.X + 48. && Origin.Y > -160. && Origin.Y < Size.Y + 48.;
	NumberWidget->SetVisibility(bNear);
	if (bNear)
	{
		const FVector2D Offset = SafePoint(At, Size) - Origin;
		if (!FVector2D(Widget->GetRenderTransform().Translation).Equals(Offset, .25))
			Widget->SetRenderTranslation(Offset);
	}
}
