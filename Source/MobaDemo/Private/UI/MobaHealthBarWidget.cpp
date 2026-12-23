#include "UI/MobaHealthBarWidget.h"
#include "UI/MobaOverheadLayout.h"
#include "AI/MobaNeutralCamp.h"
#include "TimerManager.h"
#include "Components/CanvasPanel.h"
#include "Character/MobaHeroCharacter.h"
#include "Character/MobaMinionCharacter.h"
#include "Structure/MobaStructureBase.h"
#include "Economy/MobaInventoryComponent.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/MobaStatusTimeline.h"
#include "GameFramework/PlayerController.h"
#include "Framework/MobaPlayerState.h"
#include "Combat/MobaTeamAgentInterface.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/ProgressBar.h"
#include "UI/MobaHealPreview.h"
#include "GameplayEffectTypes.h"

void UMobaHealthBarWidget::BindToAbilitySystem(UAbilitySystemComponent* InASC, const UMobaAttributeSet* InAttributeSet)
{
	auto* Avatar = IsValid(InASC) ? InASC->GetAvatarActor() : nullptr;
	auto* World = GetWorld();
	if (!IsValid(Avatar) || !IsValid(InAttributeSet) || !World || Avatar->GetWorld() != World ||
	    World->GetNetMode() == NM_DedicatedServer)
	{
		UnbindFromAbilitySystem();
		return;
	}

	if (BoundAvatar.Get() == Avatar && BoundWorld.Get() == World && BoundASC.Get() == InASC &&
	    BoundAttributeSet.Get() == InAttributeSet && HealthChangedHandle.IsValid())
	{
		RefreshPatience();
		RefreshHealth();
		RefreshMana();
		RefreshStatus();
		return;
	}

	UnbindFromAbilitySystem();

	BoundWorld = World;
	BoundAvatar = Avatar;
	BoundASC = InASC;
	BoundAttributeSet = InAttributeSet;
	HealSource = Cast<AMobaHeroCharacter>(Avatar);
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.AddUObject(this, &UMobaHealthBarWidget::RefreshHealth);
	Neutral = Cast<AMobaNeutralCreepCharacter>(Avatar);
	if (Neutral.IsValid())
		Neutral->OnPatienceChanged.AddUObject(this, &UMobaHealthBarWidget::RefreshPatience);
	RefreshPatience();
	// Two opposing melee ranks can stand only one capsule diameter apart.
	// Scale their plates uniformly so badges keep their silhouette.
	const float PlateScale = !Neutral.IsValid() && Avatar->IsA<AMobaMinionCharacter>() ? .57f : 1.f;
	SetRenderScale(FVector2D(PlateScale, PlateScale));
	Timeline = Avatar->FindComponentByClass<UMobaStatusTimeline>();
	if (Timeline.IsValid())
		Timeline->Changed.AddUObject(this, &UMobaHealthBarWidget::RefreshStatus);
	InASC->RegisterGenericGameplayTagEvent().AddUObject(this, &UMobaHealthBarWidget::OnStatusTag);
	InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetEnergyAttribute())
	    .AddUObject(this, &UMobaHealthBarWidget::OnEnergy);
	RefreshStatus();
	RefreshTeamColor();

	InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetShieldAttribute())
	    .AddUObject(this, &UMobaHealthBarWidget::HandleHealthAttributeChanged);
	HealthChangedHandle = InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetHealthAttribute())
	                          .AddUObject(this, &UMobaHealthBarWidget::HandleHealthAttributeChanged);
	MaxHealthChangedHandle = InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMaxHealthAttribute())
	                             .AddUObject(this, &UMobaHealthBarWidget::HandleHealthAttributeChanged);
	ManaChangedHandle = InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetManaAttribute())
	                        .AddUObject(this, &UMobaHealthBarWidget::HandleManaAttributeChanged);
	MaxManaChangedHandle = InASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMaxManaAttribute())
	                           .AddUObject(this, &UMobaHealthBarWidget::HandleManaAttributeChanged);

	RefreshHealth();
	RefreshMana();
}

