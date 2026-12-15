#include "Presentation/MobaGCN_Sigil.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/Milady/MobaMiladyDroneActor.h"
#include "Engine/SkeletalMesh.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Structure/MobaTurretActor.h"
#include "EngineUtils.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Economy/MobaRecovery.h"
#include "Engine/OverlapResult.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

#include "Components/DecalComponent.h"
#include "Components/WidgetComponent.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "CascadeFunctionLibrary.h"
#include "Presentation/MobaCuePalette.h"
#include "Components/MaterialBillboardComponent.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace MobaTags;

AMobaGCN_Sigil::AMobaGCN_Sigil(const FObjectInitializer& Init) : Super(Init)
{
	bAutoDestroyOnRemove = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
	Inner = CreateDefaultSubobject<UDecalComponent>(TEXT("InnerRing"));
	OuterRing = CreateDefaultSubobject<UDecalComponent>(TEXT("OuterRing"));
	for (auto* Ring : {Inner.Get(), OuterRing.Get()})
	{
		Ring->SetupAttachment(RootComponent);
		Ring->SetRelativeRotation(FRotator(-90, 0, 0));
		Ring->SetFadeScreenSize(.001f);
		Ring->SetVisibility(false);
	}
}
bool AMobaGCN_Sigil::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Params)
{
	if (!IsValid(Target) || !RingMaterial || GetNetMode() == NM_DedicatedServer)
		return false;
	if (LiftHeight > 0 && !Lifted.IsValid())
		if (auto* Hero = Cast<ACharacter>(Target))
		{
			Lifted = Hero->GetMesh();
			OriginalLocation = Lifted->GetRelativeLocation();
			Lifted->SetRelativeLocation(OriginalLocation + FVector(0, 0, LiftHeight));
		}
	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	const auto* Palette = UMobaCuePalette::ForWorld(GetWorld());
	const auto* Style = Palette ? Palette->Styles.Find(Params.MatchedTagName) : nullptr;
	StopLayers();
	GetWorldTimerManager().ClearTimer(RingTimer);
	Inner->SetRelativeScale3D(FVector::OneVector);
	if (Style && Style->Ground)
	{
		// The range is fixed. The shader animates the countdown inside the footprint.
		const auto* Pawn = Cast<ACharacter>(Target);
		const float Z = Pawn ? -Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
		const auto* Game = GetWorld()->GetGameInstance();
		const auto* Viewer = Game ? Game->GetFirstLocalPlayerController(GetWorld()) : nullptr;
		const AActor* Source = Params.GetEffectCauser();
		if (!IsValid(Source) || !Source->Implements<UMobaTeamAgentInterface>())
			Source = Target;
		if (Params.MatchedTagName == GameplayCue_Milady_Drone && IsValid(Target->GetOwner()))
			Source = Target->GetOwner();
		const bool bEnemy = Viewer && IMobaTeamAgentInterface::AreHostile(Viewer->GetPawn(), Source);
		ActiveStyle = Params.MatchedTagName;
		Carrier = Target;
		if (auto* Track = Target->FindComponentByClass<UMobaStatusTimeline>())
			Track->VisibilityChanged.AddUObject(this, &AMobaGCN_Sigil::UpdateVisuals);
		RingStart = GetWorld()->GetTimeSeconds();
		NextPulse = Style->RepeatInterval;
		PulseIndex = 0;
		Accent = Palette->AddAccent(*this, *Style, Radius, Z);
		if (Accent)
		{
			AccentSize = Accent->GetRelativeScale3D();
			AccentOffset = Accent->GetRelativeLocation();
			Star = Accent->CreateDynamicMaterialInstance(0);
			for (int i = 1; i < Accent->GetNumMaterials(); ++i)
				Accent->SetMaterial(i, Star);
		}
		const FVector Offset = Style->ParticleOffset + FVector(0, 0, Z);
		auto AddLayer = [&](UParticleSystem* Template) {
			if (auto* FX = Palette->Emit(*this, Template, Offset, Style->ParticleScale))
				Particles.Add(FX);
		};
		if (ActiveStyle == GameplayCue_LiuEr_Enhanced && Pawn && Pawn->GetMesh()->DoesSocketExist(TEXT("hand_r")))
		{
			if (auto* FX = Palette->Emit(*this, Style->LoopParticle, FVector::ZeroVector, Style->ParticleScale,
			                             Pawn->GetMesh(), TEXT("hand_r")))
				Particles.Add(FX);
		}
		else
			AddLayer(Style->LoopParticle);
		AddLayer(Style->BurstParticle);
		for (auto& Layer : Style->Layers)
			AddLayer(Layer);
		GetWorldTimerManager().SetTimer(VisualTimer, this, &AMobaGCN_Sigil::UpdateVisuals, .033f, true);
		OuterRing->SetVisibility(false);
		if (PulseMaterial)
		{
			OuterRing->SetDecalMaterial(PulseMaterial);
			OuterRing->SetRelativeLocation(FVector::ZeroVector);
			OuterRing->SetRelativeScale3D(FVector::OneVector);
		}
		if (ActiveStyle == GameplayCue_Milady_UltMark && BeaconMesh && BeaconGlow)
		{
			Beacon = NewObject<USkeletalMeshComponent>(this);
			Beacon->SetupAttachment(RootComponent);
			Beacon->SetCanEverAffectNavigation(false);
			Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Beacon->SetSkeletalMeshAsset(BeaconMesh);
			Beacon->RegisterComponent();
			BeaconMID = UMaterialInstanceDynamic::Create(BeaconGlow, this);
			for (int32 I = 0; I < Beacon->GetNumMaterials(); ++I)
				Beacon->SetMaterial(I, BeaconMID);
			ChargeHits = 0;
			BeaconPhase = 0;
			LastVisualTime = RingStart;
		}
		if (ActiveStyle == GameplayCue_Milady_Frenzy && Pawn)
		{
			ScaledBody = Pawn->GetMesh();
			InitialScale = ScaledBody->GetRelativeScale3D();
			ScaledBody->SetRelativeScale3D(InitialScale * 1.14);
		}
		Inner->DecalSize = FVector(240, Radius / .96f, Radius / .96f);
		Inner->SetDecalMaterial(Style->Ground);
		if (auto* Material = Inner->CreateDynamicMaterialInstance())
		{
			Style->Apply(*Material, bEnemy, RingStart);
			Inner->SetVisibility(true);
			UpdateVisuals();
			return true;
		}
	}
	if (CountdownSeconds > 0)
	{
		RingStart = GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(RingTimer, this, &AMobaGCN_Sigil::ShrinkRing, .05f, true);
	}
	for (auto* Ring : {Inner.Get(), OuterRing.Get()})
	{
		const float Size = Radius * (Ring == Inner ? 1.23f : 1.47f);
		Ring->DecalSize = FVector(240, Size, Size);
		Ring->SetDecalMaterial(RingMaterial);
		if (auto* Material = Ring->CreateDynamicMaterialInstance())
		{
			Material->SetVectorParameterValue(TEXT("Tint"), Ring == Inner ? Color : FLinearColor(1, .61f, .11f));
			Material->SetScalarParameterValue(TEXT("Strength"), 2.f);
		}
		Ring->SetVisibility(Ring == Inner || bDoubleRing);
	}
	return true;
}
void AMobaGCN_Sigil::StopLayers()
{
	GetWorldTimerManager().ClearTimer(VisualTimer);
	if (IsValid(Beacon))
		Beacon->DestroyComponent();
	Beacon = nullptr;
	BeaconMID = nullptr;
	if (ScaledBody.IsValid())
		ScaledBody->SetRelativeScale3D(InitialScale);
	ScaledBody.Reset();
	for (auto& FX : Particles)
		if (IsValid(FX))
		{
			FX->DeactivateSystem();
			FX->DestroyComponent();
		}
	Particles.Reset();
	ClearAnchorGuide();
	if (IsValid(AnchorCore))
		AnchorCore->DestroyComponent();
	AnchorCore = nullptr;
	if (IsValid(Accent))
		Accent->DestroyComponent();
	Accent = nullptr;
	Star = nullptr;
	if (Carrier.IsValid())
		if (auto* Track = Carrier->FindComponentByClass<UMobaStatusTimeline>())
			Track->VisibilityChanged.RemoveAll(this);
	Carrier.Reset();
	ActiveStyle = {};
}

