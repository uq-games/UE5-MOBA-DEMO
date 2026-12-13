#include "Presentation/MobaCombatCueSprite.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"

AMobaCombatCueSprite::AMobaCombatCueSprite()
{
	bAutoDestroyOnRemove = true;
	SpriteComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("CueSprite"));
	SetRootComponent(SpriteComponent);
	SpriteComponent->SetWidgetSpace(EWidgetSpace::Screen);
	SpriteComponent->SetDrawAtDesiredSize(true);
	SpriteComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpriteComponent->SetVisibility(false);
}

bool AMobaCombatCueSprite::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters&)
{
	if (!ShowSprite(Target))
	{
		FinishBurst();
		return false;
	}

	GetWorldTimerManager().SetTimer(FinishTimerHandle, this, &AMobaCombatCueSprite::FinishBurst,
		FMath::Max(BurstDuration, 0.05f), false);
	return true;
}

void AMobaCombatCueSprite::FinishBurst()
{
	ClearSprite();
	K2_EndGameplayCue();
}

bool AMobaCombatCueSprite::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters&)
{
	return ShowSprite(Target);
}

bool AMobaCombatCueSprite::OnRemove_Implementation(AActor*, const FGameplayCueParameters&)
{
	ClearSprite();
	return true;
}

bool AMobaCombatCueSprite::Recycle()
{
	ClearSprite();
	return Super::Recycle();
}

void AMobaCombatCueSprite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearSprite();
	Super::EndPlay(EndPlayReason);
}

bool AMobaCombatCueSprite::ShowSprite(AActor* Target)
{
	UWorld* World = GetWorld();
	if (!IsValid(Target) || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	ClearSprite();
	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(FVector(0.0, 0.0, Height));
	if (SpriteWidgetClass)
	{
		SpriteComponent->SetWidgetClass(SpriteWidgetClass);
		SpriteComponent->InitWidget();
		if (UUserWidget* Widget = SpriteComponent->GetUserWidgetObject())
		{
			Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			return false;
		}
	}
	else if (Sprite)
	{
		// Existing cues can still display their texture before a widget is assigned.
		SpriteImage = NewObject<UImage>(this);
		SpriteImage->SetBrushFromTexture(Sprite);
		SpriteImage->SetDesiredSizeOverride(SpriteSize);
		SpriteImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		SpriteComponent->SetSlateWidget(SpriteImage->TakeWidget());
	}
	else
	{
		return false;
	}

	SpriteComponent->SetVisibility(true);
	return true;
}

void AMobaCombatCueSprite::ClearSprite()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FinishTimerHandle);
	}
	if (IsValid(SpriteComponent))
	{
		SpriteComponent->SetVisibility(false);
		SpriteComponent->SetWidgetClass(nullptr);
		SpriteComponent->SetWidget(nullptr);
		SpriteComponent->SetSlateWidget(nullptr);
	}
	SpriteImage = nullptr;
}
