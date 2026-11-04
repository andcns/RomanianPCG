#pragma once

#include "Engine/DeveloperSettings.h"
#include "BoardNavigationSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Board Navigation"))
class UBoardNavigationSettings final : public UDeveloperSettings
{
    GENERATED_BODY()

public:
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

    UPROPERTY(Config, EditAnywhere, Category="Pacing", meta=(ClampMin="1"))
    int32 TurnsPerDay = 4;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="1", Units="cm/s"))
    float TravelSpeed = 380;

    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(ClampMin="0.1"))
    float RotationInterpSpeed = 11;

    // Relative to the tile anchor. Accounts for the stone and road surface height.
    UPROPERTY(Config, EditAnywhere, Category="Movement", meta=(Units="cm"))
    float RoadHeight = 22;

    UPROPERTY(Config, EditAnywhere, Category="Markers", meta=(ClampMin="0", Units="cm"))
    float ArrowHeight = 145;

    // Temporary encounter assignment at the first stop. Useful to disable for board-only previews.
    UPROPERTY(Config, EditAnywhere, Category="Encounters")
    bool bEnableGraveyardEncounter = true;

    UPROPERTY(Config, EditAnywhere, Category="Debug")
    bool bDrawConnections = false;
};
