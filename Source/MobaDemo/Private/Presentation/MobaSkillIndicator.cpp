#include "Presentation/MobaSkillIndicator.h"
#include "Components/StaticMeshComponent.h"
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
	if (!ensure(PlaneMesh))
		return;
	auto Layer = [this](const FString& Name, int32 Order)
	{
		FMobaGroundLayer Pair;
		for (bool bOutline : {false, true})
		{
			auto* Part = NewObject<UStaticMeshComponent>(this, FName(Name + (bOutline ? TEXT("_Outline") : TEXT(""))),
			                                             RF_Transient);
			Part->SetupAttachment(GetRootComponent());
			Part->SetVisibility(false);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetGenerateOverlapEvents(false);
			Part->SetCanEverAffectNavigation(false);
			Part->SetCastShadow(false);
			Part->SetReceivesDecals(false);
			Part->SetTranslucentSortPriority(Order + (bOutline ? 10 : 0));
			Part->SetStaticMesh(PlaneMesh);
			Part->RegisterComponent();
			(bOutline ? Pair.Outline : Pair.Surface) = Part;
		}
		return Pair;
	};
	OuterRange = Layer(TEXT("OuterRange"), 8);
	LandingRing = Layer(TEXT("LandingRing"), 13);
	LandingPath = Layer(TEXT("LandingPath"), 12);
	Tether = Layer(TEXT("Tether"), 9);
	AimShape = Layer(TEXT("AimShape"), 10);
	TargetLock = Layer(TEXT("TargetLock"), 11);
	for (int32 i = 0; i < 6; ++i)
		SecondaryLocks.Add(Layer(FString::Printf(TEXT("Echo%d"), i), 11));
}

void FMobaGroundLayer::Hide() const
{
	if (Surface)
		Surface->SetVisibility(false);
	if (Outline)
		Outline->SetVisibility(false);
}

void AMobaSkillIndicator::ShowPreview_Implementation(const FVector& Center, const FVector& Direction,
                                                     const FMobaAbilityPreviewInfo& Preview, bool bReady,
                                                     bool bOnCooldown, bool bCanAffordCost)
{
	FMobaIndicatorState State;
	State.Preview = Preview;
	State.AimCenter = Center;
	State.AimDirection = Direction.GetSafeNormal2D();
	const auto* PC = Cast<APlayerController>(GetOwner());
	State.HeroLocation = PC && PC->GetPawn()
	                         ? PC->GetPawn()->GetActorLocation()
	                         : Center - State.AimDirection * (Preview.Shape == EShape::Line ? Preview.ForwardOffset + Preview.CastRange * .5f
	                                                                                        : Preview.ForwardOffset);
	State.bReady = bReady;
	State.bOnCooldown = bOnCooldown;
	State.bCanAffordCost = bCanAffordCost;
	State.bTargetLocked = Preview.Shape == EShape::SingleTarget;
	ShowPreviewState(State);
}

static FLinearColor PreviewColor(const FMobaIndicatorState& State)
{
	if (State.bIsCharging)
		return FLinearColor(.66f, .16f, .005f);
	if (State.bReady)
	{
		if (State.bTargetLocked && !State.bUseCustomAccentColor)
			return FLinearColor(1, .26f, .16f);
		return State.bUseCustomAccentColor ? State.CustomAccentColor : FLinearColor(.015f, .105f, .68f);
	}
	if (State.bOnCooldown)
		return FLinearColor(.72f, .40f, .14f);
	if (!State.bCanAffordCost)
		return FLinearColor(.48f, .34f, .88f);
	return FLinearColor(.42f, .46f, .50f);
}

