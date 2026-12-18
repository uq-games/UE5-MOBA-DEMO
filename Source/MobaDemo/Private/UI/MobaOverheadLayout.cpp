#include "UI/MobaOverheadLayout.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/MobaHeroCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Structure/MobaStructureBase.h"

namespace
{
// A cue can lift just the visible mesh, leaving the collision capsule and world widget at ground level.
FVector2D VisualOffset(const APlayerController* Viewer, const UWidgetComponent* Bar, FVector2D Origin)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(Bar->GetOwner());
	if (!Hero || !Hero->GetMesh())
		return FVector2D::ZeroVector;
	const double Lift = Hero->GetMesh()->GetRelativeLocation().Z - Hero->GetBaseTranslationOffset().Z;
	if (Lift < 1.)
		return FVector2D::ZeroVector;
	// The vault pose itself raises both feet above the skeletal origin.
	const double Height = Lift + 116. * FMath::SmoothStep(40., 135., Lift);
	const FVector Raised = Bar->GetComponentLocation() + FVector(0, 0, Height);
	FVector2D Point;
	return UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Raised, Point, true)
	           ? Point - Origin
	           : FVector2D::ZeroVector;
}

// The widget origin is the HP strip. Its name, control and optional mark
// extend upward. Never pull an off-screen pawn back into the HUD.
double HeroTopInset(const APlayerController* Viewer, const AActor& Hero, FVector2D Anchor, bool bMarked)
{
	if (Anchor.Y > 300.)
		return -UE_DOUBLE_BIG_NUMBER;
	if (Anchor.Y < 0.)
	{
		FVector2D Center;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Hero.GetActorLocation(), Center,
		                                                                true) ||
		    Center.Y < 0.)
			return -UE_DOUBLE_BIG_NUMBER;
	}
	const double Width = UWidgetLayoutLibrary::GetViewportSize(Viewer).X /
	                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Viewer));
	const double Side = FMath::Abs(Anchor.X - .5 * Width);
	const double Header = 78. * (1. - FMath::SmoothStep(414., 490., Side));
	return Header + (bMarked ? 102. : 50.);
}

// On a steep camera a plate moved down from behind the score can
// cover the pawn. Estimate the available headroom from the projected
// distance between the body and the original 220 cm anchor. Use opposite
// sides for the two players so crossing the center cannot flip the layout.
double HeroSideInset(const APlayerController* Viewer, const AActor& Hero, FVector2D Anchor, double Drop)
{
	FVector2D Body;
	if (Drop <= 0. ||
	    !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Hero.GetActorLocation(), Body, true))
		return 0.;
	const double Span = FMath::Max(0., Body.Y - Anchor.Y);
	const double Weight = FMath::SmoothStep(0., 24., Drop - FMath::Max(0., .24 * Span - 18.));
	if (Weight <= 0.)
		return 0.;
	const double Width = UWidgetLayoutLibrary::GetViewportSize(Viewer).X /
	                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Viewer));
	const double Offset = 104. + FMath::Clamp(.79 * Span, 55., 150.);
	const bool bLeft = Anchor.X + Offset > Width - 110. || (Viewer->GetPawn() == &Hero && Anchor.X - Offset > 110.);
	return Weight * (bLeft ? -Offset : Offset);
}

