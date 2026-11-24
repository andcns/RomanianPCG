#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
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
    Rumor UMETA(DisplayName="Villager interaction", ToolTip="A villager teaches practical folklore and preparation advice.")
};

USTRUCT(BlueprintType)
struct FBoardFolklorePresence
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 AssignmentSeed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bStrigoi = false;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bIele = false;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bMuma = false;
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

    // Derived after final terrain assignment. Never inferred from decorative tiles.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Environment")
    FGameplayTagContainer EnvironmentalTags;
    // Geometric junction, independent of node type: 2 or 3 distinct forward choices.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Environment")
    bool bAtCrossroads = false;
    // Legacy predecessor metadata for authoring only. Iele uses bAtCrossroads.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Environment")
    bool bBeforeCrossroads = false;

    // A shop and paid route guidance are reserved for an inn exactly one
    // gameplay node before a genuine forward road split.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Services")
    bool bLocalInn = false;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Folklore")
    FBoardFolklorePresence FolklorePresence;

    // Longest forward hops from Start / (hops from Start + hops to Finish).
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    float RouteProgress = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Pacing")
    bool bFreeKnowledge = false;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    EBoardTerrain Terrain = EBoardTerrain::FarmFields;

    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Food")
    int32 FoodGain = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Food")
    int32 RumorFoodPrice = 0;
};

// Read-only board UI plan. These labels have no hit target and cannot commit travel.
USTRUCT(BlueprintType)
struct FBoardNodeFloater
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board UI")
    int32 NodeID = INDEX_NONE;
    // Distance from the pawn: 1 is the detailed destination, 2/3 are type-only floaters.
    UPROPERTY(BlueprintReadOnly, Category="Board UI")
    int32 Depth = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board UI")
    FVector WorldPosition = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Board UI")
    FString TypeLabel;
    UPROPERTY(BlueprintReadOnly, Category="Board UI")
    float Opacity = 0.f;
};

// Two equipment slots draw from the run-owned backpack.
UENUM(BlueprintType)
enum class EBoardItem : uint8 { None, Boots, Staff, Lantern, Garlic, Pelin, IronCross, Martisor };

USTRUCT(BlueprintType)
struct FBoardEquippedItems
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Equipment")
    EBoardItem Slot1 = EBoardItem::None;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Equipment")
    EBoardItem Slot2 = EBoardItem::None;
    bool Contains(EBoardItem Item) const { return Item != EBoardItem::None && (Slot1 == Item || Slot2 == Item); }
};

// Derived quote breakdown, never a separate mutable run-state flag source.
USTRUCT(BlueprintType)
struct FBoardTravelEquipment
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Board Run|Debug Equipment")
    bool bBoots = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Board Run|Debug Equipment")
    bool bStaff = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Board Run|Debug Equipment")
    bool bLantern = false;
};

USTRUCT(BlueprintType)
struct FBoardMoveQuote
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 BaseTimeCost = 0; // Equipment-adjusted, before hunger.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Equipment")
    int32 AuthoredBaseTimeCost = 0;
    // Requested reduction before the minimum-one clamp.
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Equipment")
    int32 EquipmentReduction = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Equipment")
    FString EquipmentExplanation;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation|Equipment")
    FBoardTravelEquipment EquipmentSnapshot;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Equipment")
    FBoardEquippedItems EquippedItemsSnapshot;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 TimeCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Navigation")
    int32 FoodCost = 0;
    // Added after hunger. Previews report it but never consume it.
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 FolkloreTimeCost = 0;
};

