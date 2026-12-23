#if WITH_DEV_AUTOMATION_TESTS

#include "Character/MobaCharacterBase.h"
#include "Components/Image.h"
#include "Components/WidgetComponent.h"
#include "Misc/AutomationTest.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Structure/MobaStructureBase.h"
#include "UI/MobaDamageLag.h"
#include "UI/MobaFormBadge.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaDamageLagTest, "MobaDemo.UI.DamageLag",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaDamageLagTest::RunTest(const FString&)
{
	auto* Health = NewObject<UProgressBar>();
	auto* Bar = NewObject<UProgressBar>();
	FMobaDamageLag Lag;
	auto Step = [&](float Value, float Delta)
	{
		Health->SetPercent(Value);
		Lag.Update(Health, Bar, Delta);
		return Bar->GetPercent();
	};
	Lag.SetMaximum(1000.f);
	TestEqual(TEXT("No damage on creation"), Step(.8f, .01f), .8f);
	Lag.SetMaximum(2000.f);
	TestEqual(TEXT("Same absolute health after purchase"), Step(.4f, .01f), .4f);
	TestEqual(TEXT("Start the damage trail"), Step(.2f, .01f), .4f);
	TestEqual(TEXT("Hold the previous health"), Step(.2f, .1f), .4f);
	Lag.SetMaximum(1000.f);
	TestEqual(TEXT("Scale a live trail in HP"), Step(.4f, .06f), .8f);
	TestTrue(TEXT("Decay after hold"), Step(.4f, .1f) < .8f);
	TestEqual(TEXT("Heal clears previous damage"), Step(.6f, .01f), .6f);
	Lag = {};
	TestEqual(TEXT("Rebinding never replays the previous unit's damage"), Step(.3f, .01f), .3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaFormBadgeTest, "MobaDemo.UI.FormTransition",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaFormBadgeTest::RunTest(const FString&)
{
	auto* Image = NewObject<UImage>();
	FMobaFormBadge Transition;
	Transition.SetForm(nullptr, true);
	Transition.Tick(Image, .15f);
	TestTrue(TEXT("Pulse at midpoint"), FMath::IsNearlyEqual(Image->GetRenderTransform().Scale.X, 1.32, .001));
	Transition.SetForm(nullptr, true);
	Transition.Tick(Image, .15f);
	TestTrue(TEXT("Refreshing does not restart a pulse"), Image->GetRenderTransform().Scale.Equals({1., 1.}));
	Transition.SetForm(nullptr, false);
	Transition.Tick(Image, .1f);
	Transition.Reset(Image);
	TestTrue(TEXT("Releasing Slate restores the original scale"), Image->GetRenderTransform().Scale.Equals({1., 1.}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaOverheadBindingTest, "MobaDemo.UI.OverheadBinding",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaOverheadBindingTest::RunTest(const FString&)
{
	const auto* Character = GetDefault<AMobaCharacterBase>();
	const auto* Building = GetDefault<AMobaStructureBase>();
	const UWidgetComponent* Bar = UMobaStatusTimeline::FindHealthBar(*Character);
	TestTrue(TEXT("Characters use their overhead component"), Bar && Bar == Character->GetHealthBarComponent());
	Bar = UMobaStatusTimeline::FindHealthBar(*Building);
	TestTrue(TEXT("Structures use their own health bar"), Bar && Bar == Building->GetHealthBarComponent());
	TestFalse(TEXT("Removed units are invisible"), UMobaStatusTimeline::Visible(nullptr, Bar));
	TestNull(TEXT("A failed lookup cannot supply the previous unit's bar"), Bar);
	return true;
}

#endif
