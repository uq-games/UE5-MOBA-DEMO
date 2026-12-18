#include "Presentation/MobaSlashArc.h"
#include "Presentation/MobaCuePalette.h"
#include "Presentation/MobaGCN_Armament.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FStrata
{
	FLinearColor Core, Main, Fringe;
};

FStrata Spectrum(AMobaSlashArc::ELight Light)
{
	using ELight = AMobaSlashArc::ELight;
	switch (Light)
	{
	case ELight::Glacier:
		return {{2.56f, 4.f, 4.31f}, {.014f, .96f, 2.57f}, {.002f, .055f, .27f}};
	case ELight::Amethyst:
		return {{2.5f, 2.98f, 5.5f}, {.66f, .025f, 2.1f}, {.105f, .001f, .21f}};
	case ELight::Tempest:
		return {{3.1f, 2.34f, .94f}, {.91f, .044f, 1.68f}, {.084f, .001f, .28f}};
	case ELight::Sun:
		return {{4.f, 3.35f, 1.48f}, {2.18f, .79f, .056f}, {.27f, .033f, .005f}};
	default:
		return {{4.6f, 2.8f, .68f}, {2.23f, .119f, .005f}, {.203f, .001f, .012f}};
	}
}
}

AMobaSlashArc::AMobaSlashArc()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Stroke"));
	SetRootComponent(Surface);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetGenerateOverlapEvents(false);
	Surface->SetCanEverAffectNavigation(false);
	Surface->SetReceivesDecals(false);
	Surface->SetCastShadow(false);
	Surface->bDisallowNanite = true;
}

bool AMobaSlashArc::CanRender(const AActor& Source)
{
	if (!IsValid(&Source) || Source.GetNetMode() == NM_DedicatedServer || Source.IsHidden() ||
	    !Source.GetWorld() || !Source.GetWorld()->IsGameWorld())
		return false;
	return !Source.FindComponentByClass<UMobaStatusTimeline>() || UMobaStatusTimeline::Visible(&Source);
}

AMobaSlashArc* AMobaSlashArc::Draw(AActor& Source, FName Name, FName Shape, FName Shade, ELight Light,
                                  FVector Center, FRotator Frame, FVector Size, float Lifetime, float Opacity, float Mode)
{
	if (!CanRender(Source) || Center.ContainsNaN() || Frame.ContainsNaN() || Size.ContainsNaN() || Lifetime <= 0)
		return nullptr;
	const auto* Palette = UMobaCuePalette::ForWorld(Source.GetWorld());
	auto* Mesh = Palette ? Palette->VolumeMeshes.FindRef(Shape).Get() : nullptr;
	auto* Material = Palette ? Palette->VolumeMaterials.FindRef(Shade).Get() : nullptr;
	if (!Mesh || !Material)
		return nullptr;
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.Owner = &Source;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Stroke = Source.GetWorld()->SpawnActor<AMobaSlashArc>(Center, Frame, Params);
	if (!Stroke)
		return nullptr;
	Stroke->Duration = Lifetime;
	Stroke->SetLifeSpan(Lifetime);
	Stroke->Tags.Add(Name);
	Stroke->InitialScale = Size;
	Stroke->SetActorScale3D(Size);
	Stroke->Surface->SetStaticMesh(Mesh);
	Stroke->Surface->ComponentTags.Add(Shape);
	auto* MID = Stroke->Surface->CreateDynamicMaterialInstance(0, Material);
	if (!MID)
	{
		Stroke->Destroy();
		return nullptr;
	}
	Stroke->Ink = MID;
	const auto Colors = Spectrum(Light);
	MID->SetVectorParameterValue("CoreColor", Colors.Core);
	MID->SetVectorParameterValue("MainColor", Colors.Main);
	MID->SetVectorParameterValue("EdgeColor", Colors.Fringe);
	MID->SetScalarParameterValue("Opacity", Opacity);
	MID->SetScalarParameterValue("Progress", 0);
	MID->SetScalarParameterValue("NoiseScale", Shape == "Whirl" ? 1.72f : 1.f);
	MID->SetScalarParameterValue(Shade == "Slash" ? TEXT("Rune") : TEXT("Mode"), Mode);
	return Stroke;
}

