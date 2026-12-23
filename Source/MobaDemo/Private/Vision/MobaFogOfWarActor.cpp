#include "Vision/MobaFogOfWarActor.h"
#include "Vision/MobaVision.h"
#include "Vision/MobaSight.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Framework/MobaPlayerState.h"
#include "CanvasItem.h"
#include "Containers/StaticArray.h"
#include "Components/PostProcessComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "GlobalRenderResources.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

namespace
{
constexpr int32 FogSegments = 40;
constexpr double FogInnerRadius = .82;

void AppendSightCircle(TArray<FCanvasUVTri>& Triangles, FVector2D Center, FVector2D Radius)
{
	// Shared unit directions contain no world or render resources. Each world owns its canvas batch.
	static const auto Directions = []
	{
		TStaticArray<FVector2D, FogSegments + 1> Result;
		for (int32 Index = 0; Index <= FogSegments; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / FogSegments;
			Result[Index] = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
		}
		return Result;
	}();
	auto Triangle = [&Triangles](FVector2D A, FVector2D B, FVector2D C, float AlphaB, float AlphaC)
	{
		auto& Tri = Triangles.AddDefaulted_GetRef();
		Tri.V0_Pos = A;
		Tri.V1_Pos = B;
		Tri.V2_Pos = C;
		Tri.V0_UV = Tri.V1_UV = Tri.V2_UV = FVector2D::ZeroVector;
		Tri.V0_Color = FLinearColor::White;
		Tri.V1_Color = FLinearColor(1, 1, 1, AlphaB);
		Tri.V2_Color = FLinearColor(1, 1, 1, AlphaC);
	};

	FVector2D Outer = Center + Radius * Directions[0];
	FVector2D Inner = Center + Radius * Directions[0] * FogInnerRadius;
	for (int32 Index = 1; Index <= FogSegments; ++Index)
	{
		const FVector2D Edge = Radius * Directions[Index];
		const FVector2D NextOuter = Center + Edge;
		const FVector2D NextInner = Center + Edge * FogInnerRadius;
		Triangle(Center, Inner, NextInner, 1, 1);
		Triangle(Inner, Outer, NextOuter, 0, 0);
		Triangle(Inner, NextOuter, NextInner, 0, 1);
		Outer = NextOuter;
		Inner = NextInner;
	}
}

void UpdateStructureVisibility(AActor& Actor, TConstArrayView<FMobaSightCircle> Sources)
{
	auto* Bar = UMobaStatusTimeline::FindHealthBar(Actor);
	if (!Bar)
		return;
	const FVector Center = Actor.GetActorLocation();
	const bool bVisible = Sources.ContainsByPredicate([Center](const FMobaSightCircle& Sight)
	{
		return Sight.Contains(Center);
	});
	if (Bar->IsVisible() == bVisible)
		return;

	Bar->SetVisibility(bVisible);
	// Building channels stay open under fog. Notify all persistent layers on the same visibility edge.
	if (auto* Track = Actor.FindComponentByClass<UMobaStatusTimeline>())
	{
		Track->Changed.Broadcast();
		Track->UpdateGlyphs();
		Track->VisibilityChanged.Broadcast();
	}
}
}

AMobaFogOfWarActor::AMobaFogOfWarActor()
{
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Fog"));
	SetRootComponent(PostProcess);
	PostProcess->bUnbound = true;
}
FVector2D AMobaFogOfWarActor::WorldUV(FVector Location) const
{
	return (FVector2D(Location) - WorldMin) / (WorldMax - WorldMin);
}
void AMobaFogOfWarActor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer || !FogMaterial || WorldMax.X <= WorldMin.X || WorldMax.Y <= WorldMin.Y)
		return;
	VisionMap = UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(this, UCanvasRenderTarget2D::StaticClass(), 512, 160);
	FogInstance = UMaterialInstanceDynamic::Create(FogMaterial, this);
	if (!VisionMap || !FogInstance)
		return;
	// Apply the clear color once when creating the resource. Repaints still clear every frame.
	VisionMap->ClearColor = FLinearColor::Black;
	VisionMap->UpdateResource();
	SightBatch = MakePimpl<FCanvasTriangleItem>(FCanvasUVTri{}, GWhiteTexture);
	SightBatch->BlendMode = SE_BLEND_Translucent;
	VisionMap->OnCanvasRenderTargetUpdate.AddDynamic(this, &AMobaFogOfWarActor::DrawVision);
	FogInstance->SetTextureParameterValue(TEXT("VisionMap"), VisionMap);
	FogInstance->SetVectorParameterValue(TEXT("Origin"), FLinearColor(WorldMin.X, WorldMin.Y, 0));
	FogInstance->SetVectorParameterValue(TEXT("Extent"),
										 FLinearColor(WorldMax.X - WorldMin.X, WorldMax.Y - WorldMin.Y, 1));
	PostProcess->Settings.AddBlendable(FogInstance, 1.f);
	FTimerManagerTimerParameters Repaint;
	Repaint.bLoop = Repaint.bMaxOncePerFrame = true;
	GetWorldTimerManager().SetTimer(Timer, this, &AMobaFogOfWarActor::Refresh, .05f, Repaint);
}
void AMobaFogOfWarActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	if (VisionMap)
		VisionMap->OnCanvasRenderTargetUpdate.RemoveAll(this);
	SightBatch.Reset();
	if (FogInstance)
		PostProcess->Settings.RemoveBlendable(FogInstance);
	FogInstance = nullptr;
	VisionMap = nullptr;
	Super::EndPlay(Reason);
}
void AMobaFogOfWarActor::Refresh()
{
	if (VisionMap)
		VisionMap->FastUpdateResource();
}

void AMobaFogOfWarActor::DrawVision(UCanvas* Canvas, int32 Width, int32 Height)
{
	const auto* PC = GetWorld()->GetFirstPlayerController();
	const auto* PS = PC && PC->IsLocalController() ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	const auto* System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	if (!Canvas || !SightBatch || !PS || !System || !PS->GetTeamTag().IsValid())
		return;

	const auto Team = PS->GetTeamTag();
	TArray<FMobaSightCircle, TInlineAllocator<32>> Sources;
	TArray<TWeakObjectPtr<AActor>, TInlineAllocator<4>> Buildings;
	for (const auto& Weak : System->Units)
	{
		const auto* Vision = Weak.Get();
		auto* Actor = Vision ? Vision->GetOwner() : nullptr;
		if (!IsValid(Actor))
			continue;
		if (Vision->Team() == Team)
		{
			if (Vision->ProvidesVision())
				Sources.Add({Actor->GetActorLocation(), Vision->VisionRadius});
			continue;
		}
		const auto* Unit = Cast<IMobaCombatUnitInterface>(Actor);
		if (Unit && !Unit->IsUnitDead() && Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
			Buildings.Add(Actor);
	}

	const FVector2D Size(Width, Height);
	const FVector2D Scale = Size / (WorldMax - WorldMin);
	auto& Triangles = SightBatch->TriangleList;
	Triangles.Reset(Sources.Num() * FogSegments * 3);
	for (const auto& Source : Sources)
		AppendSightCircle(Triangles, WorldUV(Source.Center) * Size, Scale * Source.Radius);
	if (!Triangles.IsEmpty())
		Canvas->DrawItem(*SightBatch);

	// Slate callbacks can remove components from the registry. Iterate the snapshot here.
	for (const auto& Weak : Buildings)
		if (auto* Building = Weak.Get())
			UpdateStructureVisibility(*Building, Sources);
}
