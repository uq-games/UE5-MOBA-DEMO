#include "Presentation/MobaMoveFeedback.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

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

}

void AMobaMoveFeedback::BeginPlay()
{
	Super::BeginPlay();
	if (MarkerMaterial)
	{
		ClickDecal->SetDecalMaterial(MarkerMaterial);
		DestinationDecal->SetDecalMaterial(MarkerMaterial);
	}
	ClickMaterial = ClickDecal->CreateDynamicMaterialInstance();
	DestinationMaterial = DestinationDecal->CreateDynamicMaterialInstance();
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

void AMobaMoveFeedback::ShowDestination(const FVector& Location, bool bRedirected, float MinGroundNormalZ)
{
	if (!DestinationMaterial)
	{
		return;
	}

	FHitResult Hit;
	const FCollisionObjectQueryParams GroundTypes(FCollisionObjectQueryParams::InitType::AllStaticObjects);
	const bool bHitGround = GetWorld()->LineTraceSingleByObjectType(Hit, Location + FVector(0.0, 0.0, 42.0),
		Location - FVector(0.0, 0.0, 75.0), GroundTypes) && Hit.ImpactNormal.Z >= MinGroundNormalZ;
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
