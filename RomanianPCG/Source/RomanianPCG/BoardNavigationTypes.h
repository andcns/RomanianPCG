#pragma once

#include "CoreMinimal.h"
#include "BoardNavigationTypes.generated.h"

USTRUCT(BlueprintType)
struct FBoardNavigationNode
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 NodeID = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    FVector WorldPosition = FVector::ZeroVector;

    // Junctions and endpoints are anchored to tiles. Intermediate nodes are placed by road distance.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 AnchorTileID = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    bool bIsFinish = false;
};

USTRUCT(BlueprintType)
struct FBoardTravelTurn
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 MovesCompleted = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TravelDay = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TurnOfDay = 0;
};
