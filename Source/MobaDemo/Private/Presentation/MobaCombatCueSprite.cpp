#include "Presentation/MobaCombatCueSprite.h"
#include "CascadeFunctionLibrary.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "MobaGameplayTags.h"
#include "Particles/ParticleSystem.h"
#include "Presentation/MobaDamageNumber.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"

namespace
{
	struct FMobaCueBrush : FSlateBrush
	{
		FMobaCueBrush(UTexture2D* InTexture, FVector2D Size)
			: Texture(InTexture)
		{
			SetResourceObject(InTexture);
			SetImageSize(Size);
		}

		TStrongObjectPtr<UTexture2D> Texture;
	};
}

AMobaCombatCueSprite::AMobaCombatCueSprite()
{
	bAutoDestroyOnRemove = true;
	SpriteComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("CueSprite"));
	SetRootComponent(SpriteComponent);
	SpriteComponent->SetWidgetSpace(EWidgetSpace::Screen);
	SpriteComponent->SetDrawAtDesiredSize(true);
	SpriteComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpriteComponent->SetVisibility(false);
	static ConstructorHelpers::FObjectFinderOptional<UParticleSystem> SparkImpact(
		TEXT("/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Abilities/Primary/FX/P_Wukong_Impact.P_Wukong_Impact"));
	HitParticles = SparkImpact.Get();
}

bool AMobaCombatCueSprite::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_DedicatedServer && IsValid(Target)
		&& Parameters.MatchedTagName == MobaTags::GameplayCue_Combat_Hit
		&& FMath::IsFinite(Parameters.RawMagnitude) && Parameters.RawMagnitude > 0.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.ObjectFlags |= RF_Transient;
		const FVector Location = Target->GetActorLocation() + FVector(0.0, 0.0, 248.0);
		if (AMobaDamageNumber* Number = World->SpawnActor<AMobaDamageNumber>(Location, FRotator::ZeroRotator, Spawn))
		{
			Number->ShowDamage(Parameters.RawMagnitude);
		}
		if (HitParticles)
		{
			UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, HitParticles, Target->GetActorLocation() + FVector(0.0, 0.0, 36.0),
				Target->GetActorRotation(), FVector(0.55), true, EPSCPoolMethod::AutoRelease);
		}
	}
	if (!ShowSprite(Target, true))
	{
		K2_EndGameplayCue();
		return false;
	}

	GetWorldTimerManager().SetTimer(FinishTimerHandle, this, &AMobaCombatCueSprite::K2_EndGameplayCue,
		FMath::Max(BurstDuration, 0.05f), false);
	return true;
}

bool AMobaCombatCueSprite::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters&)
{
	return ShowSprite(Target, false);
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

bool AMobaCombatCueSprite::ShowSprite(AActor* Target, bool bBurst)
{
	UWorld* World = GetWorld();
	if (!IsValid(Target) || !Sprite || !World || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(FVector(0.0, 0.0, Height));
	const TSharedRef<FMobaCueBrush> Brush = MakeShared<FMobaCueBrush>(Sprite.Get(), SpriteSize);
	const float Lifetime = FMath::Max(BurstDuration, 0.05f);
	const double EndTime = World->GetTimeSeconds() + Lifetime;
	const TWeakObjectPtr<UWorld> CueWorld(World);
	SpriteComponent->SetSlateWidget(SNew(SImage)
		.Image_Lambda([Brush]() -> const FSlateBrush* { return &Brush.Get(); })
		.Visibility(EVisibility::HitTestInvisible)
		.ColorAndOpacity_Lambda([CueWorld, EndTime, Lifetime, bBurst]()
		{
			const UWorld* ActiveWorld = CueWorld.Get();
			if (!ActiveWorld)
			{
				return FSlateColor(FLinearColor::Transparent);
			}
			const float Opacity = bBurst
				? FMath::Clamp((EndTime - ActiveWorld->GetTimeSeconds()) / Lifetime, 0.0, 1.0)
				: 0.84 + 0.16 * FMath::Square(FMath::Sin((ActiveWorld->GetTimeSeconds() - EndTime) * 5.0));
			return FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, Opacity));
		}));
	SpriteComponent->SetVisibility(true);
	return true;
}

void AMobaCombatCueSprite::ClearSprite()
{
	if (IsValid(SpriteComponent))
	{
		SpriteComponent->SetVisibility(false);
		SpriteComponent->SetSlateWidget(nullptr);
	}
}
