#include "Character/MobaCharacterBase.h"
#include "Combat/MobaCollision.h"
#include "Presentation/MobaBattleAudio.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaRespawnRestoreEffect.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Combat/MobaUnitDeathListener.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "UI/MobaHealthBarWidget.h"
#include "Vision/MobaVision.h"
#include "Framework/MobaPlayerState.h"
#include "Framework/MobaGameState.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

AMobaCharacterBase::AMobaCharacterBase(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<UMobaCharacterMovementComponent>(CharacterMovementComponentName))
{
	ConfigureBody(false);
	StatusTimeline = CreateDefaultSubobject<UMobaStatusTimeline>(TEXT("StatusTimeline"));
	Vision = CreateDefaultSubobject<UMobaVisionComponent>(TEXT("Vision"));
	HardMovementBlockedTags.AddTag(MobaTags::State_Match_Ended);
	HardMovementBlockedTags.AddTag(MobaTags::State_Dead);
	HardMovementBlockedTags.AddTag(MobaTags::State_CrowdControl_Stun);
	HardMovementBlockedTags.AddTag(MobaTags::State_CrowdControl_Root);
	HardMovementBlockedTags.AddTag(MobaTags::State_Ability_CloudRecall);
	HardMovementBlockedTags.AddTag(MobaTags::State_Ability_Recalling);
	HardMovementBlockedTags.AddTag(MobaTags::State_CrowdControl_Airborne);
	HardMovementBlockedTags.AddTag(MobaTags::State_Ability_LiuErWCharging);
	HardMovementBlockedTags.AddTag(MobaTags::State_Ability_LiuErUltStrikes);
	HardMovementBlockedTags.AddTag(MobaTags::State_Ability_LiuErUltChanneling);
	AdditionalMoveCommandBlockedTags.AddTag(MobaTags::State_Combat_Casting);
	OverheadHealthBarComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("OverheadHealthBarComponent"));
	OverheadHealthBarComponent->SetupAttachment(RootComponent);
	OverheadHealthBarComponent->SetWidgetSpace(EWidgetSpace::Screen);
	OverheadHealthBarComponent->SetDrawAtDesiredSize(true);
	OverheadHealthBarComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
}

bool AMobaCharacterBase::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget,
                                          const FVector& SrcLocation) const
{
	const auto* PC = Cast<APlayerController>(RealViewer);
	const auto* PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	if (!PS || !PS->GetTeamTag().IsValid() || PC->GetPawn() == this)
		return Super::IsNetRelevantFor(RealViewer, ViewTarget, SrcLocation);
	const auto* System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	return System && System->IsActorVisibleToTeam(this, PS->GetTeamTag());
}

void AMobaCharacterBase::RefreshBush(FGameplayTag Tag, int32 Count)
{
	if (GetNetMode() == NM_DedicatedServer || !GetMesh())
		return;
	const auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	if (IsLocallyControlled() && IsPlayerControlled() && (Count > 0) != bBushOverlay)
		UMobaBattleAudio::Play(this, "BushRustle", .31f);
	// Flash temporarily owns the overlay. Update the restore target when bush
	// visibility changes during its timer, leaving every base material untouched.
	const bool bFlashing = Flash && GetMesh()->GetOverlayMaterial() == Flash;
	if (Count > 0 && !bBushOverlay && GS && GS->BushMaterial)
	{
		bBushOverlay = true;
		BeforeBush = bFlashing ? PreviousOverlay.Get() : GetMesh()->GetOverlayMaterial();
		if (bFlashing)
			PreviousOverlay = GS->BushMaterial;
		else
			GetMesh()->SetOverlayMaterial(GS->BushMaterial);
	}
	else if (Count <= 0 && bBushOverlay)
	{
		if (bFlashing)
			PreviousOverlay = BeforeBush;
		else
			GetMesh()->SetOverlayMaterial(BeforeBush);
		bBushOverlay = false;
		BeforeBush = nullptr;
	}
	OnBushStateChanged(Count > 0);
}