void AMobaGCN_Sigil::UpdateAnchor(AActor* Target, const UMobaCuePalette* Palette, bool bVisible)
{
	if (!AnchorCore && bVisible)
	{
		AnchorCore = Palette->AddGlyph(*this, "AnchorCore", 4, {78, 176});
		if (AnchorCore)
			AnchorCore->SetRelativeLocation(FVector(0, 0, 78));
	}
	if (AnchorCore)
		AnchorCore->SetVisibility(bVisible);

	const auto* PC = GetWorld()->GetFirstPlayerController();
	const auto* Hero = PC ? Cast<AMobaHainuo>(PC->GetPawn()) : nullptr;
	// The replicated pointer is owner-only. Seeing another player's beacon grants no guide.
	auto* Root = IsValid(Hero) ? Hero->GetRootComponent() : nullptr;
	if (!Root || !Hero->IsLocallyControlled() || Hero->Anchor.Get() != Target || !Palette->GuideMaterial)
	{
		ClearAnchorGuide();
		return;
	}
	if (GuideRoot.Get() != Root || !IsValid(AnchorGuide))
		ClearAnchorGuide();
	if (!bVisible || !UMobaStatusTimeline::Visible(Hero) ||
	    FVector::Dist2D(Target->GetActorLocation(), Hero->GetActorLocation()) <= 220)
	{
		if (AnchorGuide)
			AnchorGuide->SetVisibility(false);
		return;
	}
	if (!AnchorGuide)
	{
		AnchorGuide = NewObject<UDecalComponent>(this, NAME_None, RF_Transient);
		AnchorGuide->SetupAttachment(Root);
		AnchorGuide->SetAbsolute(false, true, true);
		AnchorGuide->ComponentTags.Add("AnchorGuide");
		AnchorGuide->DecalSize = FVector(96, 48, 72);
		AnchorGuide->SetFadeScreenSize(.001f);
		AnchorGuide->SetDecalMaterial(Palette->GuideMaterial);
		AnchorGuide->RegisterComponent();
		GuideRoot = Root;
		GuideTransformHandle =
		    Root->TransformUpdated.AddWeakLambda(this, [this](USceneComponent*, EUpdateTransformFlags, ETeleportType) {
			    if (IsValid(AnchorGuide) && AnchorGuide->IsVisible())
				    AlignAnchorGuide();
		    });
	}
	AlignAnchorGuide();
}

