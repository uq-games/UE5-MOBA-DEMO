#include "Hero/Hainuo/MobaHainuoAnchor.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "Structure/MobaTurretActor.h"
#include "Presentation/MobaCuePalette.h"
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
#include "Hero/Hainuo/MobaHainuoCharacter.h"
using namespace MobaTags;
AMobaHainuoAnchor::AMobaHainuoAnchor()
{
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
	ASC = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AnchorASC"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	Sight = CreateDefaultSubobject<UMobaVisionComponent>(TEXT("Sight"));
	Sight->VisionRadius = 0;
	Sight->bDynamicMarker = true;
}
void AMobaHainuoAnchor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaHainuoAnchor, Team);
}
UAbilitySystemComponent* AMobaHainuoAnchor::GetAbilitySystemComponent() const
{
	return ASC;
}
void AMobaHainuoAnchor::BeginPlay()
{
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	UMobaCuePalette::DisplayActorCue(ASC, BeaconEffect.GetDefaultObject(), true);
}
void AMobaHainuoAnchor::EndPlay(const EEndPlayReason::Type Reason)
{
	UMobaCuePalette::DisplayActorCue(ASC, BeaconEffect.GetDefaultObject(), false);
	Super::EndPlay(Reason);
}
bool AMobaHainuoAnchor::IsNetRelevantFor(const AActor* Viewer, const AActor*, const FVector&) const
{
	auto* PC = Cast<APlayerController>(Viewer);
	auto* PS = PC ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto* System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	return PS && System && PS->GetTeamTag().IsValid() && System->IsActorVisibleToTeam(this, PS->GetTeamTag());
}
