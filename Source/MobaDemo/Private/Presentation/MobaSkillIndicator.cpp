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

void AMobaSkillIndicator::ShowPreview_Implementation(const FVector& Center, const FVector&, const FMobaAbilityPreviewInfo& Preview,
	bool bReady, bool bOnCooldown, bool bCanAffordCost)
{
	if (!DynamicRingMaterial || Preview.Shape != EMobaAbilityPreviewType::Circle
		|| !FMath::IsFinite(Preview.Radius) || Preview.Radius <= 0.0f || Center.ContainsNaN())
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

	SetActorLocationAndRotation(Ground.ImpactPoint + FVector(0.0, 0.0, GroundOffset), FRotator(-90.0, 0.0, 0.0));
	const double HalfExtent = Preview.Radius / FMath::Max(OuterRadiusFraction, 0.01f);
	const FVector Size(DecalDepth, HalfExtent, HalfExtent);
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