void AMobaSkillIndicator::ShowPreviewState(const FMobaIndicatorState& State)
{
	const auto& P = State.Preview;
	if (!OuterRange.Surface || State.HeroLocation.ContainsNaN() || State.AimCenter.ContainsNaN() ||
	    State.AimDirection.ContainsNaN() || P.Shape == EShape::None || !FMath::IsFinite(P.CastRange) ||
	    !FMath::IsFinite(P.Radius) || !FMath::IsFinite(P.Width))
	{
		HidePreview();
		return;
	}
	const auto Accent = PreviewColor(State);
	auto Draw = [&](const FMobaGroundLayer& Layer, UMaterialInterface* Parent, FVector Center, float HalfLength,
	                float HalfWidth, float Yaw = 0.f, bool bEcho = false)
	{
		auto* Rim = OutlineMaterials.FindRef(Parent).Get();
		if (!Parent || !Rim || HalfLength <= 0 || HalfWidth <= 0 || Center.ContainsNaN())
		{
			Layer.Hide();
			return;
		}
		// Find only the walkable deck, never the top of a tower or a jumping pawn.
		TArray<FHitResult> Hits;
		const FVector Vertical(0, 0, 1600);
		GetWorld()->LineTraceMultiByObjectType(Hits, Center + Vertical, Center - Vertical,
		                                       FCollisionObjectQueryParams(ECC_WorldStatic));
		Center.Z = 2.5;
		for (const auto& Hit : Hits)
			if (Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("MobaWalkable")) && Hit.ImpactNormal.Z > .8)
			{
				Center.Z = Hit.ImpactPoint.Z + 2.5;
				break;
			}
		const FTransform Pose(FRotator(0, Yaw, 0), Center, FVector(HalfLength / 50.f, HalfWidth / 50.f, 1));
		for (auto* Part : {Layer.Surface.Get(), Layer.Outline.Get()})
		{
			auto* Material = Part == Layer.Surface ? Parent : Rim;
			auto* MID = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
			if (!MID || MID->Parent != Material)
				MID = Part->CreateDynamicMaterialInstance(0, Material);
			if (!MID)
			{
				Layer.Hide();
				return;
			}
			const bool bAnchor = &Layer == &LandingRing || &Layer == &LandingPath;
			const FLinearColor Primary = bAnchor ? FLinearColor(.78f, .145f, .002f) : Accent;
			const FLinearColor Edge = bAnchor || State.bIsCharging ? FLinearColor(.39f, .053f, .001f)
			                         : State.bTargetLocked ? FLinearColor(1, .88f, .45f)
			                                               : FLinearColor(.012f, .08f, .49f);
			MID->SetVectorParameterValue(TEXT("PrimaryColor"), Primary);
			MID->SetVectorParameterValue(TEXT("CoreColor"), Edge);
			MID->SetScalarParameterValue(TEXT("Charge"),
			                             State.bIsCharging ? FMath::Clamp(State.ChargeProgress, 0.f, 1.f) : -1.f);
			MID->SetScalarParameterValue(TEXT("Echo"), bEcho ? 1.f : 0.f);
			MID->SetScalarParameterValue(TEXT("LengthCm"), 2 * HalfLength);
			MID->SetScalarParameterValue(TEXT("WidthCm"), 2 * HalfWidth);
			MID->SetScalarParameterValue(TEXT("RailWidth"), P.Width);
			MID->SetScalarParameterValue(TEXT("GoldGuide"), State.bUseCustomAccentColor ? 1.f : 0.f);
			Part->SetWorldTransform(Pose);
			Part->SetVisibility(true);
		}
	};
	const bool bSelf = P.Shape == EShape::Circle;
	const bool bPoint = P.Shape == EShape::TargetLocationCircle;
	const bool bLock = P.Shape == EShape::SingleTarget && State.bTargetLocked;
	const float Range = bSelf ? P.Radius : P.CastRange;
	Draw(OuterRange, State.bGuideOnly ? nullptr : OuterRangeMaterial.Get(), State.HeroLocation, Range + P.ForwardOffset, Range + P.ForwardOffset);
	if (P.Shape == EShape::Line)
	{
		const float Side =
		    P.bRectangle ? P.Width * .5f : P.Width * .62f;
		Draw(AimShape, P.bRectangle ? RectangleMaterial.Get() : LineArrowMaterial.Get(), State.AimCenter, Range * .5f,
		     Side, State.AimDirection.Rotation().Yaw);
	}
	else
		Draw(AimShape, bSelf ? SelfAoEMaterial.Get() : (bPoint ? TargetAoEMaterial.Get() : nullptr),
		     bSelf ? State.HeroLocation : State.AimCenter, P.Radius, P.Radius);
	const FVector Route = State.Landing - State.HeroLocation;
	const float Guide = FMath::Max(0.f, float(Route.Size2D()) - 47.f);
	const FVector Along = Route.GetSafeNormal2D();
	Draw(LandingPath, State.bShowLanding ? LandingPathMaterial.Get() : nullptr,
	     State.HeroLocation + Along * Guide * .5, Guide * .5, 7, Along.Rotation().Yaw);
	Draw(LandingRing, State.bShowLanding ? LandingRingMaterial.Get() : nullptr, State.Landing, 48, 48);
	const auto Delta = State.AimCenter - State.HeroLocation;
	Draw(Tether, bPoint || (bLock && !State.bUseCustomAccentColor) ? TetherMaterial.Get() : nullptr,
	     State.HeroLocation + Delta * .5, Delta.Size2D() * .5, 9, Delta.Rotation().Yaw);
	Draw(TargetLock, bLock ? LockReticleMaterial.Get() : nullptr, State.AimCenter, P.Radius, P.Radius);
	for (int32 i = 0; i < SecondaryLocks.Num(); ++i)
	{
		if (State.SecondaryTargetLocations.IsValidIndex(i))
			Draw(SecondaryLocks[i], LockReticleMaterial, State.SecondaryTargetLocations[i], 88, 88, 0, true);
		else
			SecondaryLocks[i].Hide();
	}
}

void AMobaSkillIndicator::HidePreview_Implementation()
{
	OuterRange.Hide();
	AimShape.Hide();
	LandingRing.Hide();
	LandingPath.Hide();
	Tether.Hide();
	TargetLock.Hide();
	for (const auto& Layer : SecondaryLocks)
		Layer.Hide();
}
