#pragma once

#include "BoardNavigationTypes.h"
#include "BoardRunRules.generated.h"

class UBoardNavigationSettings;
struct FBoardNavigationGraph;

USTRUCT(BlueprintType)
struct FBoardPhaseCosts
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs", meta=(ClampMin="1"))
    int32 Morning = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs", meta=(ClampMin="1"))
    int32 Noon = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs", meta=(ClampMin="1"))
    int32 Afternoon = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs", meta=(ClampMin="1"))
    int32 Evening = 1;

    int32 At(int32 Phase) const;
};

USTRUCT(BlueprintType)
struct FBoardTerrainCosts
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs")
    EBoardTerrain Terrain = EBoardTerrain::Rest;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs")
    FBoardPhaseCosts Clear;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs")
    FBoardPhaseCosts Rain;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Costs")
    FBoardPhaseCosts HeavyFog;

    int32 At(EBoardWeather Weather, int32 Phase) const;
};

USTRUCT(BlueprintType)
struct FBoardWeatherCluster
{
    GENERATED_BODY()
    // Calendar clusters: band 0 = days 1..5, band 1 = days 6..10, band 2 = later days.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="2"))
    int32 DifficultyBand = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather")
    TArray<EBoardWeather> Days;
};

// Pure gameplay rules shared by the runtime and native automation tests.
struct FBoardRunRules
{
    static constexpr int32 PhasesPerDay = 4;
    // Each cost unit is two hours: three units/phase and twelve units/day.
    static constexpr int32 TimeUnitsPerPhase = 3;
    static constexpr int32 TimeUnitsPerDay = PhasesPerDay * TimeUnitsPerPhase;
    static constexpr int32 Version = 8;
    static constexpr int32 FoodPerBaseTimeUnit = 3;
    static constexpr int32 BudgetAssignmentAttempts = 8;
    // Fixed uint32 avalanche, domain-separated; no GUIDs, process hashes or shared streams.
    static int32 DeriveSeed(int32 Seed, uint32 Domain, int32 Identity);
    static int32 EncounterSeed(int32 Seed, int32 NodeID);
    static int32 GraveyardLayoutForSeed(int32 Seed);
    static int32 ProgressionStage(float Progress);
    static void ApplyArcadeRoles(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings, int32 Seed);
    static void EnsureArcadeForecast(FBoardRunState& State, const UBoardNavigationSettings& Settings, int32 ThroughDay);
    static void FreezeArcadeDays(FBoardRunState& State);
    static void AdvanceWeatherStage(FBoardRunState& State, const FBoardNavigationNode& Node);
    static bool Validate(const UBoardNavigationSettings& Settings, FString& Error);
    static void AssignEnvironmentalMetadata(FBoardNavigationGraph& Graph);
    // Explicit allowlist: Travel/Encounter only; Rest and all other node roles are safe.
    static bool IsFolkloreEligible(const FBoardNavigationNode& Node);
    static void AssignFolklore(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings, int32 Seed);
    static void ResolveFolklore(FBoardRunState& State, const UBoardNavigationSettings& Settings,
        const FBoardNavigationNode& Node, const FBoardMovementRecord& Departure);
    static bool AssignNodes(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings, int32 Seed, int32 TerrainAttempt = 0, bool bGenerateFolklore = true);
    static bool PrepareBoard(FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings,
        int32 Seed, FBoardRunState& State, FString& Error);
    static bool FindCheapestRoute(const FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings,
        const FBoardRunState& InitialState, TArray<int32>& Route, int32& Cost, FString& Error, TArray<int32>* PaidRumors = nullptr);
    static bool TryOfferRecovery(FBoardRunState& State, const FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings);
    static bool CanAcceptRecovery(const FBoardRunState& State);
    static bool ResolveRecovery(FBoardRunState& State, const UBoardNavigationSettings& Settings, bool bAccept);
    static void RecordMovement(FBoardRunState& State, const FBoardMovementRecord& Record);
    static void RecordEncounterEntry(FBoardRunState& State);
    static void RecordEvent(FBoardRunState& State, FBoardRunEvent Event);
    static bool CanPayRumor(const FBoardRunState& State);
    // Pure projection from the post-payment state; later paid advice is declined.
    static FBoardVillagerAdvice BuildVillagerAdvice(const FBoardNavigationGraph& Graph,
        const UBoardNavigationSettings& Settings, const FBoardRunState& State, int32 VillagerNodeID);
    static bool ResolveRumor(FBoardRunState& State, bool bPay);
    static bool TryGrantAdditionalDays(FBoardRunState& State, const UBoardNavigationSettings& Settings,
        int32 Days, const FString& SourceEventID);
    static void EnsureForecast(FBoardRunState& State, const UBoardNavigationSettings& Settings, int32 ThroughDay);
    static FBoardRouteAssessment AssessRemaining(const FBoardNavigationGraph& Graph,
        const UBoardNavigationSettings& Settings, const FBoardRunState& State);
    static FBoardRecoveryAssessment AssessRecovery(const FBoardRunState& State, const FBoardRouteAssessment& Route);
    // One departure snapshot and arrival resolver for runtime and bounded projections.
    static FBoardMovementRecord ProjectMove(FBoardRunState& State, const UBoardNavigationSettings& Settings,
        const FBoardNavigationNode& Node, bool bAllowRevisit = false);
    static constexpr int32 BackpackCapacity = 5;
    static void GenerateStartingInventory(FBoardRunState& State);
    static int32 ItemPrice(EBoardItem Item);
    static int32 OwnedItemCapacity(const FBoardRunState& State);
    static FString PurchaseBlockReason(const FBoardRunState& State, EBoardItem Item, EBoardItem ItemToReplace = EBoardItem::None);
    static bool TryPurchaseItem(FBoardRunState& State, EBoardItem Item, EBoardItem ItemToReplace = EBoardItem::None);
    static void Initialize(FBoardRunState& State, const UBoardNavigationSettings& Settings, int32 Seed, int32 Start);
    static FBoardTravelTurn GetTurn(const FBoardRunState& State);
    static int32 TravelEquipmentReduction(EBoardTerrain Terrain, EBoardWeather Weather,
        const FBoardTravelEquipment& Equipment, FString& Explanation);
    static FBoardMoveQuote QuoteMove(const FBoardRunState& State, const UBoardNavigationSettings& Settings, EBoardTerrain Terrain);
    static FBoardArrivalFoodOutcome QuoteArrivalFood(const FBoardRunState& Departure,
        const FBoardNavigationNode& Node, int32 CommittedTime, int32 CommittedFood);
    static void Arrive(FBoardRunState& State, const UBoardNavigationSettings& Settings,
        const FBoardNavigationNode& Node, int32 CommittedCost, int32 CommittedFoodCost = INDEX_NONE, bool bAllowRevisit = false);
};