void UMobaHealthBarWidget::RefreshPatience()
{
	if (!PatienceProgressBar)
		return;
	const auto* C = Neutral.Get();
	if (!C || !C->bShowPatience)
	{
		PatienceProgressBar->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FColor Hue = C->bReturningHome ? FColor(136, 125, 115) :
	                   C->Patience < .35f ? FColor(255, 79, 28) : FColor(245, 176, 39);
	PatienceProgressBar->SetFillColorAndOpacity(FLinearColor::FromSRGBColor(Hue));
	PatienceProgressBar->SetPercent(C->Patience);
	PatienceProgressBar->SetVisibility(ESlateVisibility::HitTestInvisible);
}

bool UMobaHealthBarWidget::HasCurrentAvatar() const
{
	const auto* ASC = BoundASC.Get();
	return ASC && BoundAttributeSet.IsValid() && BoundAvatar.IsValid() && ASC->GetAvatarActor() == BoundAvatar.Get() &&
	       BoundWorld.IsValid() && BoundWorld.Get() == GetWorld();
}

void UMobaHealthBarWidget::UnbindFromAbilitySystem()
{
	ReleaseBindings();
	BoundWorld.Reset();
	BoundAvatar.Reset();
	BoundASC.Reset();
	BoundAttributeSet.Reset();
}

void UMobaHealthBarWidget::ReleaseBindings()
{
	if (Neutral.IsValid())
		Neutral->OnPatienceChanged.RemoveAll(this);
	Neutral.Reset();
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.RemoveAll(this);
	HealSource.Reset();
	MobaHealPreview::Update(PendingHealBar, nullptr, 0.f, 0.f);
	RefreshPatience();
	if (auto* World = BoundWorld.Get())
	{
		World->GetTimerManager().ClearTimer(TeamColorRetry);
		World->GetTimerManager().ClearTimer(StatusTimer);
	}
	Lag = {};
	FormTransition.Reset(FormLogo);
	if (Timeline.IsValid())
		Timeline->Changed.RemoveAll(this);
	Timeline.Reset();
	if (auto* Bag = LevelInventory.Get())
		Bag->OnEconomyChanged.RemoveAll(this);
	LevelInventory.Reset();
	CollapseOverhead();
	LastFateEnd = 0;
	PulseStart = -1;
	if (UAbilitySystemComponent* ASC = BoundASC.Get())
	{
		ASC->RegisterGenericGameplayTagEvent().RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetEnergyAttribute()).RemoveAll(this);
		ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetShieldAttribute()).RemoveAll(this);
		if (HealthChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetHealthAttribute())
			    .Remove(HealthChangedHandle);
		}
		if (MaxHealthChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMaxHealthAttribute())
			    .Remove(MaxHealthChangedHandle);
		}
		if (ManaChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetManaAttribute())
			    .Remove(ManaChangedHandle);
		}
		if (MaxManaChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMaxManaAttribute())
			    .Remove(MaxManaChangedHandle);
		}
	}

	HealthChangedHandle.Reset();
	MaxHealthChangedHandle.Reset();
	ManaChangedHandle.Reset();
	MaxManaChangedHandle.Reset();
}

void UMobaHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// The component may rebuild Slate after the player's ASC has acquired a different pawn.
	if (HasCurrentAvatar())
		BindToAbilitySystem(BoundASC.Get(), BoundAttributeSet.Get());
	else if (!BoundASC.IsExplicitlyNull())
		UnbindFromAbilitySystem();
}

void UMobaHealthBarWidget::NativeDestruct()
{
	// Keep only the weak identity for a possible reconstruction of the same unit.
	ReleaseBindings();
	Super::NativeDestruct();
}

void UMobaHealthBarWidget::HandleHealthAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshHealth();
}

void UMobaHealthBarWidget::HandleManaAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshMana();
}

void UMobaHealthBarWidget::RefreshHealth()
{
	if (!HasCurrentAvatar())
		return;
	const UMobaAttributeSet* Attributes = BoundAttributeSet.Get();

	const float CurrentHealth = Attributes->GetHealth();
	const float MaxHealth = Attributes->GetMaxHealth();
	const float Ratio = MaxHealth > 0.0f ? FMath::Clamp(CurrentHealth / MaxHealth, 0.0f, 1.0f) : 0.0f;

	Lag.SetMaximum(MaxHealth);
	MobaHealPreview::Update(PendingHealBar, HealSource.Get(), CurrentHealth, MaxHealth);
	if (IsValid(HealthProgressBar))
	{
		HealthProgressBar->SetPercent(Ratio);
	}

	if (ShieldProgressBar)
	{
		ShieldProgressBar->SetPercent(FMath::Clamp(Attributes->GetShield() / FMath::Max(MaxHealth, 1.f), 0.f, 1.f));
		ShieldProgressBar->SetVisibility(Attributes->GetShield() > 0 ? ESlateVisibility::HitTestInvisible
		                                                             : ESlateVisibility::Collapsed);
	}
	if (HealthSegmentOverlay)
	{
		const auto* Unit = BoundAvatar.Get();
		const bool Segmented = Unit && (Unit->IsA<AMobaHeroCharacter>() || Unit->IsA<AMobaStructureBase>());
		HealthSegmentOverlay->SetVisibility(Segmented ? ESlateVisibility::HitTestInvisible
		                                              : ESlateVisibility::Collapsed);
		if (Segmented)
			if (auto* Ink = HealthSegmentOverlay->GetDynamicMaterial())
				Ink->SetScalarParameterValue(TEXT("Segments"), MaxHealth / 200.f);
	}
	OnHealthChanged(CurrentHealth, MaxHealth);
}

