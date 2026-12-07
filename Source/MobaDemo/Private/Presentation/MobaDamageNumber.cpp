#include "Presentation/MobaDamageNumber.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float NumberLifetime = 0.82f;
	constexpr float NumberRiseDistance = 86.0f;
}

AMobaDamageNumber::AMobaDamageNumber()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = true;
	NumberWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("NumberWidget"));
	SetRootComponent(NumberWidget);
	NumberWidget->SetWidgetSpace(EWidgetSpace::Screen);
	NumberWidget->SetDrawAtDesiredSize(true);
	NumberWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AMobaDamageNumber::ShowDamage(float Damage)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		Destroy();
		return;
	}

	FNumberFormattingOptions Format;
	Format.SetMaximumFractionalDigits(2);
	const TWeakObjectPtr<const UWorld> CueWorld(World);
	const double EndTime = World->GetTimeSeconds() + NumberLifetime;
	FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20);
	Font.OutlineSettings.OutlineSize = 1;
	Font.OutlineSettings.OutlineColor = FLinearColor(0.05f, 0.025f, 0.0f);
	NumberWidget->SetSlateWidget(SNew(STextBlock)
		.Text(FText::AsNumber(Damage, &Format))
		.Font(Font)
		.ShadowOffset(FVector2D(1.0, 2.0))
		.ShadowColorAndOpacity(FLinearColor::Black)
		.Visibility(EVisibility::HitTestInvisible)
		.ColorAndOpacity_Lambda([CueWorld, EndTime]()
		{
			const UWorld* ActiveWorld = CueWorld.Get();
			const float Opacity = ActiveWorld ? FMath::Clamp((EndTime - ActiveWorld->GetTimeSeconds()) / 0.32f, 0.0f, 1.0f) : 0.0f;
			return FSlateColor(FLinearColor(1.0f, 0.83f, 0.42f, Opacity));
		}));
	SetLifeSpan(NumberLifetime);
}

void AMobaDamageNumber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Left = FMath::Clamp(GetLifeSpan() / NumberLifetime, 0.0f, 1.0f);
	const float PreviousLeft = FMath::Min(1.0f, Left + DeltaSeconds / NumberLifetime);
	AddActorWorldOffset(FVector(0.0, 0.0, NumberRiseDistance * (FMath::Square(PreviousLeft) - FMath::Square(Left))));
}

void AMobaDamageNumber::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	NumberWidget->SetSlateWidget(nullptr);
	Super::EndPlay(EndPlayReason);
}
