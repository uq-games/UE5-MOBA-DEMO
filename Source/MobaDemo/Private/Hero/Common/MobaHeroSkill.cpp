#include "Hero/Common/MobaHeroSkill.h"
#include "Structure/MobaStructureBase.h"
#include "Combat/MobaCollision.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Economy/MobaRecovery.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayPrediction.h"
#include "MobaGameplayTags.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Vision/MobaVision.h"

using namespace MobaTags;

UMobaHeroSkill::UMobaHeroSkill() {
  SetAssetTags(FGameplayTagContainer(Ability_Combat_Interruptible));
  ActivationOwnedTags.AddTag(State_Combat_Casting);
  ActivationBlockedTags.AddTag(State_Combat_Casting);
}
bool UMobaHeroSkill::GetPreviewInfo_Implementation(
    FMobaAbilityPreviewInfo &Out) const {
  Out = Preview;
  return Out.Shape != EMobaAbilityPreviewType::None;
}
FActiveGameplayEffectHandle
UMobaHeroSkill::Status(AActor *Target,
                       TSubclassOf<UGameplayEffect> Effect) const {
  auto *From = GetAbilitySystemComponentFromActorInfo();
  auto *To = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
  if (!From || !To || !Effect || !HasAuthority(&CurrentActivationInfo))
    return {};
  auto Spec = From->MakeOutgoingSpec(Effect, 1, From->MakeEffectContext());
  return Spec.IsValid()
             ? From->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), To)
             : FActiveGameplayEffectHandle();
}
void UMobaHeroSkill::Impact(FGameplayTag Cue, FVector Position,
                            float Radius, FVector Direction) const {
  auto *ASC = GetAbilitySystemComponentFromActorInfo();
  FGameplayCueParameters Params(ASC->MakeEffectContext());
  Params.Location = Position;
  Params.Normal = Direction.IsNearlyZero() ? GetAttackDirection() : Direction;
  Params.RawMagnitude = Radius;
  // These impacts only execute on the server. Q runs inside the target-data
  // prediction window, but the owner never predicted its impact. Restore the
  // input key on return.
  FScopedPredictionWindow VisualOnly(ASC, FPredictionKey(), false);
  ASC->ExecuteGameplayCue(Cue, Params);
}
void UMobaHeroSkill::Consume(UAbilitySystemComponent &ASC, FGameplayTag Tag) {
  ASC.RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Tag));
}
AActor *UMobaHeroSkill::PickTarget(AActor *Source, float Reach) const {
  AActor *Best = nullptr;
  float Distance = Reach;
  for (auto *Candidate :
       FindActorsInAimSphere(Reach * .45f, Reach * .65f + 80.f)) {
    if ((RequestedTarget.IsValid() && Candidate != RequestedTarget.Get()) ||
        !CanHit(Source, Candidate) ||
        !UMobaVisionSubsystem::CanSee(Source, Candidate))
      continue;
    FVector Delta = Candidate->GetActorLocation() - Source->GetActorLocation();
    float Range = IMobaCombatUnitInterface::EdgeDistance(*Source, *Candidate);
    if (Range <= Distance && FVector::DotProduct(Delta.GetSafeNormal2D(),
                                                 GetAttackDirection()) > .15f) {
      Distance = Range;
      Best = Candidate;
    }
  }
  return Best;
}
FVector UMobaHeroSkill::SafeDash(AMobaHeroCharacter &Hero, float MaxTravel,
                                 FVector Direction) {
  if (Direction.IsNearlyZero())
    Direction = GetAttackDirection();
  return SweepDash(Hero, MaxTravel, Direction);
}
FVector UMobaHeroSkill::SweepDash(const AMobaHeroCharacter &Hero, float MaxTravel, FVector Direction, float ApexHeight) {
  if (Hero.GetAbilitySystemComponent()->HasMatchingGameplayTag(State_CrowdControl_Root))
    return Hero.GetActorLocation();
  auto *World = Hero.GetWorld();
  const FTransform Origin = Hero.GetActorTransform();
  auto *Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
  if (!Nav)
    return Hero.GetActorLocation();
  auto *Capsule = Hero.GetCapsuleComponent();
  const float Half = Capsule->GetScaledCapsuleHalfHeight();
  // Cover the entire vertical envelope, including overhanging tower geometry.
  const FVector Lift(0, 0, ApexHeight * .5f);
  const auto Shape = FCollisionShape::MakeCapsule(
      Capsule->GetScaledCapsuleRadius(), Half + ApexHeight * .5f - 2.f);
  FCollisionQueryParams Query(SCENE_QUERY_STAT(HeroDash), false, &Hero);
  // The tower plinth can depenetrate a grounded pawn beyond its simple blocker.
  // Reserve a landing footprint at the rim, but allow dashing away from it.
  TArray<AMobaStructureBase*, TInlineAllocator<4>> Nearby;
  const float Clearance = 3.f * Capsule->GetScaledCapsuleRadius();
  for (TActorIterator<AMobaStructureBase> It(World); It; ++It)
    if (!It->IsUnitDead() && FVector::Dist2D(It->GetActorLocation(), Origin.GetLocation()) <=
                             MaxTravel + It->GetCombatRadius() + Clearance)
      Nearby.Add(*It);
  FVector Safe = Origin.GetLocation();
  for (float Step = 0; Step < MaxTravel; Step += 15) {
    const float Travel = FMath::Min(Step + 15.f, MaxTravel);
    FVector Foot = Origin.GetLocation() + Direction * Travel;
    Foot.Z = Safe.Z - Half;
    FNavLocation Projected;
    if (!Nav->ProjectPointToNavigation(Foot, Projected, FVector(15, 15, 50)) ||
        FVector::Dist2D(Foot, Projected.Location) > 8. ||
        FMath::Abs(Foot.Z - Projected.Location.Z) > 32.)
      break;
    FVector Next(Foot.X, Foot.Y, Projected.Location.Z + Half + 2.);
    for (const auto* Building : Nearby) {
      const FVector Center = Building->GetActorLocation();
      const double Distance = FVector::Dist2D(Next, Center);
      if (Distance < Building->GetCombatRadius() + Clearance && Distance < FVector::Dist2D(Safe, Center))
        return Safe;
    }
    FHitResult Hit;
    if (World->SweepSingleByObjectType(Hit, Safe + Lift, Next + Lift, FQuat::Identity,
                                    MobaCollision::TerrainAndStructureObjects(), Shape, Query))
      break;
    Safe = Next;
  }
  return Safe;
}
void UMobaHeroSkill::Travel(AMobaHeroCharacter &Hero, FVector Target,
                            float Duration, float Height,
                            TFunction<void()> Finish, UAnimMontage *LandingClip,
                            float ContactTime) {
  bTravelling = true;
  TWeakObjectPtr<UMobaHeroSkill> Weak(this);
  auto End = [Weak](bool Cancelled) {
    if (auto *Skill = Weak.Get();
        Skill && Skill->IsActive() && Skill->bTravelling) {
      Skill->bTravelling = false;
      Skill->EndAbility(Skill->CurrentSpecHandle, Skill->CurrentActorInfo,
                        Skill->CurrentActivationInfo, true, Cancelled);
    }
  };
  auto Done = [Weak, Finish = MoveTemp(Finish), End]() {
    if (Weak.IsValid() && Weak->IsActive() && Weak->bTravelling)
      Finish();
    End(false);
  };
  auto Abort = [End]() { End(true); };
  // Reconcile the montage clock with swept movement. A blocked/interrupted leap
  // must not hit, and a notify one frame ahead of the landing must wait.
  bContactReached = !LandingClip;
  if (LandingClip)
    ArmContact(LandingClip, ContactTime, [this]() {
      bContactReached = true;
      if (PendingLanding) {
        auto Land = MoveTemp(PendingLanding);
        Land();
      }
    });
  auto Arrive = [Weak, Done = MoveTemp(Done)]() mutable {
    if (auto *Skill = Weak.Get(); Skill && Skill->IsActive()) {
      // Swept arrival is authoritative. ResolveHitOnce also guards against a
      // late notify, stun or double settlement on the next animation tick.
      if (!Skill->bContactReached && Skill->UsesStagedMotion())
        Skill->ResolveHitOnce();
      if (!Weak.IsValid() || !Skill->IsActive())
        return;
      if (Skill->bContactReached)
        Done();
      else
        Skill->PendingLanding = MoveTemp(Done);
    }
  };
  if (Height > 0)
    Hero.StartKineticArcLeap(Hero.GetActorLocation(), Target, Duration, Height,
                             Arrive, Abort);
  else
    Hero.StartKineticDash(Hero.GetActorLocation(), Target, Duration, Arrive,
                          Abort);
}
void UMobaHeroSkill::EndAbility(FGameplayAbilitySpecHandle H,
                                const FGameplayAbilityActorInfo *Info,
                                FGameplayAbilityActivationInfo Activation,
                                bool Replicate, bool Cancelled) {
  if (auto *Hero = Cast<AMobaHeroCharacter>(Info->AvatarActor.Get());
      Hero && Hero->HasAuthority()) {
    if (bTravelling)
      Hero->StopKinetic();
    if (Cancelled && (!Stages.IsEmpty() || UsesStagedMotion()))
      Hero->Stage(nullptr);
  }
  if (!Cancelled && ReleaseAtContact() && Info->IsLocallyControlled())
    if (auto *ASC = Cast<UMobaAbilitySystemComponent>(Info->AbilitySystemComponent.Get()))
      ASC->ReserveFollowUp();
  PendingLanding = nullptr;
  bTravelling = false;
  Super::EndAbility(H, Info, Activation, Replicate, Cancelled);
}