// Reserve room for visible hero names and badges without changing any world-space anchor.
FVector2D AvoidHeroBars(const APlayerController* Viewer, const AActor* Unit, bool bMarked)
{
	const auto* State = Unit->GetWorld()->GetGameState();
	const auto* Source = Unit->FindComponentByClass<UWidgetComponent>();
	if (!State || !Source || !Source->IsVisible() || !Viewer || !Viewer->IsLocalController())
		return FVector2D::ZeroVector;
	FVector2D Origin;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Source->GetComponentLocation(), Origin,
	                                                                true))
		return FVector2D::ZeroVector;

	const FVector2D Lift = VisualOffset(Viewer, Source, Origin);
	Origin += Lift;
	const bool bHero = Unit->IsA<AMobaHeroCharacter>();
	FVector2D Shift = FVector2D::ZeroVector;
	for (const auto& Player : State->PlayerArray)
	{
		const auto* Hero = IsValid(Player) ? Cast<AMobaHeroCharacter>(Player->GetPawn()) : nullptr;
		if (Hero == Unit || !UMobaStatusTimeline::Visible(Hero))
			continue;
		const auto* Bar = Hero->FindComponentByClass<UWidgetComponent>();
		FVector2D Point;
		if (!Bar || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Bar->GetComponentLocation(),
		                                                                        Point, true))
			continue;
		Point += VisualOffset(Viewer, Bar, Point);
		const FVector2D Gap = Origin + Shift - Point;
		if (bHero)
		{
			if (FMath::Abs(Gap.X) >= 207.)
				continue;
			const auto* Plate = Bar->GetUserWidgetObject();
			const auto* Badge = Plate ? Plate->GetWidgetFromName(TEXT("MarkBadgeContainer")) : nullptr;
			const bool bOtherMarked = Badge && Badge->IsVisible();
			// Prefer lifting the upper bar. At the top edge only the lower
			// bar can yield. Both widgets resolve ties from the same raw points.
			if (Gap.Y < 0 || (Gap.Y == 0 && Viewer->GetPawn() == Unit))
				Shift.Y -= FMath::Max(0.0, (bOtherMarked ? 110. : 68.) + Gap.Y);
			else if (Point.Y < 192.)
			{
				const double Upper = HeroTopInset(Viewer, *Hero, Point, bOtherMarked);
				Shift.Y += FMath::Max(0., Upper + (bMarked ? 110. : 68.) - Origin.Y);
			}
			continue;
		}
		const double Below = bMarked ? 84.0 : 34.0;
		if (FMath::Abs(Gap.X) >= 176 || Gap.Y <= -48 || Gap.Y >= Below)
			continue;
		const double Side = (Gap.X < 0 ? -176.0 : 176.0) - Gap.X;
		const double Vertical = Gap.Y < 0 || (bMarked && Gap.Y < 20) ? -48 - Gap.Y : Below - Gap.Y;
		if (FMath::Abs(Side) < FMath::Abs(Vertical))
			Shift.X += Side;
		else
			Shift.Y += Vertical;
	}
	if (bHero)
	{
		Shift.Y = FMath::Max(Shift.Y, HeroTopInset(Viewer, *Unit, Origin, bMarked) - Origin.Y);
		Shift.X = HeroSideInset(Viewer, *Unit, Origin, Shift.Y);
		return Lift + Shift;
	}
	return Lift + Shift.GetClampedToMaxSize(70.);
}
}

FVector2D MobaOverheadLayout::Offset(const APlayerController* Viewer, const AActor& Unit, bool bMarked,
                                     FVector2D Previous, float Delta)
{
	if (Unit.IsA<AMobaStructureBase>())
	{
		const auto* Bar = Unit.FindComponentByClass<UWidgetComponent>();
		FVector2D Screen;
		double Drop = 0.;
		if (Bar && Viewer && Bar->IsVisible() &&
		    UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Bar->GetComponentLocation(), Screen,
		                                                               true))
		{
			const double Width = UWidgetLayoutLibrary::GetViewportSize(Viewer).X /
			                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Viewer));
			// Top frame is 604 x 78, the HP strip extends 64 px to either side.
			if (Screen.Y >= -32. && FMath::Abs(Screen.X - Width * .5) < 374.)
				Drop = FMath::Max(0., (bMarked ? 142. : 92.) - Screen.Y);
		}
		return FVector2D(0., Drop);
	}
	const FVector2D Target = AvoidHeroBars(Viewer, &Unit, bMarked);
	if (Previous.Equals(Target, .1))
		return Previous;
	return Unit.IsA<AMobaHeroCharacter>() && (Target.Y < Previous.Y || Target.Y > 0.)
	           ? Target
	           : FMath::Vector2DInterpTo(Previous, Target, Delta, 28.f);
}
