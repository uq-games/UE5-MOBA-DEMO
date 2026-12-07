#include "Presentation/MobaMoveFeedback.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName TintParameter(TEXT("Tint"));
	const FName StrengthParameter(TEXT("Strength"));
	const FLinearColor ClickTint(0.16f, 0.92f, 0.62f);
	const FLinearColor DestinationTint(0.18f, 0.78f, 1.0f);
	const FLinearColor RedirectedTint(1.0f, 0.6f, 0.2f);
	constexpr float ClickDuration = 0.34f;
	constexpr float ClickStartScale = 0.62f;
	constexpr float ClickEndScale = 1.30f;
	constexpr float ClickStrength = 0.92f;
	constexpr float CursorPreviewStrength = 0.7f;
	constexpr float DestinationStrength = 0.9f;
}

AMobaMoveFeedback::AMobaMoveFeedback()
{
	SetReplicates(false);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FeedbackRoot")));

	ClickDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("ClickDecal"));
	ClickDecal->SetupAttachment(RootComponent);
	ClickDecal->DecalSize = FVector(24.0, 74.0, 74.0);
	ClickDecal->SetVisibility(false);
	ClickDecal->SetFadeScreenSize(0.001f);
	ClickDecal->SetSortOrder(2);

	DestinationDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("DestinationDecal"));
	DestinationDecal->SetupAttachment(RootComponent);
	DestinationDecal->DecalSize = FVector(30.0, 62.0, 62.0);
	DestinationDecal->SetVisibility(false);
	DestinationDecal->SetFadeScreenSize(0.001f);
	DestinationDecal->SetSortOrder(1);

	SkillRangeDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("SkillRangeDecal"));
	SkillRangeDecal->SetupAttachment(RootComponent);
	SkillRangeDecal->SetVisibility(false);
	SkillRangeDecal->SetFadeScreenSize(0.001f);
	SkillRangeDecal->SetSortOrder(3);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MarkerMaterial(
		TEXT("/Game/Blueprints/Player/M_MobaMoveFeedback.M_MobaMoveFeedback"));
	if (MarkerMaterial.Succeeded())
	{
		ClickDecal->SetDecalMaterial(MarkerMaterial.Object);
		DestinationDecal->SetDecalMaterial(MarkerMaterial.Object);
		SkillRangeDecal->SetDecalMaterial(MarkerMaterial.Object);
	}
}

void AMobaMoveFeedback::BeginPlay()
{
	Super::BeginPlay();
	ClickMaterial = ClickDecal->CreateDynamicMaterialInstance();
	DestinationMaterial = DestinationDecal->CreateDynamicMaterialInstance();
	SkillRangeMaterial = SkillRangeDecal->CreateDynamicMaterialInstance();
	if (SkillRangeMaterial)
	{
		SkillRangeMaterial->SetScalarParameterValue(StrengthParameter, 0.85f);
	}
	if (ClickMaterial)
	{
		ClickMaterial->SetVectorParameterValue(TintParameter, ClickTint);
	}
	if (DestinationMaterial)
	{
		DestinationMaterial->SetScalarParameterValue(TEXT("DestinationShape"), 1.0f);
	}
}

void AMobaMoveFeedback::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ClickElapsed += DeltaSeconds;
	if (ClickElapsed >= ClickDuration)
	{
		ClickDecal->SetVisibility(false);
		SetActorTickEnabled(false);
		return;
	}

	const float Alpha = ClickElapsed / ClickDuration;
	const float Size = FMath::Lerp(ClickStartScale, ClickEndScale, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.0f));
	ClickDecal->SetRelativeScale3D(FVector(1.0, Size, Size));
	ClickMaterial->SetScalarParameterValue(StrengthParameter, ClickStrength * FMath::Square(1.0f - Alpha));
}

void AMobaMoveFeedback::PlayClick(const FVector& Location, const FVector& Normal)
{
	if (!ClickMaterial)
	{
		return;
	}

	ClickElapsed = 0.0f;
	ClickDecal->SetWorldLocationAndRotation(Location + Normal * 2.0, (-Normal).Rotation());
	ClickDecal->SetRelativeScale3D(FVector(1.0, ClickStartScale, ClickStartScale));
	ClickMaterial->SetScalarParameterValue(StrengthParameter, ClickStrength);
	ClickDecal->SetVisibility(true);
	SetActorTickEnabled(true);
}

