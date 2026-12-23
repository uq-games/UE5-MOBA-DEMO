#include "Presentation/MobaStatusTimeline.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/MobaCuePalette.h"
#include "Structure/MobaStructureBase.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Vision/MobaVision.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

using namespace MobaTags;
UMobaStatusTimeline::UMobaStatusTimeline()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}
void UMobaStatusTimeline::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMobaStatusTimeline, Clocks);
	DOREPLIFETIME(UMobaStatusTimeline, Lifetime);
}
float UMobaStatusTimeline::Now() const
{
	const auto* GS = GetWorld()->GetGameState();
	return GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}
UWidgetComponent* UMobaStatusTimeline::FindHealthBar(const AActor& Actor)
{
	UWidgetComponent* Bar = nullptr;
	if (const auto* Character = Cast<AMobaCharacterBase>(&Actor))
		Bar = Character->GetHealthBarComponent();
	else if (const auto* Structure = Cast<AMobaStructureBase>(&Actor))
		Bar = Structure->GetHealthBarComponent();
	else
		Bar = Actor.FindComponentByClass<UWidgetComponent>();
	return IsValid(Bar) ? Bar : nullptr;
}

bool UMobaStatusTimeline::Visible(const AActor* Actor)
{
	const UWidgetComponent* Bar = nullptr;
	return Visible(Actor, Bar);
}

bool UMobaStatusTimeline::Visible(const AActor* Actor, const UWidgetComponent*& OutBar)
{
	OutBar = nullptr;
	if (!IsValid(Actor) || Actor->IsHidden() || Actor->GetNetMode() == NM_DedicatedServer)
		return false;
	OutBar = FindHealthBar(*Actor);
	if (OutBar && !OutBar->IsVisible())
		return false;
	if (Actor->HasAuthority())
	{
		auto* World = Actor->GetWorld();
		auto* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC || !PC->GetPawn() || !UMobaVisionSubsystem::CanSee(PC->GetPawn(), Actor))
			return false;
	}
	return true;
}
bool UMobaStatusTimeline::Inspectable(FGameplayTag Tag)
{
	static const FGameplayTagContainer Tags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
	    State_CrowdControl_Unstoppable,
	    State_Combat_Untargetable, State_Ability_Recalling, State_Ability_CloudRecall, State_Debuff_LiuErSunk,
	    State_Mark_Hainuo, State_Mark_MiladyUlt, State_Summon_Activating, State_Ability_HainuoDomain,
	    State_Buff_MechFrenzy, State_Buff_LiuErEnhancedAttack, State_Form_Melee});
	return Tags.HasTagExact(Tag) || MovementImpairments().HasTagExact(Tag);
}
void UMobaStatusTimeline::Bind(UAbilitySystemComponent* ASC)
{
	if (!GetOwner()->HasAuthority() || Bound.Get() == ASC)
		return;
	Unbind();
	if (!ASC)
		return;
	Bound = ASC;
	ASC->RegisterGenericGameplayTagEvent().AddUObject(this, &UMobaStatusTimeline::TagChanged);
	ASC->OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(this, &UMobaStatusTimeline::Added);
	ASC->OnAnyGameplayEffectRemovedDelegate().AddUObject(this, &UMobaStatusTimeline::Removed);
	Schedule();
}
void UMobaStatusTimeline::Unbind()
{
	if (auto* ASC = Bound.Get())
	{
		ASC->RegisterGenericGameplayTagEvent().RemoveAll(this);
		ASC->OnActiveGameplayEffectAddedDelegateToSelf.RemoveAll(this);
		ASC->OnAnyGameplayEffectRemovedDelegate().RemoveAll(this);
	}
	Bound.Reset();
	if (GetWorld())
		GetWorld()->GetTimerManager().ClearTimer(Pending);
}
void UMobaStatusTimeline::EndPlay(const EEndPlayReason::Type Reason)
{
	Unbind();
	GetWorld()->GetTimerManager().ClearTimer(GlyphTimer);
	for (auto& Pair : Glyphs)
		if (IsValid(Pair.Value))
			Pair.Value->DestroyComponent();
	Glyphs.Reset();
	Changed.Clear();
	VisibilityChanged.Clear();
	Super::EndPlay(Reason);
}
void UMobaStatusTimeline::TagChanged(FGameplayTag Tag, int32)
{
	if (Inspectable(Tag) || Tag == State_Dead)
		Schedule();
}
void UMobaStatusTimeline::Added(UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
{
	Schedule();
}
void UMobaStatusTimeline::Removed(const FActiveGameplayEffect&)
{
	Schedule();
}
void UMobaStatusTimeline::Schedule()
{
	// A refresh can remove and reapply the same tag during one GAS scope lock.
	if (!Pending.IsValid())
		Pending = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UMobaStatusTimeline::Collect);
}
const FMobaStatusClock* UMobaStatusTimeline::Clock(FGameplayTag Tag) const
{
	return Clocks.FindByPredicate([Tag](const FMobaStatusClock& Entry) { return Entry.Tag == Tag; });
}
void UMobaStatusTimeline::SetSummonLifetime(float Seconds)
{
	if (!GetOwner()->HasAuthority())
		return;
	Lifetime.Span = Seconds;
	Lifetime.End = Now() + Seconds;
	OnRep_Clocks();
}
void UMobaStatusTimeline::SetFlightTime(float Seconds)
{
	if (GetOwner()->HasAuthority())
		FlightTime = Seconds;
}
void UMobaStatusTimeline::Collect()
{
	Pending.Invalidate();
	auto* ASC = Bound.Get();
	if (!ASC || ASC->GetAvatarActor() != GetOwner())
		return;
	const float Time = Now();
	TArray<FMobaStatusClock> Next;
	bool Dirty = false;
	if (!ASC->HasMatchingGameplayTag(State_Dead))
		for (const FGameplayTag& Tag : ASC->GetOwnedGameplayTags())
		{
			if (!Inspectable(Tag))
				continue;
			const auto* Previous = Clock(Tag);
			FMobaStatusClock& Entry = Next.AddDefaulted_GetRef();
			Entry.Tag = Tag;
			const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
			for (const auto& Pair : ASC->GetActiveEffectsTimeRemainingAndDuration(Query))
				if (Pair.Value > 0 && Time + Pair.Key > Entry.End)
				{
					Entry.Span = Pair.Value;
					Entry.End = Time + Pair.Key;
				}
			// These ability phases use infinite GEs removed by timers or completion of the nav route.
			if (Entry.Span <= 0)
			{
				if (Previous)
					Entry = *Previous;
				else
				{
					if (Tag == State_Ability_Recalling)
						Entry.Span = 4;
					if (Tag == State_Ability_CloudRecall)
						Entry.Span = FlightTime;
					if (Tag == State_Combat_Untargetable)
						Entry.Span = .46f;
					Entry.End = Time + Entry.Span;
				}
			}
			Dirty |=
			    !Previous || !FMath::IsNearlyEqual(Entry.End, Previous->End, .002f) || Entry.Span != Previous->Span;
		}
	if (Dirty || Next.Num() != Clocks.Num())
	{
		Clocks = MoveTemp(Next);
		GetOwner()->ForceNetUpdate();
		OnRep_Clocks();
	}
}
void UMobaStatusTimeline::OnRep_Clocks()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		Changed.Broadcast();
		UpdateGlyphs();
	}
}

