#include "Hero/MobaHainuo.h"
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
#include "Materials/MaterialInstanceDynamic.h"

using namespace MobaTags;

AMobaGCN_Sigil::AMobaGCN_Sigil(const FObjectInitializer &Init) : Super(Init)
{
	bAutoDestroyOnRemove = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
	Inner = CreateDefaultSubobject<UDecalComponent>(TEXT("InnerRing"));
	OuterRing = CreateDefaultSubobject<UDecalComponent>(TEXT("OuterRing"));
	for (auto *Ring : {Inner.Get(), OuterRing.Get()})
	{
		Ring->SetupAttachment(RootComponent);
		Ring->SetRelativeRotation(FRotator(-90, 0, 0));
		Ring->SetFadeScreenSize(.001f);
		Ring->SetVisibility(false);
	}
}
bool AMobaGCN_Sigil::WhileActive_Implementation(AActor *Target, const FGameplayCueParameters &)
{
	if (!IsValid(Target) || !RingMaterial || GetNetMode() == NM_DedicatedServer)
		return false;
	AttachToActor(Target, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Inner->SetRelativeScale3D(FVector::OneVector);
	if (CountdownSeconds > 0)
	{
		RingStart = GetWorld()->GetTimeSeconds();
		GetWorldTimerManager().SetTimer(RingTimer, this, &AMobaGCN_Sigil::ShrinkRing, .05f, true);
	}
	for (auto *Ring : {Inner.Get(), OuterRing.Get()})
	{
		const float Size = Radius * (Ring == Inner ? 1.23f : 1.47f);
		Ring->DecalSize = FVector(240, Size, Size);
		Ring->SetDecalMaterial(RingMaterial);
		if (auto *Material = Ring->CreateDynamicMaterialInstance())
		{
			Material->SetVectorParameterValue(TEXT("Tint"), Ring == Inner ? Color : FLinearColor(1, .61f, .11f));
			Material->SetScalarParameterValue(TEXT("Strength"), 2.f);
		}
		Ring->SetVisibility(Ring == Inner || bDoubleRing);
	}
	return true;
}
void AMobaGCN_Sigil::ShrinkRing()
{
	const float Fraction = FMath::Clamp(1. - (GetWorld()->GetTimeSeconds() - RingStart) / CountdownSeconds, .05, 1.);
	Inner->SetRelativeScale3D(FVector(1, Fraction, Fraction));
	if (Fraction <= .05f)
		GetWorldTimerManager().ClearTimer(RingTimer);
}
void AMobaGCN_Sigil::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(RingTimer);
	Super::EndPlay(Reason);
}
bool AMobaGCN_Sigil::OnRemove_Implementation(AActor *, const FGameplayCueParameters &)
{
	GetWorldTimerManager().ClearTimer(RingTimer);
	Inner->SetVisibility(false);
	OuterRing->SetVisibility(false);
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
void AMobaHainuoAnchor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaHainuoAnchor, Team);
}
UAbilitySystemComponent *AMobaHainuoAnchor::GetAbilitySystemComponent() const
{
	return ASC;
}
void AMobaHainuoAnchor::BeginPlay()
{
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	if (HasAuthority() && BeaconEffect)
		ASC->ApplyGameplayEffectToSelf(BeaconEffect.GetDefaultObject(), 1, ASC->MakeEffectContext());
}
bool AMobaHainuoAnchor::IsNetRelevantFor(const AActor *Viewer, const AActor *, const FVector &) const
{
	auto *PC = Cast<APlayerController>(Viewer);
	auto *PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto *System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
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
void AMobaHainuo::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMobaHainuo, Anchor, COND_OwnerOnly);
}
void AMobaHainuo::PossessedBy(AController *NewController)
{
	Super::PossessedBy(NewController);
	ChangeForm(false);
	Record();
	GetWorldTimerManager().SetTimer(RecordTimer, this, &AMobaHainuo::Record, 5.f, true);
}
void AMobaHainuo::ChangeForm(bool bClose)
{
	auto *ASC = GetAbilitySystemComponent();
	auto *Attr = GetAttributeSet();
	const auto *GE = (bClose ? Melee : Ranged).GetDefaultObject();
	if (!HasAuthority() || !ASC || !Attr || !GE ||
		ASC->HasMatchingGameplayTag(bClose ? State_Form_Melee : State_Form_Ranged))
		return;
	float Fraction = Attr->GetHealth() / FMath::Max(1.f, Attr->GetMaxHealth());
	if (Form.IsValid())
		ASC->RemoveActiveGameplayEffect(Form);
	Form = ASC->ApplyGameplayEffectToSelf(GE, 1, ASC->MakeEffectContext());
	Attr->SetHealth(Attr->GetMaxHealth() * Fraction);
	if (bClose && Form.IsValid())
	{
		ExpireShield();
		ShieldLeft = 80;
		Attr->SetShield(Attr->GetShield() + ShieldLeft);
		Attr->OnShieldAbsorbedDamage.AddUniqueDynamic(this, &AMobaHainuo::Absorbed);
		GetWorldTimerManager().SetTimer(ShieldTimer, this, &AMobaHainuo::ExpireShield, 2.f, false);
	}
	ForceNetUpdate();
}
void AMobaHainuo::Absorbed(AActor *Victim, AActor *, float Amount)
{
	if (Victim == this)
		ShieldLeft = FMath::Max(0.f, ShieldLeft - Amount);
}
void AMobaHainuo::ExpireShield()
{
	GetWorldTimerManager().ClearTimer(ShieldTimer);
	if (auto *Attr = GetAttributeSet())
	{
		Attr->OnShieldAbsorbedDamage.RemoveDynamic(this, &AMobaHainuo::Absorbed);
		if (ShieldLeft > 0)
			Attr->SetShield(FMath::Max(0.f, Attr->GetShield() - ShieldLeft));
	}
	ShieldLeft = 0;
}
void AMobaHainuo::ClearAnchor()
{
	if (IsValid(Anchor))
		Anchor->Destroy();
	Anchor = nullptr;
}
void AMobaHainuo::HandleDeath(AActor *Killer)
{
	if (HasAuthority())
	{
		ClearAnchor();
		ExpireShield();
		ChangeForm(false);
	}
	Super::HandleDeath(Killer);
}
void AMobaHainuo::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(RecordTimer);
	if (HasAuthority())
	{
		ClearAnchor();
		ExpireShield();
		if (auto *ASC = GetAbilitySystemComponent(); ASC && Form.IsValid())
			ASC->RemoveActiveGameplayEffect(Form);
	}
	Super::EndPlay(Reason);
}
bool AMobaHainuo::CanRecall() const
{
	return IsValid(Anchor) && (!HasAuthority() || GetWorld()->GetTimeSeconds() - Anchor->RecordedTimestamp <= 8.);
}
void AMobaHainuo::Record()
{
	auto *ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || !AnchorClass || !GetAttributeSet() || !IsTargetableForCombat() ||
		!ASC->HasMatchingGameplayTag(State_Form_Ranged) || GetCharacterMovement()->IsFalling())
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
	Anchor->SetLifeSpan(8.f);
	ForceNetUpdate();
}
bool AMobaHainuo::Rewind()
{
	if (!HasAuthority() || !IsValid(Anchor) || IsDead() || !GetAttributeSet())
		return false;
	const FVector Point = Anchor->RecordedLocation;
	auto *Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Floor;
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!Nav || !Nav->ProjectPointToNavigation(Point - FVector(0, 0, Half), Floor, FVector(70, 70, 110)))
		return false;
	GetCharacterMovement()->StopMovementImmediately();
	if (!TeleportTo(Floor.Location + FVector(0, 0, Half + 2), GetActorRotation(), false, false))
		return false;
	auto *Stats = GetAttributeSet();
	Stats->SetHealth(FMath::Clamp(FMath::Max(Stats->GetHealth(), Anchor->RecordedHealth), 1.f, Stats->GetMaxHealth()));
	ClearAnchor();
	ForceNetUpdate();
	return true;
}

