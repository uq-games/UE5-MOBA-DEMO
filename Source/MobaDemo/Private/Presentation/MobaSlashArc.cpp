#include "Presentation/MobaSlashArc.h"
#include "Presentation/MobaCuePalette.h"
#include "Character/MobaHeroCharacter.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaGCN_Armament.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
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
		return {{1.8f, 3.55f, 4.31f}, {.002f, .69f, 2.12f}, {.001f, .029f, .19f}};
	case ELight::Amethyst:
		return {{2.5f, 2.98f, 5.5f}, {.66f, .025f, 2.1f}, {.105f, .001f, .21f}};
	case ELight::Tempest:
		return {{3.1f, 2.34f, .94f}, {.91f, .044f, 1.68f}, {.084f, .001f, .28f}};
	case ELight::Sun:
		return {{4.f, 3.35f, 1.48f}, {2.18f, .79f, .056f}, {.27f, .033f, .005f}};
	default:
		return {{4.2f, 2.35f, .53f}, {2.05f, .103f, .003f}, {.079f, .001f, .012f}};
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
	{
		// A homing shot is spawned at the capsule. Its first few server samples
		// may still be *behind* the emitting jewel. Blend by travelled distance
		// so the streak never retreats between network updates.
		const FVector Position = Source->GetActorLocation();
		const double Span = FMath::Max(360., 1.91 * FVector::Dist(BeamOrigin, BeamAnchor));
		const double Progress = FVector::Dist(BeamOrigin, Position) / Span;
		const auto Bias = (BeamAnchor - BeamOrigin) * (1. - FMath::SmoothStep(0., 1., Progress));
		Align(BeamAnchor, Position + Bias);
		break;
	}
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
		FX->SetActorScale3D(FVector(.37 * Scale));
	}
}

void AMobaSlashArc::Hit(AActor& Target, const AActor* InstigatorActor, bool bHeavy)
{
	if (!CanRender(Target))
		return;
	const bool bVisible = IsValid(InstigatorActor) && CanRender(*InstigatorActor);
	const auto* Hero = bVisible ? Cast<AMobaHeroCharacter>(InstigatorActor) : nullptr;
	const auto* Fighter = bVisible ? Cast<IMobaCombatUnitInterface>(InstigatorActor) : nullptr;
	const bool bSummon = Fighter && Fighter->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Summon);
	if (!Hero && !bSummon && !bHeavy && !Target.IsA<AMobaHeroCharacter>())
		return;

	// Never reveal a concealed attacker's bearing through hit feedback.
	FVector Incoming = bVisible ? Target.GetActorLocation() - InstigatorActor->GetActorLocation() :
	                              -Target.GetActorForwardVector();
	Incoming = Incoming.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const auto Style = Hero ? Hero->GetWeaponCue() : FGameplayTag();
	const auto* Pawn = bVisible ? Cast<AMobaCharacterBase>(InstigatorActor) : nullptr;
	ELight Light = Pawn && Pawn->GetTeamTag() == MobaTags::Team_Blue ? ELight::Glacier : ELight::Sun;
	if (Style == MobaTags::GameplayCue_Weapon_Cinder)
		Light = ELight::Cinder;
	else if (Style == MobaTags::GameplayCue_Weapon_Fate)
		Light = ELight::Glacier;
	else if (Style == MobaTags::GameplayCue_Weapon_Scepter || bSummon)
		Light = ELight::Amethyst;

	const float Size = (Hero ? 1.f : bSummon ? .61f : .47f) * (bHeavy ? 1.45f : 1.f);
	const FVector Impact = Target.GetActorLocation() + FVector(0, 0, 36) - Incoming * 43;
	// Project the incident direction into the view plane so the cross remains legible
	// even when the attacker approaches along the camera axis.
	const auto* View = Target.GetWorld()->GetFirstPlayerController();
	const auto* Camera = View ? View->PlayerCameraManager.Get() : nullptr;
	const FVector Normal = Camera ? -Camera->GetCameraRotation().Vector() : FVector::UpVector;
	const auto Slant = FRotationMatrix::MakeFromZX(Normal, Incoming).Rotator();
	Draw(Target, bHeavy ? "HeavyHit" : "Hit", "Array", "Cross", Light, Impact + Normal * 42, Slant, FVector(124 * Size),
	     .175f, 1.f, bHeavy ? 1.f : 0.f);
	Illuminate(Target, Impact, Incoming + FVector(0, 0, .36), Light, Size);
	if (bHeavy)
		Draw(Target, "Shock", "Array", "Sundial", ELight::Sun, Impact, FRotator::ZeroRotator,
		     FVector(118 * Size), .28f, .72f, 1.f);
}

void AMobaSlashArc::DroneBeam(AActor& Source, FVector Point, float Strength)
{
	if (auto* FX = Draw(Source, "Lightning", "Ray", "Laser", ELight::Amethyst, Source.GetActorLocation(),
	                    FRotator::ZeroRotator, FVector(2.08), .274f, Strength))
	{
		FX->Motion = EMotion::Scanner;
		FX->BeamAnchor = Point;
		FX->Align(Source.GetActorLocation(), Point);
		Illuminate(Source, Point, Source.GetActorLocation() - Point, ELight::Tempest, .91f);
		Discharge(Source, Point, 67, ELight::Amethyst, .238f);
	}
}

AMobaSlashArc* AMobaSlashArc::Pulse(AActor& Shot)
{
	const auto* Owner = Shot.GetOwner();
	if (!IsValid(Owner) || !CanRender(*Owner))
		return nullptr;
	const auto* Focus = AMobaGCN_Armament::FindPart(*Owner, "FocusCrystal");
	const FVector Muzzle = Focus ? Focus->GetComponentLocation() :
	                             Owner->GetActorLocation() + FVector(0, 0, 27);
	auto* FX = Draw(Shot, "Pulse", "Ray", "Laser", ELight::Amethyst, Muzzle, FRotator::ZeroRotator,
	                FVector(2.1), 2.5f, 1.f, 3.f);
	if (FX)
	{
		FX->Motion = EMotion::Projectile;
		FX->BeamAnchor = Muzzle;
		FX->BeamOrigin = Shot.GetActorLocation();
		FX->Align(Muzzle, Muzzle);
		Illuminate(*Shot.GetOwner(), Muzzle, Shot.GetActorForwardVector(), ELight::Tempest, 1.12f);
	}
	return FX;
}

void AMobaSlashArc::Discharge(AActor& Source, FVector Point, float Reach, ELight Light, float Duration)
{
	Draw(Source, "Discharge", "Array", "Sundial", Light, Point, FRotator::ZeroRotator,
	     FVector(Reach), Duration, .83f, 1.f);
}