void AMobaCharacterBase::ConfigureBody(bool bCreep)
{
	bCreepBody = bCreep;
	auto* Body = GetCapsuleComponent();
	Body->SetCollisionObjectType(bCreep ? ECC_MobaCreep : ECC_Pawn);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Body->SetCollisionResponseToChannel(ECC_MobaCreep, bCreep ? ECR_Block : ECR_Overlap);
	GetMesh()->SetCollisionResponseToChannel(ECC_MobaCreep, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void AMobaCharacterBase::BeginPlay()
{
	ConfigureBody(bCreepBody);
	// Single-process PIE is not a dedicated executable. Remove the screen component
	// before Super dispatches its BeginPlay and implicitly instantiates the widget.
	if (GetNetMode() == NM_DedicatedServer && OverheadHealthBarComponent)
	{
		OverheadHealthBarComponent->DestroyComponent();
		OverheadHealthBarComponent = nullptr;
	}
	Super::BeginPlay();
	for (auto* Part : TInlineComponentArray<UPrimitiveComponent*>(this))
		Part->SetReceivesDecals(false);

	if (GetNetMode() == NM_DedicatedServer &&
	    GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered)
	{
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	}

	BindCombatStateCallbacks();
	BindHealthBarWidget();
}

void AMobaCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindCombatStateCallbacks();
	ClearFlash();
	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* AMobaCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

UMobaAttributeSet* AMobaCharacterBase::GetAttributeSet() const
{
	return AttributeSet.Get();
}

FGameplayTag AMobaCharacterBase::GetTeamTag() const
{
	return FGameplayTag();
}

bool AMobaCharacterBase::IsHostileTo(const AActor* OtherActor) const
{
	return IMobaTeamAgentInterface::AreHostile(this, OtherActor);
}

bool AMobaCharacterBase::IsDead() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Dead);
}

bool AMobaCharacterBase::IsHardMovementBlocked() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return ASC && ASC->HasAnyMatchingGameplayTags(HardMovementBlockedTags);
}

bool AMobaCharacterBase::IsMoveCommandBlocked() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return !ASC || ASC->GetAvatarActor() != this || !AttributeSet.IsValid() || IsHardMovementBlocked() ||
	       ASC->HasAnyMatchingGameplayTags(AdditionalMoveCommandBlockedTags);
}

void AMobaCharacterBase::HandleDeath(AActor* KillerActor)
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || ASC->GetAvatarActor() != this || IsDead() || bHandlingDeath)
	{
		return;
	}

	TGuardValue<bool> DeathGuard(bHandlingDeath, true);
	const UGameplayEffect* DeathEffect = DeathEffectClass.GetDefaultObject();
	if (DeathEffect && DeathEffect->DurationPolicy == EGameplayEffectDurationType::Infinite)
	{
		const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(DeathEffectClass, 1.0f, ASC->MakeEffectContext());
		if (Spec.IsValid())
		{
			ActiveDeathEffect = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
		}
	}
	if (!IsDead())
	{
		bAddedLooseDeadTag = true;
		ASC->AddLooseGameplayTag(MobaTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	}

	ASC->CancelAllAbilities();
	ApplyDeathPresentation();

	ForceNetUpdate();
	if (UWorld* World = GetWorld())
	{
		if (IMobaUnitDeathListener* Listener = Cast<IMobaUnitDeathListener>(World->GetAuthGameMode()))
		{
			Listener->HandleUnitDied(*this, KillerActor);
		}
	}
}

