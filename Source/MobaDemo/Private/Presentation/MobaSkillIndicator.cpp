#include "Presentation/MobaSkillIndicator.h"
#include "Components/DecalComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"

using EShape = EMobaAbilityPreviewType;

AMobaSkillIndicator::AMobaSkillIndicator()
{
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("IndicatorRoot")));
}

void AMobaSkillIndicator::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
		return;
	auto Layer = [this](FName Name, int32 Order, UMaterialInterface* Material)
	{
		auto* D = NewObject<UDecalComponent>(this, Name, RF_Transient);
		D->SetupAttachment(GetRootComponent());
		D->SetVisibility(false);
		D->SetFadeScreenSize(.001f);
		D->SetSortOrder(Order);
		D->SetDecalMaterial(Material);
		D->RegisterComponent();
		return D;
	};
	OuterRangeDecal = Layer(TEXT("OuterRange"), 8, OuterRangeMaterial);
	TetherDecal = Layer(TEXT("Tether"), 9, TetherMaterial);
	AimShapeDecal = Layer(TEXT("AimShape"), 10, LineArrowMaterial);
	TargetLockDecal = Layer(TEXT("TargetLock"), 11, LockReticleMaterial);
	for (int32 i = 0; i < 6; ++i)
		SecondaryLockDecals.Add(Layer(*FString::Printf(TEXT("Echo%d"), i), 11, LockReticleMaterial));
}

void AMobaSkillIndicator::ShowPreview_Implementation(const FVector& Center, const FVector& Direction,
	const FMobaAbilityPreviewInfo& Preview, bool bReady, bool bOnCooldown, bool bCanAffordCost)
{
	FMobaIndicatorState State;
	State.Preview = Preview;
	State.AimCenter = Center;
	State.AimDirection = Direction.GetSafeNormal2D();
	const auto* PC = Cast<APlayerController>(GetOwner());
	State.HeroLocation = PC && PC->GetPawn() ? PC->GetPawn()->GetActorLocation() :
		Center - State.AimDirection * (Preview.Shape == EShape::Line ? Preview.CastRange * .5f : Preview.ForwardOffset);
	State.bReady = bReady;
	State.bOnCooldown = bOnCooldown;
	State.bCanAffordCost = bCanAffordCost;
	State.bTargetLocked = Preview.Shape == EShape::SingleTarget;
	ShowPreviewState(State);
}

static FLinearColor PreviewColor(const FMobaIndicatorState& State)
{
	if (State.bIsCharging) return FLinearColor(1, .74f, .20f);
	if (State.bReady)
	{
		if (State.bTargetLocked) return FLinearColor(1, .26f, .16f);
		return State.bUseCustomAccentColor ? State.CustomAccentColor : FLinearColor(.14f, .78f, 1);
	}
	if (State.bOnCooldown) return FLinearColor(.72f, .40f, .14f);
	if (!State.bCanAffordCost) return FLinearColor(.48f, .34f, .88f);
	return FLinearColor(.42f, .46f, .50f);
}

