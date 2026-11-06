#pragma once

#include "BoardNavigationTypes.h"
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
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Board Navigation"))
class UBoardNavigationSettings final : public UDeveloperSettings
{
    GENERATED_BODY()

public:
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

    // The board starts with this many full days of travel.
    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 StartingDays = 5;

    UPROPERTY(Config, EditAnywhere, Category="Time Budget", meta=(ClampMin="1"))
    int32 TurnsPerDay = 4;

    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 StartingBani = 10;

    UPROPERTY(Config, EditAnywhere, Category="Resources", meta=(ClampMin="0"))
    int32 StartingFood = 5;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="1", Units="cm/s"))
    float TravelSpeed = 380;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="0.1"))
    float RotationInterpSpeed = 11;

    // Relative to the tile anchor. Accounts for the stone and road surface height.
    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(Units="cm"))
    float RoadHeight = 22;

    UPROPERTY(Config, EditAnywhere, Category="Markers", meta=(ClampMin="0", Units="cm"))
    float ArrowHeight = 145;

    // Relative weights for each generated stop. A weight of zero excludes that type.
    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 TravelNodeWeight = 70;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100"))
    int32 RumorNodeWeight = 20;

    UPROPERTY(Config, EditAnywhere, Category="Node Generation", meta=(ClampMin="0", ClampMax="100", EditCondition="bEnableGraveyardEncounter"))
    int32 EncounterNodeWeight = 10;

    // Enables the current playable encounter for both generated and overridden stops.
    UPROPERTY(Config, EditAnywhere, Category="Encounters")
    bool bEnableGraveyardEncounter = true;

    // Replace the generated type at specific stops for a board seed.
    UPROPERTY(Config, EditAnywhere, Category="Encounters", meta=(TitleProperty="NodeID"))
    TArray<FBoardNodeTypeOverride> NodeTypeOverrides;

    // Optional Widget Blueprint based on Board Rumor Widget. Uses the native debug popup when empty.
    UPROPERTY(Config, EditAnywhere, Category="UI")
    TSubclassOf<UBoardRumorWidget> RumorWidgetClass;

    UPROPERTY(Config, EditAnywhere, Category="Debug")
    bool bDrawConnections = false;
};
