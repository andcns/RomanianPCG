#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Engine/StaticMesh.h"
#include "CampAtlasPainterLibrary.generated.h"

UCLASS()
class CAMPATLASPAINTER_API UCampAtlasPainterLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Lists continuous UV islands in LOD0. Existing UV0 is preserved in UV2 on first edit. */
    UFUNCTION(BlueprintCallable, Category="Camp Atlas Painter")
    static int32 GetUVIslandCount(UStaticMesh* Mesh);

    /** Inspect the selected island after painting: cell and repeat-coordinate span. */
    UFUNCTION(BlueprintCallable, Category="Camp Atlas Painter")
    static FString DescribeUVIsland(UStaticMesh* Mesh, int32 IslandIndex);

    /** Assign one UV island to an atlas cell (0..15, top-left first). Writes UV0 tile id and UV3 local/repeat coordinates. UV2 preserves the original UVs (UV1 reserved for lightmaps). */
    UFUNCTION(BlueprintCallable, Category="Camp Atlas Painter", meta=(CallInEditor="true"))
    static bool PaintUVIsland(UStaticMesh* Mesh, int32 IslandIndex, int32 TileIndex,
        float RepeatU, float RepeatV, float RotationDegrees, float OffsetU, float OffsetV, FString& Message);
};