void UMobaHealthBarWidget::RefreshMana()
{
	if (!HasCurrentAvatar())
		return;
	const UMobaAttributeSet* Attributes = BoundAttributeSet.Get();

	const float CurrentMana = Attributes->GetMana();
	const float MaxMana = Attributes->GetMaxMana();
	const float Ratio = MaxMana > 0.0f ? FMath::Clamp(CurrentMana / MaxMana, 0.0f, 1.0f) : 0.0f;

	if (IsValid(ManaProgressBar))
	{
		ManaProgressBar->SetPercent(Ratio);
	}

	OnManaChanged(CurrentMana, MaxMana);
}

void UMobaHealthBarWidget::RefreshTeamColor()
{
	auto* Unit = BoundAvatar.Get();
	if (!HasCurrentAvatar() || !HealthProgressBar || !Unit->Implements<UMobaTeamAgentInterface>())
	{
		return;
	}
	const APlayerController* Viewer = GetOwningPlayer();
	const auto* Player = Viewer ? Viewer->GetPlayerState<AMobaPlayerState>() : nullptr;
	const FGameplayTag Team = IMobaTeamAgentInterface::Execute_GetMobaTeamTag(Unit);
	const auto* Hero = Cast<AMobaHeroCharacter>(Unit);
	auto* OwnerPS = Hero ? Hero->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto* Inventory = OwnerPS ? OwnerPS->Inventory.Get() : nullptr;
	if (!Player || !Player->GetTeamTag().IsValid() || !Team.IsValid() || (Hero && !Inventory))
	{
		GetWorld()->GetTimerManager().SetTimer(TeamColorRetry, this, &UMobaHealthBarWidget::RefreshTeamColor, 0.25f,
		                                       false);
		return;
	}
	HealthProgressBar->SetFillColorAndOpacity(Player->GetTeamTag() == Team ? AlliedHealthColor : EnemyHealthColor);
	if (Inventory && LevelInventory.Get() != Inventory)
	{
		if (auto* Previous = LevelInventory.Get())
			Previous->OnEconomyChanged.RemoveAll(this);
		LevelInventory = Inventory;
		Inventory->OnEconomyChanged.AddUObject(this, &UMobaHealthBarWidget::RefreshLevel);
		RefreshLevel();
		RefreshStatus();
	}
	if (LevelBadgeInk && Hero)
		LevelBadgeInk->SetColorAndOpacity(Player->GetTeamTag() == Team ? FLinearColor(.012f, .08f, .22f)
		                                                               : FLinearColor(.25f, .012f, .028f));
}

void UMobaHealthBarWidget::RefreshLevel()
{
	if (LevelBadgeText && LevelInventory.IsValid())
		LevelBadgeText->SetText(FText::AsNumber(FMath::Clamp(LevelInventory->Wallet.Level, 1, 15)));
}

bool UMobaHealthBarWidget::HasVisibleMark() const
{
	return MarkBadgeContainer && MarkBadgeContainer->IsVisible();
}

void UMobaHealthBarWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	if (!HasCurrentAvatar())
	{
		if (HealthChangedHandle.IsValid())
			UnbindFromAbilitySystem();
		return;
	}
	Lag.Update(HealthProgressBar, DamageLagBar, Delta);
	if (const auto* Unit = BoundAvatar.Get())
	{
		const FVector2D Previous = GetRenderTransform().Translation;
		const bool bMarked = HasVisibleMark();
		const FVector2D Next = MobaOverheadLayout::Offset(GetOwningPlayer(), *Unit, bMarked, Previous, Delta);
		if (!Previous.Equals(Next, UE_DOUBLE_SMALL_NUMBER))
			SetRenderTranslation(Next);
	}
	FormTransition.Tick(FormLogo, Delta);
}
