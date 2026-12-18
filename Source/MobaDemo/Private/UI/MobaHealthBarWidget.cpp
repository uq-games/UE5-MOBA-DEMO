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
	if (!IsValid(InASC) || !IsValid(InAttributeSet) || !IsValid(InASC->GetAvatarActor()) ||
	    InASC->GetAvatarActor()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (Timeline.IsValid() && Timeline->GetOwner() == InASC->GetAvatarActor() && BoundASC.Get() == InASC &&
	    BoundAttributeSet.Get() == InAttributeSet && HealthChangedHandle.IsValid())
	{
		RefreshPatience();
		RefreshHealth();
		RefreshMana();
		RefreshStatus();
		return;
	}

	UnbindFromAbilitySystem();

	BoundASC = InASC;
	BoundAttributeSet = InAttributeSet;
	HealSource = Cast<AMobaHeroCharacter>(InASC->GetAvatarActor());
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.AddUObject(this, &UMobaHealthBarWidget::RefreshHealth);
	Neutral = Cast<AMobaNeutralCreepCharacter>(InASC->GetAvatarActor());
	if (Neutral.IsValid())
		Neutral->OnPatienceChanged.AddUObject(this, &UMobaHealthBarWidget::RefreshPatience);
	RefreshPatience();
	// Two opposing melee ranks can stand only one capsule diameter apart.
	// Scale their plates uniformly so badges keep their silhouette.
	const float PlateScale = !Neutral.IsValid() && InASC->GetAvatarActor()->IsA<AMobaMinionCharacter>() ? .57f : 1.f;
	SetRenderScale(FVector2D(PlateScale, PlateScale));
	Timeline = InASC->GetAvatarActor()->FindComponentByClass<UMobaStatusTimeline>();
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

void UMobaHealthBarWidget::UnbindFromAbilitySystem()
{
	if (Neutral.IsValid())
		Neutral->OnPatienceChanged.RemoveAll(this);
	Neutral.Reset();
	if (HealSource.IsValid())
		HealSource->OnPendingHealChanged.RemoveAll(this);
	HealSource.Reset();
	MobaHealPreview::Update(PendingHealBar, nullptr, 0.f, 0.f);
	RefreshPatience();
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(TeamColorRetry);
		GetWorld()->GetTimerManager().ClearTimer(StatusTimer);
	}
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
	BoundASC.Reset();
	BoundAttributeSet.Reset();
}

void UMobaHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Lag = {};
	BindToAbilitySystem(BoundASC.Get(), BoundAttributeSet.Get());
}

void UMobaHealthBarWidget::NativeDestruct()
{
	// The component can reconstruct its Slate widget while keeping this UUserWidget.
	const TWeakObjectPtr<UAbilitySystemComponent> ASC = BoundASC;
	const TWeakObjectPtr<const UMobaAttributeSet> Attributes = BoundAttributeSet;
	UnbindFromAbilitySystem();
	BoundASC = ASC;
	BoundAttributeSet = Attributes;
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
	const UMobaAttributeSet* Attributes = BoundAttributeSet.Get();
	if (!Attributes)
	{
		return;
	}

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
		const auto* Unit = BoundASC.IsValid() ? BoundASC->GetAvatarActor() : nullptr;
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
	const UMobaAttributeSet* Attributes = BoundAttributeSet.Get();
	if (!Attributes)
	{
		return;
	}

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
	const auto* ASC = BoundASC.Get();
	auto* Unit = ASC ? ASC->GetAvatarActor() : nullptr;
	if (!GetWorld() || !HealthProgressBar || !IsValid(Unit) || !Unit->Implements<UMobaTeamAgentInterface>())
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

void UMobaHealthBarWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	Lag.Update(HealthProgressBar, DamageLagBar, Delta);
	const auto* Unit = BoundASC.IsValid() ? BoundASC->GetAvatarActor() : nullptr;
	if (IsValid(Unit))
	{
		const FVector2D Previous = GetRenderTransform().Translation;
		const bool bMarked = MarkBadgeContainer && MarkBadgeContainer->IsVisible();
		const FVector2D Next = MobaOverheadLayout::Offset(GetOwningPlayer(), *Unit, bMarked, Previous, Delta);
		if (!Previous.Equals(Next, UE_DOUBLE_SMALL_NUMBER))
			SetRenderTranslation(Next);
	}
	if (BadgePulse > 0)
	{
		BadgePulse = FMath::Max(0.f, BadgePulse - Delta);
		if (auto* Icon = GetWidgetFromName("FormLogo"))
			Icon->SetRenderScale(FVector2D(1, 1) * (1 + .32f * FMath::Sin(PI * BadgePulse / .3f)));
	}
}
