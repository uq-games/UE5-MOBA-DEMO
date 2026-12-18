#include "Presentation/MobaAfterimage.h"
#include "Presentation/MobaCuePalette.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaHeroCharacter.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MobaGameplayTags.h"

void FMobaTrail::Sample(AMobaHeroCharacter& Hero)
{
	const auto* Mesh = Hero.GetMesh();
	const auto* Anim = Mesh->GetAnimInstance();
	const auto* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const auto* Palette = Montage ? UMobaCuePalette::ForWorld(Hero.GetWorld()) : nullptr;
	const auto* Window = Palette ? Palette->TravelWindows.Find(Montage->GetFName()) : nullptr;
	const FVector Location = Mesh->GetComponentLocation();
	if (!Window)
	{
		Motion = NAME_None;
		Previous = Location;
		return;
	}
	const float Position = Anim->Montage_GetPosition(Montage);
	if (Motion != Montage->GetFName() || Position < Clock - .08f)
	{
		Count = 0;
		Motion = Montage->GetFName();
		Previous = Location;
		Clock = 0;
	}
	const double Start = Window->X;
	const double Duration = Window->Y;
	if (Position < Start)
		Previous = Location;
	else if (Count < 3 && Position <= Start + Duration + .08)
	{
		const double Distance = FVector::Distance(Previous, Location);
		// Network smoothing may deliver several frames of travel at once. Keep
		// the first silhouette behind the carrier and spread out later samples.
		if (Distance > 900.)
			Count = 3;
		while (Count < 3 && Position >= Start + Duration * (.043 + .246 * Count) &&
		       FVector::DistSquared(Previous, Location) > FMath::Square(22.))
		{
			const auto Fraction = Count == 0 ? 0. : Count == 1 ? .27 : .46;
			AMobaAfterimage::Leave(Hero, FMath::Lerp(Previous, Location, Fraction));
			Previous = FMath::Lerp(Previous, Location, .66);
			++Count;
		}
	}
	Clock = Position;
}

AMobaAfterimage::AMobaAfterimage()
{
	PrimaryActorTick.bCanEverTick = true;
	Silhouette = CreateDefaultSubobject<UPoseableMeshComponent>("Outline");
	SetRootComponent(Silhouette);
	Silhouette->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Silhouette->SetCanEverAffectNavigation(false);
	Silhouette->SetGenerateOverlapEvents(false);
	Silhouette->SetCastShadow(false);
	Silhouette->SetReceivesDecals(false);
}

void AMobaAfterimage::Leave(AMobaHeroCharacter& Hero, FVector At)
{
	auto* Mesh = Hero.GetMesh();
	UWorld* World = Hero.GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !IsValid(Mesh) || !Mesh->GetSkinnedAsset() ||
	    Hero.IsDead() || !Mesh->IsVisible() || !UMobaStatusTimeline::Visible(&Hero))
		return;
	const auto* Palette = UMobaCuePalette::ForWorld(World);
	auto* Shader = Palette ? Palette->VolumeMaterials.FindRef("Trace").Get() : nullptr;
	if (!Shader)
		return;
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.Owner = &Hero;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FTransform Frame = Mesh->GetComponentTransform();
	Frame.SetLocation(At);
	auto* Echo = World->SpawnActor<AMobaAfterimage>(AMobaAfterimage::StaticClass(), Frame, Params);
	if (!Echo)
		return;
	constexpr float Fade = .34f;
	Echo->SetLifeSpan(Fade);
	auto* Pose = Echo->Silhouette.Get();
	Pose->SetSkinnedAssetAndUpdate(Mesh->GetSkinnedAsset());
	Pose->CopyPoseFromSkeletalComponent(Mesh);
	auto* Ink = UMaterialInstanceDynamic::Create(Shader, Echo);
	const bool bStar = Hero.GetWeaponCue() == MobaTags::GameplayCue_Weapon_Fate;
	Ink->SetVectorParameterValue("Tint", bStar ? FLinearColor(.004f, .48f, 1.71f) : FLinearColor(1.25f, .059f, .016f));
	Ink->SetScalarParameterValue("Birth", World->GetTimeSeconds());
	Ink->SetScalarParameterValue("FadeTime", Fade);
	for (int32 I = 0; I < Pose->GetNumMaterials(); ++I)
		Pose->SetMaterial(I, Ink);
}

void AMobaAfterimage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* OwnerHero = Cast<AMobaHeroCharacter>(GetOwner());
	if (!IsValid(OwnerHero) || OwnerHero->IsDead() || !UMobaStatusTimeline::Visible(OwnerHero))
		Destroy();
}
