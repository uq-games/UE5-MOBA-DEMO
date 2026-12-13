#include "Hero/MobaHainuo.h"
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
	if (Params.MatchedTagName == GameplayCue_LiuEr_UltClones)
		if (auto* Unit = Cast<ACharacter>(Target))
		{
			HiddenBody = Unit->GetMesh();
			HiddenBody->SetVisibility(false, true);
		}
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
		GuideTransformHandle = Root->TransformUpdated.AddWeakLambda(
		    this, [this](USceneComponent*, EUpdateTransformFlags, ETeleportType) {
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
	if (ActiveStyle == GameplayCue_LiuEr_UltClones)
	{
		if (PulseIndex > 3)
			return;
		for (int32 i = 0; i < Particles.Num(); ++i)
			if (auto* FX = Particles[i].Get(); IsValid(FX))
			{
				const float Angle = 45.f + (PulseIndex - i) * 90.f;
				FX->SetRelativeLocation(FRotator(0, Angle, 0).Vector() * 175 + FVector(0, 0, -65));
				FX->ActivateSystem(true);
			}
	}
	else if (IsValid(Particles[0]))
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
	if (HiddenBody.IsValid())
		HiddenBody->SetVisibility(true, true);
	HiddenBody.Reset();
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

AMobaHainuoAnchor::AMobaHainuoAnchor()
{
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
	ASC = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AnchorASC"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	Sight = CreateDefaultSubobject<UMobaVisionComponent>(TEXT("Sight"));
	Sight->VisionRadius = 0;
	Sight->bDynamicMarker = true;
}
void AMobaHainuoAnchor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaHainuoAnchor, Team);
}
UAbilitySystemComponent* AMobaHainuoAnchor::GetAbilitySystemComponent() const
{
	return ASC;
}
void AMobaHainuoAnchor::BeginPlay()
{
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	UMobaCuePalette::DisplayActorCue(ASC, BeaconEffect.GetDefaultObject(), true);
}
void AMobaHainuoAnchor::EndPlay(const EEndPlayReason::Type Reason)
{
	UMobaCuePalette::DisplayActorCue(ASC, BeaconEffect.GetDefaultObject(), false);
	Super::EndPlay(Reason);
}
bool AMobaHainuoAnchor::IsNetRelevantFor(const AActor* Viewer, const AActor*, const FVector&) const
{
	auto* PC = Cast<APlayerController>(Viewer);
	auto* PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto* System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	return PS && System && PS->GetTeamTag().IsValid() && System->IsActorVisibleToTeam(this, PS->GetTeamTag());
}
AMobaHainuo::AMobaHainuo()
{
	Staff = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Staff"));
	Staff->SetupAttachment(GetMesh(), TEXT("hand_l"));
	Staff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Staff->SetCanEverAffectNavigation(false);
	Staff->SetRelativeRotation(FRotator(0, 0, 90));
}
void AMobaHainuo::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMobaHainuo, Anchor, COND_OwnerOnly);
}
void AMobaHainuo::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	ChangeForm(false);
}
void AMobaHainuo::ChangeForm(bool bClose, bool bDash, TSubclassOf<UGameplayEffect> Reduced,
                             TSubclassOf<UGameplayEffect> Full)
{
	auto* ASC = GetAbilitySystemComponent();
	auto* Stats = GetAttributeSet();
	if (!HasAuthority() || !ASC || !Stats)
		return;
	const bool Same = ASC->HasMatchingGameplayTag(bClose ? State_Form_Melee : State_Form_Ranged);
	if (Same && !bDash)
		return;
	if (Same && bDash)
	{
		if (bClose && Stats->GetHealth() > 0.f)
		{
			float HealAmount = 100.f;
			if (const auto* ReducedGE = Reduced.GetDefaultObject(); ReducedGE && !ReducedGE->Modifiers.IsEmpty())
			{
				ReducedGE->Modifiers[0].ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, HealAmount);
			}
			UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(), FMath::Max(0.f, HealAmount), 0.f);
			ForceNetUpdate();
		}
		return;
	}
	const auto* Effect = (bClose ? (Full ? Full : Melee) : Ranged).GetDefaultObject();
	if (!Effect)
		return;
	const float Before = Stats->GetHealth();
	if (Form.IsValid())
		ASC->RemoveActiveGameplayEffect(Form);
	const float Base = Stats->GetMaxHealth();
	Form = ASC->ApplyGameplayEffectToSelf(Effect, 1, ASC->MakeEffectContext());
	if (Before > 0)
		Stats->SetHealth(
		    FMath::Clamp(Before + FMath::Max(0.f, Stats->GetMaxHealth() - Base), 1.f, Stats->GetMaxHealth()));
	ForceNetUpdate();
}
void AMobaHainuo::ClearAnchor()
{
	if (IsValid(Anchor))
		Anchor->Destroy();
	Anchor = nullptr;
}
void AMobaHainuo::HandleDeath(AActor* Killer)
{
	if (HasAuthority())
	{
		ClearAnchor();

		ChangeForm(false);
	}
	Super::HandleDeath(Killer);
}
void AMobaHainuo::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority())
	{
		ClearAnchor();

		if (auto* ASC = GetAbilitySystemComponent(); ASC && Form.IsValid())
			ASC->RemoveActiveGameplayEffect(Form);
	}
	Super::EndPlay(Reason);
}
bool AMobaHainuo::CanRecall() const
{
	return IsValid(Anchor);
}
void AMobaHainuo::Record()
{
	auto* ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || !AnchorClass || !GetAttributeSet() || !IsTargetableForCombat() ||
	    !ASC->HasMatchingGameplayTag(State_Form_Ranged))
		return;
	if (MovingBySkill() || ASC->HasMatchingGameplayTag(State_Ability_HainuoDomain))
		return;
	ClearAnchor();
	const FTransform Spot(FRotator::ZeroRotator, GetActorLocation());
	Anchor = GetWorld()->SpawnActorDeferred<AMobaHainuoAnchor>(AnchorClass, Spot, this, this,
	                                                           ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Anchor)
		return;
	Anchor->Team = GetTeamTag();
	Anchor->RecordedLocation = GetActorLocation();
	Anchor->RecordedHealth = GetAttributeSet()->GetHealth();
	Anchor->RecordedTimestamp = GetWorld()->GetTimeSeconds();
	Anchor->FinishSpawning(Spot);
	Anchor->SetReplicateMovement(true);
	ForceNetUpdate();
}
bool AMobaHainuo::Rewind()
{
	if (!HasAuthority() || !IsValid(Anchor) || IsDead() || !GetAttributeSet())
		return false;
	const FVector Point = Anchor->RecordedLocation;
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Floor;
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!Nav || !Nav->ProjectPointToNavigation(Point - FVector(0, 0, Half), Floor, FVector(70, 70, 110)))
		return false;
	GetCharacterMovement()->StopMovementImmediately();
	if (!TeleportTo(Floor.Location + FVector(0, 0, Half + 2), GetActorRotation(), false, false))
		return false;
	ChangeForm(false);
	ClearAnchor();
	ForceNetUpdate();
	return true;
}

