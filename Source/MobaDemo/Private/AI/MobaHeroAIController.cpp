#include "AI/MobaHeroAIController.h"
#include "Hero/LiuEr/MobaLiuErCharacter.h"
#include "Hero/LiuEr/Abilities/MobaGA_LiuEr_W.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAbilityCharges.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Framework/MobaGameState.h"
#include "Framework/MobaPlayerState.h"
#include "Hero/Hainuo/MobaHainuoCharacter.h"
#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "Hero/Milady/MobaMiladyCharacter.h"
#include "Hero/Milady/MobaMiladyMechCharacter.h"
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
	GetWorldTimerManager().SetTimer(Pulse, this, &AMobaHeroAIController::Decide, .25f, true);
}
void AMobaHeroAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(Pulse);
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
	StopMovement();
	if (!ASC->TryActivateAbilityByInputTag(Input))
		return false;
	UE_LOG(LogTemp, Display, TEXT("Solo cast %s %s"), *PS->SelectedHeroId.ToString(), *Input.ToString());
	return true;
}
void AMobaHeroAIController::ReleasePole()
{
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* ASC = PS ? Cast<UMobaAbilitySystemComponent>(PS->GetAbilitySystemComponent()) : nullptr;
	if (auto* W = ASC ? Cast<UMobaGA_LiuEr_W>(ASC->ActiveInput(Ability_Skill_W)) : nullptr)
	{
		if (auto* Target = GetCombatAimTarget())
			W->ReleaseW(Target->GetActorLocation());
		else
			W->K2_CancelAbility();
	}
}
void AMobaHeroAIController::Decide()
{
	auto* GS = GetWorld()->GetGameState<AMobaGameState>();
	auto* PS = GetPlayerState<AMobaPlayerState>();
	auto* Self = Cast<AMobaHeroCharacter>(GetPawn());
	if (!HasAuthority() || !GS || GS->MatchResult.Phase != EMobaMatchPhase::InProgress || !PS || !Self ||
	    Self->IsDead())
	{
		Aim.Reset();
		StopMovement();
		return;
	}
	auto* ASC = Cast<UMobaAbilitySystemComponent>(Self->GetAbilitySystemComponent());
	auto* Stats = Self->GetAttributeSet();
	if (!ASC || !Stats || ASC->GetAvatarActor() != Self)
		return;
	if (auto* Item = PS->Inventory->Recommended(); Item && PS->Inventory->Wallet.Gold >= Item->Cost)
		PS->Inventory->Purchase(Item->ItemId);
	if (Aim.IsValid() && !GetCombatAimTarget())
	{
		Aim.Reset();
		StopMovement();
	}
	if (Self->MovingBySkill() || Self->IsHardMovementBlocked())
		return;
	const double Now = GetWorld()->GetTimeSeconds();
	auto* Milady = Cast<AMobaMilady>(Self);
	if (Milady && SplitAt > 0 && Now >= SplitAt)
	{
		SplitAt = 0;
		if (ASC->HasMatchingGameplayTag(State_Ability_MiladyQActive))
			Milady->Server_SplitDrone();
	}
	for (const auto& Tag : TArray<FGameplayTag> {Ability_Attack_Basic, Ability_Skill_Q, Ability_Skill_W, Ability_Skill_E, Ability_Utility_Recall})
		if (ASC->ActiveInput(Tag))
			return;
	const FVector Here = Self->GetActorLocation();
	const float Health = Stats->GetHealth() / FMath::Max(1.f, Stats->GetMaxHealth());
	const auto Team = PS->GetTeamTag();
	AMobaTurretActor* Tower = nullptr;
	AMobaStructureBase* Objective = nullptr;
	FVector Retreat = Home;
	for (TActorIterator<AMobaStructureBase> It(GetWorld()); It; ++It)
	{
		auto* Building = *It;
		if (!UMobaVisionSubsystem::CanSee(Self, Building) || Building->IsUnitDead())
			continue;
		auto* Turret = Cast<AMobaTurretActor>(Building);
		if (Building->GetMobaTeamTag_Implementation() == Team)
		{
			if (Turret)
				Retreat = Turret->GetActorLocation() + (Home - Turret->GetActorLocation()).GetSafeNormal2D() * 480;
			continue;
		}
		if (!IMobaCombatUnitInterface::CanAttack(Self, Building))
			continue;
		if (Turret)
			Tower = Turret;
		if (!Objective || Turret)
			Objective = Building;
	}
	int32 Cover = 0;
	bool Strong = false, Threat = false, HasBots = false;
	float Best = MAX_flt;
	AActor* Enemy = nullptr;
	auto* Hainuo = Cast<AMobaHainuo>(Self);
	bool SafeAnchor = Hainuo && Hainuo->CanRecall();
	if (SafeAnchor && Tower && FVector::Dist2D(Tower->GetActorLocation(), Hainuo->Anchor->RecordedLocation) < 1050)
		SafeAnchor = false;
	for (TActorIterator<AMobaCharacterBase> It(GetWorld()); It; ++It)
	{
		auto* Candidate = *It;
		if (Candidate == Self || !UMobaVisionSubsystem::CanSee(Self, Candidate))
			continue;
		if (Candidate->IsDead() || !Candidate->GetAttributeSet())
			continue;
		auto* Vitals = Candidate->GetAttributeSet();
		auto Type = Candidate->GetUnitTypeTag();
		if (Candidate->GetTeamTag() == Team)
		{
			if (auto* Bot = Cast<AMobaMiladyMechCharacter>(Candidate); Bot && Bot->SummonerActor.Get() == Self)
				HasBots = true;
			if (Tower && Type.MatchesTag(Unit_Minion) &&
			    IMobaCombatUnitInterface::EdgeDistance(*Tower, *Candidate) < 850)
			{
				++Cover;
				Strong |= Vitals->GetHealth() > .35f * Vitals->GetMaxHealth();
			}
			continue;
		}
		if (Type.MatchesTag(Unit_Neutral) || !IMobaCombatUnitInterface::CanAttack(Self, Candidate))
			continue;
		const float Distance = FVector::Dist2D(Here, Candidate->GetActorLocation());
		Threat |= Distance < 1200;
		if (SafeAnchor && FVector::Dist2D(Hainuo->Anchor->RecordedLocation, Candidate->GetActorLocation()) < 440)
			SafeAnchor = false;
		if (Distance > 1250)
			continue;
		const bool LastHit = Type.MatchesTag(Unit_Minion) && Vitals->GetHealth() <= Stats->GetAttackDamage();
		const float Score = Distance - (LastHit ? 1800 : Type.MatchesTag(Unit_Hero) ? 550 : 0);
		if (Score < Best)
		{
			Best = Score;
			Enemy = Candidate;
		}
	}
	Aim = Enemy;
	if (Health < .35f && SafeAnchor && Use(Ability_Skill_E))
		return;
	if (Health < .40f && FVector::Dist2D(Here, Home) < 500)
	{
		StopMovement();
		return;
	}
	if (Health < .40f && !Threat && Use(Ability_Utility_Recall))
		return;
	if (Health < .28f)
	{
		Aim.Reset();
		Walk(FVector::Dist2D(Here, Retreat) < 350 || FVector::Dist2D(Home, Here) < FVector::Dist2D(Home, Retreat)
		         ? Home
				 : Retreat);
		return;
	}
	const bool Unsafe =
	    Tower && (!Cover || (Cover == 1 && !Strong && Health < .75f) || Tower->GetLockedTarget() == Self);
	const float Margin = Tower ? 880 + Self->GetCombatRadius() + Tower->GetCombatRadius() : 0;
	auto Danger = [&](FVector At) { return Unsafe && FVector::Dist2D(At, Tower->GetActorLocation()) < Margin; };
	FVector Hold =
	    Tower ? Tower->GetActorLocation() + (Home - Tower->GetActorLocation()).GetSafeNormal2D() * (Margin + 85) : Home;
	if (Danger(Here))
	{
		Aim.Reset();
		Walk(Hold);
		return;
	}
	if (!Enemy)
		Aim = Objective;
	auto* Target = GetCombatAimTarget();
	if (!Target)
	{
		StopMovement();
		return;
	}
	FVector Point = Target->GetActorLocation(), Dir = (Point - Here).GetSafeNormal2D();
	float D = FVector::Dist2D(Here, Point);
	float Edge = IMobaCombatUnitInterface::EdgeDistance(*Self, *Target);
	auto* Rival = Cast<AMobaHeroCharacter>(Target);
	const bool Weak = Rival && Rival->GetAttributeSet()->GetHealth() < .4f * Rival->GetAttributeSet()->GetMaxHealth();
	auto Range = [&](FGameplayTag Tag) {
		const auto* GA = ASC->GetAbilityByInputTag(Tag);
		return GA ? GA->GetCastRangeFor(*ASC) : 0.f;
	};
	const float Reach = Range(Ability_Attack_Basic);
	if (Self->IsA<AMobaLiuErCharacter>())
	{
		if (Enemy && D < Range(Ability_Skill_Q) && Use(Ability_Skill_Q))
			return;
		if (Edge <= Reach && ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack) && !Danger(Point) &&
		    Use(Ability_Attack_Basic))
			return;
		if (Rival && Stats->GetEnergy() >= 30 && D < 400 && !Danger(Here + Dir * Range(Ability_Skill_E)) &&
		    Use(Ability_Skill_E))
			return;
		if (Enemy && (Weak || D > 340) && D < Range(Ability_Skill_W) + 150 && !Danger(Point) && Use(Ability_Skill_W))
		{
			GetWorldTimerManager().SetTimer(Release, this, &AMobaHeroAIController::ReleasePole, .4f, false);
			return;
		}
	}
	else if (Hainuo)
	{
		const bool Melee = ASC->HasMatchingGameplayTag(State_Form_Melee);
		if (Enemy && D < (Melee ? 300.f : Range(Ability_Skill_Q)) && Use(Ability_Skill_Q))
			return;
		if (!Melee && Health > .60f && Rival && (D < 360 || (Weak && D < 790)) && !Danger(Here + 450 * Dir) &&
		    Use(Ability_Skill_W))
			return;
	}
	else if (Milady)
	{
		if (HasBots && (Rival || Target == Tower) && D <= Range(Ability_Skill_E) && Use(Ability_Skill_E))
			return;
		if (D <= Range(Ability_Skill_W) && Milady->Charges->State.Current > 0 && !HasBots && Use(Ability_Skill_W))
			return;
		if (Enemy && D < Range(Ability_Skill_Q) && Use(Ability_Skill_Q))
		{
			SplitAt = Now + .45;
			return;
		}
		if (D <= Range(Ability_Skill_W) && Milady->Charges->State.Current > 0 && Use(Ability_Skill_W))
			return;
	}
	if (Edge <= Reach)
	{
		StopMovement();
		Use(Ability_Attack_Basic);
		return;
	}
	const FVector Goal = Point - Dir * FMath::Max(80.f, .82f * Reach);
	Walk(Danger(Goal) ? Hold : Goal);
}
