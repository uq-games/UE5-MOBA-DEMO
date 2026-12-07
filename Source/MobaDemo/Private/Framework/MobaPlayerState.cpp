#include "Framework/MobaPlayerState.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Character/MobaHeroCharacter.h"
#include "Framework/MobaGameMode.h"
#include "GameFramework/GameStateBase.h"
#include "GameplayEffect.h"
#include "Net/UnrealNetwork.h"

AMobaPlayerState::AMobaPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UMobaAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AttributeSet = CreateDefaultSubobject<UMobaAttributeSet>(TEXT("AttributeSet"));
	
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	
	SetNetUpdateFrequency(100.0f);
}

void AMobaPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMobaPlayerState, TeamTag);
	DOREPLIFETIME(AMobaPlayerState, Kills);
	DOREPLIFETIME(AMobaPlayerState, Deaths);
	DOREPLIFETIME(AMobaPlayerState, RespawnEndTime);
}

UAbilitySystemComponent* AMobaPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AMobaPlayerState::SetTeamTag(const FGameplayTag& NewTeamTag)
{
	if (HasAuthority() && TeamTag != NewTeamTag)
	{
		TeamTag = NewTeamTag;
		OnRep_TeamTag();
	}
}

void AMobaPlayerState::InitializeDefaultAttributes(TSubclassOf<UGameplayEffect> EffectClass, AActor* Avatar)
{
	if (!HasAuthority() || bDefaultAttributesInitialized || !IsValid(AbilitySystemComponent)
		|| !IsValid(Avatar) || AbilitySystemComponent->GetAvatarActor() != Avatar)
	{
		return;
	}

	const UGameplayEffect* DefaultEffect = EffectClass.GetDefaultObject();
	if (!IsValid(DefaultEffect) || DefaultEffect->DurationPolicy != EGameplayEffectDurationType::Instant)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s requires an Instant Default Attributes Effect."), *GetNameSafe(Avatar));
		return;
	}

	FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	Context.AddSourceObject(Avatar);
	const FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(EffectClass, 1.0f, Context);
	if (Spec.IsValid())
	{
		// Applying an instant effect can call attribute delegates before returning.
		bDefaultAttributesInitialized = true;
		bDefaultAttributesInitialized = AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data).WasSuccessfullyApplied();
	}
}

void AMobaPlayerState::InitializeStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& AbilityClasses, AActor* Avatar)
{
	if (!HasAuthority() || bStartupAbilitiesGranted || !IsValid(AbilitySystemComponent)
		|| !IsValid(Avatar) || AbilitySystemComponent->GetAvatarActor() != Avatar || AbilityClasses.IsEmpty())
	{
		return;
	}

	bStartupAbilitiesGranted = true;
	AbilitySystemComponent->GrantStartupAbilities(AbilityClasses);
}

void AMobaPlayerState::AddKill()
{
	if (HasAuthority())
	{
		++Kills;
		OnRep_Kills();
	}
}

void AMobaPlayerState::AddDeath()
{
	if (HasAuthority())
	{
		++Deaths;
		OnRep_Deaths();
	}
}

void AMobaPlayerState::OnRep_TeamTag()
{
	OnScoreChanged.Broadcast();
}

void AMobaPlayerState::OnRep_Kills()
{
	OnScoreChanged.Broadcast();
}

void AMobaPlayerState::OnRep_Deaths()
{
	OnScoreChanged.Broadcast();
}

void AMobaPlayerState::OnRep_RespawnEndTime()
{
	OnRespawnChanged.Broadcast();
}

void AMobaPlayerState::SetRespawnEndTime(double NewTime)
{
	RespawnEndTime = NewTime;
	OnRep_RespawnEndTime();
	ForceNetUpdate();
}

void AMobaPlayerState::ScheduleRespawn(AMobaHeroCharacter* Hero, float Delay)
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!HasAuthority() || !GameState || !IsValid(Hero) || GetPawn() != Hero || !Hero->IsDead())
	{
		return;
	}

	Delay = FMath::Max(Delay, 0.1f);
	PendingRespawnHero = Hero;
	GetWorldTimerManager().SetTimer(RespawnTimer, this, &AMobaPlayerState::TryCompleteRespawn, Delay, false);
	SetRespawnEndTime(GameState->GetServerWorldTimeSeconds() + Delay);
}

void AMobaPlayerState::TryCompleteRespawn()
{
	AMobaHeroCharacter* Hero = PendingRespawnHero.Get();
	AMobaGameMode* GameMode = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	if (GameMode && Hero && GetPawn() == Hero && Hero->IsDead() && !GameMode->TryRespawnHero(*Hero))
	{
		ScheduleRespawn(Hero, 1.0f);
		return;
	}
	PendingRespawnHero.Reset();
	SetRespawnEndTime(0.0);
}

void AMobaPlayerState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
	}
	Super::EndPlay(EndPlayReason);
}
