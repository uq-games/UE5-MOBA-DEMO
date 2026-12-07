#include "Character/MobaHeroCharacter.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaGameMode.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"

AMobaHeroCharacter::AMobaHeroCharacter()
{
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	}
}

void AMobaHeroCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	AMobaPlayerState* MobaPlayerState = GetPlayerState<AMobaPlayerState>();
	AttachAbilitySystem(MobaPlayerState);
	if (IsValid(MobaPlayerState))
	{
		MobaPlayerState->InitializeDefaultAttributes(DefaultAttributesEffect, this);
		MobaPlayerState->InitializeStartupAbilities(StartupAbilities, this);
	}
}

void AMobaHeroCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	AttachAbilitySystem(GetPlayerState<AMobaPlayerState>());
}

void AMobaHeroCharacter::OnDeathConfirmed()
{
	if (const AMobaGameMode* GameMode = GetWorld()->GetAuthGameMode<AMobaGameMode>())
	{
		GameMode->ScheduleHeroRespawn(*this);
	}
}

void AMobaHeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DetachAbilitySystem();
	Super::EndPlay(EndPlayReason);
}

FGameplayTag AMobaHeroCharacter::GetTeamTag() const
{
	const AMobaPlayerState* MobaPlayerState = GetPlayerState<AMobaPlayerState>();
	return IsValid(MobaPlayerState) ? MobaPlayerState->GetTeamTag() : FGameplayTag();
}

bool AMobaHeroCharacter::IsDead() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return ASC && ASC->HasMatchingGameplayTag(MobaTags::State_Dead);
}

bool AMobaHeroCharacter::IsMovementBlocked() const
{
	const UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	return !ASC || ASC->GetAvatarActor() != this || !AttributeSet.IsValid()
		|| IsDead()
		|| ASC->HasMatchingGameplayTag(MobaTags::State_CrowdControl_Stun)
		|| ASC->HasMatchingGameplayTag(MobaTags::State_Combat_Casting);
}

void AMobaHeroCharacter::AttachAbilitySystem(AMobaPlayerState* MobaPlayerState)
{
	UMobaAbilitySystemComponent* ASC = IsValid(MobaPlayerState)
		? Cast<UMobaAbilitySystemComponent>(MobaPlayerState->GetAbilitySystemComponent())
		: nullptr;
	if (!IsValid(ASC))
	{
		// Unpossessing can replicate a null PlayerState while the old avatar still needs its attributes.
		return;
	}
	if (AbilitySystemComponent.Get() != ASC)
	{
		DetachAbilitySystem();
	}

	AbilitySystemComponent = ASC;
	AttributeSet = MobaPlayerState->GetAttributeSet();
	ASC->InitAbilityActorInfo(MobaPlayerState, this);
	BindCombatStateCallbacks();
	BindAttributeCallbacks();
	RefreshMovementSpeed();
	BindHealthBarWidget();
}

void AMobaHeroCharacter::DetachAbilitySystem()
{
	UnbindCombatStateCallbacks();
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (ASC && MoveSpeedChangedDelegateHandle.IsValid())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute()).Remove(MoveSpeedChangedDelegateHandle);
	}
	MoveSpeedChangedDelegateHandle.Reset();
	AbilitySystemComponent.Reset();
	AttributeSet.Reset();
}

void AMobaHeroCharacter::BindAttributeCallbacks()
{
	UMobaAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if (!ASC || !AttributeSet.IsValid() || MoveSpeedChangedDelegateHandle.IsValid())
	{
		return;
	}

	MoveSpeedChangedDelegateHandle = ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute())
		.AddUObject(this, &AMobaHeroCharacter::OnMoveSpeedChanged);
}

void AMobaHeroCharacter::OnMoveSpeedChanged(const FOnAttributeChangeData&)
{
	RefreshMovementSpeed();
}

void AMobaHeroCharacter::RefreshMovementSpeed()
{
	const UMobaAttributeSet* Attributes = AttributeSet.Get();
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!Attributes || !MoveComp)
	{
		return;
	}

	const float MoveSpeed = Attributes->GetMoveSpeed();
	if (MoveSpeed > 0.0f)
	{
		MoveComp->MaxWalkSpeed = MoveSpeed;
	}
}
