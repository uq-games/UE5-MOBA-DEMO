#include "Presentation/MobaSkillImpact.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Presentation/MobaMoveFeedback.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float RingDuration = 0.52f;
	const FName TintParameter(TEXT("Tint"));
	const FName StrengthParameter(TEXT("Strength"));
}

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

	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> Ring(
		TEXT("/Game/Blueprints/Player/M_MobaMoveFeedback.M_MobaMoveFeedback"));
	static ConstructorHelpers::FObjectFinderOptional<UParticleSystem> Burst(
		TEXT("/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Abilities/DoubleJump/FX/p_GroundSlam_StaffImpact.p_GroundSlam_StaffImpact"));
	ImpactRing->SetDecalMaterial(Ring.Get());
	ImpactParticles->SetTemplate(Burst.Get());
}

void AMobaSkillImpact::PlayImpact(float Radius, bool bHostile)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || Radius <= 0.0f)
	{
		Destroy();
		return;
	}

	RingMaterial = ImpactRing->CreateDynamicMaterialInstance();
	if (RingMaterial)
	{
		ImpactRing->DecalSize = AMobaMoveFeedback::GetRingProjectionSize(Radius, 75.0f);
		RingMaterial->SetVectorParameterValue(TintParameter,
			bHostile ? FLinearColor(1.0f, 0.23f, 0.12f) : FLinearColor(0.16f, 0.78f, 1.0f));
		RingMaterial->SetScalarParameterValue(StrengthParameter, 1.0f);
		ImpactRing->SetVisibility(true);
		ImpactRing->MarkRenderStateDirty();
		SetActorTickEnabled(true);
	}
	if (ImpactParticles->Template)
	{
		ImpactParticles->SetRelativeScale3D(FVector(FMath::Clamp(Radius / 360.0f, 0.3f, 2.0f)));
		ImpactParticles->Activate(true);
	}
	SetLifeSpan(0.95f);
}

void AMobaSkillImpact::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ImpactElapsed += DeltaSeconds;
	const float Remaining = 1.0f - FMath::Clamp(ImpactElapsed / RingDuration, 0.0f, 1.0f);
	RingMaterial->SetScalarParameterValue(StrengthParameter, FMath::Square(Remaining));
	if (Remaining <= 0.0f)
	{
		ImpactRing->SetVisibility(false);
		SetActorTickEnabled(false);
	}
}
