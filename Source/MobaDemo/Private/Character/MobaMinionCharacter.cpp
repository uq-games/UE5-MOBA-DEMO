#include "Character/MobaMinionCharacter.h"
#include "Vision/MobaVision.h"
#include "Components/SkeletalMeshComponent.h"
#include "Presentation/MobaBattleAudio.h"
#include "AI/MobaMinionAIController.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AMobaMinionCharacter::AMobaMinionCharacter()
{
	ConfigureBody(true);
	Vision->VisionRadius = 750.f;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AMobaMinionAIController::StaticClass();
	UnitTypeTag = MobaTags::Unit_Minion_Melee;
	OwnedASC = CreateDefaultSubobject<UMobaAbilitySystemComponent>(TEXT("AbilitySystem"));
	OwnedASC->SetIsReplicated(true);
	OwnedASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	OwnedAttributes = CreateDefaultSubobject<UMobaAttributeSet>(TEXT("Attributes"));
	GetCapsuleComponent()->InitCapsuleSize(32.f, 72.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -72), FRotator(0, -90, 0));
	OverheadHealthBarComponent->SetRelativeLocation(FVector(0, 0, 110));
	GetCharacterMovement()->bOrientRotationToMovement = true;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 135.f;
	GetCharacterMovement()->AvoidanceWeight = .52f;
}
void AMobaMinionCharacter::InitializeLane(FGameplayTag Team, const TArray<TObjectPtr<AActor>>& Route)
{
	if (!HasAuthority())
		return;
	TeamTag = Team;
	Waypoints = Route;
	OnRep_TeamTag();
}
void AMobaMinionCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// Initial attribute RepNotifies on a newly replicated pawn can run before BeginPlay.
	AbilitySystemComponent = OwnedASC;
	AttributeSet = OwnedAttributes;
}
void AMobaMinionCharacter::BeginPlay()
{
	OwnedASC->InitAbilityActorInfo(this, this);
	if (HasAuthority())
	{
		if (DefaultAttributesEffect)
			OwnedASC->ApplyGameplayEffectToSelf(DefaultAttributesEffect.GetDefaultObject(), 1.f,
			                                    OwnedASC->MakeEffectContext());
		OwnedASC->GrantStartupAbilities(StartupAbilities);
		OwnedASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute())
		    .AddWeakLambda(this, [this](const FOnAttributeChangeData& Changed)
		                   { GetCharacterMovement()->MaxWalkSpeed = FMath::Max(0.f, Changed.NewValue); });
		if (OwnedAttributes->GetMoveSpeed() > 0)
			GetCharacterMovement()->MaxWalkSpeed = OwnedAttributes->GetMoveSpeed();
	}
	Super::BeginPlay();
	OnRep_TeamTag();
	if (GetNetMode() != NM_DedicatedServer)
		GetWorldTimerManager().SetTimer(AnimationTimer, this, &AMobaMinionCharacter::UpdateAnimation, 0.12f, true);
}
void AMobaMinionCharacter::OnRep_TeamTag()
{
	if (GetNetMode() == NM_DedicatedServer)
		return;
	if (TeamTag == MobaTags::Team_Red && RedMesh)
		GetMesh()->SetSkeletalMeshAsset(RedMesh);
	OnTeamTagUpdated(TeamTag);
}
void AMobaMinionCharacter::PlayAttack()
{
	if (!HasAuthority())
		return;
	++AttackSequence;
	OnRep_Attack();
	ForceNetUpdate();
}
void AMobaMinionCharacter::OnRep_Attack()
{
	if (GetNetMode() != NM_DedicatedServer && AttackAnimation && !IsDead())
	{
		if (GetUnitTypeTag() == MobaTags::Unit_Minion_Melee)
			UMobaBattleAudio::Play(this, "MinionBlade", .55f);
		GetMesh()->PlayAnimation(AttackAnimation, false);
		AttackEndTime = GetWorld()->GetTimeSeconds() + AttackAnimation->GetPlayLength();
	}
}
void AMobaMinionCharacter::UpdateAnimation()
{
	const bool bDead = IsDead();
	if (!bDead && GetWorld()->GetTimeSeconds() < AttackEndTime)
		return;
	UAnimSequence* Clip = bDead ? DeathAnimation.Get()
	                            : (GetVelocity().SizeSquared2D() > 100.f ? RunAnimation.Get() : IdleAnimation.Get());
	const bool Waiting = !bDead && ActivatingAnimation && OwnedASC &&
	                     OwnedASC->HasMatchingGameplayTag(MobaTags::State_Summon_Activating);
	if (Waiting)
		Clip = ActivatingAnimation;
	auto* Current = GetMesh()->GetSingleNodeInstance();
	if (Clip && (!Current || Current->GetCurrentAsset() != Clip))
		GetMesh()->PlayAnimation(Clip, !bDead && !Waiting);
}
void AMobaMinionCharacter::HandleDeath(AActor* Killer)
{
	if (!HasAuthority() || IsDead())
		return;
	Super::HandleDeath(Killer);
	if (IsDead())
		SetLifeSpan(FMath::Max(0.1f, CorpseLifeSpan));
}
void AMobaMinionCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(AnimationTimer);
	if (HasAuthority() && OwnedASC)
		OwnedASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute()).RemoveAll(this);
	Super::EndPlay(Reason);
}
void AMobaMinionCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaMinionCharacter, TeamTag);
	DOREPLIFETIME(AMobaMinionCharacter, AttackSequence);
}
