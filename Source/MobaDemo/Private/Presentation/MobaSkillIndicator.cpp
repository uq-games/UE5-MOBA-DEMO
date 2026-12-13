#include "Presentation/MobaSkillIndicator.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

AMobaSkillIndicator::AMobaSkillIndicator()
{
	SetReplicates(false);
	RangeDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("RangeDecal"));
	SetRootComponent(RangeDecal);
	RangeDecal->SetVisibility(false);
	RangeDecal->SetFadeScreenSize(0.001f);
	RangeDecal->SetSortOrder(3);
}

void AMobaSkillIndicator::BeginPlay()
{
	Super::BeginPlay();
	if (RingMaterial)
	{
		RangeDecal->SetDecalMaterial(RingMaterial);
	}
	DynamicRingMaterial = RangeDecal->CreateDynamicMaterialInstance();
	if (DynamicRingMaterial)
	{
		DynamicRingMaterial->SetScalarParameterValue(StrengthParameter, Strength);
	}
}

void AMobaSkillIndicator::ShowPreview_Implementation(const FVector& Center, const FVector& Direction, const FMobaAbilityPreviewInfo& Preview,
	bool bReady, bool bOnCooldown, bool bCanAffordCost)
{
	const bool bLine=Preview.Shape==EMobaAbilityPreviewType::Line;
	if (!DynamicRingMaterial || Preview.Shape == EMobaAbilityPreviewType::None
		|| !FMath::IsFinite(Preview.Radius) || (!bLine && Preview.Radius <= 0.0f) || Center.ContainsNaN())
	{
		HidePreview();
		return;
	}

	FHitResult Ground;
	const FVector Up(0.0, 0.0, GroundTraceHalfHeight);
	if (!GetWorld()->LineTraceSingleByObjectType(Ground, Center + Up, Center - Up, FCollisionObjectQueryParams(ECC_WorldStatic))
		|| Ground.ImpactNormal.Z < MinGroundNormalZ)
	{
		HidePreview();
		return;
	}

	SetActorLocationAndRotation(Ground.ImpactPoint + FVector(0.0, 0.0, GroundOffset), FRotator(-90.0, Direction.Rotation().Yaw, 0.0));
	const double HalfExtent = Preview.Radius / FMath::Max(OuterRadiusFraction, 0.01f);
	const float DiameterFraction=FMath::Max(2.f*OuterRadiusFraction,.02f);
	const FVector Size(DecalDepth, bLine ? Preview.Width/DiameterFraction : HalfExtent, bLine ? Preview.CastRange/DiameterFraction : HalfExtent);
	if (RangeDecal->DecalSize != Size)
	{
		RangeDecal->DecalSize = Size;
		RangeDecal->MarkRenderStateDirty();
	}

	FLinearColor Tint = BlockedTint;
	if (bReady)
	{
		Tint = ReadyTint;
	}
	else if (bOnCooldown)
	{
		Tint = CooldownTint;
	}
	else if (!bCanAffordCost)
	{
		Tint = InsufficientCostTint;
	}
	DynamicRingMaterial->SetVectorParameterValue(TintParameter, Tint);
	RangeDecal->SetVisibility(true);
}

void AMobaSkillIndicator::HidePreview_Implementation()
{
	RangeDecal->SetVisibility(false);
}
