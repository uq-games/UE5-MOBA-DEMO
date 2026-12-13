#include "Hero/MobaMilady.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

AMobaMiladyDroneActor::AMobaMiladyDroneActor()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(40);
	PrimaryActorTick.bCanEverTick = true;
	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCanEverAffectNavigation(false);
	SetRootComponent(Model);
	ASC = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("DroneASC"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
}
UAbilitySystemComponent *AMobaMiladyDroneActor::GetAbilitySystemComponent() const
{
	return ASC;
}
void AMobaMiladyDroneActor::BeginPlay()
{
	ASC->InitAbilityActorInfo(this, this);
	Super::BeginPlay();
	SetActorTickEnabled(HasAuthority());
	if (HasAuthority() && FlightEffect)
		ASC->ApplyGameplayEffectToSelf(FlightEffect.GetDefaultObject(), 1, ASC->MakeEffectContext());
}
void AMobaMiladyDroneActor::Launch(float Range, bool bChild, float Power)
{
	Remaining = Range;
	bFragment = bChild;
	Speed = bChild ? 830 : 650;
	Damage = Power;
	GetWorldTimerManager().SetTimer(PulseTimer, this, &AMobaMiladyDroneActor::Pulse, .25f, true, bChild ? .08f : .2f);
	SetLifeSpan(Range / Speed + .1f);
}
void AMobaMiladyDroneActor::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!HasAuthority())
		return;
	auto *Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !Hero->GetAbilitySystemComponent() ||
		Hero->GetAbilitySystemComponent()->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		Destroy();
		return;
	}
	float Step = FMath::Min(Remaining, Speed * Delta);
	SetActorLocation(GetActorLocation() + GetActorForwardVector() * Step);
	Remaining -= Step;
	if (Remaining <= 0)
		Destroy();
}
void AMobaMiladyDroneActor::Pulse()
{
	auto *Hero = Cast<AMobaMilady>(GetOwner());
	if (!Hero || !HasAuthority())
		return;
	TArray<FOverlapResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector Point = GetActorLocation() - FVector(0, 0, 130);
	GetWorld()->OverlapMultiByObjectType(Hits, Point, FQuat::Identity, Objects, FCollisionShape::MakeSphere(160));
	TSet<AActor *> Once;
	for (const auto &Hit : Hits)
	{
		auto *Enemy = Hit.GetActor();
		if (!IMobaCombatUnitInterface::CanAttack(Hero, Enemy) || Once.Contains(Enemy))
			continue;
		Once.Add(Enemy);
		bool bOverlap = false;
		if (Contacts)
		{
			auto *Previous = Contacts->Find(Enemy);
			if (!Previous)
				Contacts->Add(Enemy, this);
			else
				bOverlap = Previous->Get() != this;
		}
		if (!Hero->DamageEnemy(Enemy, Damage * (bOverlap ? .5f : 1.f)))
			continue;

		if (bFragment && Slow && IsValid(Cast<APawn>(Enemy)))
		{
			auto *Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
			if (Target)
			{
				Target->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(MobaTags::State_Debuff_MiladySlow));
				Target->ApplyGameplayEffectToSelf(Slow.GetDefaultObject(), 1,
												  Hero->GetAbilitySystemComponent()->MakeEffectContext());
			}
		}
	}
}
void AMobaMiladyDroneActor::Split()
{
	if (!HasAuthority() || bFragment || Remaining < 10)
		return;
	auto SharedContacts = MakeShared<FContacts>();
	for (float Yaw : {-18.f, 18.f})
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.Instigator = GetInstigator();
		auto *Part = GetWorld()->SpawnActor<AMobaMiladyDroneActor>(GetClass(), GetActorLocation(),
																   GetActorRotation() + FRotator(0, Yaw, 0), Params);
		if (!Part)
			continue;
		Part->Launch(Remaining, true, Damage);
		Part->Contacts = SharedContacts;
	}
	Destroy();
}
void AMobaMiladyDroneActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(PulseTimer);
	if (HasAuthority() && !bFragment)
		if (auto *Hero = Cast<AMobaMilady>(GetOwner()))
			Hero->DroneEnded(this);
	Super::EndPlay(Reason);
}
