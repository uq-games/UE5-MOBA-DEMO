#include "Vision/MobaFogOfWarActor.h"
#include "Vision/MobaVision.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Combat/MobaCombatUnitInterface.h"
#include "Framework/MobaPlayerState.h"
#include "CanvasItem.h"
#include "Components/PostProcessComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "GameFramework/PlayerController.h"
#include "GlobalRenderResources.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MobaGameplayTags.h"
#include "TimerManager.h"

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
	VisionMap->ClearColor = FLinearColor::Black;
	VisionMap->OnCanvasRenderTargetUpdate.AddDynamic(this, &AMobaFogOfWarActor::DrawVision);
	FogInstance->SetTextureParameterValue(TEXT("VisionMap"), VisionMap);
	FogInstance->SetVectorParameterValue(TEXT("Origin"), FLinearColor(WorldMin.X, WorldMin.Y, 0));
	FogInstance->SetVectorParameterValue(TEXT("Extent"),
										 FLinearColor(WorldMax.X - WorldMin.X, WorldMax.Y - WorldMin.Y, 1));
	PostProcess->Settings.AddBlendable(FogInstance, 1.f);
	GetWorldTimerManager().SetTimer(Timer, this, &AMobaFogOfWarActor::Refresh, .05f, true);
}
void AMobaFogOfWarActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(Timer);
	if (VisionMap)
		VisionMap->OnCanvasRenderTargetUpdate.RemoveAll(this);
	Super::EndPlay(Reason);
}
void AMobaFogOfWarActor::Refresh()
{
	if (VisionMap)
		VisionMap->UpdateResource();
}
void AMobaFogOfWarActor::DrawVision(UCanvas *Canvas, int32 Width, int32 Height)
{
	auto *PC = GetWorld()->GetFirstPlayerController();
	auto *PS = PC && PC->IsLocalController() ? PC->GetPlayerState<AMobaPlayerState>() : nullptr;
	auto *System = GetWorld()->GetSubsystem<UMobaVisionSubsystem>();
	if (!Canvas || !PS || !System || !PS->GetTeamTag().IsValid())
		return;
	const FVector2D Size(Width, Height);
	const FVector2D Scale = Size / (WorldMax - WorldMin);
	TArray<FCanvasUVTri> Tris;
	TArray<UMobaVisionComponent *, TInlineAllocator<32>> Sources;
	for (const auto &Weak : System->Units)
	{
		auto *Unit = Weak.Get();
		if (!Unit || Unit->Team() != PS->GetTeamTag() || !Unit->ProvidesVision())
			continue;
		Sources.Add(Unit);
		const FVector2D Center = WorldUV(Unit->GetOwner()->GetActorLocation()) * Size;
		const FVector2D Radius = Scale * Unit->VisionRadius;
		constexpr int32 Steps = 40;
		for (int32 i = 0; i < Steps; ++i)
		{
			auto Edge = [&](int32 Index) {
				const float Angle = UE_TWO_PI * Index / Steps;
				return Radius * FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
			};
			const FVector2D A = Edge(i), B = Edge(i + 1);
			const FVector2D InnerA = Center + A * .82, InnerB = Center + B * .82;
			auto Triangle = [&](FVector2D X, FVector2D Y, FVector2D Z, float AlphaY, float AlphaZ) {
				auto &T = Tris.AddDefaulted_GetRef();
				T.V0_Pos = X;
				T.V1_Pos = Y;
				T.V2_Pos = Z;
				T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
				T.V0_Color = FLinearColor::White;
				T.V1_Color = FLinearColor(1, 1, 1, AlphaY);
				T.V2_Color = FLinearColor(1, 1, 1, AlphaZ);
			};
			Triangle(Center, InnerA, InnerB, 1, 1);
			Triangle(InnerA, Center + A, Center + B, 0, 0);
			Triangle(InnerA, Center + B, InnerB, 0, 1);
		}
	}
	if (!Tris.IsEmpty())
	{
		FCanvasTriangleItem Item(Tris, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	for (const auto &Weak : System->Units)
	{
		auto *Vision = Weak.Get();
		if (!Vision || Vision->Team() == PS->GetTeamTag())
			continue;
		auto *Actor = Vision->GetOwner();
		auto *Unit = Cast<IMobaCombatUnitInterface>(Actor);
		if (!Unit || Unit->IsUnitDead() || !Unit->GetUnitTypeTag().MatchesTag(MobaTags::Unit_Structure))
			continue;
		bool bVisible = Sources.ContainsByPredicate([Actor](auto *S) {
			return FVector::DistSquared2D(S->GetOwner()->GetActorLocation(), Actor->GetActorLocation()) <=
				   FMath::Square(S->VisionRadius);
		});
		if (auto *Bar = Actor->FindComponentByClass<UWidgetComponent>(); Bar && Bar->IsVisible() != bVisible)
		{
			Bar->SetVisibility(bVisible);
			// Structure channels stay open under fog. Apply this visibility edge to all
			// persistent layers now, independent of the next client animation timer.
			if (auto *Track = Actor->FindComponentByClass<UMobaStatusTimeline>())
			{
				Track->Changed.Broadcast();
				Track->UpdateGlyphs();
				Track->VisibilityChanged.Broadcast();
			}
		}
	}
}