void UMobaStatusTimeline::HighlightEcho()
{
	if (GetNetMode() != NM_DedicatedServer)
		EchoUntil = GetWorld()->GetTimeSeconds() + .09f;
}

bool UMobaStatusTimeline::IsEchoHighlighted() const
{
	return GetWorld() && EchoUntil > GetWorld()->GetTimeSeconds();
}

void UMobaStatusTimeline::UpdateGlyphs()
{
	auto* Unit = GetOwner();
	if (!IsValid(Unit) || GetNetMode() == NM_DedicatedServer)
		return;
	const auto* Palette = UMobaCuePalette::ForWorld(GetWorld());
	const float Time = Now();
	const UWidgetComponent* Bar = nullptr;
	const bool Show = Visible(Unit, Bar);
	const auto* Capsule = Unit->FindComponentByClass<UCapsuleComponent>();
	const float Top = Unit->IsA<AMobaStructureBase>() && Bar ? Bar->GetRelativeLocation().Z + 35
	                  : Capsule                              ? Capsule->GetScaledCapsuleHalfHeight()
	                                                         : 90.f;
	bool Running = false;
	auto Draw = [&](FGameplayTag Tag, FName Label, int32 Kind, FVector2D HalfSize, float Height) {
		const auto* Entry = Clock(Tag);
		auto* Plane = Glyphs.FindRef(Tag).Get();
		if (!Entry || (Entry->Span > 0 && Entry->End <= Time))
		{
			if (IsValid(Plane))
				Plane->DestroyComponent();
			Glyphs.Remove(Tag);
			return;
		}
		Running = true;
		if (!Show || !Palette)
		{
			if (IsValid(Plane))
				Plane->SetVisibility(false);
			return;
		}
		if (!IsValid(Plane))
		{
			Plane = Palette->AddGlyph(*Unit, Label, Kind, HalfSize);
			if (!Plane)
				return;
			Glyphs.Add(Tag, Plane);
		}
		Plane->SetVisibility(true);
		// Only a stack change needs a new offset. The unit root drives movement.
		const FVector Offset(0, 0, Height);
		if (!Plane->GetRelativeLocation().Equals(Offset))
			Plane->SetRelativeLocation(Offset);
		if (auto* Ink = Cast<UMaterialInstanceDynamic>(Plane->GetMaterial(0)))
			Ink->SetScalarParameterValue(TEXT("RadialProgress"), Entry->Fraction(Time));
	};
	const auto Marked = [this, Time](FGameplayTag Tag) {
		const auto* Mark = Clock(Tag);
		return Mark && (Mark->Span <= 0 || Mark->End > Time);
	};
	Draw(State_CrowdControl_Stun, "StunStars", 2, {70, 34},
	     Top + (Marked(State_Mark_MiladyUlt) || Marked(State_Mark_Hainuo) ? 20 : 54));
	Draw(State_Ability_HainuoDomain, "DomainGuard", 3, {119, 136}, 0);
	auto& Timers = GetWorld()->GetTimerManager();
	if (!Running)
		Timers.ClearTimer(GlyphTimer);
	else if (!Timers.IsTimerActive(GlyphTimer))
	{
		FTimerManagerTimerParameters Refresh;
		Refresh.bLoop = Refresh.bMaxOncePerFrame = true;
		Timers.SetTimer(GlyphTimer, this, &UMobaStatusTimeline::UpdateGlyphs, .033f, Refresh);
	}
}
