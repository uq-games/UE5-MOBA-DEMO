#include "Presentation/MobaSkillImpact.h"
#include "Presentation/MobaCuePalette.h"
#include "MobaGameplayTags.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"

AMobaSkillImpact::AMobaSkillImpact()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ImpactRoot")));

	ImpactRing = CreateDefaultSubobject<UDecalComponent>(TEXT("ImpactRing"));
	ImpactRing->SetupAttachment(RootComponent);
	ImpactRing->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
	ImpactRing->SetSortOrder(4);
	ImpactRing->SetFadeScreenSize(0.001f);
	ImpactRing->SetVisibility(false);

	ImpactParticles = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("ImpactParticles"));
	ImpactParticles->SetupAttachment(RootComponent);
	ImpactParticles->SetAutoActivate(false);
}

void AMobaSkillImpact::PlayImpact(float Radius, bool bHostile, FGameplayTag Cue, bool bEmpowered)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(Radius) || Radius <= 0.0f)
	{
		Destroy();
		return;
	}

	ImpactElapsed = 0.0f;
	const auto* Palette = UMobaCuePalette::ForWorld(World);
	const auto* Style = Palette ? Palette->Styles.Find(Cue) : nullptr;
	const bool bStyled = Style && Style->Ground;
	const auto Tint = bHostile ? HostileTint : FriendlyTint;
	if (bStyled)
	{
		RingDuration = FMath::Max(Style->Seconds, .05f);
		ImpactLifeSpan = FMath::Max(ImpactLifeSpan, RingDuration + .05f);
		ImpactRing->SetDecalMaterial(Style->Ground);
		const float Scale = Style->ParticleScale * (bEmpowered ? 1.35f : 1.f);
		// The blue ground outline shows the range. The weapon owns the sweep.
		if (Cue != MobaTags::GameplayCue_Hainuo_Sweep)
			Palette->Emit(*this, Style->BurstParticle, Style->ParticleOffset, Scale);
		for (auto& Particle : Style->Layers)
			Palette->Emit(*this, Particle, Style->ParticleOffset, Scale);
		if (bEmpowered)
			Palette->Emit(*this, Style->ExitParticle, Style->ParticleOffset, Scale);
	}
	else if (RingMaterial)
		ImpactRing->SetDecalMaterial(RingMaterial);
	DynamicRingMaterial = ImpactRing->CreateDynamicMaterialInstance();
	if (DynamicRingMaterial)
	{
		const double HalfExtent = Radius / (bStyled ? .96f : FMath::Max(OuterRadiusFraction, 0.01f));
		ImpactRing->DecalSize = FVector(DecalDepth, HalfExtent, HalfExtent);
		if (bStyled && Cue == MobaTags::GameplayCue_LiuEr_Rush)
		{
			// Decal local Z projects along the dash. Include the 150 cm capsule end caps.
			ImpactRing->DecalSize = FVector(DecalDepth, 150.f / .96f, (Radius + 150.f) / .96f);
			DynamicRingMaterial->SetScalarParameterValue(TEXT("Aspect"), (Radius + 150.f) / 150.f);
		}
		if (bStyled && (Cue == MobaTags::GameplayCue_LiuEr_Cleave || Cue == MobaTags::GameplayCue_LiuEr_Finisher))
			ImpactRing->DecalSize.Y *= Cue == MobaTags::GameplayCue_LiuEr_Cleave ? .64f : .36f;
		if (bStyled)
			Style->Apply(*DynamicRingMaterial, bHostile, World->GetTimeSeconds());
		else
			DynamicRingMaterial->SetVectorParameterValue(TintParameter, Tint);
		DynamicRingMaterial->SetScalarParameterValue(StrengthParameter, 1.0f);
		ImpactRing->SetVisibility(true);
		ImpactRing->MarkRenderStateDirty();
		SetActorTickEnabled(true);
	}
	if (!bStyled && ImpactParticleTemplate)
	{
		ImpactParticles->SetTemplate(ImpactParticleTemplate);
	}
	if (!bStyled && ImpactParticles->Template)
	{
		ImpactParticles->SetRelativeScale3D(FVector(FMath::Clamp(Radius / FMath::Max(ParticleReferenceRadius, 0.01f), 0.3f, 2.0f)));
		ImpactParticles->Activate(true);
	}
	SetLifeSpan(FMath::Max(ImpactLifeSpan, 0.01f));
}

void AMobaSkillImpact::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ImpactElapsed += DeltaSeconds;
	const float Remaining = 1.0f - FMath::Clamp(ImpactElapsed / FMath::Max(RingDuration, 0.01f), 0.0f, 1.0f);
	DynamicRingMaterial->SetScalarParameterValue(StrengthParameter, FMath::Square(Remaining));
	if (Remaining <= 0.0f)
	{
		ImpactRing->SetVisibility(false);
		SetActorTickEnabled(false);
	}
}
