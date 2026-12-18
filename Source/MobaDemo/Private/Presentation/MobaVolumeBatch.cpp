#include "Presentation/MobaVolumeFX.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Presentation/MobaCuePalette.h"

void FMobaVolumeBatch::Add(AActor& Owner, const UMobaCuePalette& Palette, FName Layer, FName Shape, FName Shade,
                           FVector Point, FVector Dimensions, FRotator Rotation)
{
	if (!IsValid(Component))
	{
		UStaticMesh* Mesh = Palette.VolumeMeshes.FindRef(Shape);
		if (!Mesh)
			return;
		Component = NewObject<UInstancedStaticMeshComponent>(&Owner);
		Component->ComponentTags.Add(Layer);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetReceivesDecals(false);
		if (UMaterialInterface* Material = Palette.VolumeMaterials.FindRef(Shade))
		{
			if (Shade != "Basalt" && Shade != "Granite")
				Component->bDisallowNanite = true;
			Component->SetMaterial(0, Material);
		}
		Component->SetupAttachment(Owner.GetRootComponent());
		Component->RegisterComponent();
		// The mesh and its pivot are fixed for this layer. Dimensions are in world centimetres.
		const auto Bounds = Mesh->GetBounds();
		Pivot = Bounds.Origin;
		Extent = (Bounds.BoxExtent * 2.).ComponentMax(FVector(.001));
	}
	const FVector Scale = Dimensions.ComponentMax(FVector(.001)) / Extent;
	Poses.Emplace(Rotation.Quaternion(), Point - Rotation.RotateVector(Pivot * Scale), Scale);
}

void FMobaVolumeBatch::Flush()
{
	if (!IsValid(Component))
		return;
	if (Component->GetInstanceCount() != Poses.Num())
	{
		Component->ClearInstances();
		if (!Poses.IsEmpty())
			Component->AddInstances(Poses, false, false, false);
	}
	else if (!Poses.IsEmpty())
		Component->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
}