static void MarkFate(AActor *Source, AActor *Target, TSubclassOf<UGameplayEffect> Effect)
{
	auto *From = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Source);
	auto *To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!From || !To || !Effect || !IMobaCombatUnitInterface::CanAttack(Source, Target) ||
		CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag().MatchesTag(Unit_Structure))
		return;
	To->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(State_Mark_Hainuo));
	auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
	if (Spec.IsValid())
		From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
}
void AMobaHainuoBolt::OnServerHit(AActor &Target, float Damage)
{
	auto *Source = GetOwner();
	MarkFate(Source, &Target, MarkEffect);
	if (!Echo || !Source || !HasAuthority())
		return;
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Target.GetActorLocation(), FQuat::Identity,
										 FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(900),
										 FCollisionQueryParams(SCENE_QUERY_STAT(HainuoEcho), false, &Target));
	TSet<AActor *> Seen;
	for (const auto &Hit : Hits)
	{
		auto *Other = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Source, Other) || Seen.Contains(Other) ||
			!UMobaVisionSubsystem::CanSee(Source, Other))
			continue;
		Seen.Add(Other);
		auto *ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Other);
		if (!ASC || !ASC->HasMatchingGameplayTag(State_Mark_Hainuo))
			continue;
		const FVector Start = Target.GetActorLocation() + FVector(0, 0, 175);
		Launch(*Source, Echo, Start, (Other->GetActorLocation() - Start).GetSafeNormal(), Other, EchoDamage,
			   .6f * Damage);
	}
}
float UMobaGA_Hainuo::GetCastRangeFor(const UAbilitySystemComponent &ASC) const
{
	return StartupInputTag == Ability_Attack_Basic && ASC.HasMatchingGameplayTag(State_Form_Melee) ? 260.f
																								   : GetCastRange();
}
bool UMobaGA_Hainuo::PreviewFor(const UAbilitySystemComponent &ASC, FMobaAbilityPreviewInfo &Out) const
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
bool UMobaGA_Hainuo::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *Info,
										const FGameplayTagContainer *SourceTags,
										const FGameplayTagContainer *TargetTags,
										FGameplayTagContainer *OptionalRelevantTags) const
{
	auto *Hero = Info ? Cast<AMobaHainuo>(Info->AvatarActor.Get()) : nullptr;
	return Hero && (StartupInputTag != Ability_Skill_E || Hero->CanRecall()) &&
		   Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, OptionalRelevantTags);
}
UAnimMontage *UMobaGA_Hainuo::PrepareAttack(AActor *Source)
{
	if (HasAuthority(&CurrentActivationInfo))
	{
		if (StartupInputTag == Ability_Skill_E)
		{
			auto *Hero = CastChecked<AMobaHainuo>(Source);
			if (Hero->CanRecall())
			{
				Hero->Anchor->SetLifeSpan(2);

				Protection = Status(Source, Recall);
			}
		}
		else if (StartupInputTag == Ability_Skill_W || StartupInputTag == Ability_Skill_Q)
			CastChecked<AMobaHainuo>(Source)->Record();
	}
	if (Sweep && GetAbilitySystemComponentFromActorInfo()->HasMatchingGameplayTag(State_Form_Melee))
		return Sweep;
	return AttackMontage;
}
void UMobaGA_Hainuo::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo *Info,
								const FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
	if (Protection.IsValid() && Info && Info->AbilitySystemComponent.IsValid())
		Info->AbilitySystemComponent->RemoveActiveGameplayEffect(Protection);
	Protection.Invalidate();
	Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
