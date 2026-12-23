#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UI/MobaMinimapProjection.h"
#include "Vision/MobaSight.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaSightTest, "MobaDemo.Vision.TeamSight",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaSightTest::RunTest(const FString&)
{
	using namespace MobaSight;
	const FVector Edge(3., 4., 900.);
	const FVector Beyond(3., 4.01, 0.);
	constexpr uint8 Both = Blue | Red;
	TArray<FSource> Sources;
	TestEqual(TEXT("No vision for a neutral unit"), VisibleTeams(Sources, 0, Edge, -1, false), uint8(0));
	TestEqual(TEXT("Own team sees a hidden ally"), VisibleTeams(Sources, Red, Edge, 7, false), Red);

	Sources.Add({{FVector::ZeroVector, 5.f}, Blue, 2, false});
	TestEqual(TEXT("Inclusive planar radius"), VisibleTeams(Sources, Red, Edge, -1, false), Both);
	TestEqual(TEXT("Outside the radius"), VisibleTeams(Sources, Red, Beyond, -1, false), Red);
	TestEqual(TEXT("Different bushes"), VisibleTeams(Sources, Red, Edge, 7, false), Red);
	TestEqual(TEXT("Shared bush"), VisibleTeams(Sources, Red, Edge, 2, false), Both);
	TestEqual(TEXT("Revealed in a bush"), VisibleTeams(Sources, Red, Edge, 7, true), Both);
	TestEqual(TEXT("Reveal still requires range"), VisibleTeams(Sources, Red, Beyond, 7, true), Red);

	Sources.Add({{FVector::ZeroVector, 5.f}, Blue, -1, true});
	TestEqual(TEXT("A second source has true sight"), VisibleTeams(Sources, 0, Edge, 7, false), Blue);
	TestEqual(TEXT("True sight still requires range"), VisibleTeams(Sources, 0, Beyond, 7, false), uint8(0));
	Sources.Add({{Edge, 1.f}, Red, 7, false});
	TestEqual(TEXT("Both teams see a neutral unit"), VisibleTeams(Sources, 0, Edge, 7, false), Both);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMobaMinimapTest, "MobaDemo.Vision.MinimapProjection",
                                EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMobaMinimapTest::RunTest(const FString&)
{
	const FVector2D Min(-6000., -1550.), Max(6400., 1750.);
	const FMobaMinimapProjection Blue(Min, Max, false);
	const FMobaMinimapProjection Red(Min, Max, true);
	const FVector2D Center(.5, .5);
	TestTrue(TEXT("Nonzero map origin"), Blue.ToUV(FVector(200., 100., -5.)).Equals(Center));
	TestTrue(TEXT("Blue base is bottom left"), Blue.ToUV(FVector(Min.X, 100., 0.)).Y > .5);
	TestTrue(TEXT("Red base is bottom left"), Red.ToUV(FVector(Max.X, 100., 0.)).X < .5);
	for (const FVector2D& Point : {Min, Max, FVector2D(-5217., 1007.), FVector2D(522., -350.)})
	{
		const FVector2D B = Blue.ToUV(FVector(Point, 95.));
		const FVector2D R = Red.ToUV(FVector(Point, -10.));
		TestTrue(TEXT("Team change rotates the map halfway"), (B + R).Equals(FVector2D(1., 1.)));
		TestTrue(TEXT("Blue map click"), Blue.ToWorld(B).Equals(Point));
		TestTrue(TEXT("Red map click"), Red.ToWorld(R).Equals(Point));
	}
	TestTrue(TEXT("Drag outside clamps blue corner"), Blue.ToWorld(FVector2D(-1., -1.)).Equals({200., Min.Y}));
	TestTrue(TEXT("Drag outside clamps red corner"), Red.ToWorld(FVector2D(-1., -1.)).Equals({200., Max.Y}));
	return true;
}

#endif
