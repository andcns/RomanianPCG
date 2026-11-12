#include "BoardNavigationSettings.h"

UBoardNavigationSettings::UBoardNavigationSettings()
{
    // Rows are ordered pointwise for every phase/weather combination. One cost unit = two hours.
    TerrainCosts = {
        {EBoardTerrain::Rest,         {1,1,1,1}, {1,1,1,1},    {1,1,1,1}},
        {EBoardTerrain::FarmFields,   {2,2,2,2}, {3,3,4,3},    {3,3,3,3}},
        {EBoardTerrain::Hills,        {3,3,3,3}, {4,4,5,5},    {5,5,6,7}},
        {EBoardTerrain::MountainPath, {4,4,4,4}, {6,6,7,7},    {7,7,8,8}},
        {EBoardTerrain::Marshland,    {5,5,5,5}, {8,8,9,9},    {8,8,10,10}},
        {EBoardTerrain::Forest,       {6,6,6,6}, {9,10,11,11}, {10,11,12,12}}
    };
    EarlyTerrainWeights = {10,45,25,10,7,3};
    LateTerrainWeights = {10,20,25,20,15,10};
    RecoveryWeights = {{EBoardRecoveryPressure::Healthy,0}, {EBoardRecoveryPressure::LowSlack,20},
        {EBoardRecoveryPressure::NeedsRecovery,60}, {EBoardRecoveryPressure::Unknown,0}};
    using W = EBoardWeather;
    WeatherClusters = {
        {0, {W::Clear,W::Clear,W::Rain,W::Rain,W::Clear}},
        {0, {W::Clear,W::Rain,W::Rain,W::Clear,W::Clear}},
        {1, {W::HeavyFog,W::Rain,W::Rain,W::HeavyFog,W::Clear}},
        {1, {W::Clear,W::Rain,W::HeavyFog,W::HeavyFog,W::Clear}},
        {2, {W::Rain,W::HeavyFog,W::HeavyFog,W::Rain,W::Clear}},
        {2, {W::HeavyFog,W::HeavyFog,W::Rain,W::HeavyFog,W::Clear}}
    };
}
