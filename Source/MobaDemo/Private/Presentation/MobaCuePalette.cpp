#include "Presentation/MobaCuePalette.h"
#include "Components/StaticMeshComponent.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/MobaGameState.h"
#include "Materials/MaterialInstanceDynamic.h"

// The drone and beacon are replicated actors with purely cosmetic lifetime effects.
// Minimal GE cues skip the owner. Use actor relevance as the lifetime on every viewer
// so the owner sees the same cue and re-entering vision recreates it without a new RPC.
void UMobaCuePalette::DisplayActorCue(UAbilitySystemComponent* ASC, const UGameplayEffect* Cosmetic, bool bActive)
{
	if (!IsValid(ASC) || !Cosmetic || !ASC->GetWorld() || ASC->GetWorld()->GetNetMode() == NM_DedicatedServer)
		return;
	const auto Event = bActive ? EGameplayCueEvent::WhileActive : EGameplayCueEvent::Removed;
	for (const auto& Cue : Cosmetic->GameplayCues)
		for (const FGameplayTag& Tag : Cue.GameplayCueTags)
			ASC->InvokeGameplayCueEvent(Tag, Event, ASC->MakeEffectContext());
}

const UMobaCuePalette* UMobaCuePalette::ForWorld(const UWorld* World)
{
	const auto* State = World && World->GetNetMode() != NM_DedicatedServer ? World->GetGameState<AMobaGameState>() : nullptr;
	return State ? State->CombatEffects.Get() : nullptr;
}

UStaticMeshComponent* UMobaCuePalette::AddRibbon(AActor& Owner, const FMobaCueStyle& Style, float Radius,
	float BaseZ, FLinearColor Tint, bool bBurst) const
{
	if (!Shell || !Style.Ribbon || Style.Height <= 0 || !Owner.GetRootComponent() || Owner.GetNetMode() == NM_DedicatedServer)
		return nullptr;
	const float Width = Radius * Style.RimScale;
	const auto Extent = Shell->GetBounds().BoxExtent;
	if (Width <= 0 || Extent.GetMin() <= 0)
		return nullptr;
	auto* Material = UMaterialInstanceDynamic::Create(Style.Ribbon, &Owner);
	if (!Material)
		return nullptr;
	Material->SetVectorParameterValue(TEXT("Tint"), Tint);
	Material->SetScalarParameterValue(TEXT("Born"), Owner.GetWorld()->GetTimeSeconds());
	Material->SetScalarParameterValue(TEXT("Height"), Style.Height);
	Material->SetScalarParameterValue(TEXT("Seconds"), Style.Seconds);
	Material->SetScalarParameterValue(TEXT("Burst"), bBurst ? 1.f : 0.f);

	auto* Band = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
	Band->SetCanEverAffectNavigation(false);
	Band->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Band->SetGenerateOverlapEvents(false);
	Band->SetCastShadow(false);
	Band->SetReceivesDecals(false);
	Band->SetStaticMesh(Shell);
	Band->SetMaterial(0, Material);
	Band->SetupAttachment(Owner.GetRootComponent());
	Band->SetRelativeLocation(FVector(0, 0, BaseZ + Style.Height * .5f));
	Band->SetRelativeScale3D(FVector(Width, Width, Style.Height * .5f) / Extent);
	Band->RegisterComponent();
	return Band;
}
