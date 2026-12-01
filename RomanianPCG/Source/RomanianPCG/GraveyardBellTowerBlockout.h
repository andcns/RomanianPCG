#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GraveyardBellTowerBlockout.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UBoxComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

// Gameplay tower retained for existing puzzle contracts, now with authored meshes.
UCLASS()
class AGraveyardBellTowerBlockout : public AActor
{
    GENERATED_BODY()
public:
    AGraveyardBellTowerBlockout();
    FVector GetLadderFoot() const;
    FVector GetLadderTop() const;
    FVector GetLadderClimbStart(bool bDescending) const;
    FVector GetBellLocation() const;
    FVector GetBellVisualLocation() const;
    void ApplyManualTuning(const FVector& LadderOffset,
        const TArray<FTransform>& ColliderTransforms, const TArray<FVector>& ColliderExtents);
    bool BeginBellSwing(uint8 Direction);
    bool AdvanceBellSwing(float DeltaSeconds,uint8& PeakDirection);
    void HoldBellUntilNoteEnds(float Seconds);
    void CancelBellSwing();
    bool IsBellSwinging() const { return bSwinging; }
    void FlashBell(bool bCorrect);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TObjectPtr<USceneComponent> TowerRoot;
    UPROPERTY(VisibleAnywhere,Category="Authored Tower") TObjectPtr<UStaticMeshComponent> TowerMesh;
    UPROPERTY(VisibleAnywhere,Category="Authored Tower") TObjectPtr<UStaticMeshComponent> LadderMesh;
    UPROPERTY(VisibleAnywhere,Category="Authored Tower") TObjectPtr<UStaticMeshComponent> BellHolderMesh;
    UPROPERTY(VisibleAnywhere,Category="Ladder") TObjectPtr<USceneComponent> LadderBottomStart;
    UPROPERTY(VisibleAnywhere,Category="Ladder") TObjectPtr<USceneComponent> LadderTopStart;
    UPROPERTY(VisibleAnywhere,Category="Ladder") TObjectPtr<USceneComponent> LadderTopLanding;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<USceneComponent> BellPivot;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<UStaticMeshComponent> BellCylinder;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<USceneComponent> ClapperPivot;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<UStaticMeshComponent> ClapperMesh;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<USceneComponent> RopePivot;
    UPROPERTY(VisibleAnywhere,Category="Bell") TObjectPtr<UStaticMeshComponent> RopeMesh;
    UPROPERTY() TObjectPtr<UPointLightComponent> BellFeedbackLight;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BellMaterial;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> CollisionPieces;
    bool bSwinging=false;
    bool bPeakPlayed=false;
    uint8 SwingDirection=0;
    float SwingElapsed=0.f;
    float SwingMinimumDuration=1.f;
    float TintElapsed=0.f;
    FLinearColor TintColor=FLinearColor::White;
};
