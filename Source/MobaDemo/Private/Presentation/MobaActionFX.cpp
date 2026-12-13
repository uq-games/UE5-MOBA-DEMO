#include "Presentation/MobaActionFX.h"
#include "Presentation/MobaCuePalette.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MobaGameplayTags.h"
#include "Engine/World.h"

AMobaActionFX::AMobaActionFX()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Root"));
}
AMobaActionFX* AMobaActionFX::Begin(AActor* Source, FVector Point, FLinearColor Color, float Life)
{
	if (!IsValid(Source) || Source->GetNetMode() == NM_DedicatedServer || Source->IsHidden())
		return nullptr;
	auto* Palette = UMobaCuePalette::ForWorld(Source->GetWorld());
	if (!Palette || !Palette->ActionGlow || !Palette->BeamMesh)
		return nullptr;
	FActorSpawnParameters Params;
	Params.Owner = Source;
	Params.ObjectFlags |= RF_Transient;
	auto* FX = Source->GetWorld()->SpawnActor<AMobaActionFX>(Point, FRotator::ZeroRotator, Params);
	if (!FX)
		return nullptr;
	FX->Glow = UMaterialInstanceDynamic::Create(Palette->ActionGlow, FX);
	FX->Glow->SetVectorParameterValue("Tint", Color);
	FX->LifeSeconds = Life;
	FX->SetLifeSpan(Life);
	return FX;
}
void AMobaActionFX::Segment(FVector A, FVector B, float Radius)
{
	auto* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(UMobaCuePalette::ForWorld(GetWorld())->BeamMesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	Part->SetReceivesDecals(false);
	Part->SetMaterial(0, Glow);
	Part->SetupAttachment(RootComponent);
	Part->SetRelativeLocationAndRotation((A + B) * .5, (B - A).Rotation());
	Part->SetRelativeScale3D(FVector((B - A).Size() * .012, Radius * .02, Radius * .02));
	Part->RegisterComponent();
}
void AMobaActionFX::Beam(AActor* Source, FVector Point, FLinearColor Color)
{
	if (auto* FX = Begin(Source, Source->GetActorLocation(), Color, .12f))
	{
		FX->Segment(FVector::ZeroVector, Point - FX->GetActorLocation(), 7);
		auto* Style = UMobaCuePalette::ForWorld(FX->GetWorld())->Styles.Find(MobaTags::GameplayCue_Milady_Drop);
		if (Style)
			UMobaCuePalette::Emit(*FX, Style->BurstParticle, Point - FX->GetActorLocation(), .28f);
	}
}
void AMobaActionFX::Blade(AActor* Source)
{
	auto* FX = Begin(Source, Source->GetActorLocation(), FLinearColor(.06f, 2.4f, 4), .42f);
	if (!FX)
		return;
	FX->bOrbit = true;
	FVector Last(0, -85, 0);
	for (int i = 1; i <= 14; ++i)
	{
		float A = PI * i / 14.f;
		FVector P(66 * FMath::Sin(A), -85 * FMath::Cos(A), 0);
		FX->Segment(Last, P, 3 + 11 * FMath::Sin(A));
		Last = P;
	}
	auto* Style = UMobaCuePalette::ForWorld(FX->GetWorld())->Styles.Find(MobaTags::GameplayCue_Hainuo_Sweep);
	if (Style)
		UMobaCuePalette::Emit(*FX, Style->BurstParticle, FVector::ZeroVector, .38f);
}
void AMobaActionFX::Clone(AActor* Source, FVector Point, int32 Index)
{
	auto* Hero = Cast<ACharacter>(Source);
	auto* Palette = Hero ? UMobaCuePalette::ForWorld(Source->GetWorld()) : nullptr;
	if (!Palette || !Palette->CloneSwings.IsValidIndex(Index))
		return;
	auto* Clip = Palette->CloneSwings[Index].Get();
	const FRotator Facing(0, 90.f * Index + 45, 0);
	auto* FX = Begin(Source, Point - Facing.Vector() * 155, FLinearColor(1.55f, .64f, .105f), .26f);
	if (!FX || !Clip)
		return;
	auto* Mesh = NewObject<USkeletalMeshComponent>(FX);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	Mesh->SetSkeletalMeshAsset(Hero->GetMesh()->GetSkeletalMeshAsset());
	Mesh->SetupAttachment(FX->GetRootComponent());
	Mesh->SetRelativeLocationAndRotation(Hero->GetMesh()->GetRelativeLocation(),
	                                     Facing + Hero->GetMesh()->GetRelativeRotation());
	Mesh->SetRelativeScale3D(Hero->GetMesh()->GetRelativeScale3D());
	for (int i = 0; i < Mesh->GetNumMaterials(); ++i)
		Mesh->SetMaterial(i, FX->Glow);
	Mesh->RegisterComponent();
	Mesh->PlayAnimation(Clip, false);
	Mesh->SetPlayRate(Clip->GetPlayLength() / .26f);
	if (auto* Style = Palette->Styles.Find(MobaTags::GameplayCue_LiuEr_UltClones))
		UMobaCuePalette::Emit(*FX, Style->LoopParticle, FVector(0, 0, -55), .55f);
}
void AMobaActionFX::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!IsValid(GetOwner()) || GetOwner()->IsHidden())
	{
		Destroy();
		return;
	}
	const float A = FMath::Clamp(GetGameTimeSinceCreation() / LifeSeconds, 0.f, 1.f);
	Glow->SetScalarParameterValue("Opacity", FMath::Min(.82f, 3.f * (1 - A)));
	if (bOrbit)
	{
		const FRotator R(0, GetOwner()->GetActorRotation().Yaw + 360 * A, 0);
		SetActorLocationAndRotation(
		    GetOwner()->GetActorLocation() + R.Vector() * 320 * FMath::Min(1.f, 4 * FMath::Min(A, 1 - A)), R);
	}
}
