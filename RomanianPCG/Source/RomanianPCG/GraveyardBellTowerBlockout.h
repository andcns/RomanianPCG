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
    FVector GetBellLocation() const;

private:
    UPROPERTY() TObjectPtr<USceneComponent> TowerRoot;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Blocks;
};