void UMobaGA_Hainuo::ResolveHit_Implementation(AActor *Source)
{
	auto *Hero = CastChecked<AMobaHainuo>(Source);
	auto *ASC = Hero->GetAbilitySystemComponent();
	if (StartupInputTag == Ability_Skill_W)
	{
		SafeDash(*Hero, 450);
		bool bClose = false;
		for (auto *Enemy : FindActorsInAimSphere(0, 550))
			if (Enemy->IsA<AMobaHeroCharacter>() && CanHit(Hero, Enemy) &&
				FVector::Dist2D(Hero->GetActorLocation(), Enemy->GetActorLocation()) <= 550)
			{
				bClose = true;
				break;
			}
		Hero->ChangeForm(bClose);
		if (!bClose)
		{
			Status(Hero, Haste);
			Hero->Record();
		}
		return;
	}
	if (StartupInputTag == Ability_Skill_E)
	{
		if (!Protection.IsValid() || !Hero->Rewind())
			return;
		ASC->RemoveActiveGameplayEffect(Protection);
		Protection.Invalidate();
		Impact(GameplayCue_Hainuo_Shock, Hero->GetActorLocation(), 380);
		for (auto *Enemy : FindActorsInAimSphere(0, 380))
			if (CanHit(Hero, Enemy))
				ApplyDamageToTarget(Enemy, CalculateSkillDamage());
		return;
	}
	const bool bBasic = StartupInputTag == Ability_Attack_Basic;
	if (ASC->HasMatchingGameplayTag(State_Form_Melee))
	{
		int32 Healing = 0;
		for (auto *Enemy : FindActorsInAimSphere(0, bBasic ? 260 : 300))
		{
			if (!CanHit(Hero, Enemy) || (bBasic && !UMobaVisionSubsystem::CanSee(Hero, Enemy)))
				continue;
			if (!ApplyDamageToTarget(Enemy, CalculateSkillDamage()))
				continue;
			MarkFate(Hero, Enemy, MarkEffect);
			if (!bBasic && Enemy->IsA<APawn>())
				Healing += Enemy->IsA<AMobaHeroCharacter>() ? 80 : 40;
		}
		if (Healing)
			UMobaRecoveryEffect::Restore(ASC, UMobaRecoveryEffect::StaticClass(), FMath::Min(Healing, 200), 0);
		return;
	}
	auto *Target = bBasic ? PickTarget(Hero, GetCastRangeFor(*ASC)) : nullptr;
	if (bBasic && !Target)
		return;
	AMobaProjectileBase::Launch(*Hero, Shot, Hero->GetActorLocation(), GetAttackDirection(), Target, DamageEffectClass,
								CalculateSkillDamage());
}
