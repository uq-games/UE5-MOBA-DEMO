#include "Hero/Common/MobaGA_Recall.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Economy/MobaRecovery.h"
#include "NavigationPath.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayPrediction.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"

using namespace MobaTags;

UMobaGA_Recall::UMobaGA_Recall()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	StartupInputTag = Ability_Utility_Recall;
	FGameplayTagContainer Tags(Ability_Combat_Interruptible);
	Tags.AddTag(Ability_Utility_Recall);
	SetAssetTags(Tags);
	ActivationBlockedTags.AddTag(State_Combat_Casting);
	ActivationBlockedTags.AddTag(State_Ability_LiuErUltChanneling);
}
bool UMobaGA_Recall::SetState(TSubclassOf<UGameplayEffect> Effect)
{
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!Effect || !ASC)
		return false;
	if (State.IsValid())
		ASC->RemoveActiveGameplayEffect(State);
	State = ASC->ApplyGameplayEffectToSelf(Effect.GetDefaultObject(), 1, ASC->MakeEffectContext());
	return State.IsValid();
}
void UMobaGA_Recall::ActivateAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                     FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Data)
{
	auto* Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get());
	if (Hero && Hero->HasAuthority() && CommitAbility(H, Info, Activation))
	{
		const auto Team = Hero->GetTeamTag();
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->PlayerStartTag != Team.GetTagName() &&
			    It->PlayerStartTag != (Team == Team_Blue ? FName("Team_Blue") : FName("Team_Red")))
				continue;
			if (!SetState(RecallEffect))
				break;
			Home = It->GetActorLocation();
			Hero->Stage(Hero->RecallMontage ? Hero->RecallMontage.Get() : RecallClip.Get());
			Hero->GetCharacterMovement()->StopMovementImmediately();
			Hero->GetWorldTimerManager().SetTimer(Timer, this, &UMobaGA_Recall::ReturnHome, 4.f, false);
			return;
		}
	}
	EndAbility(H, Info, Activation, true, true);
}
void UMobaGA_Recall::RideCloud()
{
	auto* Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	if (!Hero || !Hero->HasAuthority() || !IsActive() ||
	    !Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_Ability_Recalling) ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_CrowdControl_Root))
		return;
	auto* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Hero, Hero->GetActorLocation(), Home, Hero);
	if (!Path || !Path->IsValid() || Path->IsPartial() || !SetState(CloudEffect))
		return;
	Hero->Stage(CloudClip);
	Route = Path->PathPoints;
	Hero->StatusTimeline->SetFlightTime(Path->GetPathLength() / 1200.f);
	Hero->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Node = 1;
	Hero->GetWorldTimerManager().SetTimer(Timer, this, &UMobaGA_Recall::Fly, .0333333f, true);
}
void UMobaGA_Recall::Fly()
{
	auto* Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	if (!IsValid(Hero) || Hero->IsDead() ||
	    Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(State_CrowdControl_Root))
	{
		K2_CancelAbility();
		return;
	}
	if (!Route.IsValidIndex(Node))
	{
		ReturnHome();
		return;
	}
	// Follow the authoritative nav corridor above the floor. A swept walking capsule
	// catches the lip of the fountain ramp and cannot traverse friendly buildings.
	const FVector Goal = Route[Node] + FVector(0, 0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 120);
	const FVector Next = FMath::VInterpConstantTo(Hero->GetActorLocation(), Goal, 1.f / 30, 1200);
	Hero->SetActorLocation(Next, false, nullptr, ETeleportType::TeleportPhysics);
	if (FVector::Dist2D(Goal, Next) < 2)
		++Node;
	Hero->ForceNetUpdate();
}
void UMobaGA_Recall::ReturnHome()
{
	auto* Hero = Cast<AMobaHeroCharacter>(GetAvatarActorFromActorInfo());
	if (IsValid(Hero) && !Hero->IsDead())
		Hero->TeleportTo(Home, Hero->GetActorRotation());
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
void UMobaGA_Recall::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (GetWorld())
		GetWorld()->GetTimerManager().ClearTimer(Timer);
	if (State.IsValid() && Info->AbilitySystemComponent.IsValid())
		Info->AbilitySystemComponent->RemoveActiveGameplayEffect(State);
	if (State.IsValid())
		if (auto* Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get()))
			Hero->Stage(nullptr);
	State.Invalidate();
	if (!Route.IsEmpty())
		if (auto* Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get()); Hero && !Hero->IsDead())
			Hero->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	Route.Reset();
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
