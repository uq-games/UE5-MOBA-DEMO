#include "Presentation/MobaSkillImpact.h"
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

void AMobaSkillImpact::PlayImpact(float Radius, bool bHostile)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(Radius) || Radius <= 0.0f)
	{
		Destroy();
		return;
	}

	ImpactElapsed = 0.0f;
	if (RingMaterial)
	{
		ImpactRing->SetDecalMaterial(RingMaterial);
	}
	DynamicRingMaterial = ImpactRing->CreateDynamicMaterialInstance();
	if (DynamicRingMaterial)
	{
		const double HalfExtent = Radius / FMath::Max(OuterRadiusFraction, 0.01f);
		ImpactRing->DecalSize = FVector(DecalDepth, HalfExtent, HalfExtent);
		DynamicRingMaterial->SetVectorParameterValue(TintParameter, bHostile ? HostileTint : FriendlyTint);
		DynamicRingMaterial->SetScalarParameterValue(StrengthParameter, 1.0f);
		ImpactRing->SetVisibility(true);
		ImpactRing->MarkRenderStateDirty();
		SetActorTickEnabled(true);
	}
	if (ImpactParticleTemplate)
	{
		ImpactParticles->SetTemplate(ImpactParticleTemplate);
	}
	if (ImpactParticles->Template)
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
