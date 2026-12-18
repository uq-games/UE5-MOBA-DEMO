#include "Presentation/MobaSlashArc.h"
#include "Presentation/MobaCuePalette.h"
#include "Presentation/MobaGCN_Armament.h"
#include "MobaGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Components/StaticMeshComponent.h"

void AMobaSlashArc::Contact(AActor& Source, const UAnimMontage* Clip)
{
	if (!Clip || !CanRender(Source))
		return;
	const auto* Palette = UMobaCuePalette::ForWorld(Source.GetWorld());
	const FName Name = Palette ? Palette->MotionCues.FindRef(Clip->GetFName()) : NAME_None;
	if (Name.IsNone())
		return;
	if (Name == "CastStar" || Name == "Launch")
	{
		const bool bStar = Name == "CastStar";
		const auto* Focus = AMobaGCN_Armament::FindPart(Source, "FocusCrystal");
		if (!Focus || !Focus->IsVisible())
			return;
		const auto Forward = Source.GetActorForwardVector();
		const auto Muzzle = Focus->GetComponentLocation();
		const auto Shade = bStar ? ELight::Glacier : ELight::Tempest;
		const auto Frame = FRotationMatrix::MakeFromZ(Forward).Rotator();
		Draw(Source, Name, "Array", "Sundial", Shade, Muzzle, Frame, FVector(bStar ? 104. : 79.),
		     .36f, 1.f, bStar ? 0.f : 3.f);
		Illuminate(Source, Muzzle, Forward, bStar ? ELight::Sun : ELight::Tempest, 1.24f);
		return;
	}
	Slash(Source, Name);
}

void AMobaSlashArc::Slash(AActor& Source, FName Name)
{
	// The three planes follow the moving pole end at t0 +/- 78 ms of the 150 Hz clips.
	const bool bTime = Name == "Clockwise" || Name == "Return" || Name == "Equinox";
	const bool bVertical = Name == "Leap" || Name == "Vault";
	const bool bHeavy = Name == "Rising";
	const bool bReverse = Name == "Forehand" || Name == "Rising" || Name == "Return";
	const bool bFull = bTime || bHeavy;
	const FName Mesh = bVertical ? "Skyfall" : bFull ? "Whirl" : "Crescent";
	const auto Color = bTime ? ELight::Glacier : ELight::Cinder;
	const auto Forward = Source.GetActorForwardVector();
	FVector Center = Source.GetActorLocation();
	const float Life = bVertical ? .343f : bFull ? .327f : .263f;
	float Radius = bFull ? (Name == "Equinox" ? 320.f : 282.f) : 223.f;
	float Roll = bTime ? -8 : bHeavy ? 14 : bReverse ? -13 : 21;
	const float Yaw = Source.GetActorRotation().Yaw;
	if (bVertical)
	{
		Radius = Name == "Vault" ? 305.f : 288.f;
		Center += Forward * 45 - FVector(0, 0, 64);
		Roll = 88;
	}
	else if (bTime)
		Center.Z += 4;
	else
		Center.Z += bHeavy ? 20 : 26;
	const float Side = bReverse ? -1.f : 1.f;
	const auto Frame = FRotator(bVertical ? 12.f : -4.f, Yaw, Roll);
	const auto Scale = FVector(Radius, Radius * Side, Radius) * .01;
	Draw(Source, Name, Mesh, "Slash", Color, Center, Frame, Scale, Life, bVertical ? .89f : 1.f, bTime ? 2.f : 0.f);
	if (bFull || bVertical)
	{
		const FRotator Echo(Frame.Pitch + 5, Yaw + (bVertical ? 14 : -25) * Side,
		                    bVertical && Name == "Vault" ? 46 : Roll - 9);
		Draw(Source, "Chasing", Mesh, "Slash", ELight::Sun, Center + FVector(0, 0, 7),
		     Echo, Scale * (bTime ? .89 : .81), Life * 1.14f, bTime ? .72f : .38f, bTime ? 1.f : 0.f);
	}
	const FVector Tangent = Frame.RotateVector(FVector(0, Side, .13));
	Illuminate(Source, Center + Forward * Radius * .74, Tangent, bTime ? ELight::Glacier : ELight::Sun, bTime ? .85f : 1.02f);
}

void AMobaSlashArc::Ground(AActor& Source, const FGameplayTag& Tag, FVector Foot, FRotator Aim, float Radius)
{
	using namespace MobaTags;
	const FVector Base = Foot + FVector(0, 0, 5);
	if (Tag == GameplayCue_LiuEr_Cleave || (Tag == GameplayCue_LiuEr_Slam && Radius < 420))
	{
		const bool bSlam = Tag == GameplayCue_LiuEr_Slam;
		const FRotator Frame(0, Aim.Yaw, 90);
		Draw(Source, "Cleave", "Skyfall", "Slash", ELight::Cinder, Base + FVector(0, 0, 26),
		     FRotator(90, Aim.Yaw, 90), FVector(bSlam ? .86 : 1.39, Radius * .011, 1.07), .329f, bSlam ? .63f : .96f);
		if (!bSlam)
		{
			// Fanning out from the centreline keeps both shoulders of the ridge visible.
			Draw(Source, "Heat", "Crescent", "Slash", ELight::Cinder, Base + FVector(0, 0, 14),
			     Aim, FVector(Radius * .01, 1.28, .63), .35f, .81f);
		}
		if (bSlam)
		{
			Draw(Source, "Cross", "Skyfall", "Slash", ELight::Sun, Base, Frame, FVector(1.91), .319f, .72f);
			Discharge(Source, Base, Radius * 1.15f, ELight::Sun, .37f);
		}
		Illuminate(Source, Base, Aim.Vector() + FVector(0, 0, .68), ELight::Sun, 1.39f);
	}
	else if (Tag == GameplayCue_LiuEr_Finisher || Tag == GameplayCue_LiuEr_Slam)
	{
		const bool bPillar = Tag == GameplayCue_LiuEr_Slam;
		Discharge(Source, Base, Radius * 1.13f, ELight::Sun, bPillar ? .71f : .395f);
		Draw(Source, "Faults", "Array", "Sundial", ELight::Cinder, Base, Aim, FVector(Radius),
		     bPillar ? 1.14f : .45f, bPillar ? 1.f : .78f, 2.f);
		if (bPillar)
		{
			Illuminate(Source, Base, FVector::UpVector, ELight::Sun, 3.14f);
			Draw(Source, "Corona", "Whirl", "Slash", ELight::Cinder, Base + FVector(0, 0, 21),
			     Aim, FVector(Radius * .0097), .644f, .73f);
		}
	}
	// The EM wave originates at the release, after the singularity contracts.
}
