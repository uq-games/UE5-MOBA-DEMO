#include "UI/MobaHealthBarWidget.h"
#include "AI/MobaNeutralCamp.h"
#include "TimerManager.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/GameStateBase.h"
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

namespace
{
// A cue can lift just the visible mesh, leaving the collision capsule and world widget at ground level.
FVector2D VisualOffset(const APlayerController* Viewer, const UWidgetComponent* Bar, FVector2D Origin)
{
	const auto* Hero = Cast<AMobaHeroCharacter>(Bar->GetOwner());
	if (!Hero || !Hero->GetMesh())
		return FVector2D::ZeroVector;
	const double Lift = Hero->GetMesh()->GetRelativeLocation().Z - Hero->GetBaseTranslationOffset().Z;
	if (Lift < 1.)
		return FVector2D::ZeroVector;
	// The vault pose itself raises both feet above the skeletal origin.
	const double Height = Lift + 116. * FMath::SmoothStep(40., 135., Lift);
	const FVector Raised = Bar->GetComponentLocation() + FVector(0, 0, Height);
	FVector2D Point;
	return UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Raised, Point, true)
	           ? Point - Origin : FVector2D::ZeroVector;
}

// The widget origin is the HP strip. Its name, control and optional mark
// extend upward. Never pull an off-screen pawn back into the HUD.
double HeroTopInset(const APlayerController* Viewer, const AActor& Hero, FVector2D Anchor, bool bMarked)
{
	if (Anchor.Y > 300.)
		return -UE_DOUBLE_BIG_NUMBER;
	if (Anchor.Y < 0.)
	{
		FVector2D Center;
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Hero.GetActorLocation(), Center, true) ||
		    Center.Y < 0.)
			return -UE_DOUBLE_BIG_NUMBER;
	}
	const double Width = UWidgetLayoutLibrary::GetViewportSize(Viewer).X /
	                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Viewer));
	const double Side = FMath::Abs(Anchor.X - .5 * Width);
	const double Header = 78. * (1. - FMath::SmoothStep(414., 490., Side));
	return Header + (bMarked ? 102. : 50.);
}

// On a steep camera a plate moved down from behind the score can
// cover the pawn. Estimate the available headroom from the projected
// distance between the body and the original 220 cm anchor. Use opposite
// sides for the two players so crossing the center cannot flip the layout.
double HeroSideInset(const APlayerController* Viewer, const AActor& Hero, FVector2D Anchor, double Drop)
{
	FVector2D Body;
	if (Drop <= 0. || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Hero.GetActorLocation(), Body, true))
		return 0.;
	const double Span = FMath::Max(0., Body.Y - Anchor.Y);
	const double Weight = FMath::SmoothStep(0., 24., Drop - FMath::Max(0., .24 * Span - 18.));
	if (Weight <= 0.)
		return 0.;
	const double Width = UWidgetLayoutLibrary::GetViewportSize(Viewer).X /
	                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(Viewer));
	const double Offset = 104. + FMath::Clamp(.79 * Span, 55., 150.);
	const bool bLeft = Anchor.X + Offset > Width - 110. ||
	                   (Viewer->GetPawn() == &Hero && Anchor.X - Offset > 110.);
	return Weight * (bLeft ? -Offset : Offset);
}

