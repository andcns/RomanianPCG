#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GraveyardVisualTuning.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UArrowComponent;
class UBoxComponent;

USTRUCT(BlueprintType)
struct FGraveyardLayoutTuning
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, Category="Layout") bool bLampsCaptured=false;
    UPROPERTY(VisibleAnywhere, Category="Layout") bool bObjectsCaptured=false;
    UPROPERTY(VisibleAnywhere, Category="Layout") TArray<FTransform> LampOffsets;
    UPROPERTY(VisibleAnywhere, Category="Layout") FTransform CryptOffset=FTransform::Identity;
    UPROPERTY(VisibleAnywhere, Category="Layout") FTransform GateOffset=FTransform::Identity;
    UPROPERTY(VisibleAnywhere, Category="Layout") FTransform ChurchOffset=FTransform::Identity;
    UPROPERTY(VisibleAnywhere, Category="Layout") FTransform BellOffset=FTransform::Identity;
};

// Place one actor in LVL_Biome_Graveyard. Each preview group is a local
// assembly: move the mesh components with viewport gizmos, then save the map.
// The preview staging locations are ignored by runtime procedural placement.
UCLASS(Blueprintable)
class AGraveyardVisualTuning : public AActor
{
    GENERATED_BODY()
public:
    AGraveyardVisualTuning();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Preview")
    TObjectPtr<USceneComponent> PreviewRoot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Preview")
    TArray<TObjectPtr<USceneComponent>> LampPreviewAnchors;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Preview")
    TArray<TObjectPtr<UStaticMeshComponent>> LampPosts;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Preview")
    TArray<TObjectPtr<UStaticMeshComponent>> LampLanterns;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Preview")
    TArray<TObjectPtr<UPointLightComponent>> LampLights;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crypt")
    TObjectPtr<USceneComponent> CryptPreviewAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Crypt")
    TObjectPtr<UStaticMeshComponent> CryptPreview;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Gates")
    TObjectPtr<USceneComponent> GatesPreviewAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<USceneComponent> ChurchPreviewAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<USceneComponent> BellTowerPreviewAnchor;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<UStaticMeshComponent> ChurchPreviewProxy;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<UStaticMeshComponent> BellTowerPreviewProxy;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<UArrowComponent> ChurchFrontArrow;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landmarks")
    TObjectPtr<UArrowComponent> BellTowerLadderArrow;

    // Applied to every generated tower. Edit in LVL_Biome_Graveyard Details and save the map.
    UPROPERTY(EditInstanceOnly, Category="Tower Manual Tuning") FVector LadderPlacementOffset=FVector::ZeroVector;
    // Eight entries: two lower side walls, one complete floor, four balcony guards, one ladder.
    // Each transform is an additional local-space offset/rotation/scale on its collision box.
    UPROPERTY(EditInstanceOnly, Category="Tower Manual Tuning") TArray<FTransform> TowerColliderAdjustments;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tower Visual Gizmos")
    TObjectPtr<UStaticMeshComponent> TowerLadderPreview;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tower Visual Gizmos")
    TArray<TObjectPtr<UBoxComponent>> TowerCollisionPreviews;
    FVector GetLadderPreviewOffset() const;
    TArray<FTransform> GetTowerPreviewCollisionAdjustments() const;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Gates")
    TArray<TObjectPtr<UStaticMeshComponent>> GateLeaves;

    // Capture once after positioning the five preview anchors in the editor.
    // Each offset is relative to its corresponding procedural landmark.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    bool bCapturedLampPlacement=false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    TArray<FTransform> CapturedLampOffsets;
    UFUNCTION(CallInEditor, Category="Captured Placement")
    void CapturePreviewLampPlacements();

    // Captured relative to the procedural hint and exit landmarks, not world coordinates.
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    bool bCapturedObjectPlacement=false;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    FTransform CapturedCryptOffset=FTransform::Identity;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    FTransform CapturedGateOffset=FTransform::Identity;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    FTransform CapturedChurchOffset=FTransform::Identity;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Captured Placement")
    FTransform CapturedBellTowerOffset=FTransform::Identity;
    UFUNCTION(CallInEditor, Category="Captured Placement")
    void CapturePreviewObjectPlacements();

    UPROPERTY(EditInstanceOnly, Category="Layout Presets", meta=(ClampMin="0",ClampMax="7",UIMin="0",UIMax="7"))
    int32 PreviewLayout=0;
    UPROPERTY(VisibleInstanceOnly, Category="Layout Presets")
    TArray<FGraveyardLayoutTuning> LayoutProfiles;
    UFUNCTION(CallInEditor, Category="Layout Presets")
    void ShowSelectedLayout();
    const FGraveyardLayoutTuning* GetLayoutProfile(int32 Layout) const;

    // 0 entrance, 1 exit, 2 crypt, 3 bell tower, 4 church.
    UStaticMeshComponent* GetPost(int32 Index) const;
    UStaticMeshComponent* GetLantern(int32 Index) const;
    UPointLightComponent* GetLight(int32 Index) const;
    UStaticMeshComponent* GetGateLeaf(int32 Index) const;
};