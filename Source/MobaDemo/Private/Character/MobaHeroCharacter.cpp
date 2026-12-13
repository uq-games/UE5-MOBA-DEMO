#include "Character/MobaHeroCharacter.h"
#include "Framework/MobaGameState.h"
#include "Hero/MobaHeroDefinition.h"
#include "MobaGameplayTags.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaPlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"

AMobaHeroCharacter::AMobaHeroCharacter()
{
	UnitTypeTag = MobaTags::Unit_Hero;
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
		const auto* Match=GetWorld()->GetGameState<AMobaGameState>();
		const auto* Def=Match ? Match->Hero(MobaPlayerState->SelectedHeroId) : nullptr;
		MobaPlayerState->InitializeDefaultAttributes(Def ? Def->DefaultAttributesEffect : DefaultAttributesEffect, this);
		MobaPlayerState->InitializeStartupAbilities(Def ? Def->StartupAbilities : StartupAbilities, this);
  if (Match && Match->MatchResult.Phase==EMobaMatchPhase::Ended && AbilitySystemComponent.IsValid() &&
   !AbilitySystemComponent->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
   AbilitySystemComponent->AddLooseGameplayTag(MobaTags::State_Match_Ended,1,EGameplayTagReplicationState::TagOnly);
	}
}

void AMobaHeroCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	AttachAbilitySystem(GetPlayerState<AMobaPlayerState>());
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