// Purchased local report. Generated from the real run once, never reconstructed by UI.
USTRUCT(BlueprintType)
struct FBoardVillagerAdvice
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 Seed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 PurchaseElapsedTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 FoodAfterPayment = 0;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 Lookahead = 6;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    TArray<int32> RouteNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 TargetNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    EBoardTerrain Terrain = EBoardTerrain::Rest;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    EBoardWeather Weather = EBoardWeather::Clear;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    EBoardTimePhase Phase = EBoardTimePhase::Morning;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 DepartureDay = 1;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    FBoardMoveQuote Quote;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    int32 WeatherExtraTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    bool bIncludesRetreat = false;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    bool bSearchComplete = true;
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    FString Text;
    // Short, route-authored summary for the narrow handwritten journal page.
    UPROPERTY(BlueprintReadOnly, Category="Villager Advice")
    FString JournalText;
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
    bool bResolved = false;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    int32 FoodSpent = 0;
    UPROPERTY(BlueprintReadOnly, Category="Rumor")
    int32 BaniSpent = 0;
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

UENUM(BlueprintType)
enum class EBoardRunEventType : uint8 { RumorPaid, RumorDeclined, AdditionalDays, RecoveryOffered, RecoveryAccepted, RecoveryDeclined, Movement, EncounterEntered, ResourceAdjustment, FolkloreResolved, ForcedRetreat, ItemPurchased };

USTRUCT(BlueprintType)
struct FBoardRunEvent
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardRunEventType Type = EBoardRunEventType::AdditionalDays;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    FString SourceEventID;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 Amount = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 ElapsedTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 FoodAfter = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 Sequence = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 BaniDelta = 0;
    // Optional for ItemPurchased: the surrendered owned item. Older events default to None.
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardItem ReplacedItem = EBoardItem::None;
};

// Internal planning facts. Never displayed by the player HUD.
USTRUCT(BlueprintType)
struct FBoardRouteAssessment
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    bool bEvaluationSucceeded = false;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    int32 CheapestRemainingTime = -1;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    int32 RemainingTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    int32 TimeSlack = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    bool CanFinishWithoutRecovery = false;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    int32 TimeDeficit = 0;
};

UENUM(BlueprintType)
enum class EBoardRecoveryPressure : uint8 { Healthy, LowSlack, NeedsRecovery, Unknown };

USTRUCT(BlueprintType)
struct FBoardRecoveryAssessment
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    EBoardRecoveryPressure Pressure = EBoardRecoveryPressure::Unknown;
    // A deterministic input for future optional event weighting, not an event guarantee.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Assessment")
    int32 DecisionSeed = 0;
};

UENUM(BlueprintType)
enum class EBoardRecoveryOfferStatus : uint8 { NotOffered, Pending, Accepted, Declined };

USTRUCT(BlueprintType)
struct FBoardRecoveryOffer
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardRecoveryOfferStatus Status = EBoardRecoveryOfferStatus::NotOffered;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    FString SourceEventID;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 FoodPrice = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    int32 DecisionSeed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    int32 Roll = -1;
};

USTRUCT(BlueprintType)
struct FBoardFolkloreResult
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    FBoardFolklorePresence Presence;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bStrigoiActive = false;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bIeleActive = false;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    bool bMumaActive = false;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 RetreatNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 FoodDelta = 0;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    FString Reason;
};

// Original reward and its one-time arrival adjustment, separate from travel spending/lore.
USTRUCT(BlueprintType)
struct FBoardArrivalFoodOutcome
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    int32 OriginalReward = 0;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    int32 Bonus = 0;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    int32 Penalty = 0;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    int32 FoodDelta = 0;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    bool bFarm = false;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    bool bMorning = false;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    bool bMartisorEquipped = false;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    bool bRewardBlocked = false;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    bool bSkipped = false;
    UPROPERTY(BlueprintReadOnly, Category="Arrival Food")
    FString Reason;
};

// Captured at commitment, completed from actual arrival deltas. Never reconstructed.
USTRUCT(BlueprintType)
struct FBoardMovementRecord
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 Origin = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 Destination = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    EBoardTerrain Terrain = EBoardTerrain::Rest;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    EBoardWeather Weather = EBoardWeather::Clear;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    EBoardTimePhase Phase = EBoardTimePhase::Morning;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 DepartureDay = 1;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 ElapsedBefore = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 BaseTime = 0; // Adjusted base, consistent with BaseTimeCost.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 AuthoredBaseTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 EquipmentReduction = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    FBoardTravelEquipment EquipmentSnapshot;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Equipment")
    FBoardEquippedItems EquippedItemsSnapshot;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    FString EquipmentExplanation;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 QuotedTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 HungerPenalty = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 FolkloreTimeCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 FolkloreFoodDelta = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 ResolvedNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 FoodSpent = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 TimeCharged = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 FoodReward = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    FBoardArrivalFoodOutcome ArrivalFood;
};

