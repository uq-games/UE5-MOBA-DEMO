#include "Presentation/MobaDamageNumber.h"
#include "Components/WidgetComponent.h"
#include "UI/MobaDamageNumberWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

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
			for (int32 Lane = 0; Lane < 12; ++Lane)
			{
				Offset.X = (Lane % 2 ? -1 : 1) * (134 + 66 * ((Lane / 2) % 3));
				Offset.Y = Lane < 6 ? 0 : 40;
				if (!Busy.ContainsByPredicate([Offset](const FVector2D& Point) {
					    return FMath::Abs(Point.X - Offset.X) < 62 && FMath::Abs(Point.Y - Offset.Y) < 50;
				    }))
					break;
			}
		}
		Widget->SetRenderTranslation(Offset);
		SetLifeSpan(FMath::Max(DisplayDuration, 0.01f));
		SetActorTickEnabled(!FMath::IsNearlyZero(RiseDistance));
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
	AddActorWorldOffset(FVector(0.0, 0.0, RiseDistance * (FMath::Square(PreviousLeft) - FMath::Square(Left))));
}
