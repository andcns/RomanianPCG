#pragma once

#include "CoreMinimal.h"
#include "BoardNavigationTypes.generated.h"

UENUM(BlueprintType)
enum class EBoardWeather : uint8 { Clear, Rain, HeavyFog };

UENUM(BlueprintType)
enum class EBoardTimePhase : uint8 { Morning, Noon, Afternoon, Evening };

UENUM(BlueprintType)
enum class EBoardTerrain : uint8 { Rest, FarmFields, Hills, MountainPath, Marshland, Forest };

UENUM(BlueprintType)
enum class EBoardRunStatus : uint8 { InProgress, Succeeded, Expired };

UENUM(BlueprintType)
enum class EBoardDifficulty : uint8 { Easy, Medium, Hard };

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

    // Longest forward hops from Start / (hops from Start + hops to Finish).
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    float RouteProgress = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    EBoardTerrain Terrain = EBoardTerrain::FarmFields;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Food")
    int32 FoodGain = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Food")
    int32 RumorFoodPrice = 0;
};

USTRUCT(BlueprintType)
struct FBoardMoveQuote
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 BaseTimeCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TimeCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 FoodCost = 0;
};

USTRUCT(BlueprintType)
struct FBoardRumorResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    bool bInformationGained = false;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    int32 FoodSpent = 0;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    int32 TimeSpent = 0;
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

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 ElapsedPhases = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TotalPhasesRemaining = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 ElapsedTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TimeUnitsRemaining = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TimeUnitsUntilNextPhase = 0;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    EBoardTimePhase Phase = EBoardTimePhase::Morning;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    EBoardWeather Weather = EBoardWeather::Clear;
};

// In-session state. This is deliberately not a disk SaveGame schema.
USTRUCT(BlueprintType)
struct FBoardRunState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 RulesVersion = 3;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 Seed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 MovesCompleted = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 ElapsedTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 BudgetTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardDifficulty Difficulty = EBoardDifficulty::Easy;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 OptimalRouteCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 LeewayTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    int32 TerrainAssignmentAttempt = 0;
    // A generation-time proof, not automatically shown to the player.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    TArray<int32> CertifiedRoute;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    FBoardResources Resources;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardRunStatus Status = EBoardRunStatus::InProgress;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    TArray<EBoardWeather> DailyWeather;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    TArray<int32> ArrivedNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    TArray<int32> KnownRumorNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    FBoardRumorResult LastRumorResult;
};
