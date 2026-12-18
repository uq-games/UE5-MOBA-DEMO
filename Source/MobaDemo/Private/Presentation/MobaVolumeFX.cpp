#include "Presentation/MobaVolumeFX.h"
#include "Presentation/MobaCuePalette.h"
#include "Presentation/MobaSlashArc.h"
#include "Presentation/MobaGCN_Armament.h"
#include "Presentation/MobaStatusTimeline.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
FVector Radial(float Radians)
{
	return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0);
}
FVector Up(float Height)
{
	return FVector(0, 0, Height);
}
} // namespace

AMobaVolumeFX::AMobaVolumeFX()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>("Origin"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

AMobaVolumeFX *AMobaVolumeFX::Create(AActor *Source, FName Style, FVector Point, FRotator Orientation, float Life,
                                     float Extent)
{
	if (!IsValid(Source) || Source->GetNetMode() == NM_DedicatedServer)
		return nullptr;
	auto *Data = UMobaCuePalette::ForWorld(Source->GetWorld());
	if (!Data || Data->VolumeMeshes.IsEmpty())
		return nullptr;
	FActorSpawnParameters Params;
	Params.Owner = Source;
	Params.ObjectFlags = RF_Transient;
	auto *FX = Source->GetWorld()->SpawnActor<AMobaVolumeFX>(Point, Orientation, Params);
	if (FX)
	{
		FX->Kind = Style;
		FX->LaunchOrigin = Point;
		FX->Tags.Add(Style);
		FX->Palette = Data;
		FX->Reach = Extent;
		FX->bFollow = Life <= 0;
		if (FX->bFollow)
			FX->AttachToActor(Source, FAttachmentTransformRules::KeepWorldTransform);
		else
			FX->SetLifeSpan(Life);
		// Keep the server trajectory intact. The rendered spear leaves the visible
		// crystal, then converges on the authoritative projectile over its first flight.
		auto* Caster = Source->GetOwner();
		if ((Style == "Orb" || Style == "Spear" || Style == "Echo") && IsValid(Caster) &&
		    UMobaStatusTimeline::Visible(Caster))
		{
			const auto* Gem = AMobaGCN_Armament::FindPart(*Caster, "FocusCrystal");
			if (Gem && Gem->IsVisible())
			{
				const auto Offset = FX->GetActorTransform().InverseTransformPosition(Gem->GetComponentLocation());
				if (Offset.X > 0.)
					FX->LaunchOffset = Offset - FVector(Style == "Orb" ? 27 : 94, 0, 0);
			}
		}
		FX->Draw(0);
	}
	return FX;
}

void AMobaVolumeFX::SetCharge(float Value, float Angle, FVector Core)
{
	Heat = Value;
	Spin = Angle;
	Center = Core;
}

void AMobaVolumeFX::Add(FName Layer, FName Shape, FName Shade, FVector Point, FVector Dimensions, FRotator Rotation)
{
	auto &Batch = Batches.FindOrAdd(Layer);
	if (!Batch)
	{
		UStaticMesh *Mesh = Palette->VolumeMeshes.FindRef(Shape);
		if (!Mesh)
			return;
		Batch = NewObject<UInstancedStaticMeshComponent>(this);
		Batch->ComponentTags.Add(Layer);
		Batch->SetStaticMesh(Mesh);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCastShadow(false);
		Batch->SetReceivesDecals(false);
		if (UMaterialInterface *Material = Palette->VolumeMaterials.FindRef(Shade))
		{
			if (Shade != "Basalt" && Shade != "Granite")
				Batch->bDisallowNanite = true;
			Batch->SetMaterial(0, Material);
		}
		Batch->SetupAttachment(RootComponent);
		Batch->RegisterComponent();
	}
	// Rock pivots and imported sizes differ. Work in world centimetres about the bounds center.
	const auto Bounds = Batch->GetStaticMesh()->GetBounds();
	const FVector Scale = Dimensions.ComponentMax(FVector(.001)) / (Bounds.BoxExtent * 2.).ComponentMax(FVector(.001));
	Frames.FindOrAdd(Layer).Emplace(Rotation.Quaternion(), Point - Rotation.RotateVector(Bounds.Origin * Scale),
	                                Scale);
}

void AMobaVolumeFX::Line(FName Shade, FVector A, FVector B, float Width)
{
	Add(Shade, "Bar", Shade, (A + B) * .5, FVector((B - A).Size(), Width, Width), (B - A).Rotation());
}

void AMobaVolumeFX::Orbit(FName Shade, FVector Point, float Radius, FRotator Rotation, float Thickness)
{
	const FName Batch = Shade == "Gold" ? "GoldRing" : Shade == "Violet" ? "IonRing" : "StarRing";
	Add(Batch, "Ring", Shade, Point, FVector(2 * Radius, 2 * Radius, Thickness), Rotation);
}

void AMobaVolumeFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFollow && !IsValid(GetOwner()))
	{
		Destroy();
		return;
	}
	if (!IsHidden())
		Draw(GetGameTimeSinceCreation());
}

