#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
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
using namespace MobaTags;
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
	GetMesh()->ForceClothNextUpdateTeleportAndReset();
	ChangeForm(false);
	ClearAnchor();
	ForceNetUpdate();
	return true;
}