static void MarkFate(AActor* Source, AActor* Target, TSubclassOf<UGameplayEffect> Effect)
{
	auto* From = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Source);
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!From || !To || !Effect || !IMobaCombatUnitInterface::CanAttack(Source, Target) ||
	    CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag().MatchesTag(Unit_Structure))
		return;
	To->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(State_Mark_Hainuo));
	auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
	if (Spec.IsValid())
		From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
}
AMobaHainuoBolt::AMobaHainuoBolt()
{
	// M_StarCurrent is translucent. Keep Nanite for opaque assets, use the staff's
	// fallback mesh for the flying spear and echo only.
	Body->bDisallowNanite = true;
}

float AMobaHainuoBolt::ImpactDamage(AActor& Target, float Raw)
{
	if (!Volley)
		return Raw;
	int32& Count = Volley->Hits.FindOrAdd(&Target);
	if (Count++ > 0)
		return Raw * .3f;
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo) && Volley->Credits < 5)
		if (auto* From = Cast<UMobaAbilitySystemComponent>(
		        UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner())))
		{
			++Volley->Credits;
			From->ModifyCooldownByTag(Cooldown_Skill_Q, -.2f);
		}
	return Raw;
}
void AMobaHainuoBolt::OnServerHit(AActor& Target, float Damage)
{
	if (Volley)
	{
		MarkFate(GetOwner(), &Target, MarkEffect);
		return;
	}
	if (BonusMagic <= 0 || !EchoDamage || !IMobaCombatUnitInterface::CanAttack(GetOwner(), &Target))
		return;
	auto* From = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	if (!From || !To)
		return;
	auto Spec = From->MakeOutgoingSpec(EchoDamage, 1, From->MakeEffectContext());
	if (!Spec.IsValid())
		return;
	Spec.Data->AddDynamicAssetTag(Data_Damage_Magic);
	Spec.Data->SetSetByCallerMagnitude(Data_Damage, BonusMagic);
	From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
}
float UMobaGA_Hainuo::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	return StartupInputTag == Ability_Attack_Basic && ASC.HasMatchingGameplayTag(State_Form_Melee) ? 260.f
	                                                                                               : GetCastRange();
}
bool UMobaGA_Hainuo::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (StartupInputTag == Ability_Skill_Q && ASC.HasMatchingGameplayTag(State_Form_Melee))
	{
		Out = {};
		Out.Shape = EMobaAbilityPreviewType::Circle;
		Out.Radius = 300;
		return true;
	}
	return Super::PreviewFor(ASC, Out);
}
bool UMobaGA_Hainuo::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
                                        const FGameplayTagContainer* SourceTags,
                                        const FGameplayTagContainer* TargetTags,
                                        FGameplayTagContainer* OptionalRelevantTags) const
{
	auto* Hero = Info ? Cast<AMobaHainuo>(Info->AvatarActor.Get()) : nullptr;
	return Hero && (StartupInputTag != Ability_Skill_E || Hero->CanRecall()) &&
	       Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
UAnimMontage* UMobaGA_Hainuo::PrepareAttack(AActor* Source)
{
	if (HasAuthority(&CurrentActivationInfo) && StartupInputTag == Ability_Skill_W)
		CastChecked<AMobaHainuo>(Source)->Record();
	return Sweep && GetAbilitySystemComponentFromActorInfo()->HasMatchingGameplayTag(State_Form_Melee)
	           ? Sweep.Get()
			   : NextAttack(Source);
}
bool UMobaGA_Hainuo::BeginSequence(AActor* Source)
{
	if (StartupInputTag == Ability_Skill_W)
	{
		auto* Hero = CastChecked<AMobaHainuo>(Source);
		const auto Start = Hero->GetActorLocation();
		const auto Goal = SafeDash(*Hero, 450);
		Impact(GameplayCue_Hainuo_PortalIn, Start, 120);
		Impact(GameplayCue_Hainuo_PortalIn, (Start + Goal) * .5, 85);
		Travel(*Hero, Goal, .18f, 0, [this, Hero]() { ResolveHit(Hero); });
		return true;
	}
	if (StartupInputTag != Ability_Skill_E)
		return false;
	Protection = Status(Source, Recall);
	UMobaRecoveryEffect::Restore(GetAbilitySystemComponentFromActorInfo(), UMobaRecoveryEffect::StaticClass(),
	                             120 + 40 * (Rank() - 1), 0);
	Source->GetWorldTimerManager().SetTimer(Pulse, this, &UMobaGA_Hainuo::ResolveDomain, 1.5f, false);
	return true;
}
void UMobaGA_Hainuo::ResolveDomain()
{
	auto* Hero = Cast<AMobaHainuo>(GetAvatarActorFromActorInfo());
	if (!IsActive())
		return;
	if (IsValid(Hero) && !Hero->IsDead() && Hero->HasAuthority())
	{
		const FVector Origin = Hero->GetActorLocation();
		Impact(GameplayCue_Hainuo_Shock, Origin, 420);
		for (auto* Target : FindActorsInAimSphere(0, 420))
		{
			if (!CanHit(Hero, Target))
				continue;
			if (ApplyTaggedDamage(Target, CalculateSkillDamage() + 60 * (Rank() - 1), false, false, true))
				MarkFate(Hero, Target, MarkEffect);
		}
		Stage(0);
		Hero->Rewind();
		for (TActorIterator<AMobaTurretActor> It(GetWorld()); It; ++It)
			if (It->GetMobaTeamTag_Implementation() == Hero->GetTeamTag() &&
			    FVector::Dist2D(It->GetActorLocation(), Origin) <= 420)
				It->RewindTower();
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
void UMobaGA_Hainuo::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (GetWorld())
		GetWorld()->GetTimerManager().ClearTimer(Pulse);
	if (Protection.IsValid() && Info && Info->AbilitySystemComponent.IsValid())
		Info->AbilitySystemComponent->RemoveActiveGameplayEffect(Protection);
	Protection.Invalidate();
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
void UMobaGA_Hainuo::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaHainuo>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	bool Melee = ASC->HasMatchingGameplayTag(State_Form_Melee);
	if (StartupInputTag == Ability_Skill_W)
	{

		Impact(GameplayCue_Hainuo_PortalOut, Hero->GetActorLocation(), 120);
		bool Close = false;
		for (auto* Enemy : FindActorsInAimSphere(0, 550))
			if (Enemy->IsA<AMobaHeroCharacter>() && CanHit(Hero, Enemy) && UMobaVisionSubsystem::CanSee(Hero, Enemy) &&
			    FVector::Dist2D(Hero->GetActorLocation(), Enemy->GetActorLocation()) <= 550)
			{
				Close = true;
				break;
			}
		Hero->ChangeForm(Close, true, HalfMelee, FullMelee);
		if (!Close)
		{
			Consume(*ASC, State_Buff_HainuoHaste);
			Status(Hero, Melee ? Haste : HalfHaste);
		}
		return;
	}
	if (StartupInputTag == Ability_Skill_E)
		return;
	const bool Basic = StartupInputTag == Ability_Attack_Basic;
	auto* Stats = Hero->GetAttributeSet();
	const float AP = Stats->GetAbilityPower();
	if (Melee)
	{
		Impact(GameplayCue_Hainuo_Sweep, Hero->GetActorLocation(), Basic ? 260.f : 300.f);
		int32 Marked = 0;
		for (auto* Enemy : FindActorsInAimSphere(0, Basic ? 260 : 300))
		{
			if (!CanHit(Hero, Enemy))
				continue;
			if (Basic)
			{
				if (UMobaVisionSubsystem::CanSee(Hero, Enemy) &&
				    ApplyBasicAttackDamage(Enemy, Stats->GetAttackDamage()) && CanHit(Hero, Enemy))
					ApplyTaggedDamage(Enemy, 28 + .45f * AP, false, false, true);
				continue;
			}
			auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
			if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo))
				++Marked;
			if (!ApplyTaggedDamage(Enemy, CalculateSkillDamage() + 20 * (Rank() - 1), false, false, true))
				continue;
			MarkFate(Hero, Enemy, MarkEffect);
			if (CanApplyCrowdControl(Enemy))
			{
				Consume(*To, State_Debuff_HainuoSlow);
				Status(Enemy, Slow);
			}
		}
		if (Marked)
		{
			const float Mult =
			    1 + FMath::Clamp(1 - Stats->GetHealth() / FMath::Max(1.f, Stats->GetMaxHealth()), 0.f, 1.f);
			UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(),
			                             (45 + .2f * AP) * Mult * FMath::Min(3, Marked), 0);
			ASC->ModifyCooldownByTag(Cooldown_Skill_Q, -.2f * FMath::Min(5, Marked));
		}
		return;
	}
	const auto Origin = Hero->GetActorLocation();
	if (Basic)
	{
		if (auto* Target = PickTarget(Hero, GetCastRangeFor(*ASC)))
			if (auto* Bolt = Cast<AMobaHainuoBolt>(AMobaProjectileBase::Launch(
			        *Hero, Shot, Origin, GetAttackDirection(), Target, DamageEffectClass, Stats->GetAttackDamage())))
				Bolt->BonusMagic = 16 + .28f * AP;
		return;
	}
	auto Context = MakeShared<AMobaHainuoBolt::FVolley>();
	const float Raw = CalculateSkillDamage() + 20 * (Rank() - 1);
	auto Fire = [&](TSubclassOf<AMobaProjectileBase> Class, AActor* Target, FVector From) {
		if (auto* Bolt = Cast<AMobaHainuoBolt>(
		        AMobaProjectileBase::Launch(*Hero, Class, From, GetAttackDirection(), Target, DamageEffectClass, Raw)))
			Bolt->SetVolley(Context);
	};
	Fire(Shot, nullptr, Origin);
	for (auto* Target : FindActorsInAimSphere(0, GetCastRange()))
	{
		if (!CanHit(Hero, Target) || !UMobaVisionSubsystem::CanSee(Hero, Target) ||
		    FVector::DotProduct(Target->GetActorLocation() - Origin, GetAttackDirection()) <= 0)
			continue;
		auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (To && To->HasMatchingGameplayTag(State_Mark_Hainuo))
			Fire(ExtraShot, Target, Origin + FVector(0, 0, 140));
	}
}