void AMobaGCN_Sigil::ClearAnchorGuide()
{
	if (auto* Root = GuideRoot.Get())
		Root->TransformUpdated.Remove(GuideTransformHandle);
	GuideTransformHandle.Reset();
	GuideRoot.Reset();
	if (IsValid(AnchorGuide))
		AnchorGuide->DestroyComponent();
	AnchorGuide = nullptr;
}

void AMobaGCN_Sigil::AlignAnchorGuide()
{
	const auto* Root = GuideRoot.Get();
	const auto* Hero = Root ? Cast<AMobaHainuo>(Root->GetOwner()) : nullptr;
	const auto* Target = Carrier.Get();
	if (!Target || !IsValid(Hero) || !Hero->IsLocallyControlled() || Hero->Anchor.Get() != Target ||
	    FVector::Dist2D(Target->GetActorLocation(), Hero->GetActorLocation()) <= 220)
	{
		AnchorGuide->SetVisibility(false);
		return;
	}
	const auto Direction = (Target->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
	// Absolute rotation locks the decal axes, but its translation still uses the moving root's basis.
	const FVector Offset = Direction * 141 + FVector(0, 0, -Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	AnchorGuide->SetRelativeLocation(Root->GetComponentTransform().InverseTransformVector(Offset));
	AnchorGuide->SetWorldRotation(FRotator(-90, Direction.Rotation().Yaw, 0));
	AnchorGuide->SetVisibility(true);
}

void AMobaGCN_Sigil::UpdateVisuals()
{
	auto* Target = Carrier.Get();
	const auto* Palette = UMobaCuePalette::ForWorld(GetWorld());
	const auto* Style = Palette ? Palette->Styles.Find(ActiveStyle) : nullptr;
	auto* Unit = Cast<IMobaCombatUnitInterface>(Target);
	if (!Target || !Style || (Unit && Unit->IsUnitDead()))
	{
		ClearSigil();
		return;
	}
	const bool bVisible = UMobaStatusTimeline::Visible(Target);
	if (ActiveStyle == GameplayCue_Hainuo_Anchor)
		UpdateAnchor(Target, Palette, bVisible);
	Inner->SetVisibility(bVisible);
	for (auto& FX : Particles)
		if (IsValid(FX))
			FX->SetVisibility(bVisible);
	const float Age = GetWorld()->GetTimeSeconds() - RingStart;
	if (const auto* Drone = Cast<AMobaMiladyDroneActor>(Target))
	{
		const float Fade = Drone->FadeAlpha;
		Inner->SetRelativeScale3D(FVector(1, Fade, Fade));
		for (auto& FX : Particles)
			if (IsValid(FX))
				FX->SetWorldScale3D(FVector(Style->ParticleScale * Fade));
	}
	if (ActiveStyle == GameplayCue_Hainuo_Domain && PulseMaterial)
	{
		const float Size = 680.f * FMath::SmoothStep(0.f, .42f, Age);
		OuterRing->DecalSize = FVector(240, Size / .96f, Size / .96f);
		OuterRing->MarkRenderStateDirty();
		OuterRing->SetVisibility(bVisible && Age < .48f);
	}
	if (ActiveStyle == GameplayCue_LiuEr_Enhanced && PulseMaterial)
	{
		auto* Caster = Cast<AMobaLiuErCharacter>(Target);
		auto* Lock = Caster && Caster->IsLocallyControlled() ? Caster->LeapTarget() : nullptr;
		OuterRing->SetVisibility(bVisible && Lock);
		if (Lock)
		{
			OuterRing->SetWorldLocation(Lock->GetActorLocation());
			OuterRing->DecalSize = FVector(250, 77, 77);
			OuterRing->MarkRenderStateDirty();
		}
	}
	if (Beacon && BeaconMID)
	{
		const float Heat = FMath::Min(12, ChargeHits) * .13f;
		const double Now = GetWorld()->GetTimeSeconds();
		BeaconPhase += (Now - LastVisualTime) * (3.6f + Heat * 6);
		LastVisualTime = Now;
		const float Pulse = .5f + .5f * FMath::Sin(BeaconPhase * 2);
		const float Z = Target->IsA<ACharacter>() ? 293.f : 410.f;
		Beacon->SetVisibility(bVisible);
		Beacon->SetRelativeLocationAndRotation(
		    FVector(50 * FMath::Cos(BeaconPhase), 50 * FMath::Sin(BeaconPhase), Z + 12 * Pulse),
		    FRotator(-12, FMath::RadiansToDegrees(BeaconPhase), 13));
		Beacon->SetRelativeScale3D(FVector(1.1f + Heat * .24f));
		BeaconMID->SetScalarParameterValue(TEXT("Heat"), Heat + Pulse * .3f);
		OuterRing->SetVisibility(bVisible && PulseMaterial);
		OuterRing->DecalSize = FVector(320, 120 + 75 * Pulse, 120 + 75 * Pulse);
		OuterRing->MarkRenderStateDirty();
	}
	if (ActiveStyle == GameplayCue_Milady_Activating && Lifted.IsValid())
	{
		float Fall = FMath::Min(Age / .2f, 1.f);
		Lifted->SetRelativeLocation(OriginalLocation + FVector(0, 0, 420 * (1 - Fall * Fall)));
		if (Fall >= 1)
		{
			Lifted.Reset();
			if (auto* Drop = Palette->Styles.Find(GameplayCue_Milady_Drop); bVisible && Drop)
				if (auto* Burst =
				        Palette->Emit(*this, Drop->BurstParticle ? Drop->BurstParticle.Get() : Drop->LoopParticle.Get(),
				                      FVector(0, 0, -65), .6f))
					Particles.Add(Burst);
		}
	}
	if (Accent)
	{
		Accent->SetVisibility(bVisible);
		Accent->SetRelativeRotation(FRotator(68, Age * 32, 0));
		Accent->SetRelativeScale3D(AccentSize);
		Accent->SetRelativeLocation(AccentOffset);
		if (Star)
			Star->SetScalarParameterValue("Opacity", 1.f);
	}
	if (!bVisible || Style->RepeatInterval <= 0 || Age < NextPulse || Particles.IsEmpty())
		return;
	NextPulse = Age + Style->RepeatInterval;
	++PulseIndex;
	if (IsValid(Particles[0]))
		Particles[0]->ActivateSystem(true);
}

void AMobaGCN_Sigil::ShrinkRing()
{
	const float Fraction = FMath::Clamp(1. - (GetWorld()->GetTimeSeconds() - RingStart) / CountdownSeconds, .05, 1.);
	Inner->SetRelativeScale3D(FVector(1, Fraction, Fraction));
	if (Fraction <= .05f)
		GetWorldTimerManager().ClearTimer(RingTimer);
}
void AMobaGCN_Sigil::RestoreMesh()
{
	if (Lifted.IsValid())
		Lifted->SetRelativeLocation(OriginalLocation);
	Lifted.Reset();
}
void AMobaGCN_Sigil::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearSigil();
	Super::EndPlay(Reason);
}
bool AMobaGCN_Sigil::Recycle()
{
	ClearSigil();
	return Super::Recycle();
}
void AMobaGCN_Sigil::ClearSigil()
{
	RestoreMesh();
	StopLayers();
	GetWorldTimerManager().ClearTimer(RingTimer);
	Inner->SetVisibility(false);
	OuterRing->SetVisibility(false);
}
bool AMobaGCN_Sigil::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters&)
{
	if (Carrier.IsValid() && Target == Carrier.Get() && UMobaStatusTimeline::Visible(Target) && Inner->IsVisible())
	{
		const auto* Palette = UMobaCuePalette::ForWorld(GetWorld());
		const auto* Style = Palette ? Palette->Styles.Find(ActiveStyle) : nullptr;
		if (Style && Style->ExitParticle)
			UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, Style->ExitParticle, Target->GetActorLocation(),
			                                                FRotator::ZeroRotator, FVector(Style->ParticleScale), true,
			                                                EPSCPoolMethod::AutoRelease);
	}
	ClearSigil();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	return true;
}
