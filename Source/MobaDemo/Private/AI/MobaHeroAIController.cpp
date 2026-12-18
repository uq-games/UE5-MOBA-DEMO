#include "AI/MobaHeroAIController.h"
#include "AI/MobaHeroBotNodes.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Character/MobaHeroCharacter.h"
#include "Character/MobaSummonCharacter.h"
#include "Economy/MobaRecovery.h"
#include "Framework/MobaGameMode.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Structure/MobaTurretActor.h"
#include "Economy/MobaInventoryComponent.h"
#include "Economy/MobaItemDefinition.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
#include "EngineUtils.h"
#include "Navigation/PathFollowingComponent.h"

using namespace MobaTags;
AMobaHeroAIController::AMobaHeroAIController()
{
	bWantsPlayerState = true;
}
void AMobaHeroAIController::OnPossess(APawn* PawnToControl)
{
	Super::OnPossess(PawnToControl);
	if (!HasAuthority() || GetPawn() != PawnToControl)
		return;
	Home = PawnToControl->GetActorLocation();
	NextStepTime = 0.;
	const auto* Mode = GetWorld()->GetAuthGameMode<AMobaGameMode>();
	UBehaviorTree* Tree = Mode ? Mode->HeroBotTree.Get() : nullptr;
	UBlackboardComponent* Board = nullptr;
	if (ensure(Tree && Tree->BlackboardAsset && UseBlackboard(Tree->BlackboardAsset, Board)))
	{
		Board->SetValueAsBool(MobaBB::Blocked, true);
		ensure(RunBehaviorTree(Tree));
	}
}
void AMobaHeroAIController::OnUnPossess()
{
	if (auto* Brain = Cast<UBehaviorTreeComponent>(GetBrainComponent()))
		Brain->StopTree(EBTStopMode::Forced);
	StopMovement();
	Defenses.Reset();
	SeenEnemies.Reset();
	GetWorldTimerManager().ClearTimer(Repeat);
	GetWorldTimerManager().ClearTimer(Release);
	Aim.Reset();
	Super::OnUnPossess();
}
AActor* AMobaHeroAIController::GetCombatAimTarget() const
{
	auto* Candidate = Aim.Get();
	return UMobaVisionSubsystem::CanSee(GetPawn(), Candidate) &&
	               IMobaCombatUnitInterface::CanAttack(GetPawn(), Candidate)
	           ? Candidate
			   : nullptr;
}
FVector AMobaHeroAIController::GetCombatAimDirection(const APawn& Avatar) const
{
	if (auto* Target = GetCombatAimTarget())
		return (Target->GetActorLocation() - Avatar.GetActorLocation()).GetSafeNormal2D();
	return Avatar.GetActorForwardVector().GetSafeNormal2D();
}
bool AMobaHeroAIController::CursorPoint(const APawn& User, FVector& Point, AActor*& Target) const
{
	Target = GetCombatAimTarget();
	if (!Target)
		return false;
	Point = Target->GetActorLocation();
	return true;
}
void AMobaHeroAIController::Walk(FVector Goal)
{
	if (GetMoveStatus() == EPathFollowingStatus::Moving && FVector::Dist2D(Destination, Goal) < 65)
		return;
	Destination = Goal;
	// Never give path following a live enemy actor to track beyond line of sight.
	MoveToLocation(Goal, 28, false, true, true, false, nullptr, true);
}
bool AMobaHeroAIController::Use(FGameplayTag Input)
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* ASC = PS ? Cast<UMobaAbilitySystemComponent>(PS->GetAbilitySystemComponent()) : nullptr;
	if (!ASC || !ASC->CanActivateAbilityByInputTag(Input))
		return false;
	if (Input != Ability_Utility_Recovery)
		StopMovement();
	if (!ASC->TryActivateAbilityByInputTag(Input))
		return false;
	UE_LOG(LogTemp, Display, TEXT("Solo cast %s %s"), *PS->SelectedHeroId.ToString(), *Input.ToString());
	return true;
}

bool AMobaHeroAIController::InDanger(FVector Point) const
{
	for (const auto& Zone : Defenses)
		if (Zone.bUnsafe && FVector::Dist2D(Point, Zone.Center) < Zone.Radius)
			return true;
	return false;
}

FVector AMobaHeroAIController::SafeApproach(FVector Point) const
{
	// Pick the first unsafe boundary along the route from our own base, even if
	// a goal is on the far side of the tower or in the overlap with the nexus.
	for (const auto& Zone : Defenses)
	{
		if (!Zone.bUnsafe)
			continue;
		const FVector TowardHome = (Home - Zone.Center).GetSafeNormal2D();
		const FVector Stop = Zone.Center + TowardHome * (Zone.Radius + 90.);
		if (FVector::DotProduct(Point - Stop, TowardHome) < 0.)
			Point = Stop;
	}
	return Point;
}