bool AMobaCharacterBase::HasExternalDeathTag(const UMobaAbilitySystemComponent& ASC) const
{
	int32 OwnedCount = bAddedLooseDeadTag ? 1 : 0;
	if (const FActiveGameplayEffect* Effect = ASC.GetActiveGameplayEffect(ActiveDeathEffect);
	    Effect && !Effect->bIsInhibited && Effect->Spec.Def)
	{
		// GAS updates the definition tags and dynamic tags separately, once per explicit tag.
		for (const FGameplayTagContainer* GrantedTags :
		     {&Effect->Spec.Def->GetGrantedTags(), &Effect->Spec.DynamicGrantedTags})
		{
			for (const FGameplayTag& Tag : *GrantedTags)
			{
				OwnedCount += Tag.MatchesTag(MobaTags::State_Dead) ? 1 : 0;
			}
		}
	}
	return ASC.GetTagCount(MobaTags::State_Dead) > OwnedCount;
}

bool AMobaCharacterBase::RespawnAt(const AActor& Start)
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || ASC->GetAvatarActor() != this || !IsDead() || bRespawning ||
	    HasExternalDeathTag(*ASC))
	{
		return false;
	}

	TGuardValue<bool> RespawnGuard(bRespawning, true);
	const TSubclassOf<UGameplayEffect> RestoreClass =
	    RespawnRestoreEffectClass ? RespawnRestoreEffectClass
		                          : TSubclassOf<UGameplayEffect>(UMobaRespawnRestoreEffect::StaticClass());
	const UGameplayEffect* RestoreEffect = RestoreClass.GetDefaultObject();
	if (!RestoreEffect || RestoreEffect->DurationPolicy != EGameplayEffectDurationType::Instant)
	{
		return false;
	}
	const FGameplayEffectSpecHandle Restore = ASC->MakeOutgoingSpec(RestoreClass, 1.0f, ASC->MakeEffectContext());
	const FGameplayAttribute Health = UMobaAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Mana = UMobaAttributeSet::GetManaAttribute();
	const float PreviousHealth = ASC->GetNumericAttributeBase(Health);
	const float PreviousMana = ASC->GetNumericAttributeBase(Mana);
	const FVector DeathLocation = GetActorLocation();
	const FRotator DeathRotation = GetActorRotation();
	const FRotator SpawnRotation(0.0, Start.GetActorRotation().Yaw, 0.0);
	if (!Restore.IsValid() || !TeleportTo(Start.GetActorLocation(), SpawnRotation))
	{
		return false;
	}
	// Teleport overlaps can apply state effects synchronously before restoration.
	if (HasExternalDeathTag(*ASC) || !ASC->ApplyGameplayEffectSpecToSelf(*Restore.Data).WasSuccessfullyApplied())
	{
		TeleportTo(DeathLocation, DeathRotation, false, true);
		return false;
	}

	if (HasExternalDeathTag(*ASC))
	{
		ASC->SetNumericAttributeBase(Health, PreviousHealth);
		ASC->SetNumericAttributeBase(Mana, PreviousMana);
		TeleportTo(DeathLocation, DeathRotation, false, true);
		return false;
	}

	if (ActiveDeathEffect.IsValid())
	{
		ASC->RemoveActiveGameplayEffect(ActiveDeathEffect);
		ActiveDeathEffect.Invalidate();
	}
	if (bAddedLooseDeadTag)
	{
		bAddedLooseDeadTag = false;
		ASC->RemoveLooseGameplayTag(MobaTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	}
	if (IsDead())
	{
		// A synchronous effect-removal listener may add another death source during commit.
		bAddedLooseDeadTag = true;
		ASC->AddLooseGameplayTag(MobaTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
		ASC->SetNumericAttributeBase(Health, PreviousHealth);
		ASC->SetNumericAttributeBase(Mana, PreviousMana);
		TeleportTo(DeathLocation, DeathRotation, false, true);
		return false;
	}

	ResetDeathPresentation();
	GetCharacterMovement()->SetDefaultMovementMode();
	ForceNetUpdate();
	return true;
}

void AMobaCharacterBase::BindCombatStateCallbacks()
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!ASC || DeadTagChangedHandle.IsValid())
	{
		return;
	}

	StatusTimeline->Bind(ASC);
	BushHandle = ASC->RegisterGameplayTagEvent(MobaTags::State_InBush, EGameplayTagEventType::NewOrRemoved)
	                 .AddUObject(this, &AMobaCharacterBase::RefreshBush);
	RefreshBush(MobaTags::State_InBush, ASC->GetTagCount(MobaTags::State_InBush));
	DeadTagChangedHandle = ASC->RegisterGameplayTagEvent(MobaTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
	                           .AddUObject(this, &AMobaCharacterBase::OnDeadTagChanged);
	AirborneHandle =
	    ASC->RegisterGameplayTagEvent(MobaTags::State_CrowdControl_Airborne, EGameplayTagEventType::NewOrRemoved)
	        .AddUObject(this, &AMobaCharacterBase::OnStunTagChanged);
	StunTagChangedHandle =
	    ASC->RegisterGameplayTagEvent(MobaTags::State_CrowdControl_Stun, EGameplayTagEventType::NewOrRemoved)
	        .AddUObject(this, &AMobaCharacterBase::OnStunTagChanged);
	OnDeadTagChanged(MobaTags::State_Dead, ASC->GetTagCount(MobaTags::State_Dead));
	OnStunTagChanged(MobaTags::State_CrowdControl_Stun, ASC->GetTagCount(MobaTags::State_CrowdControl_Stun));
}

