#include "Combat/MobaProjectileBase.h"
#include "Combat/MobaCollision.h"
#include "Presentation/MobaBattleAudio.h"
#include "Presentation/MobaVolumeFX.h"
#include "Presentation/MobaSlashArc.h"
#include "GameFramework/Pawn.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Presentation/MobaCuePalette.h"
#include "Particles/ParticleSystem.h"
#include "MobaGameplayTags.h"
#include "Net/UnrealNetwork.h"

AMobaProjectileBase::AMobaProjectileBase()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(30.f);
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetReceivesDecals(false);
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
AMobaProjectileBase* AMobaProjectileBase::Launch(AActor& Source, TSubclassOf<AMobaProjectileBase> Class,
                                                 const FVector& Origin, const FVector& Direction, AActor* Target,
                                                 TSubclassOf<UGameplayEffect> DamageEffect, float Damage)
{
	if (!Source.HasAuthority() || !Class || !DamageEffect || Damage <= 0.f || Direction.IsNearlyZero())
		return nullptr;
	FTransform Transform(Direction.Rotation(), Origin);
	auto* Shot = Source.GetWorld()->SpawnActorDeferred<AMobaProjectileBase>(
	    Class, Transform, &Source, Cast<APawn>(&Source), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shot)
	{
		Shot->Destination = Target;
		Shot->Effect = DamageEffect;
		Shot->Amount = Damage;
		Shot->FinishSpawning(Transform);
	}
	return Shot;
}
void AMobaProjectileBase::BeginPlay()
{
	// Sweeps use the actor transform; the flight model never participates in collision.
	if (GetNetMode() == NM_DedicatedServer)
	{
		Body->DestroyComponent();
		Body = nullptr;
	}
	Super::BeginPlay();
	SetActorTickEnabled(HasAuthority());
	if (HasAuthority())
		SetLifeSpan(MaxRange / FMath::Max(1.f, Speed) + 1.f);
	if (GetNetMode() != NM_DedicatedServer && !bImpacted)
	{
		if (FlightStroke == "Pulse")
			PulseRay = AMobaSlashArc::Pulse(*this);
		else if (bLevelFlight || !FlightStroke.IsNone())
			Ribbon = AMobaVolumeFX::Create(this, FlightStroke.IsNone() ? FName("Spear") : FlightStroke,
			                               GetActorLocation(), GetActorRotation(), 0);
		// The pulse and orb have a complete tip and stream, originating at the
		// weapon. Do not also leave the older trail at the centre of the capsule.
		const bool bGuided = PulseRay || (FlightStroke == "Orb" && Ribbon);
		if (bGuided)
			Body->SetVisibility(false);
		else if (!Ribbon || FlightStroke.IsNone())
			for (auto* Template : {TrailTemplate.Get(), SecondaryTrail.Get()})
				if (auto* FX = UMobaCuePalette::Emit(*this, Template, FVector::ZeroVector, TrailScale))
					FlightFX.Add(FX);
		const auto* Unit = Cast<IMobaCombatUnitInterface>(GetOwner());
		if (Unit && Unit->GetUnitTypeTag() == MobaTags::Unit_Structure_Nexus)
			UMobaBattleAudio::Play(this, "NexusCannon");
		else
			UMobaBattleAudio::Emit(this, LaunchSound, GetActorLocation());
		OnProjectileLaunched();
	}
}
void AMobaProjectileBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || bImpacted)
		return;
	auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (!ASC || ASC->HasMatchingGameplayTag(MobaTags::State_Match_Ended))
	{
		Destroy();
		return;
	}
	const FVector Start = GetActorLocation();
	const float Step = FMath::Min(MaxRange - Travel, Speed * DeltaSeconds);
	FVector Direction = GetActorForwardVector();
	AActor* Target = Destination.Get();
	if (Mode == EMobaProjectileMode::HomingTarget)
	{
		if (!IMobaCombatUnitInterface::CanAttack(GetOwner(), Target))
		{
			Destroy();
			return;
		}
		FVector End = Target->GetActorLocation();
		if (bLevelFlight)
			End.Z = Start.Z;
		const FVector Delta = End - Start;
		Direction = Delta.GetSafeNormal();
		SetActorRotation(Direction.Rotation());
		if (Delta.Size() <= Step + HitRadius)
		{
			SetActorLocation(End);
			Impact(*Target);
			return;
		}
	}
	else
	{
		Direction = Direction.GetSafeNormal2D();
		TArray<FHitResult> Hits;
		const auto Objects = MobaCollision::CombatUnitObjects();
		GetWorld()->SweepMultiByObjectType(Hits, Start, Start + Direction * Step, FQuat::Identity, Objects,
		                                   FCollisionShape::MakeSphere(HitRadius),
		                                   FCollisionQueryParams(SCENE_QUERY_STAT(MobaProjectile), false, GetOwner()));
		for (const FHitResult& Hit : Hits)
		{
			if (IMobaCombatUnitInterface::CanAttack(GetOwner(), Hit.GetActor()))
			{
				if (bPiercing)
				{
					if (!PiercedActors.Contains(Hit.GetActor()))
					{
						PiercedActors.Add(Hit.GetActor());
						Impact(*Hit.GetActor());
					}
					continue;
				}
				SetActorLocation(Hit.Location);
				Impact(*Hit.GetActor());
				return;
			}
		}
	}
	SetActorLocationAndRotation(Start + Direction * Step, Direction.Rotation());
	Travel += Step;
	if (Travel >= MaxRange)
		Destroy();
}
void AMobaProjectileBase::Impact(AActor& Target)
{
	auto* SourceASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	auto* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(&Target);
	if (SourceASC && TargetASC && IMobaCombatUnitInterface::CanAttack(GetOwner(), &Target))
	{
		auto Context = SourceASC->MakeEffectContext();
		Context.AddInstigator(SourceASC->GetOwnerActor(), GetOwner());
		// Replicate a stable class reference, never the short-lived projectile instance.
		Context.AddSourceObject(GetClass());
		auto Spec = SourceASC->MakeOutgoingSpec(Effect, 1.f, Context);
		if (Spec.IsValid())
		{
			const float Final = ImpactDamage(Target, Amount);
			Spec.Data->SetSetByCallerMagnitude(MobaTags::Data_Damage, Final);
			if (bMagic)
				Spec.Data->AddDynamicAssetTag(MobaTags::Data_Damage_Magic);
			if (IsSignal() ||
			    SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC).WasSuccessfullyApplied())
				OnServerHit(Target, Final);
			if (ImpactCueTag.IsValid() && ImpactCueTag != MobaTags::GameplayCue_Combat_Hit)
				TargetASC->ExecuteGameplayCue(ImpactCueTag, FGameplayCueParameters(Context));
		}
	}
	// The damage execution emits one Combat.Hit cue per victim.
	if (bPiercing && Mode == EMobaProjectileMode::LinearDirection)
		return;
	bImpacted = true;
	OnRep_Impact();
	ForceNetUpdate();
	SetLifeSpan(0.35f);
}
void AMobaProjectileBase::OnRep_Impact()
{
	SetActorTickEnabled(false);
	if (GetNetMode() == NM_DedicatedServer)
		return;
	Body->SetVisibility(false);
	if (IsValid(PulseRay))
		PulseRay->Destroy();
	PulseRay = nullptr;
	if (IsValid(Ribbon))
		Ribbon->Destroy();
	Ribbon = nullptr;
	for (auto& FX : FlightFX)
		if (IsValid(FX))
			FX->DestroyComponent();
	FlightFX.Reset();
	UMobaCuePalette::Emit(*this, ImpactParticles, FVector::ZeroVector, .68f);
	OnProjectileImpacted(GetActorLocation());
}
void AMobaProjectileBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMobaProjectileBase, bImpacted);
}