void AMobaHeroAIController::EvaluateHero()
{
	auto* Board = GetBlackboardComponent();
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* Self = Cast<AMobaHeroCharacter>(GetPawn());
	auto* ASC = Self ? Cast<UMobaAbilitySystemComponent>(Self->GetAbilitySystemComponent()) : nullptr;
	const auto* Stats = Self ? Self->GetAttributeSet() : nullptr;
	if (!HasAuthority() || !Board)
		return;
	const bool bReady = PS && GS && GS->MatchResult.Phase == EMobaMatchPhase::InProgress &&
	                    Stats && !Self->IsDead() && ASC && ASC->GetAvatarActor() == Self;
	const bool bBlocked = !bReady || Self->MovingBySkill() || Self->IsHardMovementBlocked();
	Board->SetValueAsBool(MobaBB::Blocked, bBlocked);
	if (bBlocked)
	{
		// Keep the latched aim through the charge. ReleaseCharge rechecks vision.
		if (!bReady || !GetCombatAimTarget())
		{
			Aim.Reset();
			Board->ClearValue(MobaBB::Target);
		}
		Board->SetValueAsInt(MobaBB::Mode, int32(EMobaBotAction::Idle));
		Board->ClearValue(MobaBB::Destination);
		Board->ClearValue(MobaBB::Pack);
		for (const FName Key : {MobaBB::Emergency, MobaBB::Sustain, MobaBB::Recovery, MobaBB::Recall})
			Board->SetValueAsBool(Key, false);
		return;
	}
	if (auto* Bag = PS->Inventory.Get())
		if (const auto* Item = Bag->Recommended(); Item && Bag->CanPurchase(Item->ItemId))
			Bag->Purchase(Item->ItemId);

	const auto Team = PS->GetTeamTag();
	const FVector Here = Self->GetActorLocation();
	const float Ratio = Stats->GetHealth() / FMath::Max(1.f, Stats->GetMaxHealth());
	Board->SetValueAsFloat(MobaBB::Health, Ratio);
	Defenses.Reset();
	SeenEnemies.Reset();
	bHasSupport = false;
	AMobaDefensiveStructure* Objective = nullptr;
	TArray<AMobaDefensiveStructure*, TInlineAllocator<2>> Buildings;
	for (TActorIterator<AMobaDefensiveStructure> It(GetWorld()); It; ++It)
	{
		auto* Building = *It;
		if (!UMobaVisionSubsystem::CanSee(Self, Building) || Building->IsUnitDead() ||
		    Building->GetMobaTeamTag_Implementation() == Team)
			continue;
		// A protected nexus still fires. Use the same target-edge range as Scan().
		Buildings.Add(Building);
		Defenses.Add({Building->GetActorLocation(), Building->GetAttackRange()+Self->GetCombatRadius()+45.f, true});
		if (IMobaCombatUnitInterface::CanAttack(Self, Building) &&
		    (!Objective || Building->IsA<AMobaTurretActor>()))
			Objective = Building;
	}

	float Best = MAX_flt;
	float RivalDistance = MAX_flt;
	AActor* Enemy = nullptr;
	for (TActorIterator<AMobaCharacterBase> It(GetWorld()); It; ++It)
	{
		auto* Candidate = *It;
		if (Candidate == Self || !UMobaVisionSubsystem::CanSee(Self, Candidate))
			continue;
		const auto* Vitals = Candidate->GetAttributeSet();
		if (Candidate->IsDead() || !Vitals)
			continue;
		const auto Type = Candidate->GetUnitTypeTag();
		if (Candidate->GetTeamTag() == Team)
		{
			if (auto* Summon = Cast<AMobaSummonCharacter>(Candidate); Summon && Summon->SummonerActor.Get() == Self)
				bHasSupport |= Type.MatchesTag(Unit_Summon);
			for (int32 I = 0; I < Buildings.Num(); ++I)
			{
				const auto* Guard = Buildings[I];
				if (Type.MatchesTag(Unit_Minion) && Guard->GetLockedTarget() != Self &&
				    (Guard->GetLockedTarget() == Candidate || Vitals->GetHealth() > .35f * Vitals->GetMaxHealth()) &&
				    IMobaCombatUnitInterface::EdgeDistance(*Guard, *Candidate) <= Guard->GetAttackRange())
					Defenses[I].bUnsafe = false;
			}
			continue;
		}
		if (Type.MatchesTag(Unit_Neutral) || !IMobaCombatUnitInterface::CanAttack(Self, Candidate))
			continue;
		SeenEnemies.Add(Candidate);
		const float Distance = FVector::Dist2D(Here, Candidate->GetActorLocation());
		if (Type.MatchesTag(Unit_Hero))
			RivalDistance = FMath::Min(RivalDistance, Distance);
		if (Distance > 1250)
			continue;
		const bool bLastHit = Type.MatchesTag(Unit_Minion) && Vitals->GetHealth() <= Stats->GetAttackDamage();
		const float Score = Distance - (bLastHit ? 1800 : Type.MatchesTag(Unit_Hero) ? 550 : 0);
		if (Score < Best)
		{
			Best = Score;
			Enemy = Candidate;
		}
	}
	if (Aim.IsValid() && !GetCombatAimTarget())
		StopMovement();
	Aim = Enemy ? Enemy : Objective;
	AMobaHealPackActor* Pack = nullptr;
	if (Ratio < .50f)
		for (TActorIterator<AMobaHealPackActor> It(GetWorld()); It; ++It)
		{
			const FVector Location = It->GetActorLocation();
			if (It->bIsAvailable && FVector::DistSquared2D(Location, Home) < Home.SizeSquared2D() &&
			    (!Pack || Self->GetSquaredDistanceTo(*It) < Self->GetSquaredDistanceTo(Pack)))
				Pack = *It;
		}
	const bool bDanger = InDanger(Here);
	const bool bNearHome = FVector::Dist2D(Home, Here) < 410.;
	const bool bHealing = ASC->HasMatchingGameplayTag(State_Ability_Recovery);
	const bool bRecover = !bDanger && !bNearHome && Ratio < .65f && RivalDistance > 820.f &&
	                      ASC->CanActivateAbilityByInputTag(Ability_Utility_Recovery);
	const bool bRecall = !bDanger && !bNearHome && !bRecover && !bHealing && !Pack &&
	                     Ratio < .32f && RivalDistance > 1200.f;
	const FGameplayTag Escape = Ratio < .35f ? SafeRetreatInput() : FGameplayTag();
	const bool bRewind = Escape.IsValid() && ASC->CanActivateAbilityByInputTag(Escape);
	const bool bRetreat = bDanger || (!bRewind && !bRecover && !bHealing && !bRecall && !Pack &&
	                                  Ratio < .32f && !bNearHome);
	const bool bSustain = bRecover || bHealing || bRecall || bRewind || Pack || (bNearHome && Ratio < .65f);
	EMobaBotAction Action = Enemy ? EMobaBotAction::Combat : EMobaBotAction::Push;
	FVector Goal = Home;
	if (bRetreat)
	{
		Action = EMobaBotAction::Retreat;
		Goal = bDanger ? SafeApproach(Here) : Home;
	}
	else if (bSustain)
	{
		Action = bRewind ? EMobaBotAction::Rewind : Pack ? EMobaBotAction::HealPack :
		         bRecall ? EMobaBotAction::Recall : EMobaBotAction::Recover;
		if (Pack)
			Goal = Pack->GetActorLocation();
		else if (!bNearHome && !bRecall)
			Goal = RivalDistance < 1250.f ? Here + (Home - Here).GetSafeNormal2D() * 270. : Here;
	}
	else if (auto* Target = GetCombatAimTarget())
	{
		const auto* Attack = ASC->GetAbilityByInputTag(Ability_Attack_Basic);
		const float Reach = Attack ? Attack->GetCastRangeFor(*ASC) : 0.f;
		const FVector Point = Target->GetActorLocation();
		const auto* Unit = CastChecked<IMobaCombatUnitInterface>(Target);
		Goal = SafeApproach(Point - (Point - Here).GetSafeNormal2D() * (Unit->GetCombatRadius() + .82f * Reach));
	}
	if (bRetreat || bSustain)
		Aim.Reset();
	Board->SetValueAsObject(MobaBB::Target, Aim.Get());
	Board->SetValueAsObject(MobaBB::Pack, Pack);
	Board->SetValueAsVector(MobaBB::Destination, Goal);
	Board->SetValueAsInt(MobaBB::Mode, int32(Action));
	Board->SetValueAsBool(MobaBB::Recovery, bRecover);
	Board->SetValueAsBool(MobaBB::Recall, bRecall);
	Board->SetValueAsBool(MobaBB::Emergency, bRetreat);
	Board->SetValueAsBool(MobaBB::Sustain, bSustain);
}

void AMobaHeroAIController::EmergencyRetreat()
{
	if (const auto* Board = GetBlackboardComponent(); Board && Board->IsVectorValueSet(MobaBB::Destination))
		Walk(Board->GetValueAsVector(MobaBB::Destination));
}

void AMobaHeroAIController::RecoverOrRecall()
{
	const auto* Board = GetBlackboardComponent();
	if (!Board)
		return;
	if (Board->GetValueAsInt(MobaBB::Mode) == int32(EMobaBotAction::Rewind))
	{
		const FGameplayTag Escape = SafeRetreatInput();
		if (Escape.IsValid() && Use(Escape))
			return;
	}
	if (Board->GetValueAsBool(MobaBB::Recovery))
		Use(Ability_Utility_Recovery);
	if (Board->GetValueAsBool(MobaBB::Recall) && Use(Ability_Utility_Recall))
		return;
	const FVector Goal = Board->GetValueAsVector(MobaBB::Destination);
	const APawn* Self = GetPawn();
	if (Self && Board->IsVectorValueSet(MobaBB::Destination) && FVector::Dist2D(Self->GetActorLocation(), Goal) > 60.)
		Walk(Goal);
	else
		StopMovement();
}