void AMobaMoveFeedback::ShowCursorPreview(const FVector& Location, const FVector& Normal)
{
	if (!DestinationMaterial)
	{
		return;
	}

	if (!bShowingCursorPreview)
	{
		DestinationMaterial->SetVectorParameterValue(TintParameter, DestinationTint);
		DestinationMaterial->SetScalarParameterValue(StrengthParameter, CursorPreviewStrength);
		bShowingCursorPreview = true;
	}
	DestinationDecal->SetWorldLocationAndRotation(Location + Normal * 2.0, (-Normal).Rotation());
	DestinationDecal->SetVisibility(true);
}

void AMobaMoveFeedback::ClearCursorPreview()
{
	if (bShowingCursorPreview)
	{
		bShowingCursorPreview = false;
		RefreshDestination();
	}
}

void AMobaMoveFeedback::ShowDestination(const FVector& Location, bool bRedirected)
{
	if (!DestinationMaterial)
	{
		return;
	}

	FHitResult Hit;
	const FCollisionObjectQueryParams GroundTypes(FCollisionObjectQueryParams::InitType::AllStaticObjects);
	const bool bHitGround = GetWorld()->LineTraceSingleByObjectType(Hit, Location + FVector(0.0, 0.0, 42.0),
		Location - FVector(0.0, 0.0, 75.0), GroundTypes) && Hit.ImpactNormal.Z >= 0.55f;
	const FVector Normal = bHitGround ? Hit.ImpactNormal : FVector::UpVector;
	const FVector Surface = bHitGround ? Hit.ImpactPoint : Location;
	DestinationTransform.Emplace((-Normal).Rotation(), Surface + Normal * 2.0);
	bDestinationRedirected = bRedirected;
	RefreshDestination();
}

void AMobaMoveFeedback::ClearDestination()
{
	DestinationTransform.Reset();
	RefreshDestination();
}

void AMobaMoveFeedback::ShowSkillRange(const FVector& Center, float Radius, bool bReady)
{
	if (!SkillRangeMaterial || Radius <= 0.0f)
	{
		HideSkillRange();
		return;
	}

	FHitResult Ground;
	const FVector Up(0.0, 0.0, 240.0);
	const FCollisionObjectQueryParams WorldStatic(ECC_WorldStatic);
	if (!GetWorld()->LineTraceSingleByObjectType(Ground, Center + Up, Center - Up, WorldStatic)
		|| Ground.ImpactNormal.Z < 0.55f)
	{
		HideSkillRange();
		return;
	}
	SkillRangeDecal->SetWorldLocationAndRotation(Ground.ImpactPoint + FVector(0.0, 0.0, 2.0), FRotator(-90.0, 0.0, 0.0));
	const FVector Size = GetRingProjectionSize(Radius, 80.0f);
	if (SkillRangeDecal->DecalSize != Size)
	{
		SkillRangeDecal->DecalSize = Size;
		SkillRangeDecal->MarkRenderStateDirty();
	}
	SkillRangeMaterial->SetVectorParameterValue(TintParameter,
		bReady ? FLinearColor(0.25f, 0.74f, 1.0f) : FLinearColor(0.60f, 0.42f, 0.30f));
	SkillRangeDecal->SetVisibility(true);
}

void AMobaMoveFeedback::HideSkillRange()
{
	SkillRangeDecal->SetVisibility(false);
}

FVector AMobaMoveFeedback::GetRingProjectionSize(float Radius, float Depth)
{
	// M_MobaMoveFeedback places the ring at 0.70 of the projection, with an opacity half-width of 0.105.
	constexpr double OuterRadiusFraction = 0.805;
	const double HalfExtent = Radius / OuterRadiusFraction;
	return FVector(Depth, HalfExtent, HalfExtent);
}

void AMobaMoveFeedback::RefreshDestination()
{
	if (bShowingCursorPreview)
	{
		return;
	}
	if (!DestinationTransform.IsSet())
	{
		DestinationDecal->SetVisibility(false);
		return;
	}

	DestinationDecal->SetWorldTransform(DestinationTransform.GetValue());
	DestinationMaterial->SetVectorParameterValue(TintParameter, bDestinationRedirected ? RedirectedTint : DestinationTint);
	DestinationMaterial->SetScalarParameterValue(StrengthParameter, DestinationStrength);
	DestinationDecal->SetVisibility(true);
}