void AMobaVolumeFX::Draw(float Age)
{
	for (auto &Pair : Frames)
		Pair.Value.Reset();
	if (Kind == "Upheaval" || Kind == "Ridge" || Kind == "Vortex")
		Earth(Age);
	else if (Kind == "Domain" || Kind == "Anchor" || Kind == "Shards" || Kind == "Stardust" ||
	         Kind == "Spear" || Kind == "Echo" || Kind == "Orb")
		TimeMagic(Age);
	else
		Machine(Age);
	for (auto &Pair : Frames)
	{
		auto *Batch = Batches.FindChecked(Pair.Key).Get();
		auto &Poses = Pair.Value;
		if (Batch->GetInstanceCount() != Poses.Num())
		{
			Batch->ClearInstances();
			if (Poses.Num())
				Batch->AddInstances(Poses, false, false, false);
		}
		else if (Poses.Num())
			Batch->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
	}
}

void AMobaVolumeFX::Earth(float Age)
{
	if (Kind == "Vortex")
	{
		Add("FootSeal", "Array", "Vortex", Up(5), FVector(268, 268, .001), FRotator(0, Age * 175, 0));
		for (int I = 0; I < 3; ++I)
		{
			const float A = Age * 6 + 2 * PI * I / 3;
			const float Radius = 102 + 8 * FMath::Sin(Age * 10 + I);
			const auto P = Radial(A) * Radius + Up(13 + I * 10);
			Add("Vane", "Coil", "HelixGilt", P, FVector(101, 19, 30),
			    FRotator(18, FMath::RadiansToDegrees(A) + 110, 37));
		}
		for (int I = 0; I < 18; ++I)
		{
			const float T = FMath::Frac(Age * 1.8f + I * .618f);
			const float A = I * 2.4f + 2 * T;
			const FVector P = Radial(A) * (115 - 98 * T) + Up(5 + 69 * T * T);
			Line("Gold", P, P + Radial(A + 1.9f) * 23, 3 * FMath::Sin(PI * T));
		}
		return;
	}
	const bool bRing = Kind == "Upheaval";
	const int Count = bRing ? 14 : 8;
	FRandomStream R(1473);
	const float Fade = 1 - FMath::SmoothStep(bRing ? 1.32f : .30f, bRing ? 1.78f : .71f, Age);
	for (int I = 0; I < Count; ++I)
	{
		const float Angle = 2 * PI * I / Count;
		const float Rise = FMath::SmoothStep(0.f, bRing ? .12f : .082f, Age - (bRing ? 0.f : (I / 2) * .014f));
		const float H = R.FRandRange(.68f, 1.14f) * (bRing ? 224 : 98);
		const float W = (bRing ? 116.f : Reach * .28f) * R.FRandRange(.85f, 1.12f);
		const FVector Axis = bRing ? Radial(Angle) * Reach * R.FRandRange(.57f, .7f)
		                           : FVector(Reach * ((2.f * I + 1) / Count - 1),
		                                     (I % 2 ? -1 : 1) * R.FRandRange(61, 76), 0);
		const float Yaw = bRing ? I * 360.f / Count : (I % 2 ? -65 : 65);
		const FName Shape = I % 2 ? "Basalt" : "Granite";
		Add(Shape, Shape, Shape, Axis + Up(H * (Rise * Fade - (bRing ? .72f : .84f))), FVector(W * .93, W * 1.24, H),
		    FRotator(-R.FRandRange(25, 43), Yaw, R.FRandRange(-17, 17)));
	}
	if (Age < 1.28f)
	{
		for (int I = 0; I < (bRing ? 24 : 11); ++I)
		{
			const FVector D = Radial(I * 2.4f);
			const float V = R.FRandRange(260, 530) * (bRing ? 1.f : .7f);
			const float Flight = 2 * V / 980;
			const float Bounce = FMath::Clamp(Age - Flight, 0.f, Flight * .32f);
			const float Z = Age < Flight ? V * Age - 490 * Age * Age : Bounce * (.32f * V - 490 * Bounce);
			const float Size = R.FRandRange(10, 32) * (1 - FMath::SmoothStep(Flight, Flight * 1.32f, Age));
			const FVector Start = bRing ? D * 95 : FVector(R.FRandRange(-.8f, .8f) * Reach, 0, 0);
			const FVector P = Start + D * (FMath::Min(Age, Flight) * R.FRandRange(145, 350)) + Up(Z + Size * .4f);
			Add("Debris", "Granite", "Granite", P, FVector(Size, Size * .67, Size * 1.1),
			    FRotator(450 * Age, I * 45, Age * 310));
			if (Age < .35f)
				Line("Ember", P, P + D * 16 + Up(21), 4 * (1 - Age / .35f));
		}
	}
	if (bRing && Age < .95f)
	{
		const float T = Age / .95f;
		for (int I = 0; I < 26; ++I)
		{
			const float W = (82 + I % 5 * 19) * FMath::Sin(PI * FMath::Sqrt(T));
			const float Distance = Reach * (.18f + .93f * (1 - FMath::Square(1 - T))) + 20 * FMath::Sin(I * 37.f);
			Add("Dust", "Cloud", "Dust", Radial(I * 2 * PI / 26) * Distance + Up(12 + T * 36),
			    FVector(W, W * .91, W * .56), FRotator(T * 110, I * 17, 0));
		}
	}
	if (bRing && Age < .97f)
	{
		const float T = FMath::Sin(PI * FMath::Sqrt(Age / .97f));
		const FVector Plant(146, 0, 0);
		Add("Sunbeam", "Column", "PillarLight", Plant + Up(311), FVector(207 * T, 207 * T, 620));
		for (int I = 0; I < 20; ++I)
		{
			const FVector Start = Plant + Radial(I * 2.4f) * (68 + I % 4 * 12);
			const float Z = FMath::Frac(.33f * I + Age * 1.3f) * 360;
			Add("Ascend", "Gem", "Gold", Start + Up(Z), FVector(6, 6, 78) * T);
		}
	}
}

