#include "MobaGripTools.h"
#include "ClothingAssetBase.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"

// Reject render vertices which map to an unrelated triangle on a simplified mesh.
// In the reference pose, distance to the barycentric point is bounded by the
// recorded offset along the surface normal. Index is zero based here.
int32 UMobaGripTools::CapeErrors(USkeletalMesh* Mesh, int32 Lod)
{
	const auto* Model = Mesh ? Mesh->GetImportedModel() : nullptr;
	if (!Model || !Model->LODModels.IsValidIndex(Lod))
		return INDEX_NONE;
	const auto& Render = Model->LODModels[Lod];
	int32 Wrong = 0, Active = 0;
	float Max = 0;
	for (const auto& Section : Render.Sections)
	{
		if (!Section.HasClothingData())
			continue;
		const auto* Cloth = Mesh->GetClothingAsset(Section.ClothingData.AssetGuid);
		const auto& Map = Section.ClothMappingDataLODs[0];
		const int32 Count = Section.SoftVertices.Num();
		if (!Cloth || Count == 0 || Map.Num() != Count)
			return INDEX_NONE;
		TArray<FVector3f> Positions;
		TArray<uint32> Triangles;
		TArray<float> Distance;
		Cloth->GetSimulationMesh(Lod, Positions, Triangles, Distance);
		for (int32 K = 0; K < Count; ++K)
		{
			const auto& Pair = Map[K];
			const auto* Id = Pair.SourceMeshVertIndices;
			if (Id[3] == MAX_uint16)
				continue;
			++Active;
			if (!Positions.IsValidIndex(Id[0]) || !Positions.IsValidIndex(Id[1]) || !Positions.IsValidIndex(Id[2]))
				return INDEX_NONE;
			const FVector4f B = Pair.PositionBaryCoordsAndDist;
			const auto Point = B.X * Positions[Id[0]] + B.Y * Positions[Id[1]] + B.Z * Positions[Id[2]];
			const float Excess = (Point - Section.SoftVertices[K].Position).Size() - FMath::Abs(B.W);
			Max = FMath::Max(Excess, Max);
			Wrong += Excess > 1.f;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("P19 CAPE %s LOD=%d vertices=%d cloth=%d mismatch=%d max=%.3f"),
	       *Mesh->GetName(), Lod, int32(Render.NumVertices), Active, Wrong, Max);
	return Active ? Wrong : INDEX_NONE;
}
