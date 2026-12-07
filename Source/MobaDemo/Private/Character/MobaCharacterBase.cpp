#include "Character/MobaCharacterBase.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaRespawnRestoreEffect.h"
#include "Animation/AnimMontage.h"
#include "Character/MobaCharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "Presentation/MobaSkillImpact.h"
#include "UI/MobaHealthBarWidget.h"

AMobaCharacterBase::AMobaCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UMobaCharacterMovementComponent>(CharacterMovementComponentName))
{
	OverheadHealthBarComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("OverheadHealthBarComponent"));
	OverheadHealthBarComponent->SetupAttachment(RootComponent);
	OverheadHealthBarComponent->SetWidgetSpace(EWidgetSpace::Screen);
	OverheadHealthBarComponent->SetDrawAtDesiredSize(true);
	OverheadHealthBarComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 220.0f));
}

void AMobaCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer && GetMesh()->VisibilityBasedAnimTickOption
		== EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered)
	{
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;
	}

	BindCombatStateCallbacks();
	BindHealthBarWidget();
}

void AMobaCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindCombatStateCallbacks();
	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* AMobaCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

void AMobaCharacterBase::HandleGameplayCue(UObject* Self, FGameplayTag CueTag, EGameplayCueEvent::Type EventType,
	const FGameplayCueParameters& Parameters)
{
	if (CueTag != MobaTags::GameplayCue_Combat_SkillQImpact)
	{
		IGameplayCueInterface::HandleGameplayCue(Self, CueTag, EventType, Parameters);
		return;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || EventType != EGameplayCueEvent::Executed)
	{
		return;
	}

	const FVector Center = Parameters.Location;
	const FVector Up(0.0, 0.0, 240.0);
	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, Center + Up, Center - Up,
		FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		return;
	}
	const APlayerController* LocalPlayer = World->GetFirstPlayerController();
	const bool bHostile = LocalPlayer && IsHostileTo(LocalPlayer->GetPawn());
	FActorSpawnParameters Spawn;
	Spawn.ObjectFlags |= RF_Transient;
	if (AMobaSkillImpact* Effect = World->SpawnActor<AMobaSkillImpact>(
		Ground.ImpactPoint + FVector(0.0, 0.0, 3.0), FRotator::ZeroRotator, Spawn))
	{
		Effect->PlayImpact(Parameters.RawMagnitude, bHostile);
	}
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
	if (!IsValid(OtherActor) || OtherActor == this)
	{
		return false;
	}

	const AMobaCharacterBase* OtherCharacter = Cast<AMobaCharacterBase>(OtherActor);
	if (!OtherCharacter)
	{
		return false;
	}

	const FGameplayTag Team = GetTeamTag();
	const FGameplayTag OtherTeam = OtherCharacter->GetTeamTag();
	return Team.IsValid() && OtherTeam.IsValid() && Team != OtherTeam;
}

bool AMobaCharacterBase::IsDead() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Dead);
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

	AMobaPlayerState* VictimState = GetPlayerState<AMobaPlayerState>();
	if (IsValid(VictimState))
	{
		VictimState->AddDeath();
	}

	if (IsValid(KillerActor) && KillerActor != this)
	{
		AMobaPlayerState* KillerState = Cast<AMobaPlayerState>(KillerActor);
		if (const APawn* KillerPawn = Cast<APawn>(KillerActor))
		{
			KillerState = KillerPawn->GetPlayerState<AMobaPlayerState>();
		}
		if (IsValid(KillerState) && KillerState != VictimState)
		{
			KillerState->AddKill();
		}
	}
	ForceNetUpdate();
	OnDeathConfirmed();
}

bool AMobaCharacterBase::RespawnAt(const AActor& Start)
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!HasAuthority() || !ASC || ASC->GetAvatarActor() != this || !IsDead())
	{
		return false;
	}

	const FGameplayEffectSpecHandle Restore =
		ASC->MakeOutgoingSpec(UMobaRespawnRestoreEffect::StaticClass(), 1.0f, ASC->MakeEffectContext());
	const FVector DeathLocation = GetActorLocation();
	const FRotator DeathRotation = GetActorRotation();
	const FRotator SpawnRotation(0.0, Start.GetActorRotation().Yaw, 0.0);
	if (!Restore.IsValid() || !TeleportTo(Start.GetActorLocation(), SpawnRotation))
	{
		return false;
	}
	if (!ASC->ApplyGameplayEffectSpecToSelf(*Restore.Data).WasSuccessfullyApplied())
	{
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
		return false;
	}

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

	DeadTagChangedHandle = ASC->RegisterGameplayTagEvent(MobaTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &AMobaCharacterBase::OnDeadTagChanged);
	StunTagChangedHandle = ASC->RegisterGameplayTagEvent(MobaTags::State_CrowdControl_Stun, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &AMobaCharacterBase::OnStunTagChanged);
	OnDeadTagChanged(MobaTags::State_Dead, ASC->GetTagCount(MobaTags::State_Dead));
	OnStunTagChanged(MobaTags::State_CrowdControl_Stun, ASC->GetTagCount(MobaTags::State_CrowdControl_Stun));
}

void AMobaCharacterBase::UnbindCombatStateCallbacks()
{
	if (UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		ASC->UnregisterGameplayTagEvent(DeadTagChangedHandle, MobaTags::State_Dead, EGameplayTagEventType::NewOrRemoved);
		ASC->UnregisterGameplayTagEvent(StunTagChangedHandle, MobaTags::State_CrowdControl_Stun, EGameplayTagEventType::NewOrRemoved);
	}
	DeadTagChangedHandle.Reset();
	StunTagChangedHandle.Reset();
}

void AMobaCharacterBase::OnDeadTagChanged(const FGameplayTag, int32 Count)
{
	if (bHandlingDeath || !AbilitySystemComponent.IsValid() || AbilitySystemComponent->GetAvatarActor() != this)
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
	CapsuleVisibilityResponse = Capsule->GetCollisionResponseToChannel(ECC_Visibility);
	MeshPawnResponse = CharacterMesh->GetCollisionResponseToChannel(ECC_Pawn);
	MeshVisibilityResponse = CharacterMesh->GetCollisionResponseToChannel(ECC_Visibility);
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CharacterMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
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

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, CapsulePawnResponse);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, CapsuleVisibilityResponse);
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, MeshPawnResponse);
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
