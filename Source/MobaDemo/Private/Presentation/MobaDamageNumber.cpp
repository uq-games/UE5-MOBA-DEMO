#include "Presentation/MobaDamageNumber.h"
#include "Components/WidgetComponent.h"
#include "UI/MobaDamageNumberWidget.h"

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
		// Keep rising numbers beside the fixed-width overhead stack.
		Widget->SetRenderTranslation(FVector2D(106, 0));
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