void AMobaVolumeFX::TimeMagic(float Age)
{
	if (Kind == "Spear" || Kind == "Echo" || Kind == "Orb")
	{
		const bool bOrb = Kind == "Orb";
		const bool bEcho = Kind == "Echo";
		const double Advance = FVector::Dist(LaunchOrigin, GetActorLocation());
		const double Span = FMath::Max(325., LaunchOffset.Length() * 1.92);
		const FVector Offset = LaunchOffset * (1. - FMath::SmoothStep(0., Span, Advance));
		const float Len = FMath::Min(float(Advance + 15), bOrb ? 161.f : bEcho ? 196.f : 265.f);
		const float Width = bOrb ? 40 : bEcho ? 47 : 71;
		const float Head = bOrb ? 18 : 85;
		for (int I = 0; I < 2; ++I)
			Add(I ? "HelixB" : "HelixA", "Coil", (I != 0) != bEcho ? "HelixGilt" : "HelixFrost",
			    Offset + FVector(Head - Len * .5, 0, 0), FVector(Len, Width, Width),
			    FRotator(0, 0, 180 * I + Age * 784));
		Add("Head", "Gem", "Crystal", Offset + FVector(Head + 9, 0, 0),
		    bOrb ? FVector(24, 24, 52) : FVector(19, 19, 76), FRotator(-90, 0, 0));
		Add("Lance", "Ray", "HelixFrost", Offset + FVector(Head - Len * .39, 0, 0),
		    FVector(Len * .87, bOrb ? 19 : 30, bOrb ? 19 : 30));
		return;
	}
	if (Kind == "Domain")
	{
		const float R = Reach * FMath::SmoothStep(0.f, .36f, Age);
		Add("Dome", "Dome", "Dome", Up(1 + R * .37f), FVector(2 * R, 2 * R, R * .74));
		Orbit("Ice", Up(6), R, FRotator::ZeroRotator, 6);
		Add("Clock", "Array", "Corona", Up(4), FVector(2.06 * R, 2.06 * R, .001), FRotator(0, Age * 19, 0));
		if (Heat > 0)
		{
			Add("StaffLight", "Gem", "Crystal", Center, FVector(22, 22, 42) * Heat, FRotator(0, Age * 240, 0));
			Orbit("Gold", Center, 16 + 16 * Heat, FRotator(55, FMath::RadiansToDegrees(Spin), 0), 1 + 2 * Heat);
		}
		for (int I = 0; I < 36; ++I)
		{
			const float T = FMath::Frac(I * .618f + Age * .71f);
			const FVector P = Radial(I * 2.4f + Age * .16f) * R * FMath::Sqrt(1 - T * T) * .94 + Up(R * .72f * T);
			const FVector Size = FVector(5, 5, 23) * FMath::Sin(T * PI);
			Add("Hours", "Gem", "Ice", P, Size);
		}
		return;
	}
	if (Kind == "Anchor")
	{
		const FVector Pivot = Up(79 + 8 * FMath::Sin(4 * Age));
		const float Turn = Age * 93;
		Orbit("Gold", Pivot, 72, FRotator(38, Turn, 12), 3);
		Orbit("Ice", Pivot, 55, FRotator(-48, -Turn, 18), 3);
		Add("Focus", "Gem", "Crystal", Pivot, FVector(39, 39, 99), FRotator(0, Turn, 0));
		for (int I = 0; I < 12; ++I)
		{
			const FRotator Frame(38, Turn, 12);
			const FVector D = Frame.RotateVector(Radial(PI * I / 6));
			Line("Gold", Pivot + D * 69, Pivot + D * (I % 3 ? 77 : 89), 2.8f);
		}
		return;
	}
	const bool bDash = Kind == "Stardust";
	const float T = FMath::Clamp(Age / .52f, 0.f, 1.f);
	for (int I = 0; I < 14; ++I)
	{
		const FVector D = Radial(2.4f * I);
		const float Radius = (60 + 20 * (I % 5)) * (1 - FMath::Square(1 - T));
		const FVector P = bDash ? FVector(I * 14, 32 * D.Y, 80 + 42 * D.X + 80 * T)
		                        : D * Radius + Up((185 + I % 4 * 90) * Age - 490 * Age * Age);
		const float W = (bDash ? 8.f : 18.f) * (1 - T * T);
		Add(I % 4 ? "Crystal" : "Glint", "Gem", I % 4 ? "Crystal" : "Gold", P, FVector(W, W, 3 * W),
		    FRotator(310 * Age + I * 18, 85 * I, 60 * I));
	}
	if (!bDash)
		Orbit("Ice", Up(0), 140 * T, FRotator(16, Age * 125, 25), 5 * (1 - T));
}

