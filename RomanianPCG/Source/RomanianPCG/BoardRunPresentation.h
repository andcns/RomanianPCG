#pragma once
#include "BoardNavigationTypes.h"

// Formats recorded facts and authoritative quotes; owns no gameplay calculations.
struct FBoardRunPresentation
{
    static FString RouteStatus(EBoardTerrain Terrain, const FBoardMoveQuote& Quote);
    static FString MovementFeedback(const FBoardMovementRecord& Move);
    static FString JourneyReport(const FBoardRunState& State);
};
