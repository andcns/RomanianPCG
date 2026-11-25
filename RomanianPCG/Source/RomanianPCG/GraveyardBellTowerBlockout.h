#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GraveyardBellTowerBlockout.generated.h"

class USceneComponent;
class UStaticMeshComponent;

// Temporary large, climbable tower silhouette. Everything is built from the
// engine cube mesh and can be replaced by an authored bell tower later.
UCLASS()
class AGraveyardBellTowerBlockout : public AActor
{
    GENERATED_BODY()
public:
    AGraveyardBellTowerBlockout();
    FVector GetLadderFoot() const;
    FVector GetLadderTop() const;
    FVector GetLadderClimbStart(bool bDescending) const;
    FVector GetBellLocation() const; // Deck-level interaction point.
    FVector GetBellVisualLocation() const;
    bool BeginBellSwing(uint8 Direction);
    bool AdvanceBellSwing(float DeltaSeconds,uint8& PeakDirection);
    void HoldBellUntilNoteEnds(float Seconds);
    void CancelBellSwing();
    bool IsBellSwinging() const { return bSwinging; }
    void FlashBell(bool bCorrect);
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY() TObjectPtr<USceneComponent> TowerRoot;
    // Authored snap anchors, visible/tunable in the tower actor's component tree.
    UPROPERTY(VisibleAnywhere,Category="Ladder") TObjectPtr<USceneComponent> LadderBottomStart;
    UPROPERTY(VisibleAnywhere,Category="Ladder") TObjectPtr<USceneComponent> LadderTopStart;
    UPROPERTY() TObjectPtr<USceneComponent> BellPivot;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> BellCylinder;
    UPROPERTY() TObjectPtr<class UPointLightComponent> BellFeedbackLight;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> BellMaterial;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Blocks;
    bool bSwinging=false;
    bool bPeakPlayed=false;
    uint8 SwingDirection=0;
    float SwingElapsed=0.f;
    float SwingMinimumDuration=1.f;
    float TintElapsed=0.f;
    FLinearColor TintColor=FLinearColor::White;
};