void AMobaSkillIndicator::ShowPreviewState(const FMobaIndicatorState& State)
{
	const auto& P = State.Preview;
	if (!OuterRangeDecal || State.HeroLocation.ContainsNaN() || State.AimCenter.ContainsNaN() ||
		State.AimDirection.ContainsNaN() || P.Shape == EShape::None || !FMath::IsFinite(P.CastRange) ||
		!FMath::IsFinite(P.Radius) || !FMath::IsFinite(P.Width))
	{
		HidePreview();
		return;
	}
	const auto Accent = PreviewColor(State);
	// Decal UV.x follows local Z (forward after -90 pitch), UV.y follows local Y.
	auto Draw = [&](UDecalComponent* D, UMaterialInterface* Material, FVector Center, float HalfLength,
		float HalfWidth, float Yaw = 0.f, bool bEcho = false)
	{
		if (!Material || HalfLength <= 0 || HalfWidth <= 0 || Center.ContainsNaN())
		{
			D->SetVisibility(false);
			return;
		}
		auto* MID = Cast<UMaterialInstanceDynamic>(D->GetDecalMaterial());
		if (!MID || MID->Parent != Material)
		{
			D->SetDecalMaterial(Material);
			MID = D->CreateDynamicMaterialInstance();
		}
		if (!MID) return;
		MID->SetVectorParameterValue(TEXT("PrimaryColor"), Accent);
		MID->SetVectorParameterValue(TEXT("CoreColor"), State.bIsCharging || State.bTargetLocked ?
			FLinearColor(1,.88f,.45f) : FLinearColor(.77f,.97f,1));
		MID->SetScalarParameterValue(TEXT("Charge"), State.bIsCharging ? FMath::Clamp(State.ChargeProgress,0.f,1.f) : -1.f);
		MID->SetScalarParameterValue(TEXT("Echo"), bEcho ? 1.f : 0.f);
		MID->SetScalarParameterValue(TEXT("LengthCm"), 2*HalfLength);
		MID->SetScalarParameterValue(TEXT("WidthCm"), 2*HalfWidth);
		MID->SetScalarParameterValue(TEXT("RailWidth"), P.Width);
		MID->SetScalarParameterValue(TEXT("SplitSlope"), FMath::Tan(FMath::DegreesToRadians(P.SecondaryAngleDeg)));
		const FVector Size(210, HalfWidth / .96f, HalfLength / .96f);
		if (!D->DecalSize.Equals(Size))
		{
			D->DecalSize = Size;
			D->MarkRenderStateDirty();
		}
		Center.Z = State.HeroLocation.Z - 65;
		D->SetWorldLocationAndRotation(Center, FRotator(-90, Yaw, 0));
		D->SetVisibility(true);
	};
	const bool bSelf = P.Shape == EShape::Circle;
	const bool bPoint = P.Shape == EShape::TargetLocationCircle;
	const bool bLock = P.Shape == EShape::SingleTarget && State.bTargetLocked;
	const float Range = bSelf ? P.Radius : P.CastRange;
	Draw(OuterRangeDecal, OuterRangeMaterial, State.HeroLocation, Range, Range);
	if (P.Shape == EShape::Line)
	{
		const float Side = P.bRectangle ? P.Width * .5f : P.Width * .68f + (P.SecondaryAngleDeg > 0 ? P.CastRange * .16f : 0.f);
		Draw(AimShapeDecal, P.bRectangle ? RectangleMaterial.Get() : LineArrowMaterial.Get(), State.AimCenter, Range*.5f, Side, State.AimDirection.Rotation().Yaw);
	}
	else
		Draw(AimShapeDecal, bSelf ? SelfAoEMaterial.Get() : (bPoint ? TargetAoEMaterial.Get() : nullptr),
			bSelf ? State.HeroLocation : State.AimCenter, P.Radius, P.Radius);
	const auto Delta = State.AimCenter - State.HeroLocation;
	Draw(TetherDecal, bPoint || bLock ? TetherMaterial.Get() : nullptr, State.HeroLocation + Delta*.5,
		Delta.Size2D()*.5, 9, Delta.Rotation().Yaw);
	Draw(TargetLockDecal, bLock ? LockReticleMaterial.Get() : nullptr, State.AimCenter, P.Radius, P.Radius);
	for (int32 i = 0; i < SecondaryLockDecals.Num(); ++i)
	{
		if (State.SecondaryTargetLocations.IsValidIndex(i))
			Draw(SecondaryLockDecals[i], LockReticleMaterial, State.SecondaryTargetLocations[i], 88, 88, 0, true);
		else
			SecondaryLockDecals[i]->SetVisibility(false);
	}
}

void AMobaSkillIndicator::HidePreview_Implementation()
{
	if (!OuterRangeDecal) return;
	for (auto* D : {OuterRangeDecal.Get(), AimShapeDecal.Get(), TetherDecal.Get(), TargetLockDecal.Get()})
		D->SetVisibility(false);
	for (auto& D : SecondaryLockDecals)
		D->SetVisibility(false);
}
