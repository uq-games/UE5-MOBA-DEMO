#include "Presentation/MobaSigilLayers.h"

#include "Components/AudioComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/MobaCuePalette.h"
#include "Presentation/MobaSkillIndicator.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Presentation/MobaVolumeFX.h"

void FMobaAnchorGuide::Update(AActor& Cue, AActor& Marker, const UMobaCuePalette& Palette, bool bVisible,
                              TSubclassOf<AMobaSkillIndicator> GuideClass)
{
	if (!IsValid(Glyph) && bVisible)
	{
		Glyph = Palette.AddGlyph(Cue, "AnchorCore", 4, {60, 134});
		if (Glyph)
			Glyph->SetRelativeLocation(FVector(0, 0, 78));
	}
	if (IsValid(Glyph))
		Glyph->SetVisibility(bVisible);

	auto* World = Cue.GetWorld();
	const auto* PC = World->GetFirstPlayerController();
	const auto* Hero = PC ? Cast<AMobaHainuo>(PC->GetPawn()) : nullptr;
	// Only the owner receives the anchor reference. Never infer ownership by distance or tag.
	auto* Root = IsValid(Hero) ? Hero->GetRootComponent() : nullptr;
	if (!Root || !Hero->IsLocallyControlled() || Hero->Anchor.Get() != &Marker || !GuideClass)
	{
		Unbind();
		return;
	}
	if (BoundRoot.Get() != Root || Beacon.Get() != &Marker || !IsValid(Indicator))
		Unbind();
	if (!bVisible || !UMobaStatusTimeline::Visible(Hero) ||
	    FVector::Dist2D(Marker.GetActorLocation(), Hero->GetActorLocation()) <= 220)
	{
		if (Indicator)
			Indicator->HidePreview();
		return;
	}
	if (!Indicator)
	{
		Indicator = World->SpawnActor<AMobaSkillIndicator>(GuideClass);
		if (!Indicator)
			return;
		Indicator->Tags.Add(TEXT("AnchorGuide"));
		BoundRoot = Root;
		Beacon = &Marker;
		// This value is embedded at a fixed address in Cue. Recycle tears down the exact emitter.
		TransformHandle = Root->TransformUpdated.AddWeakLambda(
		    &Cue, [this](USceneComponent*, EUpdateTransformFlags, ETeleportType) { Align(); });
	}
	Align();
}

void FMobaAnchorGuide::Align()
{
	if (!IsValid(Indicator) || Indicator->IsActorBeingDestroyed())
		return;
	const auto* Root = BoundRoot.Get();
	const auto* Hero = Root ? Cast<AMobaHainuo>(Root->GetOwner()) : nullptr;
	const auto* Target = Beacon.Get();
	if (!Target || !UMobaStatusTimeline::Visible(Target) || !IsValid(Hero) || !UMobaStatusTimeline::Visible(Hero) ||
	    !Hero->IsLocallyControlled() || Hero->Anchor.Get() != Target ||
	    FVector::Dist2D(Target->GetActorLocation(), Hero->GetActorLocation()) <= 220)
	{
		Indicator->HidePreview();
		return;
	}
	const auto Direction = (Target->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
	FMobaIndicatorState State;
	State.bGuideOnly = State.bReady = true;
	State.HeroLocation = Hero->GetActorLocation();
	State.AimDirection = Direction;
	State.AimCenter = State.HeroLocation + Direction * 141;
	State.Preview.Shape = EMobaAbilityPreviewType::Line;
	State.Preview.CastRange = 144;
	State.Preview.Width = 65;
	Indicator->ShowPreviewState(State);
}

void FMobaAnchorGuide::Unbind()
{
	if (auto* Root = BoundRoot.Get())
		Root->TransformUpdated.Remove(TransformHandle);
	TransformHandle.Reset();
	BoundRoot.Reset();
	Beacon.Reset();
	if (IsValid(Indicator))
		Indicator->Destroy();
	Indicator = nullptr;
}

void FMobaAnchorGuide::Reset()
{
	Unbind();
	if (IsValid(Glyph))
		Glyph->DestroyComponent();
	Glyph = nullptr;
}

void FMobaMagneticBeacon::Spawn(AActor& Cue, USkeletalMesh* Mesh, UMaterialInterface* Glow, double Started)
{
	Reset();
	if (!Mesh || !Glow)
		return;
	Beacon = NewObject<USkeletalMeshComponent>(&Cue);
	Beacon->SetupAttachment(Cue.GetRootComponent());
	Beacon->SetReceivesDecals(false);
	Beacon->SetCanEverAffectNavigation(false);
	Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beacon->SetSkeletalMeshAsset(Mesh);
	Beacon->RegisterComponent();
	Material = UMaterialInstanceDynamic::Create(Glow, &Cue);
	for (int32 I = 0; I < Beacon->GetNumMaterials(); ++I)
		Beacon->SetMaterial(I, Material);
	LastVisualTime = Started;
}

void FMobaMagneticBeacon::AddCharge(float Damage)
{
	if (IsValid(Beacon) && FMath::IsFinite(Damage) && Damage > 0)
		ChargeDamage += Damage;
}

void FMobaMagneticBeacon::Reset()
{
	if (IsValid(Beacon))
		Beacon->DestroyComponent();
	Beacon = nullptr;
	Material = nullptr;
	ChargeDamage = Phase = 0.f;
	LastVisualTime = 0.;
}

void FMobaMagneticBeacon::Update(const AActor& Cue, const AActor& Target, UAudioComponent* Voice, AMobaVolumeFX* Volume,
                                 float Age, bool bVisible)
{
	if (!IsValid(Beacon) || !IsValid(Material))
		return;
	const float Heat = FMath::Min(1.65f, ChargeDamage / 580.f);
	if (IsValid(Voice))
	{
		const float Energy = FMath::Clamp(Age / 6.f + .31f * Heat, 0.f, 1.f);
		Voice->SetPitchMultiplier(.82f + .69f * Energy);
		Voice->SetVolumeMultiplier(.13f + .23f * Energy);
	}
	const double Now = Cue.GetWorld()->GetTimeSeconds();
	Phase += (Now - LastVisualTime) * (3.6f + Heat * 6);
	LastVisualTime = Now;
	Beacon->SetVisibility(bVisible);
	if (!bVisible)
		return;
	const float Pulse = .5f + .5f * FMath::Sin(Phase * 2);
	const float Z = Target.IsA<ACharacter>() ? 79.f : 385.f;
	FVector Eye;
	FRotator View = FRotator::ZeroRotator;
	if (const auto* Viewer = Cue.GetWorld()->GetFirstPlayerController())
		Viewer->GetPlayerViewPoint(Eye, View);
	// Damage numbers leave above and right. Keep the generator below that lane.
	const FVector Side = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
	const FVector Toward = -View.Vector().GetSafeNormal2D();
	const FVector Offset = Cue.GetActorQuat().UnrotateVector(Side * (165. + 8. * FMath::Cos(Phase)) + Toward * 46.);
	Beacon->SetRelativeLocationAndRotation(Offset + FVector(0, 0, Z + 15 * Pulse),
	                                       FRotator(-12, FMath::RadiansToDegrees(Phase), 13));
	Beacon->SetRelativeScale3D(FVector(1.87f + Heat * .33f));
	if (Volume)
		Volume->SetCharge(Heat, Phase, Beacon->GetRelativeLocation());
	Material->SetScalarParameterValue(TEXT("Heat"), Heat + Pulse * .3f);
}
