#include "Presentation/MobaGCN_Sigil.h"
#include "Presentation/MobaGCN_Armament.h"
#include "Presentation/MobaBattleAudio.h"
#include "Components/AudioComponent.h"
#include "Presentation/MobaVolumeFX.h"
#include "Hero/LiuEr/MobaGoldenStaffActor.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/Milady/MobaMiladyDroneActor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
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
#include "Presentation/MobaSkillIndicator.h"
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
			if (auto* Player = Cast<AMobaHeroCharacter>(Target))
				Player->FinishMeshEase();
			Lifted = Hero->GetMesh();
			OriginalLocation = Lifted->GetRelativeLocation();
			bPoleRising = Params.MatchedTagName == GameplayCue_LiuEr_PoleVault;
			if (bPoleRising)
			{
				// This compressed crouch folds simulated shoulder vertices through the back
				// even after a reset. Use the authored cape weights for the held pose only.
				SavedClothBlend = Lifted->ClothBlendWeight;
				Lifted->ClothBlendWeight = 0.f;
				Lifted->ForceClothNextUpdateTeleportAndReset();
			}
			if (Params.MatchedTagName == GameplayCue_Milady_Activating)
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
		if (UMobaStatusTimeline::Visible(Target))
		{
			// PortalOut arrives before the new form tag. Use the form cue itself.
			if (ActiveStyle == GameplayCue_Hainuo_FormMelee)
				UMobaBattleAudio::Play(Target, "ToMelee", .5f);
			else if (ActiveStyle == GameplayCue_Hainuo_Anchor)
				UMobaBattleAudio::Play(Target, "Anchor", .45f);
			else if (ActiveStyle == GameplayCue_Milady_UltMark)
				UMobaBattleAudio::Play(Target, "Shock", .8f);
		}
		if (ActiveStyle == GameplayCue_LiuEr_PoleVault && SupportClass)
		{
			const FTransform Pose(Target->GetActorRotation(), Target->GetActorLocation() + FVector(0,0,Z));
			Support = GetWorld()->SpawnActorDeferred<AMobaGoldenStaffActor>(SupportClass, Pose, Target);
			if (Support)
			{
				Support->bSupport = true;
				Support->FinishSpawning(Pose);
			}
		}
		if (auto* Track = Target->FindComponentByClass<UMobaStatusTimeline>())
			Track->VisibilityChanged.AddUObject(this, &AMobaGCN_Sigil::UpdateVisuals);
		FName Shape;
		if (ActiveStyle == GameplayCue_LiuEr_PoleVault) Shape = "Vortex";
		if (ActiveStyle == GameplayCue_Hainuo_Domain) Shape = "Domain";
		if (ActiveStyle == GameplayCue_Hainuo_Anchor) Shape = "Anchor";
		if (ActiveStyle == GameplayCue_Milady_UltMark) Shape = "Field";
		if (ActiveStyle == GameplayCue_Milady_Drone) Shape = "Jets";
		if (ActiveStyle == GameplayCue_Milady_Frenzy) Shape = "Frenzy";
		if (!Shape.IsNone())
		{
			const bool bGround = Shape=="Vortex" || Shape=="Domain" || Shape=="Anchor";
			Volume = AMobaVolumeFX::Create(this, Shape, Target->GetActorLocation()+FVector(0,0,bGround ? Z : 0.f),
			                              Target->GetActorRotation(), 0, Radius);
		}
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
			Beacon->SetReceivesDecals(false);
			Beacon->SetCanEverAffectNavigation(false);
			Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Beacon->SetSkeletalMeshAsset(BeaconMesh);
			Beacon->RegisterComponent();
			BeaconMID = UMaterialInstanceDynamic::Create(BeaconGlow, this);
			for (int32 I = 0; I < Beacon->GetNumMaterials(); ++I)
				Beacon->SetMaterial(I, BeaconMID);
			ChargeDamage = 0;
			BeaconPhase = 0;
			LastVisualTime = RingStart;
		}
		if (ActiveStyle == GameplayCue_Milady_Frenzy && Pawn)
		{
			ScaledBody = Pawn->GetMesh();
			InitialScale = ScaledBody->GetRelativeScale3D();
			ScaledBody->SetRelativeScale3D(InitialScale * 1.14);
		}
		if (ActiveStyle == GameplayCue_LiuEr_Enhanced || Volume)
		{
			Inner->SetVisibility(false);
			UpdateVisuals();
			return true;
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
	if (IsValid(LoopVoice))
		LoopVoice->FadeOut(.065f, 0.f);
	LoopVoice = nullptr;
	GetWorldTimerManager().ClearTimer(VisualTimer);
	if (IsValid(Volume))
		Volume->Destroy();
	Volume = nullptr;
	if (IsValid(Support))
		Support->Destroy();
	Support = nullptr;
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
	if (IsValid(EnhancedGuide)) EnhancedGuide->Destroy();
	EnhancedGuide = nullptr;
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
		AnchorCore = Palette->AddGlyph(*this, "AnchorCore", 4, {60, 134});
		if (AnchorCore)
			AnchorCore->SetRelativeLocation(FVector(0, 0, 78));
	}
	if (AnchorCore)
		AnchorCore->SetVisibility(bVisible);

	const auto* PC = GetWorld()->GetFirstPlayerController();
	const auto* Hero = PC ? Cast<AMobaHainuo>(PC->GetPawn()) : nullptr;
	// The replicated pointer is owner-only. Seeing another player's beacon grants no guide.
	auto* Root = IsValid(Hero) ? Hero->GetRootComponent() : nullptr;
	if (!Root || !Hero->IsLocallyControlled() || Hero->Anchor.Get() != Target || !GuideClass)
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
			AnchorGuide->HidePreview();
		return;
	}
	if (!AnchorGuide)
	{
		AnchorGuide = GetWorld()->SpawnActor<AMobaSkillIndicator>(GuideClass);
		if (!AnchorGuide) return;
		AnchorGuide->Tags.Add(TEXT("AnchorGuide"));
		GuideRoot = Root;
		GuideTransformHandle =
		    Root->TransformUpdated.AddWeakLambda(this, [this](USceneComponent*, EUpdateTransformFlags, ETeleportType) {
			    if (IsValid(AnchorGuide) && !AnchorGuide->IsActorBeingDestroyed())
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
		AnchorGuide->Destroy();
	AnchorGuide = nullptr;
}

void AMobaGCN_Sigil::AlignAnchorGuide()
{
	const auto* Root = GuideRoot.Get();
	const auto* Hero = Root ? Cast<AMobaHainuo>(Root->GetOwner()) : nullptr;
	const auto* Target = Carrier.Get();
	if (!Target || !UMobaStatusTimeline::Visible(Target) || !IsValid(Hero) || !UMobaStatusTimeline::Visible(Hero) || !Hero->IsLocallyControlled() || Hero->Anchor.Get() != Target ||
	    FVector::Dist2D(Target->GetActorLocation(), Hero->GetActorLocation()) <= 220)
	{
		AnchorGuide->HidePreview();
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
	AnchorGuide->ShowPreviewState(State);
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
	if (!bVisible && IsValid(LoopVoice))
	{
		LoopVoice->Stop();
		LoopVoice = nullptr;
	}
	if (bVisible && !IsValid(LoopVoice))
	{
		if (ActiveStyle == GameplayCue_LiuEr_PoleVault)
			LoopVoice = UMobaBattleAudio::Play(Target, "PoleWind", .16f, true);
		else if (ActiveStyle == GameplayCue_Utility_Recovery)
			LoopVoice = UMobaBattleAudio::Play(Target, "Stardust", .085f, true);
		else if (ActiveStyle == GameplayCue_Hainuo_Domain)
			LoopVoice = UMobaBattleAudio::Play(Target, "Stardust", .13f, true);
		else if (ActiveStyle == GameplayCue_Milady_Drone)
			LoopVoice = UMobaBattleAudio::Play(Target, "Rotor", .11f, true);
		else if (ActiveStyle == GameplayCue_Milady_UltMark)
			LoopVoice = UMobaBattleAudio::Play(Target, "Charge", .13f, true);
	}
	if (ActiveStyle == GameplayCue_Hainuo_Anchor)
		UpdateAnchor(Target, Palette, bVisible);
	if (Volume)
	{
		Volume->SetActorHiddenInGame(!bVisible);
		if (ActiveStyle == GameplayCue_Milady_Frenzy && ScaledBody.IsValid() && bVisible)
		{
			const auto Head = ScaledBody->GetSocketLocation(TEXT("Head"));
			const auto Speed = FMath::Clamp(Target->GetVelocity().Size2D() / 545., 0., 1.);
			Volume->SetCharge(Speed, 0, Volume->GetActorTransform().InverseTransformPosition(Head));
		}
	}
	Inner->SetVisibility(bVisible && !Volume && ActiveStyle != GameplayCue_LiuEr_Enhanced);
	for (auto& FX : Particles)
		if (IsValid(FX))
			FX->SetVisibility(bVisible);
	const float Age = GetWorld()->GetTimeSeconds() - RingStart;
	if (const auto* Drone = Cast<AMobaMiladyDroneActor>(Target))
	{
		const float Fade = Drone->FadeAlpha;
		if (Volume) Volume->Intensity = Fade;
		Inner->SetRelativeScale3D(FVector(1, Fade, Fade));
		for (auto& FX : Particles)
			if (IsValid(FX))
				FX->SetWorldScale3D(FVector(Style->ParticleScale * Fade));
	}
	if (Lifted.IsValid() && ActiveStyle == GameplayCue_LiuEr_PoleVault)
	{
		const float Rise = FMath::SmoothStep(0.f, .16f, Age);
		Lifted->SetRelativeLocation(OriginalLocation + FVector(0, 0, LiftHeight * Rise));
		// Discard the final lift velocity once, then let the solver settle at full height.
		if (bPoleRising && Rise >= 1.f)
		{
			Lifted->ForceClothNextUpdateTeleportAndReset();
			bPoleRising = false;
		}
		if (IsValid(Support))
		{
			const FVector Feet = (Lifted->GetSocketLocation("ball_l") + Lifted->GetSocketLocation("ball_r")) * .5;
			const auto* Hero = CastChecked<ACharacter>(Target);
			const FVector Ground = Hero->GetNavAgentLocation();
			Support->SetActorHiddenInGame(!bVisible);
			Support->SetActorLocation(Ground);
			Support->SetActorScale3D(FVector(.32, .32, FMath::Max(1., Feet.Z - Ground.Z - 4.) / 644.));
		}
	}
	if (Lifted.IsValid() && ActiveStyle == GameplayCue_Hainuo_Domain)
	{
		const float Breath = FMath::Sin(Age * 7);
		const float Lift = (LiftHeight + 6 * Breath) * FMath::SmoothStep(0.f, .26f, Age)
		                   * (1 - FMath::SmoothStep(1.24f, 1.5f, Age));
		Lifted->SetRelativeLocation(OriginalLocation + FVector(0, 0, Lift));
		if (const auto* Mage = Cast<AMobaHainuo>(Target); Mage && Volume)
		{
			// Track the ornament on the authored +Z end even if the hand rotates.
			const auto* Staff = AMobaGCN_Armament::FindPart(*Mage, "HandGrip");
			if (Staff && Staff->GetStaticMesh())
			{
				const auto Bounds = Staff->GetStaticMesh()->GetBounds();
				const FVector Crown = Bounds.Origin + FVector(0, 0, .91 * Bounds.BoxExtent.Z);
				const FVector Tip = Staff->GetComponentTransform().TransformPosition(Crown);
				Volume->SetCharge(.65f + .35f * Breath, Age * 5, Volume->GetActorTransform().InverseTransformPosition(Tip));
			}
		}
	}
	if (ActiveStyle == GameplayCue_LiuEr_Enhanced && GuideClass)
	{
		auto* Caster = Cast<AMobaLiuErCharacter>(Target);
		if (bVisible && Caster && Caster->IsLocallyControlled())
		{
			if (!IsValid(EnhancedGuide))
				EnhancedGuide = GetWorld()->SpawnActor<AMobaSkillIndicator>(GuideClass);
			if (EnhancedGuide)
			{
				auto* Lock = Caster->LeapTarget();
				FMobaIndicatorState State;
				State.bReady = State.bUseCustomAccentColor = true;
				State.CustomAccentColor = FLinearColor(.82f, .30f, .015f);
				State.HeroLocation = Caster->GetActorLocation();
				State.bTargetLocked = IsValid(Lock);
				State.AimCenter = State.bTargetLocked ? Lock->GetActorLocation() : State.HeroLocation;
				State.Preview.Shape = EMobaAbilityPreviewType::SingleTarget;
				State.Preview.CastRange = Radius;
				State.Preview.Radius = 54;
				EnhancedGuide->ShowPreviewState(State);
			}
		}
		else if (EnhancedGuide) EnhancedGuide->HidePreview();
	}
	if (Beacon && BeaconMID)
	{
		const float Heat = FMath::Min(1.65f, ChargeDamage / 580.f);
		if (IsValid(LoopVoice))
		{
			const float Energy = FMath::Clamp(Age / 6.f + .31f * Heat, 0.f, 1.f);
			LoopVoice->SetPitchMultiplier(.82f + .69f * Energy);
			LoopVoice->SetVolumeMultiplier(.13f + .23f * Energy);
		}
		const double Now = GetWorld()->GetTimeSeconds();
		BeaconPhase += (Now - LastVisualTime) * (3.6f + Heat * 6);
		LastVisualTime = Now;
		const float Pulse = .5f + .5f * FMath::Sin(BeaconPhase * 2);
		const float Z = Target->IsA<ACharacter>() ? 79.f : 385.f;
		// Keep the core beside the nameplate on either team, independent of victim facing.
		FVector Eye;
		FRotator View = FRotator::ZeroRotator;
		if (const auto* Viewer = GetWorld()->GetFirstPlayerController())
			Viewer->GetPlayerViewPoint(Eye, View);
		const FVector Side = FRotationMatrix(View).GetUnitAxis(EAxis::Y);
		// Damage numbers leave above and right. Keep the generator below that lane.
		const FVector Toward = -View.Vector().GetSafeNormal2D();
		const FVector Offset = GetActorQuat().UnrotateVector(
		    Side * (165. + 8. * FMath::Cos(BeaconPhase)) + Toward * 46.);
		Beacon->SetVisibility(bVisible);
		Beacon->SetRelativeLocationAndRotation(
		    Offset + FVector(0, 0, Z + 15 * Pulse),
		    FRotator(-12, FMath::RadiansToDegrees(BeaconPhase), 13));
		Beacon->SetRelativeScale3D(FVector(1.87f + Heat * .33f));
		if (Volume) Volume->SetCharge(Heat, BeaconPhase, Beacon->GetRelativeLocation());
		BeaconMID->SetScalarParameterValue(TEXT("Heat"), Heat + Pulse * .3f);
		OuterRing->SetVisibility(false);
		OuterRing->DecalSize = FVector(320, 120 + 75 * Pulse, 120 + 75 * Pulse);
		OuterRing->MarkRenderStateDirty();
	}
	if (ActiveStyle == GameplayCue_Milady_Activating && Lifted.IsValid())
	{
		float Fall = FMath::Min(Age / .25f, 1.f);
		Lifted->SetRelativeLocation(OriginalLocation + FVector(0, 0, 420 * (1 - Fall * Fall)));
		if (Fall >= 1)
		{
			Lifted.Reset();
			if (bVisible)
				UMobaBattleAudio::Play(Target, "Deploy", .66f);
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
void AMobaGCN_Sigil::RestorePoleCloth()
{
	if (SavedClothBlend.IsSet() && Lifted.IsValid())
	{
		Lifted->ClothBlendWeight = SavedClothBlend.GetValue();
		Lifted->ForceClothNextUpdateTeleportAndReset();
	}
	SavedClothBlend.Reset();
	bPoleRising = false;
}

void AMobaGCN_Sigil::RestoreMesh()
{
	if (Lifted.IsValid())
	{
		Lifted->SetRelativeLocation(OriginalLocation);
	}
	RestorePoleCloth();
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
	if (ActiveStyle == GameplayCue_Hainuo_FormMelee && Carrier.IsValid() && Target == Carrier.Get() &&
	    UMobaStatusTimeline::Visible(Target))
		if (const auto* Hero = Cast<AMobaHeroCharacter>(Target); Hero && !Hero->IsDead())
			UMobaBattleAudio::Play(Target, "ToStaff", .5f);
	if (Carrier.IsValid() && Target == Carrier.Get() && UMobaStatusTimeline::Visible(Target) && Inner->IsVisible())
	{
		const auto* Palette = UMobaCuePalette::ForWorld(GetWorld());
		const auto* Style = Palette ? Palette->Styles.Find(ActiveStyle) : nullptr;
		if (Style && Style->ExitParticle)
			UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, Style->ExitParticle, Target->GetActorLocation(),
			                                                FRotator::ZeroRotator, FVector(Style->ParticleScale), true,
			                                                EPSCPoolMethod::AutoRelease);
	}
	if (Lifted.IsValid() && ActiveStyle == GameplayCue_LiuEr_PoleVault)
		if (auto* Hero = Cast<AMobaHeroCharacter>(Target); Hero && !Hero->IsDead())
		{
			RestorePoleCloth();
			Hero->EaseMeshHome(OriginalLocation);
			Lifted.Reset();
		}
	ClearSigil();
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	return true;
}