void AMobaSlashArc::Align(FVector Start, FVector End)
{
	const FVector Ray = End - Start;
	Surface->SetVisibility(Ray.SizeSquared() > 1.);
	SetActorLocationAndRotation(Start, Ray.Rotation());
	SetActorScale3D(FVector(FMath::Max(.001, Ray.Size() * .01), InitialScale.Y, InitialScale.Z));
}

void AMobaSlashArc::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const auto* Source = GetOwner();
	if (!Ink || !IsValid(Source) || !CanRender(*Source))
	{
		Destroy();
		return;
	}
	const float Age = FMath::Clamp(GetGameTimeSinceCreation() / Duration, 0.f, 1.f);
	Ink->SetScalarParameterValue("Progress", Age);
	switch (Motion)
	{
	case EMotion::Scanner:
		Align(Source->GetActorLocation(), BeamAnchor);
		break;
	case EMotion::Projectile:
		Align(BeamAnchor, Source->GetActorLocation());
		break;
	case EMotion::Eject:
		SetActorScale3D(InitialScale * (.13 + 1.17 * (1. - FMath::Square(1. - Age))));
		break;
	default:
		break;
	}
}

void AMobaSlashArc::Illuminate(AActor& Source, FVector Point, FVector Direction, ELight Light, float Scale)
{
	if (auto* FX = Draw(Source, "Sparks", "Fan", "Laser", Light, Point, Direction.Rotation(),
	                    FVector(Scale), .265f, 1.f, 1.f))
	{
		FX->Motion = EMotion::Eject;
		FX->SetActorScale3D(FVector(.22 * Scale));
	}
}

void AMobaSlashArc::DroneBeam(AActor& Source, FVector Point, float Strength)
{
	if (auto* FX = Draw(Source, "Lightning", "Ray", "Laser", ELight::Amethyst, Source.GetActorLocation(),
	                    FRotator::ZeroRotator, FVector(1.68), .274f, Strength))
	{
		FX->Motion = EMotion::Scanner;
		FX->BeamAnchor = Point;
		FX->Align(Source.GetActorLocation(), Point);
		Illuminate(Source, Point, Source.GetActorLocation() - Point, ELight::Tempest, .65f);
		Discharge(Source, Point, 67, ELight::Amethyst, .238f);
	}
}

AMobaSlashArc* AMobaSlashArc::Pulse(AActor& Shot)
{
	const auto* Owner = Shot.GetOwner();
	if (!IsValid(Owner) || !CanRender(*Owner))
		return nullptr;
	const auto* Focus = AMobaGCN_Armament::FindPart(*Owner, "HandGrip");
	const FVector Muzzle = Focus ? Focus->GetComponentLocation() + Focus->GetUpVector() * 83. :
	                             Owner->GetActorLocation() + FVector(0, 0, 27);
	auto* FX = Draw(Shot, "Pulse", "Ray", "Laser", ELight::Amethyst, Muzzle, FRotator::ZeroRotator,
	                FVector(1.35), .48f);
	if (FX)
	{
		FX->Motion = EMotion::Projectile;
		FX->BeamAnchor = Muzzle;
		FX->Align(Muzzle, Shot.GetActorLocation());
		Illuminate(*Shot.GetOwner(), Muzzle, Shot.GetActorForwardVector(), ELight::Tempest, .68f);
	}
	return FX;
}

void AMobaSlashArc::Discharge(AActor& Source, FVector Point, float Reach, ELight Light, float Duration)
{
	Draw(Source, "Discharge", "Array", "Sundial", Light, Point, FRotator::ZeroRotator,
	     FVector(Reach), Duration, .94f, 1.f);
}
