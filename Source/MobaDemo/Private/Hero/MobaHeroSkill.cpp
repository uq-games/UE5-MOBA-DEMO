#include "Hero/MobaHeroSkill.h"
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

UMobaHeroSkill::UMobaHeroSkill()
{
	SetAssetTags(FGameplayTagContainer(Ability_Combat_Interruptible));
	ActivationOwnedTags.AddTag(State_Combat_Casting);
	ActivationBlockedTags.AddTag(State_Combat_Casting);
}
bool UMobaHeroSkill::GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& Out) const
{
	Out = Preview;
	return Out.Shape != EMobaAbilityPreviewType::None;
}
FActiveGameplayEffectHandle UMobaHeroSkill::Status(AActor* Target, TSubclassOf<UGameplayEffect> Effect) const
{
	auto* From = GetAbilitySystemComponentFromActorInfo();
	auto* To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!From || !To || !Effect || !HasAuthority(&CurrentActivationInfo))
		return {};
	auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
	return Spec.IsValid() ? From->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), To) : FActiveGameplayEffectHandle();
}
void UMobaHeroSkill::Impact(FGameplayTag Cue, FVector Position, float Radius) const
{
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	FGameplayCueParameters Params(ASC->MakeEffectContext());
	Params.Location = Position;
	Params.Normal = GetAttackDirection();
	Params.RawMagnitude = Radius;
	// These impacts only execute on the server. Q runs inside the target-data prediction
	// window, but the owner never predicted its impact. Restore the input key on return.
	FScopedPredictionWindow VisualOnly(ASC, FPredictionKey(), false);
	ASC->ExecuteGameplayCue(Cue, Params);
}
void UMobaHeroSkill::Consume(UAbilitySystemComponent& ASC, FGameplayTag Tag)
{
	ASC.RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Tag));
}
AActor* UMobaHeroSkill::PickTarget(AActor* Source, float Reach) const
{
	AActor* Best = nullptr;
	float Distance = Reach;
	for (auto* Candidate : FindActorsInAimSphere(Reach * .45f, Reach * .65f + 80.f))
	{
		if ((RequestedTarget.IsValid() && Candidate != RequestedTarget.Get()) || !CanHit(Source, Candidate) ||
		    !UMobaVisionSubsystem::CanSee(Source, Candidate))
			continue;
		FVector Delta = Candidate->GetActorLocation() - Source->GetActorLocation();
		float Range = IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate);
		if (Range <= Distance && FVector::DotProduct(Delta.GetSafeNormal2D(), GetAttackDirection()) > .15f)
		{
			Distance = Range;
			Best = Candidate;
		}
	}
	return Best;
}
FVector UMobaHeroSkill::SafeDash(AMobaHeroCharacter& Hero, float MaxTravel, FVector Direction)
{
	if (Hero.GetAbilitySystemComponent()->HasMatchingGameplayTag(State_CrowdControl_Root))
		return Hero.GetActorLocation();
	if (Direction.IsNearlyZero())
		Direction = GetAttackDirection();
	const FTransform Origin = Hero.GetActorTransform();
	auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
		return Hero.GetActorLocation();
	auto* Capsule = Hero.GetCapsuleComponent();
	const float Half = Capsule->GetScaledCapsuleHalfHeight();
	const auto Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Half - 2.f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(LiuErDash), false, &Hero);
	FVector Safe = Origin.GetLocation();
	for (float Travel = 15; Travel <= MaxTravel; Travel += 15)
	{
		FVector Foot = Origin.GetLocation() + Direction * Travel;
		Foot.Z = Safe.Z - Half;
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Foot, Projected, FVector(15, 15, 50)) ||
		    FVector::Dist2D(Foot, Projected.Location) > 8. || FMath::Abs(Foot.Z - Projected.Location.Z) > 32.)
			break;
		FVector Next(Foot.X, Foot.Y, Projected.Location.Z + Half + 2.);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByProfile(Hit, Safe, Next, FQuat::Identity, Capsule->GetCollisionProfileName(),
		                                     Shape, Query))
			break;
		Safe = Next;
	}
	return Safe;
}
void UMobaHeroSkill::Travel(AMobaHeroCharacter& Hero, FVector Target, float Duration, float Height,
                            TFunction<void()> Finish)
{
	bTravelling = true;
	TWeakObjectPtr<UMobaHeroSkill> Weak(this);
	auto End = [Weak](bool Cancelled) {
		if (auto* Skill = Weak.Get(); Skill && Skill->IsActive() && Skill->bTravelling)
		{
			Skill->bTravelling = false;
			Skill->EndAbility(Skill->CurrentSpecHandle, Skill->CurrentActorInfo, Skill->CurrentActivationInfo, true,
			                  Cancelled);
		}
	};
	auto Done = [Weak, Finish = MoveTemp(Finish), End]() {
		if (Weak.IsValid() && Weak->IsActive() && Weak->bTravelling)
			Finish();
		End(false);
	};
	auto Abort = [End]() { End(true); };
	if (Height > 0)
		Hero.StartKineticArcLeap(Hero.GetActorLocation(), Target, Duration, Height, Done, Abort);
	else
		Hero.StartKineticDash(Hero.GetActorLocation(), Target, Duration, Done, Abort);
}
void UMobaHeroSkill::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                                FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (auto* Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get()); Hero && Hero->HasAuthority())
	{
		if (bTravelling)
			Hero->StopKinetic();
		if (Cancelled && !Stages.IsEmpty())
			Hero->Stage(nullptr);
	}
	bTravelling = false;
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
float AMobaLiuErCharacter::GetEnergyRangeScale() const
{
	const auto* Stats = GetAttributeSet();
	return Stats ? 1.f + .25f * FMath::Clamp(Stats->GetEnergy() / 60.f, 0.f, 1.f) : 1.f;
}
void AMobaLiuErCharacter::AddEnergy(float Delta)
{
	if (auto* Stats = GetAttributeSet(); HasAuthority() && Stats && FMath::IsFinite(Delta))
		Stats->SetEnergy(FMath::Clamp(Stats->GetEnergy() + Delta, 0.f, Stats->GetMaxEnergy()));
}
void AMobaLiuErCharacter::ConsumeEnergy(float Amount)
{
	AddEnergy(-FMath::Max(0.f, Amount));
}
UMobaGA_LiuEr::UMobaGA_LiuEr()
{
	ActivationOwnedTags.RemoveTag(State_Combat_Casting);
}
bool UMobaGA_LiuEr::UsesCursorData() const
{
	return StartupInputTag == Ability_Skill_W;
}
float UMobaGA_LiuEr::GetCastRangeFor(const UAbilitySystemComponent& ASC) const
{
	const auto* Hero = Cast<AMobaLiuErCharacter>(ASC.GetAvatarActor());
	return GetCastRange() * (Hero ? Hero->GetEnergyRangeScale() : 1.f);
}
bool UMobaGA_LiuEr::PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const
{
	if (!Super::PreviewFor(ASC, Out))
		return false;
	float Scale = GetCastRangeFor(ASC) / FMath::Max(1.f, GetCastRange());
	Out.Radius *= Scale;
	Out.Width *= Scale;
	Out.ForwardOffset *= Scale;
	Out.CastRange *= Scale;
	// Only the preview uses a directional arrow. Slash retains its offset sphere.
	if (StartupInputTag == Ability_Skill_Q)
	{
		Out.Shape = EMobaAbilityPreviewType::Line;
		Out.Width = Out.Radius * 1.15f;
	}
	return true;
}
UAnimMontage* UMobaGA_LiuEr::PrepareAttack(AActor* Source)
{
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	bEnhanced = StartupInputTag == Ability_Attack_Basic && ASC->HasMatchingGameplayTag(State_Buff_LiuErEnhancedAttack);
	if (HasAuthority(&CurrentActivationInfo))
	{
		if ((StartupInputTag == Ability_Skill_Q || StartupInputTag == Ability_Skill_W) &&
		    ASC->HasMatchingGameplayTag(State_Ability_LiuErUltChanneling))
			if (auto* Ult = ASC->ActiveInput(Ability_Skill_E))
				Ult->K2_CancelAbility();
		if (bEnhanced || StartupInputTag != Ability_Attack_Basic)
			Consume(*ASC, State_Buff_LiuErEnhancedAttack);
		if (StartupInputTag != Ability_Attack_Basic)
			Status(Source, EnhancedEffect);
	}
	return bEnhanced && HeavyMontage ? HeavyMontage.Get() : NextAttack(Source);
}
bool UMobaGA_LiuEr::BeginSequence(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	auto* ASC = CastChecked<UMobaAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	Step = 0;
	Heading = GetAttackDirection();
	if (bEnhanced)
	{
		ComboTarget = PickTarget(Hero, GetCastRangeFor(*ASC));
		if (!ComboTarget.IsValid())
		{
			Complete();
			return true;
		}
		bComboCrit = ASC->RollCrit();
		bAwarded = false;
		Phase = EPhase::Combo;
	}
	else if (StartupInputTag == Ability_Skill_W)
		Phase = EPhase::Charging;
	else if (StartupInputTag == Ability_Skill_E)
		Phase = EPhase::Strikes;
	else
		return false;
	PhaseEffect = Status(Hero, SequenceEffect);
	const bool Charging = Phase == EPhase::Charging;
	Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr::Advance,
	                                      Charging ? .05f : (bEnhanced ? .11f : .15f), true, Charging ? .05f : .01f);
	return true;
}
void UMobaGA_LiuEr::ResolveHit_Implementation(AActor* Source)
{
	auto* Hero = CastChecked<AMobaLiuErCharacter>(Source);
	if (StartupInputTag == Ability_Skill_Q)
		Slash(*Hero, false);
	else if (StartupInputTag == Ability_Attack_Basic && !bEnhanced)
		if (auto* Target = PickTarget(Source, GetCastRangeFor(*Hero->GetAbilitySystemComponent())))
			if (ApplyBasicAttackDamage(Target, CalculateSkillDamage()))
			{
				Impact(GameplayCue_LiuEr_Strike, Target->GetActorLocation(), 80);
				Hero->AddEnergy(2);
			}
}
void UMobaGA_LiuEr::Slash(AMobaLiuErCharacter& Hero, bool bVault)
{
	float Scale = Hero.GetEnergyRangeScale();
	float Distance = bVault ? 0 : Preview.ForwardOffset * Scale;
	float Radius = Preview.Radius * Scale;
	Impact(bVault ? GameplayCue_LiuEr_Slam : GameplayCue_LiuEr_Cleave, GetAttackCenter(Hero, Distance), Radius);
	const float AD = Hero.GetAttributeSet()->GetAttackDamage();
	const float Damage = bVault ? 170 + 34 * (Rank() - 1) + 1.5f * AD : CalculateSkillDamage() + 25 * (Rank() - 1);
	float Heal = 0;
	bool Hit = false;
	for (auto* Target : FindActorsInAimSphere(Distance, Radius))
	{
		if (!CanHit(&Hero, Target))
			continue;
		auto Type = CastChecked<IMobaCombatUnitInterface>(Target)->GetUnitTypeTag();
		if (!ApplyBasicAttackDamage(Target, Damage))
			continue;
		Hit = true;
		if (Type.MatchesTag(Unit_Structure))
			continue;
		if (!bVault)
			Heal += (60 + 10 * (Rank() - 1) + .35f * AD) * (Type.MatchesTag(Unit_Hero) ? 1.f : .5f);
		if (CanHit(&Hero, Target) && CanApplyCrowdControl(Target))
		{
			Status(Target, StunEffect);
			Status(Target, SunkEffect);
		}
	}
	if (Hit || bVault)
		Hero.AddEnergy(15);
	if (Heal > 0)
		UMobaRecoveryEffect::Restore(Hero.GetAbilitySystemComponent(), UMobaRecoveryEffect::StaticClass(), Heal, 0);
}
void UMobaGA_LiuEr::ReleaseW(FVector Point)
{
	if (Phase != EPhase::Charging || !IsActive() || !HasAuthority(&CurrentActivationInfo) || Point.ContainsNaN())
		return;
	auto* Hero = CastChecked<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	const FVector Delta = Point - Hero->GetActorLocation();
	Hero->GetWorldTimerManager().ClearTimer(SequenceTimer);
	Phase = EPhase::Travelling;
	Hero->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(PhaseEffect);
	PhaseEffect.Invalidate();
	Stage(0);
	const FVector Landing =
	    SafeDash(*Hero, FMath::Min<float>(Delta.Size2D(), GetCastRangeFor(*Hero->GetAbilitySystemComponent())),
		         Delta.GetSafeNormal2D());
	Travel(*Hero, Landing, .24f, 190.f, [this, Hero]() {
		Stage(1);
		Slash(*Hero, true);
	});
}
void UMobaGA_LiuEr::Redirect(FVector Point)
{
	if ((Phase == EPhase::Channel || Phase == EPhase::Strikes) && HasAuthority(&CurrentActivationInfo) &&
	    !Point.ContainsNaN())
	{
		FVector Dir = (Point - GetAvatarActorFromActorInfo()->GetActorLocation()).GetSafeNormal2D();
		if (!Dir.IsNearlyZero())
			Heading = Dir;
	}
}
void UMobaGA_LiuEr::Advance()
{
	auto* Hero = Cast<AMobaLiuErCharacter>(GetAvatarActorFromActorInfo());
	if (!IsActive())
		return;
	if (!IsValid(Hero) || Hero->IsDead())
	{
		Complete(true);
		return;
	}
	auto* ASC = Hero->GetAbilitySystemComponent();
	++Step;
	switch (Phase)
	{
	case EPhase::Charging:
		Hero->AddEnergy(1);
		if (Step >= 30)
			ReleaseW(CursorLocation);
		return;
	case EPhase::Combo: {
		auto* Target = ComboTarget.Get();
		if (!Target || !CanHit(Hero, Target) || !UMobaVisionSubsystem::CanSee(Hero, Target))
		{
			Complete(true);
			return;
		}
		double Distance = IMobaCombatUnitInterface::EdgeDistance(*Hero, *Target);
		if (Step == 4)
		{
			const FVector Dir = (Target->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D();
			const FVector Before = Hero->GetActorLocation();
			Hero->GetWorldTimerManager().ClearTimer(SequenceTimer);
			const auto Goal = SafeDash(*Hero, FMath::Clamp<double>(Distance - 5., 0., 210.), Dir);
			Impact(GameplayCue_LiuEr_Finisher, (Before + Target->GetActorLocation()) * .5,
			       FVector::Dist2D(Before, Target->GetActorLocation()) * .5f + 55.f);
			Travel(*Hero, Goal, .14f, 0, [this, Hero, ASC]() {
				auto* Victim = ComboTarget.Get();
				if (Victim && CanHit(Hero, Victim) && UMobaVisionSubsystem::CanSee(Hero, Victim) &&
				    IMobaCombatUnitInterface::EdgeDistance(*Hero, *Victim) <= GetCastRangeFor(*ASC) &&
				    ApplyBasicAttackDamage(Victim, 1.25f * CalculateSkillDamage()))
					Hero->AddEnergy(2);
			});
		}
		else if (Distance <= GetCastRangeFor(*ASC) &&
		         ApplyBasicAttackDamageWithCrit(Target, CalculateSkillDamage() / 3.f, bComboCrit))
		{
			Impact(GameplayCue_LiuEr_Strike, Target->GetActorLocation(), 70);
			if (!bAwarded)
			{
				Hero->AddEnergy(2);
				bAwarded = true;
			}
		}
		return;
	}
	case EPhase::Strikes: {
		auto Targets = FindActorsInAimSphere(0, Preview.Radius * Hero->GetEnergyRangeScale());
		Targets.RemoveAll(
		    [this, Hero](AActor* T) { return !CanHit(Hero, T) || !UMobaVisionSubsystem::CanSee(Hero, T); });
		if (!Targets.IsEmpty())
		{
			auto* Target = Targets[FMath::RandHelper(Targets.Num())];
			FGameplayCueParameters Hit(ASC->MakeEffectContext());
			Hit.Location = Target->GetActorLocation();
			Hit.RawMagnitude = 85;
			Hit.NormalizedMagnitude = Step * .25f;
			ASC->ExecuteGameplayCue(GameplayCue_LiuEr_Slam, Hit);
			ApplyDamageToTarget(Target, 25 + 10 * (Rank() - 1) + .35f * Hero->GetAttributeSet()->GetAttackDamage());
		}
		if (Step == 4 && IsActive())
		{
			ASC->RemoveActiveGameplayEffect(PhaseEffect);
			Phase = EPhase::Channel;
			Stage(0);
			PhaseEffect = Status(Hero, ChannelEffect);
			Hero->GetWorldTimerManager().SetTimer(SequenceTimer, this, &UMobaGA_LiuEr::Advance, .45f, false);
		}
		return;
	}
	case EPhase::Channel: {
		Stage(1);
		const auto Start = Hero->GetActorLocation();
		Phase = EPhase::Travelling;
		Travel(*Hero, SafeDash(*Hero, GetCastRangeFor(*ASC), Heading), .18f, 0,
		       [this, Hero, Start]() { FinishRush(*Hero, Start); });
	}
		return;
	default:
		return;
	}
}
void UMobaGA_LiuEr::FinishRush(AMobaLiuErCharacter& Hero, FVector Start)
{
	const float Energy = Hero.GetAttributeSet()->GetEnergy();
	int32 Tier = Energy >= 60 ? 2 : (Energy >= 30 ? 1 : 0);
	const float Reach = GetCastRangeFor(*Hero.GetAbilitySystemComponent());
	auto Candidates = FindActorsInAimSphere(0, Reach + 200);
	Hero.ConsumeEnergy(30 * Tier);
	const FVector Path = Hero.GetActorLocation() + Heading * 100 - Start;
	auto* ASC = Hero.GetAbilitySystemComponent();
	FGameplayCueParameters Trail(ASC->MakeEffectContext());
	Trail.Location = Start + Path * .5;
	Trail.Normal = Path.GetSafeNormal2D();
	Trail.NormalizedMagnitude = Tier == 2 ? 1.f : 0.f;
	Trail.RawMagnitude = FMath::Max(1.f, float(Path.Size2D() * .5));
	ASC->ExecuteGameplayCue(GameplayCue_LiuEr_Rush, Trail);
	for (auto* Target : Candidates)
	{
		if (!CanHit(&Hero, Target))
			continue;
		FVector Closest =
		    FMath::ClosestPointOnSegment(Target->GetActorLocation(), Start, Hero.GetActorLocation() + Heading * 100);
		if (FVector::Dist2D(Closest, Target->GetActorLocation()) > 150)
			continue;
		if (ApplyBasicAttackDamage(Target, (CalculateSkillDamage() + 60 * (Rank() - 1)) * (1 + .25f * Tier)) &&
		    Tier > 0 && CanApplyCrowdControl(Target))
			if (auto* Unit = Cast<ACharacter>(Target))
			{
				if (Tier == 2)
				{
					Status(Target, AirborneEffect);
					Unit->LaunchCharacter(Heading * 385 + FVector(0, 0, 320), true, true);
				}
				else
					Unit->LaunchCharacter(Heading * 420.f + FVector(0.f, 0.f, 80.f), true, true);
			}
	}
}
void UMobaGA_LiuEr::Complete(bool Cancelled)
{
	if (IsActive())
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, Cancelled);
}
void UMobaGA_LiuEr::EndAbility(FGameplayAbilitySpecHandle H, const FGameplayAbilityActorInfo* Info,
                               FGameplayAbilityActivationInfo Activation, bool Replicate, bool Cancelled)
{
	if (auto* World = GetWorld())
		World->GetTimerManager().ClearTimer(SequenceTimer);
	auto Old = Phase;
	Phase = EPhase::Idle;
	if (auto* ASC = Cast<UMobaAbilitySystemComponent>(Info->AbilitySystemComponent.Get());
	    ASC && HasAuthority(&Activation))
	{
		if (PhaseEffect.IsValid())
			ASC->RemoveActiveGameplayEffect(PhaseEffect);
		PhaseEffect.Invalidate();
		if (Cancelled && Old == EPhase::Charging)
			ASC->RefundCooldownFraction(Cooldown_Skill_W, .2f);
		if (Cancelled && Old == EPhase::Channel)
			ASC->RefundCooldownFraction(Cooldown_Skill_E, .3f);
	}
	ComboTarget.Reset();
	Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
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
	Hero->StatusTimeline->SetFlightTime(Path->GetPathLength()/1200.f);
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