// Reserve room for visible hero names and badges without changing any world-space anchor.
FVector2D AvoidHeroBars(const APlayerController* Viewer, const AActor* Unit, bool bMarked)
{
	const auto* State = Unit->GetWorld()->GetGameState();
	const auto* Source = Unit->FindComponentByClass<UWidgetComponent>();
	if (!State || !Source || !Source->IsVisible() || !Viewer || !Viewer->IsLocalController())
		return FVector2D::ZeroVector;
	FVector2D Origin;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Source->GetComponentLocation(), Origin, true))
		return FVector2D::ZeroVector;

	const FVector2D Lift = VisualOffset(Viewer, Source, Origin);
	Origin += Lift;
	const bool bHero = Unit->IsA<AMobaHeroCharacter>();
	FVector2D Shift = FVector2D::ZeroVector;
	for (const auto& Player : State->PlayerArray)
	{
		const auto* Hero = IsValid(Player) ? Cast<AMobaHeroCharacter>(Player->GetPawn()) : nullptr;
		if (Hero == Unit || !UMobaStatusTimeline::Visible(Hero))
			continue;
		const auto* Bar = Hero->FindComponentByClass<UWidgetComponent>();
		FVector2D Point;
		if (!Bar || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Viewer, Bar->GetComponentLocation(), Point, true))
			continue;
		Point += VisualOffset(Viewer, Bar, Point);
		const FVector2D Gap = Origin + Shift - Point;
		if (bHero)
		{
			if (FMath::Abs(Gap.X) >= 207.)
				continue;
			const auto* Plate = Bar->GetUserWidgetObject();
			const auto* Badge = Plate ? Plate->GetWidgetFromName(TEXT("MarkBadgeContainer")) : nullptr;
			const bool bOtherMarked = Badge && Badge->IsVisible();
			// Prefer lifting the upper bar. At the top edge only the lower
			// bar can yield. Both widgets resolve ties from the same raw points.
			if (Gap.Y < 0 || (Gap.Y == 0 && Viewer->GetPawn() == Unit))
				Shift.Y -= FMath::Max(0.0, (bOtherMarked ? 110. : 68.) + Gap.Y);
			else if (Point.Y < 192.)
			{
				const double Upper = HeroTopInset(Viewer, *Hero, Point, bOtherMarked);
				Shift.Y += FMath::Max(0., Upper + (bMarked ? 110. : 68.) - Origin.Y);
			}
			continue;
		}
		const double Below = bMarked ? 84.0 : 34.0;
		if (FMath::Abs(Gap.X) >= 176 || Gap.Y <= -48 || Gap.Y >= Below)
			continue;
		const double Side = (Gap.X < 0 ? -176.0 : 176.0) - Gap.X;
		const double Vertical = Gap.Y < 0 || (bMarked && Gap.Y < 20) ? -48 - Gap.Y : Below - Gap.Y;
		if (FMath::Abs(Side) < FMath::Abs(Vertical))
			Shift.X += Side;
		else
			Shift.Y += Vertical;
	}
	if (bHero)
	{
		Shift.Y = FMath::Max(Shift.Y, HeroTopInset(Viewer, *Unit, Origin, bMarked) - Origin.Y);
		Shift.X = HeroSideInset(Viewer, *Unit, Origin, Shift.Y);
		return Lift + Shift;
	}
	return Lift + Shift.GetClampedToMaxSize(70.);
}
}

void UMobaHealthBarWidget::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	Lag.Update(HealthProgressBar, DamageLagBar, Delta);
	const auto* Unit = BoundASC.IsValid() ? BoundASC->GetAvatarActor() : nullptr;
	if (IsValid(Unit) && Unit->IsA<AMobaStructureBase>())
	{
		const auto* Bar = Unit->FindComponentByClass<UWidgetComponent>();
		const auto* Viewer = GetOwningPlayer();
		FVector2D Screen;
		double Drop = 0.;
		if (Bar && Viewer && Bar->IsVisible() && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
		        Viewer, Bar->GetComponentLocation(), Screen, true))
		{
			const double Width = UWidgetLayoutLibrary::GetViewportSize(this).X /
			                     FMath::Max(.01f, UWidgetLayoutLibrary::GetViewportScale(this));
			// Top frame is 604 x 78, the HP strip extends 64 px to either side.
			const bool bMarked = MarkBadgeContainer && MarkBadgeContainer->IsVisible();
			if (Screen.Y >= -32. && FMath::Abs(Screen.X - Width * .5) < 374.)
				Drop = FMath::Max(0., (bMarked ? 142. : 92.) - Screen.Y);
		}
		if (!FMath::IsNearlyEqual(double(GetRenderTransform().Translation.Y), Drop, .1))
			SetRenderTranslation(FVector2D(0., Drop));
	}
	else if (IsValid(Unit))
	{
		const FVector2D Target = AvoidHeroBars(GetOwningPlayer(), Unit, MarkBadgeContainer && MarkBadgeContainer->IsVisible());
		const FVector2D Previous = GetRenderTransform().Translation;
		if (!Previous.Equals(Target, .1))
			SetRenderTranslation(Unit->IsA<AMobaHeroCharacter>() && (Target.Y < Previous.Y || Target.Y > 0.)
			                         ? Target
			                         : FMath::Vector2DInterpTo(Previous, Target, Delta, 28.f));
	}
	if (BadgePulse > 0)
	{
		BadgePulse = FMath::Max(0.f, BadgePulse - Delta);
		if (auto* Icon = GetWidgetFromName("FormLogo"))
			Icon->SetRenderScale(FVector2D(1, 1) * (1 + .32f * FMath::Sin(PI * BadgePulse / .3f)));
	}
}
