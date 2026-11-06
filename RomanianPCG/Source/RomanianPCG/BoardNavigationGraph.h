#pragma once

#include "BoardNavigationTypes.h"

class AActor;
class UBoardNavigationSettings;

struct FBoardRoadSnapshot
{
    TArray<FVector> TilePositions;
    TArray<FIntPoint> Edges;
    TArray<int32> MainRoute;
    int32 Start = INDEX_NONE;
    int32 Finish = INDEX_NONE;
    int32 Seed = 0;

    bool Read(AActor& Board);
};

struct FBoardRoadPath
{
    TArray<FVector> Points;
    TArray<double> Distances;

    void Add(const FVector& Point);
    FVector At(double Distance) const;
    FBoardRoadPath Slice(double Begin, double End) const;
    double Length() const { return Distances.Last(); }
};

struct FBoardRoadLink
{
    int32 Destination;
    FBoardRoadPath Path;
};

struct FBoardNavigationGraph
{
    TArray<FBoardNavigationNode> Nodes;
    TArray<TArray<FBoardRoadLink>> Links;
    int32 Start = INDEX_NONE;
    int32 Finish = INDEX_NONE;
    int32 Shortest = 0;
    int32 Longest = 0;
    double Mean = 0;

    bool Build(const FBoardRoadSnapshot& Road, const UBoardNavigationSettings& Settings);
};
