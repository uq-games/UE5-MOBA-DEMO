#include "Presentation/MobaCuePalette.h"
#include "Materials/MaterialInterface.h"
#include "MobaGameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Engine/StaticMesh.h"
#include "CascadeFunctionLibrary.h"
#include "PSOPrecache.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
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

#if WITH_EDITOR
void UMobaCuePalette::PrepareHitDecals() const
{
	// PIE can defer compilation until the first draw, which projects the default
	// grid instead of the impact/slow ring. Resolve the two palette parents once
	// before play, never in the hit path. Cooked builds ship their shader maps.
	const FGameplayTag Hits[] = {MobaTags::GameplayCue_LiuEr_Strike, MobaTags::GameplayCue_LiuEr_Sunk,
	                             MobaTags::GameplayCue_Utility_Recovery};
	for (const FGameplayTag& Tag : Hits)
	{
		const FMobaCueStyle* Style = Styles.Find(Tag);
		UMaterialInterface* Ground = Style ? Style->Ground.Get() : nullptr;
		if (Ground && !Ground->IsComplete())
		{
			const double Start = FPlatformTime::Seconds();
			Ground->EnsureIsComplete();
			UE_LOG(LogTemp, Verbose, TEXT("Prepared combat decal %s ready=%d in %.2f ms"),
			       *Ground->GetName(), Ground->IsComplete(), (FPlatformTime::Seconds() - Start) * 1000.);
		}
	}
}
#endif

void FMobaCueStyle::Apply(UMaterialInstanceDynamic& Material, bool bHostile, float Start) const
{
	Material.SetVectorParameterValue(TEXT("DarkRimColor"), bHostile ? FLinearColor(.14f,.01f,.03f) : DarkRimColor);
	Material.SetVectorParameterValue(TEXT("PrimaryColor"), PrimaryColor);
	Material.SetVectorParameterValue(TEXT("CoreColor"), CoreColor);
	Material.SetScalarParameterValue(TEXT("Birth"), Start);
	Material.SetScalarParameterValue(TEXT("Span"), Seconds);
}

void UMobaCuePalette::BurstAt(const AActor& Source, UParticleSystem* Particle, FVector Location, FRotator Rotation,
                               FVector Scale)
{
	if (!IsValid(Particle) || !Source.GetWorld() || Source.GetNetMode() == NM_DedicatedServer)
		return;

	// In 5.9 Cascade pool reclaim unregisters the primitive, clearing its PSO state. The FX component
	// keeps its own "already requested" flag across reuse, so the next proxy can hit an engine ensure.
	// Keep precaching enabled and let just these one-shots auto-destroy on affected renderers.
	const auto Pool = IsComponentPSOPrecachingEnabled() ? EPSCPoolMethod::None : EPSCPoolMethod::AutoRelease;
	UCascadeFunctionLibrary::SpawnEmitterAtLocation(&Source, Particle, Location, Rotation, Scale, true, Pool);
}

UParticleSystemComponent* UMobaCuePalette::Emit(AActor& Owner, UParticleSystem* Particle, FVector Offset,
	float Scale, USceneComponent* Parent, FName Socket)
{
	if (!Particle || Owner.GetNetMode() == NM_DedicatedServer || !Owner.GetRootComponent()) return nullptr;
	auto* FX = NewObject<UParticleSystemComponent>(&Owner, NAME_None, RF_Transient);
	FX->SetAutoActivate(false);
	FX->SetCanEverAffectNavigation(false);
	FX->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FX->SetCastShadow(false);
	FX->SetupAttachment(Parent ? Parent : Owner.GetRootComponent(), Socket);
	FX->SetRelativeLocation(Offset);
	FX->SetRelativeScale3D(FVector(Scale));
	FX->SetTemplate(Particle);
	FX->RegisterComponent();
	FX->ActivateSystem(true);
	return FX;
}

UStaticMeshComponent* UMobaCuePalette::AddAccent(AActor& Owner, const FMobaCueStyle& Style, float Radius, float Z)
{
	if (!Style.AccentMesh || !Style.AccentMeshMaterial || Owner.GetNetMode() == NM_DedicatedServer)
		return nullptr;
	auto* Ring = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
	Ring->SetCanEverAffectNavigation(false);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetGenerateOverlapEvents(false);
	Ring->SetCastShadow(false);
	Ring->SetReceivesDecals(false);
	Ring->SetStaticMesh(Style.AccentMesh);
	for (int32 i = 0; i < Ring->GetNumMaterials(); ++i)
		Ring->SetMaterial(i, Style.AccentMeshMaterial);
	Ring->SetupAttachment(Owner.GetRootComponent());
	Ring->SetRelativeLocation(FVector(0, 0, Z + 66));
	Ring->SetRelativeScale3D(FVector(Radius / FMath::Max(1., Style.AccentMesh->GetBounds().BoxExtent.GetMax())));
	Ring->RegisterComponent();
	return Ring;
}

UMaterialBillboardComponent* UMobaCuePalette::AddGlyph(AActor& Owner, FName Label, int32 Kind, FVector2D HalfSize) const
{
	if (!OverheadMaterial || Owner.GetNetMode() == NM_DedicatedServer || !Owner.GetRootComponent())
		return nullptr;
	auto* Plane = NewObject<UMaterialBillboardComponent>(&Owner, NAME_None, RF_Transient);
	Plane->SetupAttachment(Owner.GetRootComponent());
	Plane->SetCanEverAffectNavigation(false);
	Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plane->SetCastShadow(false);
	Plane->SetAbsolute(false, true, true);
	Plane->ComponentTags.Add(Label);
	auto* Ink = UMaterialInstanceDynamic::Create(OverheadMaterial, Plane);
	Ink->SetScalarParameterValue(TEXT("GlyphKind"), Kind);
	// MaterialBillboard maps BaseSizeX to camera up and BaseSizeY to camera right.
	Plane->AddElement(Ink, nullptr, false, HalfSize.Y, HalfSize.X, nullptr);
	Plane->RegisterComponent();
	return Plane;
}
