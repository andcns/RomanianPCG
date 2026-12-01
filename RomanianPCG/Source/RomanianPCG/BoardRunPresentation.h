#pragma once
#include "BoardNavigationTypes.h"

struct FBoardNavigationGraph;

// Formats recorded facts and authoritative quotes; owns no gameplay calculations.
struct FBoardRunPresentation
{
    // Free lessons use ordered learned-node history excluding paid-report events.
    // First free lesson is Garlic; paid reports and declining never advance it.
    static FString VillagerTutorialTitle(const FBoardRunState& State, int32 NodeID);
    static FString VillagerTutorialText(const FBoardRunState& State, int32 NodeID);
    static FString PaidVillagerText(const FBoardRunState& State, int32 NodeID);
    // Debug facts only; never resolves lore or changes resources/presence.
    static FString NodeDebugCard(const FBoardNavigationNode& Node, const FBoardMoveQuote& Quote, const FBoardRunState& State,
        bool bRevealUnresolvedFolklore = true);
    // Two following stops beyond detailed destinations, attached to their own gameplay nodes.
    static TArray<FBoardNodeFloater> UpcomingNodeFloaters(const FBoardNavigationGraph& Graph, int32 CurrentNodeID);
    static FString WeatherStatus(EBoardWeather Weather);
    static FString RemainingTime(int32 TimeUnits);
    static FString TravelCost(const FBoardMoveQuote& Quote);
    static FString RouteStatus(EBoardTerrain Terrain, const FBoardMoveQuote& Quote);
    static FString ArrivalFeedback(const FBoardRunState& State);
    static FString MovementFeedback(const FBoardMovementRecord& Move);
    static FString JourneyReport(const FBoardRunState& State);
};
