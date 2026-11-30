#pragma once

#include "BoardNavigationTypes.h"
#include "BoardRunRules.h"
#include "Engine/DeveloperSettings.h"
#include "BoardNavigationSettings.generated.h"

class UBoardRumorWidget;

USTRUCT(BlueprintType)
struct FBoardNodeTypeOverride
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounters")
    int32 BoardSeed = 3;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounters", meta=(ClampMin="0"))
    int32 NodeID = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounters")
    EBoardNodeType NodeType = EBoardNodeType::Travel;
    // -1 preserves generated economy. Explicit rewards apply only to Travel nodes.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Food", meta=(ClampMin="-1"))
    int32 FoodGain = -1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Food", meta=(ClampMin="-1"))
    int32 RumorFoodPrice = -1;
    // Authored location features, merged with final terrain tags. No geometry changes.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    FGameplayTagContainer EnvironmentalTags;
};

USTRUCT(BlueprintType)
struct FBoardRecoveryWeight
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery")
    EBoardRecoveryPressure Pressure = EBoardRecoveryPressure::Healthy;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recovery", meta=(ClampMin="0", ClampMax="100"))
    int32 ChancePercent = 0;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Board Navigation"))
class UBoardNavigationSettings final : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UBoardNavigationSettings();
    // Production opts in through DefaultGame.ini; legacy authored fixtures remain reproducible.
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    bool bArcadePacing = false;
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    bool bArcadeWeather = false;
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    TArray<float> ArcadeEarlyTerrain = {18,62,18,2,0,0};
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    TArray<float> ArcadeMiddleTerrain = {12,32,26,16,8,6};
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    TArray<float> ArcadeLateTerrain = {10,15,20,20,18,17};
    // X=Travel, Y=Villager, Z=Encounter candidate weights. Final arcade placement caps
    // villagers at 2-3 Early / 1-3 Middle / zero Late, with Travel the majority; encounters at two.
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    TArray<FVector> ArcadeNodeWeights = {FVector(80,20,0),FVector(58,32,10),FVector(58,17,25)};
    // X=Clear, Y=Rain, Z=Heavy Fog. Tracks are rolled at New Run, not in response to supplies.
    UPROPERTY(Config, EditAnywhere, Category="Arcade Pacing")
    TArray<FVector> ArcadeWeatherWeights = {FVector(75,20,5),FVector(40,40,20),FVector(20,35,45)};
    UPROPERTY(Config, EditAnywhere, Category="Tutorial")
    int32 TutorialSeed = -1;
    // Three complete precomputed tracks, keyed by DifficultyBand 0/1/2. No tutorial-only travel rules.
    UPROPERTY(Config, EditAnywhere, Category="Tutorial")
    TArray<FBoardWeatherCluster> TutorialWeatherTracks;
    // Reports inspect at most six direct gameplay moves; no geometry/weather RNG is consumed.
    UPROPERTY(Config, EditAnywhere, Category="Villager Advice", meta=(ClampMin="1", ClampMax="6"))
    int32 PaidVillagerLookahead = 6;
    UPROPERTY(Config, EditAnywhere, Category="Folklore", meta=(ClampMin="0", ClampMax="100"))
    int32 TravelFolkloreChancePercent = 25;
    // Only non-Rest Forest/Marshland Travel nodes receive generated burial features.
    UPROPERTY(Config, EditAnywhere, Category="Folklore", meta=(ClampMin="0", ClampMax="100"))
    int32 TravelBurialGroundChancePercent = 25;
    // Use the placed generator's seed when this is off so a board can be reproduced in Play.
    UPROPERTY(Config, EditAnywhere, Category="Board Generation")
    bool bRandomizeSeedOnNewRun = true;

    // Desired mean travel turns when each fork option is equally likely.
    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1"))
    int32 TargetMoves = 16;

    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1"))
    int32 TypicalMinimumMoves = 12;

    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1"))
    int32 TypicalMaximumMoves = 20;

    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1", Units="cm"))
    float MinimumNodeSpacing = 190;

    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1", Units="cm"))
    float MaximumNodeSpacing = 1050;

    // Deadlines are generated from the cheapest verified route, never a fixed starting-day pool.
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 MinimumJourneyDays = 3;
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 EasyMaximumDays = 5;
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 MediumMaximumDays = 8;
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 HardMaximumDays = 12;
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="0", ClampMax="4"))
    int32 BudgetLeewayMoves = 2;

    // Matches authored lighting: Morning, Noon (Lunch), Afternoon, Evening.
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="4", ClampMax="4"))
    int32 TurnsPerDay = 4;

    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 StartingBani = 10;

    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 StartingFood = 30;

    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 TravelFoodGain = 6;

    // Only generated Travel nodes in Farm Fields are eligible for the fruit-farm reward.
    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0", ClampMax="100"))
    int32 TravelFoodGainChance = 35;
    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0", ClampMax="100"))
    int32 PaidRumorChance = 40;
    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 RumorFoodPrice = 3;

    UPROPERTY(Config, EditAnywhere, Category="Travel Costs")
    TArray<FBoardTerrainCosts> TerrainCosts;

    // Five authored days per cluster. All three difficulty bands must be present.
    UPROPERTY(Config, EditAnywhere, Category="Weather")
    TArray<FBoardWeatherCluster> WeatherClusters;

    // Terrain order: Rest, Farm Fields, Hills, Mountain Path, Marshland, Forest.
    UPROPERTY(Config, EditAnywhere, Category="Node Generation")
    TArray<float> EarlyTerrainWeights;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation")
    TArray<float> LateTerrainWeights;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="1", Units="cm/s"))
    float TravelSpeed = 380;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="0.1"))
    float RotationInterpSpeed = 11;

    UPROPERTY(Config, EditAnywhere, Category="Board Camera", meta=(ClampMin="0", Units="cm"))
    float CameraPanRadius = 1250.f;
    UPROPERTY(Config, EditAnywhere, Category="Board Camera", meta=(ClampMin="1", Units="cm/s"))
    float CameraPanSpeed = 1250.f;
    UPROPERTY(Config, EditAnywhere, Category="Board Camera", meta=(ClampMin="0.5", ClampMax="2.0"))
    float CameraPanSensitivity = 1.f;
    UPROPERTY(Config, EditAnywhere, Category="Board Camera", meta=(ClampMin="0.4", ClampMax="1"))
    float CameraMinimumZoom = .65f;
    UPROPERTY(Config, EditAnywhere, Category="Board Camera", meta=(ClampMin="1", ClampMax="2.5"))
    float CameraMaximumZoom = 1.6f;

    // Relative to the tile anchor. Accounts for the stone and road surface height.
    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(Units="cm"))
    float RoadHeight = 22;

    UPROPERTY(Config, EditAnywhere, Category="Markers", meta=(ClampMin="0", Units="cm"))
    float ArrowHeight = 145;

    // Relative weights for each generated stop. A weight of zero excludes that type.
    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 TravelNodeWeight = 65;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 RumorNodeWeight = 30;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100", EditCondition="bEnableGraveyardEncounter"))
    int32 EncounterNodeWeight = 5;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 LateTravelNodeWeight = 35;
    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 LateRumorNodeWeight = 20;
    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 LateEncounterNodeWeight = 45;

    // Enables the current playable encounter for both generated and overridden stops.
    UPROPERTY(Config, EditAnywhere, Category="Encounters")
    bool bEnableGraveyardEncounter = true;

    // Replace the generated type at specific stops for a board seed.
    UPROPERTY(Config, EditAnywhere, Category="Encounters", meta=(TitleProperty="NodeID"))
    TArray<FBoardNodeTypeOverride> NodeTypeOverrides;

    UPROPERTY(Config, EditAnywhere, Category="Recovery", meta=(ClampMin="1"))
    int32 RecoveryFoodPrice = 6;
    UPROPERTY(Config, EditAnywhere, Category="Recovery")
    TArray<FBoardRecoveryWeight> RecoveryWeights;
    // Enable only when the board art consistently represents the assigned travel terrain.
    UPROPERTY(Config, EditAnywhere, Category="UI")
    bool bShowTravelTerrainLabels = false;

    // Andrei owns presentation pacing; this never changes the committed price.
    UPROPERTY(Config, EditAnywhere, Category="UI", meta=(ClampMin="0.5", ClampMax="6.0", Units="s"))
    float TurnResolutionDuration = 3.f;

    // Fixed exposure per Morning/Noon/Afternoon/Evening; blends with the lights.
    // Board only. Preset compensation remains in BP_LightingController.
    UPROPERTY(Config, EditAnywhere, Category="UI|Board Lighting", meta=(ClampMin="-10", ClampMax="20"))
    TArray<float> BoardExposureEV100 = {0.f,1.f,-1.f,-2.f};

    // Optional Widget Blueprint based on Board Rumor Widget. Uses the native debug popup when empty.
    UPROPERTY(Config, EditAnywhere, Category="UI")
    TSubclassOf<UBoardRumorWidget> RumorWidgetClass;

    UPROPERTY(Config, EditAnywhere, Category="Debug")
    bool bDrawConnections = false;
};
