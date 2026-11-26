#include "CampAtlasPainterLibrary.h"
#include "StaticMeshAttributes.h"
#include "MeshDescription.h"
#include "ScopedTransaction.h"
#include "Math/UnrealMathUtility.h"

namespace CampAtlas
{
    struct FIsland
    {
        TArray<FPolygonID> Polygons;
        TSet<FVertexInstanceID> Corners;
    };

    static void EnsureBackupUV(FMeshDescription& Mesh, TVertexInstanceAttributesRef<FVector2f>& UV)
    {
        if (UV.GetNumChannels() < 3)
        {
            UV.SetNumChannels(3);
            for (const FVertexInstanceID Corner : Mesh.VertexInstances().GetElementIDs())
            {
                UV.Set(Corner, 2, UV.Get(Corner, 0));
            }
        }
        // UV1 is reserved for generated lightmaps in Unreal; keep tiling in UV3.
        if (UV.GetNumChannels() < 4) UV.SetNumChannels(4);
    }

    static TArray<FIsland> FindIslands(FMeshDescription& Mesh, TVertexInstanceAttributesRef<FVector2f>& UV, int32 SourceChannel)
    {
        TArray<FIsland> Islands;
        TSet<int32> Visited;
        for (const FPolygonID Start : Mesh.Polygons().GetElementIDs())
        {
            if (Visited.Contains(Start.GetValue())) continue;
            FIsland Island;
            TArray<FPolygonID> Queue = { Start };
            Visited.Add(Start.GetValue());
            for (int32 QueueIndex = 0; QueueIndex < Queue.Num(); ++QueueIndex)
            {
                const FPolygonID Poly = Queue[QueueIndex];
                Island.Polygons.Add(Poly);
                for (const FVertexInstanceID Corner : Mesh.GetPolygonVertexInstances(Poly)) Island.Corners.Add(Corner);

                for (const FEdgeID Edge : Mesh.GetPolygonPerimeterEdges(Poly))
                {
                    const TArray<FPolygonID> Adjacent = Mesh.GetEdgeConnectedPolygons(Edge);
                    if (Adjacent.Num() != 2) continue;
                    const FVertexID A = Mesh.GetEdgeVertex(Edge, 0);
                    const FVertexID B = Mesh.GetEdgeVertex(Edge, 1);
                    const FVector2f UA = UV.Get(Mesh.GetVertexInstanceForPolygonVertex(Poly, A), SourceChannel);
                    const FVector2f UB = UV.Get(Mesh.GetVertexInstanceForPolygonVertex(Poly, B), SourceChannel);
                    for (const FPolygonID Other : Adjacent)
                    {
                        if (Other == Poly || Visited.Contains(Other.GetValue())) continue;
                        const FVector2f OA = UV.Get(Mesh.GetVertexInstanceForPolygonVertex(Other, A), SourceChannel);
                        const FVector2f OB = UV.Get(Mesh.GetVertexInstanceForPolygonVertex(Other, B), SourceChannel);
                        if (UA.Equals(OA, 0.0001f) && UB.Equals(OB, 0.0001f))
                        {
                            Visited.Add(Other.GetValue());
                            Queue.Add(Other);
                        }
                    }
                }
            }
            Islands.Add(MoveTemp(Island));
        }
        return Islands;
    }
}

int32 UCampAtlasPainterLibrary::GetUVIslandCount(UStaticMesh* Mesh)
{
#if WITH_EDITOR
    if (!Mesh || !Mesh->GetMeshDescription(0)) return 0;
    FMeshDescription* Description = Mesh->GetMeshDescription(0);
    FStaticMeshAttributes Attributes(*Description);
    auto UV = Attributes.GetVertexInstanceUVs();
    return CampAtlas::FindIslands(*Description, UV, UV.GetNumChannels() >= 4 ? 2 : 0).Num();
#else
    return 0;
#endif
}

FString UCampAtlasPainterLibrary::DescribeUVIsland(UStaticMesh* Mesh, int32 IslandIndex)
{
#if WITH_EDITOR
    if(!Mesh || !Mesh->GetMeshDescription(0)) return TEXT("No editable LOD0 mesh.");
    FMeshDescription* Description=Mesh->GetMeshDescription(0);
    FStaticMeshAttributes Attributes(*Description);
    auto UV=Attributes.GetVertexInstanceUVs();
    const int32 SourceChannel=UV.GetNumChannels()>=4 ? 2 : 0;
    const TArray<CampAtlas::FIsland> Islands=CampAtlas::FindIslands(*Description,UV,SourceChannel);
    if(!Islands.IsValidIndex(IslandIndex)) return TEXT("Invalid UV island index.");
    if(UV.GetNumChannels()<4) return FString::Printf(TEXT("Island %d: unpainted (%d UV channels)."),
        IslandIndex,UV.GetNumChannels());
    const CampAtlas::FIsland& Island=Islands[IslandIndex];
    FVector2f Min(FLT_MAX,FLT_MAX),Max(-FLT_MAX,-FLT_MAX);
    int32 Cell=-1;
    for(const FVertexInstanceID Corner:Island.Corners)
    {
        const FVector2f Position=UV.Get(Corner,3);
        Min.X=FMath::Min(Min.X,Position.X); Min.Y=FMath::Min(Min.Y,Position.Y);
        Max.X=FMath::Max(Max.X,Position.X); Max.Y=FMath::Max(Max.Y,Position.Y);
        if(Cell<0)
        {
            const FVector2f CellUV=UV.Get(Corner,0);
            Cell=FMath::Clamp(FMath::FloorToInt(CellUV.Y*4.f),0,3)*4+
                FMath::Clamp(FMath::FloorToInt(CellUV.X*4.f),0,3);
        }
    }
    return FString::Printf(TEXT("Island %d: cell %d, UV3 range (%.2f..%.2f, %.2f..%.2f), %d polygons."),
        IslandIndex,Cell,Min.X,Max.X,Min.Y,Max.Y,Island.Polygons.Num());
#else
    return TEXT("Editor-only function.");
#endif
}

