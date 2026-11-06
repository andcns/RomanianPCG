#pragma once

#include "CoreMinimal.h"
#include "BoardNavigationTypes.generated.h"

UENUM(BlueprintType)
enum class EBoardNodeType : uint8
{
    Travel,
    Graveyard UMETA(DisplayName="Encounter", ToolTip="Starts the current Graveyard encounter."),
    Rumor UMETA(ToolTip="Available to Blueprint arrival events for rumor logic.")
};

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

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    EBoardNodeType NodeType = EBoardNodeType::Travel;
};

USTRUCT(BlueprintType)
struct FBoardResources
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Board Resources")
    int32 Bani = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Resources")
    int32 Food = 0;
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

    // Includes the current day while it still has turns.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 DaysRemaining = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TurnsRemaining = 0;
};
