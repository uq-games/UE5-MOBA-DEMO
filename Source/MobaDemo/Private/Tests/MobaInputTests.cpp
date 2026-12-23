#if WITH_DEV_AUTOMATION_TESTS

#include "Framework/MobaComboWindow.h"
#include "Framework/MobaMoveGoal.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaComboWindowTest, "MobaDemo.Input.ComboWindow",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaComboWindowTest::RunTest(const FString&)
{
	FMobaComboWindow Window;
	Window.Open(10.);
	TestFalse(TEXT("No contact marker"), Window.CanAdmit(0.));
	TestTrue(TEXT("Inclusive 220ms boundary"), Window.CanAdmit(10.22));
	TestFalse(TEXT("A later contact cannot use the RTT allowance"), Window.CanAdmit(10.221));
	TestFalse(TEXT("Last eligible instant"), Window.Expired(Window.Expires));
	TestTrue(TEXT("Unconfirmed normal input expires"), Window.Expired(10.221));

	Window.Admit(10.01, 0.);
	TestTrue(TEXT("Minimum allowance"), FMath::IsNearlyEqual(Window.ConfirmBy, 10.13));
	TestFalse(TEXT("Early confirmation cannot shorten the input slot"), Window.Expired(10.2));
	Window.Open(20.);
	Window.Admit(20.2, .18);
	TestTrue(TEXT("Three RTTs and a fixed margin"), FMath::IsNearlyEqual(Window.ConfirmBy, 20.86));
	TestFalse(TEXT("Admitted input survives delayed confirmation"), Window.Expired(20.8));
	Window.Acknowledge();
	TestTrue(TEXT("No extension after the dispatch opportunity"), Window.Expired(20.8));
	Window.Open(30.);
	Window.Admit(30.2, 2.);
	TestTrue(TEXT("Bounded confirmation wait"), FMath::IsNearlyEqual(Window.ConfirmBy, 31.1));
	TestTrue(TEXT("Hard timeout"), Window.Expired(31.101));
	// Reproduce an admitted strike from a lossy PIE trace. The effect arrived 814.5 ms after contact.
	Window.Open(12.6399);
	Window.Admit(12.6593, FMobaComboWindow::RoundTrip(.225, .2273, .240858));
	TestFalse(TEXT("Latest packet covers an observed confirmation spike"), Window.Expired(12.6593 + .8145));
	TestTrue(TEXT("Confirmation is still bounded"), Window.Expired(12.6593 + .843));
	TestEqual(TEXT("A fast packet cannot reduce the average"), FMobaComboWindow::RoundTrip(.21, .24, .16), .24);
	TestEqual(TEXT("Keep PlayerState if the driver is absent"), FMobaComboWindow::RoundTrip(.18, 0., 0.), .18);

	Window.Open(40.);
	TestTrue(TEXT("Next input has no predecessor deadline"), Window.ConfirmBy == 0. && Window.Contact == 0.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaMoveGoalTest, "MobaDemo.Input.StructureApproach",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaMoveGoalTest::RunTest(const FString&)
{
	const FVector Start(-500., 0., 30.);
	const FVector Center(0., 0., 100.);
	FMobaMoveGoal Ground(Start);
	TestFalse(TEXT("Ground clicks remain on the deck"), Ground.TryStructure(Start, Center, 105.));
	TestEqual(TEXT("Ground has no fallback probes"), Ground.NumProbes(), 1);
	TestTrue(TEXT("Unmodified click"), Ground.Probe(0).Equals(Start));

	FMobaMoveGoal Tower(Center);
	TestTrue(TEXT("Tower center is redirected"), Tower.TryStructure(Start, Center, 105.));
	TestEqual(TEXT("Five ordered probes"), Tower.NumProbes(), 5);
	TestTrue(TEXT("Approach from the pawn side"), Tower.Probe(0).Equals(FVector(-190., 0., 30.)));
	TestTrue(TEXT("Outside the same edge"), Tower.Probe(1).Equals(FVector(-255., 0., 30.)));
	TestTrue(TEXT("Opposite tangent offsets"), (Tower.Probe(2) + Tower.Probe(3)).Equals(2. * Tower.Probe(1)));
	TestTrue(TEXT("Last probe steps further out"), Tower.Probe(4).Equals(FVector(-340., 0., 30.)));

	FMobaMoveGoal Core(FVector(100., 100., 0.));
	TestTrue(TEXT("Nexus corner"), Core.TryStructure(Start, Center, 150.));
	TestTrue(TEXT("Preserve square footprint and pawn height"), Core.Probe(0).Equals(FVector(235., 235., 30.)));
	FMobaMoveGoal Degenerate(Center);
	Degenerate.TryStructure(Center, Center, 105.);
	TestTrue(TEXT("Coincident points have a finite fallback"), Degenerate.Probe(0).Equals(FVector(190., 0., 100.)));
	return true;
}

#endif