bool UCampAtlasPainterLibrary::PaintUVIsland(UStaticMesh* Mesh, int32 IslandIndex, int32 TileIndex,
    float RepeatU, float RepeatV, float RotationDegrees, float OffsetU, float OffsetV, FString& Message)
{
#if WITH_EDITOR
    if (!Mesh || !Mesh->GetMeshDescription(0)) { Message = TEXT("Missing editable LOD0 mesh."); return false; }
    if (TileIndex < 0 || TileIndex > 15 || RepeatU <= 0 || RepeatV <= 0)
    { Message = TEXT("Tile must be 0..15 and repeats must be positive."); return false; }

    FMeshDescription* Description = Mesh->GetMeshDescription(0);
    FStaticMeshAttributes Attributes(*Description);
    auto UV = Attributes.GetVertexInstanceUVs();
    // Three channels usually mean UV2 already belongs to the asset, NOT our backup.
    // Refuse to overwrite it with an ambiguous mapping. Fresh meshes (1/2 UV sets)
    // and meshes already painted by this tool (4 UV sets) are supported.
    if(UV.GetNumChannels()==3)
    { Message=TEXT("Three UV channels found: UV2 may contain authored data. Duplicate and prepare this mesh first; no changes made."); return false; }
    const int32 Channel = UV.GetNumChannels() >= 4 ? 2 : 0;
    const TArray<CampAtlas::FIsland> Islands = CampAtlas::FindIslands(*Description, UV, Channel);
    if (!Islands.IsValidIndex(IslandIndex)) { Message = FString::Printf(TEXT("Island range: 0..%d"), Islands.Num() - 1); return false; }

    // Copy the untouched original UV to UV2 the first time this mesh is painted.
    const FScopedTransaction Transaction(NSLOCTEXT("CampAtlasPainter", "PaintIsland", "Paint Atlas UV Island"));
    Mesh->Modify();
    CampAtlas::EnsureBackupUV(*Description, UV);
    const CampAtlas::FIsland& Island = Islands[IslandIndex];

    FVector2f Min(FLT_MAX, FLT_MAX), Max(-FLT_MAX, -FLT_MAX);
    for (const FVertexInstanceID Corner : Island.Corners)
    {
        const FVector2f P = UV.Get(Corner, 2);
        Min.X = FMath::Min(Min.X, P.X); Min.Y = FMath::Min(Min.Y, P.Y);
        Max.X = FMath::Max(Max.X, P.X); Max.Y = FMath::Max(Max.Y, P.Y);
    }
    const FVector2f Span = Max - Min;
    if (Span.X < 0.00001f || Span.Y < 0.00001f)
    { Message = TEXT("Degenerate UV island. Unwrap before painting."); return false; }

    const FVector2f TileCenter((TileIndex % 4 + 0.5f) * .25f,
                                (TileIndex / 4 + 0.5f) * .25f);
    const float Angle = FMath::DegreesToRadians(RotationDegrees);
    const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
    for (const FVertexInstanceID Corner : Island.Corners)
    {
        const FVector2f P = (UV.Get(Corner, 2) - Min) / Span - FVector2f(.5f, .5f);
        const FVector2f Rotated(C * P.X - S * P.Y, S * P.X + C * P.Y);
        const FVector2f Repeated((Rotated.X + .5f) * RepeatU + OffsetU,
                                 (Rotated.Y + .5f) * RepeatV + OffsetV);
        // Keep a small non-degenerate UV0 gradient for Unreal's tangent generation.
        // Shader Floor(UV0 * 4) still selects the same tile for this entire island.
        const FVector2f TangentUV = (UV.Get(Corner, 2) - Min) / Span;
        UV.Set(Corner, 0, TileCenter + (TangentUV - FVector2f(.5f, .5f)) * .01f);
        UV.Set(Corner, 3, Repeated);
    }
    Mesh->CommitMeshDescription(0);
    Mesh->PostEditChange();
    Mesh->MarkPackageDirty();
    Message = FString::Printf(TEXT("Painted island %d (%d polygons), tile %d. UV0=tile, UV2=source, UV3=local repeats."),
        IslandIndex, Island.Polygons.Num(), TileIndex);
    return true;
#else
    Message = TEXT("Editor-only function.");
    return false;
#endif
}