void AMobaVolumeFX::Machine(float Age)
{
	if (Kind == "Frenzy")
	{
		const float Height = 2 * FMath::Sin(Age * 16);
		const float Length = 78 + Heat * 99 + Height;
		for (float Side : {-1.f, 1.f})
		{
			const FVector Eye = Center + FVector(36, Side * 19, 2);
			Add("Eyes", "Cloud", "Crimson", Eye, FVector(16, 17, 12 + Height),
			    FRotator(0, 30 * Side, 0));
			Add("EyeBurst", "Ray", "Ruby", Eye + FVector(4, 0, 0), FVector(35 + Height, 13, 13),
			    FRotator(7 * Side, 90 + Side * 30, 0));
			Add("Edges", "Ray", "Ruby", Center + FVector(16, Side * 39, 6), FVector(37, 11, 11),
			    FRotator(-11, Side * -28, 0));
			Add("Stream", "Ray", "Tail", FVector(-Length * .5 - 14, Side * 24, 19 + Height),
			    FVector(Length, 31, 31), FRotator(8, -Side * 4, 0));
		}
		return;
	}
	if (Kind == "Jets")
	{
		for (float Side : {-1.f, 1.f})
		{
			const FVector Nozzle(-35, Side * 24, 0);
			const float Length = (75 + 14 * FMath::Sin(Age * 43)) * Intensity;
			Add("Exhaust", "Ray", "Magnet", Nozzle - FVector(Length * .5, 0, 0),
			    FVector(Length, 28, 28) * Intensity, FRotator(0, -Side * 6, 0));
			Add("Ignition", "Fan", "Surge", Nozzle - FVector(Length * .19, 0, 0),
			    FVector(46, 21, 21) * Intensity, FRotator(0, 180, 0));
		}
		return;
	}
	if (Kind == "Merge")
	{
		Orbit("Violet", Up(0), 25 + Age * 215, FRotator(31, Age * 210, 0), 7 - 20 * Age);
		Add("Rejoin", "Fan", "Surge", Up(0), FVector(182, 191, 100) * (.34 + Age * 3), FRotator(0, Age * 415, 0));
		Orbit("Ice", Up(0), 65 - 165 * Age, FRotator(-36, -Age * 210, 0), 5 - 15 * Age);
		return;
	}
	if (Kind == "Drop")
	{
		const float T = FMath::Clamp(Age / .25f, 0.f, 1.f);
		const float Floor = 470 * (1 - T * T);
		const float Lock = 275 * (1 - FMath::SmoothStep(.29f, .58f, Age));
		if (Lock > .01f)
			Add("Lock", "Array", "Reticle", Up(5), FVector(Lock, Lock, .001), FRotator(0, -Age * 140, 0));
		if (Age > .245f && !bReleased)
		{
			bReleased = true;
			AMobaSlashArc::Discharge(*this, GetActorLocation() + Up(5), 177, AMobaSlashArc::ELight::Tempest, .36f);
			AMobaSlashArc::Illuminate(*this, GetActorLocation(), FVector::UpVector, AMobaSlashArc::ELight::Sun, 1.1f);
		}
		const float Width = 1 - FMath::SmoothStep(.23f, .34f, Age);
		if (Width > 0)
		{
			Add("Column", "Column", "Beam", Up((720 + Floor) * .5f),
			    FVector(104 * Width, 104 * Width, 720 - Floor));
			for (int I = 0; I < 3; ++I)
			{
				const FVector D = Radial(I * 2 * PI / 3 + Age * 5) * 43;
				Line("Gold", D + Up(Floor), D + Up(665), 5 * Width);
			}
		}
		if (T >= 1)
		{
			const float Fall = FMath::Clamp((Age - .25f) / .37f, 0.f, 1.f);
			Orbit("Violet", Up(6), 28 + 108 * Fall, FRotator::ZeroRotator, 6 * (1 - Fall));
			for (int I = 0; I < 12; ++I)
			{
				const FVector V = Radial(2.4f * I);
				const FVector P = V * (28 + 110 * Fall) + Up((75 + 5 * I) * FMath::Sin(Fall * PI));
				Line("Gold", P, P + V * 21, 4 * (1 - Fall));
			}
		}
		return;
	}
	if (Kind == "Field")
	{
		const float Yaw = FMath::RadiansToDegrees(Spin);
		for (int I = 0; I < 3; ++I)
			Orbit(I == 1 ? "Gold" : "Violet", Center, 61 + 8 * I + Heat * 6, FRotator(57, Yaw + 120 * I, 15),
			      4 + Heat);
		Add("Iris", "Cloud", "Ion", Center, FVector(43 + Heat * 25));
		const int Arcs = 2 + FMath::FloorToInt(Heat * .94f);
		for (int I = 0; I < Arcs; ++I)
		{
			FVector Last = Center;
			for (int J = 1; J <= 8; ++J)
			{
				const float T = J / 8.f;
				const FVector Jitter =
				    Radial(Spin + I * 2.4f + 2 * FMath::Sin(J * 29.f + Age * 45)) * (21 + Heat * 5);
				const FVector P = Center * (1 - T) + Jitter * FMath::Sin(PI * T);
				const float Width = (I == 0 ? 20 : 12) + Heat * 6.f;
				Add("Violet", "Ray", "Magnet", (Last + P) * .5,
				    FVector((P - Last).Size() * 1.13, Width, Width), (P - Last).Rotation());
				Last = P;
			}
		}
		return;
	}
	const float T = FMath::Clamp(Age / .55f, 0.f, 1.f);
	const float R = Reach * (1 - FMath::SmoothStep(0.f, .42f, T));
	const FVector Pivot = Up(98);
	if (T < .42f)
	{
		Add("Singularity", "Cloud", "Void", Pivot, FVector(R * 2));
		for (int I = 0; I < 3; ++I)
			Orbit(I ? "Violet" : "Gold", Pivot, R, FRotator(60, 120 * I + 440 * T, 0), 7);
	}
	const float Flash = FMath::SmoothStep(.31f, .96f, T);
	if (T > .31f && !bReleased)
	{
		bReleased = true;
		AMobaSlashArc::Discharge(*this, GetActorLocation() + Up(4), Reach * 1.11f,
		                        AMobaSlashArc::ELight::Tempest, .35f);
		AMobaSlashArc::Illuminate(*this, GetActorLocation() + Pivot, FVector::UpVector,
		                          AMobaSlashArc::ELight::Tempest, 2.7f);
	}
	if (Flash > 0)
		Add("Pulse", "Dome", "Ion", Up(Reach * Flash * .34),
		    FVector(1.93, 1.93, .68) * Reach * Flash);
	if (T > .28f)
	{
		for (int I = 0; I < 9; ++I)
		{
			const FVector D = Radial(I * 2.4f);
			FVector Last = Pivot;
			for (int J = 1; J <= 6; ++J)
			{
				const float Part = J / 6.f;
				const FVector P = Pivot + D * (Part * Reach * Flash) +
				    Up((J % 2 ? -24 : 24) + 52 * FMath::Sin(I * 4.2f) * Part);
				const float Width = (I % 3 ? 27 : 41) * (1 - FMath::SmoothStep(.74f, .99f, T));
				Add("Forks", "Ray", "Magnet", (P + Last) * .5, FVector((P-Last).Size() * 1.15, Width, Width),
				    (P - Last).Rotation());
				if (J > 1 && I % 3 == 0)
					Add("CoronaForks", "Ray", "Surge", (P + Last) * .5 + Up(5),
					    FVector((P - Last).Size() * 1.18, Width * .65, Width * .65), (P - Last).Rotation());
				Last = P;
			}
		}
	}
	for (int I = 0; I < 22; ++I)
	{
		const FVector D = Radial(I * 2.4f) * FMath::Cos(I * 1.7f) + Up(FMath::Abs(FMath::Sin(I * 1.7f)));
		Line(I % 3 ? "Violet" : "Gold", Pivot + D * (R + Flash * Reach),
		     Pivot + D * (R * .6f + Flash * Reach * .72f), 6 * (1 - T));
	}
}
