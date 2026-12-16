#include "Hero/LiuEr/MobaGoldenStaffActor.h"
#include "Components/StaticMeshComponent.h"
#include "Presentation/MobaStatusTimeline.h"

AMobaGoldenStaffActor::AMobaGoldenStaffActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Origin"));
	PrimaryActorTick.bCanEverTick = true;
}
void AMobaGoldenStaffActor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer || !StaffMesh)
	{
		Destroy();
		return;
	}
	if (bSupport)
		SetActorTickEnabled(false);
	else
		SetLifeSpan(1.8f);
	// One closed mesh with baked normals. Keep the ground pivot and 644 cm foot datum.
	auto* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(StaffMesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->SetReceivesDecals(false);
	Mesh->RegisterComponent();
	SetActorScale3D(FVector(.6, .6, .01));
}
void AMobaGoldenStaffActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float T = GetGameTimeSinceCreation();
	const float Rise = FMath::SmoothStep(0.f, .145f, T);
	const float Fade = 1 - FMath::SmoothStep(1.35f, 1.79f, T);
	const float Width = (.65f + .35f * Rise + .16f * FMath::Exp(-6 * T) * FMath::Sin(T * 30)) * Fade;
	SetActorHiddenInGame(!UMobaStatusTimeline::Visible(GetOwner()));
	SetActorScale3D(FVector(Width, Width, (Rise + .05f * FMath::Sin(T * 25) * FMath::Exp(-4 * T)) * Fade));
	SetActorRotation(FRotator(0, T * 40, 0));
}