// In-session state. This is deliberately not a disk SaveGame schema.
USTRUCT(BlueprintType)
struct FBoardRunState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 RulesVersion = 8;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 Seed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 NodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 MovesCompleted = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 ElapsedTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 CurrentDeadline = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 InitialDeadline = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 EarnedTimeExtension = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardDifficulty Difficulty = EBoardDifficulty::Easy;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    // Legacy field name: conservative certificate cost with empty equipment, no purchases or recovery.
    int32 OptimalRouteCost = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    int32 LeewayTimeUnits = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    int32 TerrainAssignmentAttempt = 0;
    // A generation-time proof, not automatically shown to the player.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    TArray<int32> CertifiedRoute;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    TArray<int32> CertifiedRumorPayNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    FBoardResources Resources;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Equipment")
    FBoardEquippedItems EquippedItems;
    // Equipped items remain owned; moving them never frees backpack capacity.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Inventory")
    TArray<EBoardItem> OwnedItems;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Inventory")
    bool bDebugInventoryActive = false;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Inventory")
    int32 VillagerShopNodeID = INDEX_NONE;
    // The current rumour node is an inn only when graph assignment says so.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Inn")
    int32 ActiveLocalInnNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Villager")
    int32 VillagerFoodOfferNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Villager")
    int32 VillagerFoodOfferAmount = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Villager")
    int32 VillagerBaniReward = 0;
    FBoardTravelEquipment GetTravelEquipment() const
    {
        return {EquippedItems.Contains(EBoardItem::Boots), EquippedItems.Contains(EBoardItem::Staff), EquippedItems.Contains(EBoardItem::Lantern)};
    }
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    EBoardRunStatus Status = EBoardRunStatus::InProgress;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    TArray<EBoardWeather> DailyWeather;
    // Only days already reached are committed in DailyWeather in arcade mode.
    // Future possibilities are immutable seeded tracks; stage transitions apply at a day boundary.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Weather")
    bool bArcadeWeather = false;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Weather")
    int32 PendingWeatherStage = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Weather")
    TArray<EBoardWeather> EarlyWeatherTrack;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Weather")
    TArray<EBoardWeather> MiddleWeatherTrack;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Weather")
    TArray<EBoardWeather> LateWeatherTrack;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    TArray<int32> ArrivedNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    TArray<int32> KnownRumorNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Villager Advice")
    TArray<FBoardVillagerAdvice> PaidVillagerAdvice;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    FBoardRumorResult LastRumorResult;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    int32 PendingRumorNodeID = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Rumor")
    int32 PendingRumorFoodPrice = 0;
    // Generated once, restored from this run rather than rolled at arrival/map return.
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    TArray<FBoardFolklorePresence> FolkloreAssignments;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    TArray<FBoardFolkloreResult> FolkloreHistory;
    UPROPERTY(BlueprintReadOnly, Category="Folklore")
    int32 PendingFolkloreTime = 0;
    // Array order is transaction order; stable IDs and integer snapshots support replay.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    TArray<FBoardRunEvent> EventHistory;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    TArray<FBoardMovementRecord> MovementHistory;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    TArray<int32> EncounterNodeIDs;
    // Indexed by Gameplay NodeID. Empty in legacy fixtures; stable across map travel.
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    TArray<int32> GraveyardNodeSeeds;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|History")
    int32 NextTransactionSequence = 0;
    UPROPERTY(BlueprintReadOnly, Category="Board Run|Debug")
    TArray<int32> RecoveryDecisionNodeIDs;
    UPROPERTY(BlueprintReadOnly, Category="Board Run")
    FBoardRecoveryOffer RecoveryOffer;
};
