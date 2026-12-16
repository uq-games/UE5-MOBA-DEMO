#include "Hero/LiuEr/MobaGoldenStaffActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/MobaStatusTimeline.h"

AMobaGoldenStaffActor::AMobaGoldenStaffActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Origin"));
	PrimaryActorTick.bCanEverTick = true;
}
void AMobaGoldenStaffActor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer || !Panel || !Lacquer || !Gold)
	{
		Destroy();
		return;
	}
	if (bSupport)
		SetActorTickEnabled(false);
	else
		SetLifeSpan(1.8f);
	// Faceted lacquer shaft, flared caps and staggered gilded inscriptions. Two draw batches.
	for (int32 Layer = 0; Layer < 2; ++Layer)
	{
		auto* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Panel);
		Mesh->SetMaterial(0, Layer ? Gold : Lacquer);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetReceivesDecals(false);
		Mesh->RegisterComponent();
		if (Layer)
		{
			// Close the top of the twelve-sided rim for the overhead camera.
			// Stagger the overlapping spans slightly to avoid coplanar faces.
			for (int32 Span = 0; Span < 6; ++Span)
				Mesh->AddInstance(FTransform(FRotator(0, Span * 30, 0).Quaternion(),
				                             FVector(0, 0, 638 + Span * .2), FVector(.86, .24, .05)));
		}
		for (int I = 0; I < 12; ++I)
		{
			const FRotator Angle(0, I * 30, 0);
			auto Face = [&](float R, float W, float Z, float H, float Tilt = 0.f) {
				Mesh->AddInstance(FTransform((Angle + FRotator(0, 0, Tilt)).Quaternion(),
				                             Angle.Vector() * R + FVector(0, 0, Z), FVector(.07, W * .01, H * .01)));
			};
			if (!Layer)
				Face(39, 23, 320, 648);
			else
			{
				for (float Z : {24.f, 616.f})
				{
					Face(44, 26, Z, 54);
					Face(48, 28, Z, 13);
				}
				for (float Z : {62.f, 83.f, 557.f, 578.f})
					Face(43, 25, Z, 9);
				for (int J = 0; J < 6; ++J)
					Face(40, 6, 130 + J * 75, 43, (I + J) % 2 ? 24 : -24);
			}
		}
	}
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