void AMobaCharacterBase::UnbindCombatStateCallbacks()
{
	StatusTimeline->Unbind();
	if (GetNetMode() != NM_DedicatedServer && OverheadHealthBarComponent)
	{
		if (auto* W = Cast<UMobaHealthBarWidget>(OverheadHealthBarComponent->GetUserWidgetObject()))
			W->UnbindFromAbilitySystem();
	}
	if (UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		ASC->UnregisterGameplayTagEvent(BushHandle, MobaTags::State_InBush, EGameplayTagEventType::NewOrRemoved);
		BushHandle.Reset();
		ASC->UnregisterGameplayTagEvent(DeadTagChangedHandle, MobaTags::State_Dead,
		                                EGameplayTagEventType::NewOrRemoved);
		ASC->UnregisterGameplayTagEvent(AirborneHandle, MobaTags::State_CrowdControl_Airborne,
		                                EGameplayTagEventType::NewOrRemoved);
		ASC->UnregisterGameplayTagEvent(StunTagChangedHandle, MobaTags::State_CrowdControl_Stun,
		                                EGameplayTagEventType::NewOrRemoved);
	}
	DeadTagChangedHandle.Reset();
	StunTagChangedHandle.Reset();
}

void AMobaCharacterBase::OnDeadTagChanged(const FGameplayTag, int32 Count)
{
	if (bHandlingDeath || bRespawning || !AbilitySystemComponent.IsValid() ||
	    AbilitySystemComponent->GetAvatarActor() != this)
	{
		return;
	}
	if (Count > 0)
	{
		ApplyDeathPresentation();
	}
	else
	{
		ResetDeathPresentation();
	}
}

void AMobaCharacterBase::OnStunTagChanged(const FGameplayTag, int32 Count)
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (Count <= 0 || !ASC || ASC->GetAvatarActor() != this || IsDead())
	{
		return;
	}

	if (HasAuthority() || IsLocallyControlled())
	{
		ConsumeMovementInputVector();
	}
	if (HasAuthority())
	{
		const FGameplayTagContainer Interruptible(MobaTags::Ability_Combat_Interruptible);
		ASC->CancelAbilities(&Interruptible);
	}
}

void AMobaCharacterBase::ApplyDeathPresentation()
{
	if (bDeathPresentationApplied)
	{
		return;
	}
	bDeathPresentationApplied = true;
	if (IsValid(OverheadHealthBarComponent))
		OverheadHealthBarComponent->SetVisibility(false);
	if (GetNetMode() != NM_DedicatedServer && !IsHidden())
		UMobaBattleAudio::Emit(this, DeathSound, GetActorLocation(), .7f);

	if (HasAuthority() || IsLocallyControlled())
	{
		ConsumeMovementInputVector();
		GetCharacterMovement()->StopMovementImmediately();
	}
	if (HasAuthority())
	{
		GetCharacterMovement()->DisableMovement();
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	CapsulePawnResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
	CapsuleCreepResponse = Capsule->GetCollisionResponseToChannel(ECC_MobaCreep);
	CapsuleVisibilityResponse = Capsule->GetCollisionResponseToChannel(ECC_Visibility);
	MeshPawnResponse = CharacterMesh->GetCollisionResponseToChannel(ECC_Pawn);
	MeshCreepResponse = CharacterMesh->GetCollisionResponseToChannel(ECC_MobaCreep);
	MeshVisibilityResponse = CharacterMesh->GetCollisionResponseToChannel(ECC_Visibility);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_MobaCreep, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CharacterMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	CharacterMesh->SetCollisionResponseToChannel(ECC_MobaCreep, ECR_Ignore);
	CharacterMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	if (GetNetMode() != NM_DedicatedServer && DeathMontage)
	{
		PlayAnimMontage(DeathMontage);
	}
}

void AMobaCharacterBase::ResetDeathPresentation()
{
	if (!bDeathPresentationApplied)
	{
		return;
	}
	bDeathPresentationApplied = false;
	if (IsValid(OverheadHealthBarComponent))
		OverheadHealthBarComponent->SetVisibility(true);

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, CapsulePawnResponse);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_MobaCreep, CapsuleCreepResponse);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, CapsuleVisibilityResponse);
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, MeshPawnResponse);
	GetMesh()->SetCollisionResponseToChannel(ECC_MobaCreep, MeshCreepResponse);
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, MeshVisibilityResponse);
	if (GetNetMode() != NM_DedicatedServer && DeathMontage)
	{
		StopAnimMontage(DeathMontage);
	}
}

void AMobaCharacterBase::BindHealthBarWidget()
{
	if (GetNetMode() == NM_DedicatedServer || !IsValid(OverheadHealthBarComponent))
	{
		return;
	}

	if (!OverheadHealthBarComponent->GetUserWidgetObject())
	{
		OverheadHealthBarComponent->InitWidget();
	}

	if (UMobaHealthBarWidget* HealthBar = Cast<UMobaHealthBarWidget>(OverheadHealthBarComponent->GetUserWidgetObject()))
	{
		HealthBar->BindToAbilitySystem(AbilitySystemComponent.Get(), AttributeSet.Get());
	}
}

float AMobaCharacterBase::GetCombatRadius() const
{
	return GetCapsuleComponent()->GetScaledCapsuleRadius();
}
bool AMobaCharacterBase::IsTargetableForCombat() const
{
	return AbilitySystemComponent.IsValid() && AbilitySystemComponent->GetAvatarActor() == this && !IsDead() &&
	       !AbilitySystemComponent->HasMatchingGameplayTag(MobaTags::State_Combat_Untargetable) &&
	       !AbilitySystemComponent->HasMatchingGameplayTag(MobaTags::State_Match_Ended);
}

void AMobaCharacterBase::FlashHit(UMaterialInterface* Material)
{
	if (!Material || GetNetMode()==NM_DedicatedServer || !GetMesh()) return;
	if (!Flash) Flash = UMaterialInstanceDynamic::Create(Material,this);
	if (GetMesh()->GetOverlayMaterial()!=Flash)
		PreviousOverlay = GetMesh()->GetOverlayMaterial();
	Flash->SetScalarParameterValue(TEXT("Birth"),GetWorld()->GetTimeSeconds());
	GetMesh()->SetOverlayMaterial(Flash);
	GetWorldTimerManager().SetTimer(FlashTimer,this,&AMobaCharacterBase::ClearFlash,.08f,false);
}
void AMobaCharacterBase::ClearFlash()
{
	GetWorldTimerManager().ClearTimer(FlashTimer);
	if (Flash && GetMesh() && GetMesh()->GetOverlayMaterial()==Flash)
		GetMesh()->SetOverlayMaterial(PreviousOverlay);
	PreviousOverlay=nullptr;
}
