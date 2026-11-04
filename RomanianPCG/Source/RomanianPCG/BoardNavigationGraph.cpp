#include "BoardNavigationGraph.h"

#include "Algo/BinarySearch.h"
#include "Algo/Reverse.h"
#include "BoardNavigationSettings.h"
#include "GameFramework/Actor.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

namespace
{
template <typename PropertyType>
const PropertyType* FindStructField(const UStruct* Struct, const FString& Name)
{
    for (TFieldIterator<PropertyType> It(Struct); It; ++It)
    {
        if (It->GetAuthoredName() == Name)
        {
            return *It;
        }
    }
    return nullptr;
}

// Find an unused road path between two distinct vertices already on the ordered network.
// The generator grows detours in this form, including detours that attach to older branches.
TArray<int32> FindDetour(int32 Origin, const TArray<TArray<int32>>& Adjacency, const TArray<bool>& Placed)
{
    TArray<int32> Parents;
    Parents.Init(INDEX_NONE, Adjacency.Num());
    Parents[Origin] = Origin;
    TArray<int32> Queue{Origin};

    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const int32 Tile = Queue[Index];
        for (const int32 Next : Adjacency[Tile])
        {
            if (Parents[Next] != INDEX_NONE)
            {
                continue;
            }
            if (!Placed[Next])
            {
                Parents[Next] = Tile;
                Queue.Add(Next);
            }
            else if (Tile != Origin)
            {
                TArray<int32> Path{Next};
                for (int32 Part = Tile; Part != Origin; Part = Parents[Part])
                {
                    Path.Add(Part);
                }
                Path.Add(Origin);
                Algo::Reverse(Path);
                return Path;
            }
        }
    }
    return {};
}

struct FRoadChain
{
    int32 From;
    int32 To;
    FBoardRoadPath Path;
    int32 MinPieces = 1;
    int32 MaxPieces = 1;
    int32 Pieces = 1;
};

struct FRoutePacing
{
    int32 Shortest = 0;
    int32 Longest = 0;
    double Mean = 0;
};

FBoardRoadPath MakeRoadPath(const TArray<int32>& Tiles, const TArray<FVector>& Positions)
{
    FBoardRoadPath Path;
    Path.Add(Positions[Tiles[0]]);
    for (int32 Index = 1; Index + 1 < Tiles.Num(); ++Index)
    {
        const FVector Center = Positions[Tiles[Index]];
        const FVector Entry = (Positions[Tiles[Index - 1]] + Center) * 0.5;
        const FVector Exit = (Positions[Tiles[Index + 1]] + Center) * 0.5;

        // Turn within the tile, entering and leaving through the matching road mouths.
        Path.Add(Entry);
        for (int32 Sample = 1; Sample <= 8; ++Sample)
        {
            const double Alpha = Sample / 8.0;
            Path.Add(FMath::Lerp(FMath::Lerp(Entry, Center, Alpha), FMath::Lerp(Center, Exit, Alpha), Alpha));
        }
    }
    Path.Add(Positions[Tiles.Last()]);
    return Path;
}

FRoutePacing Measure(const TArray<TArray<int32>>& Outgoing, const TArray<FRoadChain>& Chains)
{
    TArray<FRoutePacing> Totals;
    Totals.SetNum(Outgoing.Num());
    for (int32 Node = Outgoing.Num() - 2; Node >= 0; --Node)
    {
        FRoutePacing& Total = Totals[Node];
        Total.Shortest = MAX_int32;
        for (const int32 ChainIndex : Outgoing[Node])
        {
            const FRoadChain& Chain = Chains[ChainIndex];
            const FRoutePacing& Next = Totals[Chain.To];
            Total.Shortest = FMath::Min(Total.Shortest, Chain.Pieces + Next.Shortest);
            Total.Longest = FMath::Max(Total.Longest, Chain.Pieces + Next.Longest);
            Total.Mean += (Chain.Pieces + Next.Mean) / Outgoing[Node].Num();
        }
    }
    return Totals[0];
}
}

bool FBoardRoadSnapshot::Read(AActor& Board)
{
    UFunction* Getter = Board.FindFunction(TEXT("GetBoardData"));
    if (!Getter)
    {
        return false;
    }

    const FBoolProperty* Ready = FindFProperty<FBoolProperty>(Getter, TEXT("IsReady"));
    const FIntProperty* StartID = FindFProperty<FIntProperty>(Getter, TEXT("StartID"));
    const FIntProperty* FinishID = FindFProperty<FIntProperty>(Getter, TEXT("FinishID"));
    const FIntProperty* BoardSeed = FindFProperty<FIntProperty>(Getter, TEXT("Seed"));
    const FArrayProperty* Tiles = FindFProperty<FArrayProperty>(Getter, TEXT("BoardTiles"));
    const FArrayProperty* EdgePairs = FindFProperty<FArrayProperty>(Getter, TEXT("BoardEdges"));
    const FArrayProperty* Backbone = FindFProperty<FArrayProperty>(Board.GetClass(), TEXT("MainRouteTileIDs"));
    if (!Ready || !StartID || !FinishID || !BoardSeed || !Tiles || !EdgePairs || !Backbone)
    {
        return false;
    }

    FStructOnScope Params(Getter);
    uint8* Values = Params.GetStructMemory();
    Board.ProcessEvent(Getter, Values);
    if (!Ready->GetPropertyValue_InContainer(Values))
    {
        return false;
    }

    const FStructProperty* TileType = CastField<FStructProperty>(Tiles->Inner);
    const FStructProperty* EdgeType = CastField<FStructProperty>(EdgePairs->Inner);
    const FStructProperty* Position = TileType ? FindStructField<FStructProperty>(TileType->Struct, TEXT("WorldPosition")) : nullptr;
    const FIntProperty* TileA = EdgeType ? FindStructField<FIntProperty>(EdgeType->Struct, TEXT("Tile_A")) : nullptr;
    const FIntProperty* TileB = EdgeType ? FindStructField<FIntProperty>(EdgeType->Struct, TEXT("Tile_B")) : nullptr;
    const FIntProperty* BackboneID = CastField<FIntProperty>(Backbone->Inner);
    if (!Position || Position->Struct != TBaseStructure<FVector>::Get() || !TileA || !TileB || !BackboneID)
    {
        return false;
    }

    Start = StartID->GetPropertyValue_InContainer(Values);
    Finish = FinishID->GetPropertyValue_InContainer(Values);
    Seed = BoardSeed->GetPropertyValue_InContainer(Values);
    FScriptArrayHelper TileValues(Tiles, Tiles->ContainerPtrToValuePtr<void>(Values));
    FScriptArrayHelper EdgeValues(EdgePairs, EdgePairs->ContainerPtrToValuePtr<void>(Values));
    FScriptArrayHelper BackboneValues(Backbone, Backbone->ContainerPtrToValuePtr<void>(&Board));
    for (int32 Index = 0; Index < TileValues.Num(); ++Index)
    {
        TilePositions.Add(*Position->ContainerPtrToValuePtr<FVector>(TileValues.GetRawPtr(Index)));
    }
    for (int32 Index = 0; Index < EdgeValues.Num(); ++Index)
    {
        const uint8* Edge = EdgeValues.GetRawPtr(Index);
        Edges.Emplace(TileA->GetPropertyValue_InContainer(Edge), TileB->GetPropertyValue_InContainer(Edge));
    }
    for (int32 Index = 0; Index < BackboneValues.Num(); ++Index)
    {
        MainRoute.Add(BackboneID->GetPropertyValue(BackboneValues.GetRawPtr(Index)));
    }
    return true;
}

void FBoardRoadPath::Add(const FVector& Point)
{
    const double Segment = Points.IsEmpty() ? 0.0 : FVector::Distance(Points.Last(), Point);
    if (Points.IsEmpty() || Segment > UE_KINDA_SMALL_NUMBER)
    {
        const double Distance = Distances.IsEmpty() ? 0.0 : Distances.Last() + Segment;
        Points.Add(Point);
        Distances.Add(Distance);
    }
}

FVector FBoardRoadPath::At(double Distance) const
{
    if (Distance <= 0.0)
    {
        return Points[0];
    }
    const int32 End = Algo::LowerBound(Distances, Distance);
    if (End >= Points.Num())
    {
        return Points.Last();
    }
    const double Alpha = (Distance - Distances[End - 1]) / (Distances[End] - Distances[End - 1]);
    return FMath::Lerp(Points[End - 1], Points[End], Alpha);
}

FBoardRoadPath FBoardRoadPath::Slice(double Begin, double End) const
{
    FBoardRoadPath Result;
    Result.Add(At(Begin));
    for (int32 Index = Algo::UpperBound(Distances, Begin); Index < Points.Num() && Distances[Index] < End; ++Index)
    {
        Result.Add(Points[Index]);
    }
    Result.Add(At(End));
    return Result;
}

bool FBoardNavigationGraph::Build(const FBoardRoadSnapshot& Road, const UBoardNavigationSettings& Settings)
{
    if (Road.MainRoute.Num() < 2 || Road.MainRoute[0] != Road.Start || Road.MainRoute.Last() != Road.Finish)
    {
        return false;
    }

    TArray<TArray<int32>> Adjacency;
    Adjacency.SetNum(Road.TilePositions.Num());
    for (const FIntPoint Edge : Road.Edges)
    {
        if (!Adjacency.IsValidIndex(Edge.X) || !Adjacency.IsValidIndex(Edge.Y) || Edge.X == Edge.Y
            || Adjacency[Edge.X].Contains(Edge.Y))
        {
            return false;
        }
        Adjacency[Edge.X].Add(Edge.Y);
        Adjacency[Edge.Y].Add(Edge.X);
    }
    int32 RoadTileCount = 0;
    for (TArray<int32>& Neighbours : Adjacency)
    {
        Neighbours.Sort();
        RoadTileCount += !Neighbours.IsEmpty();
    }

    TArray<int32> Order = Road.MainRoute;
    TArray<bool> Placed;
    Placed.Init(false, Adjacency.Num());
    for (int32 Index = 0; Index < Order.Num(); ++Index)
    {
        const int32 Tile = Order[Index];
        if (!Adjacency.IsValidIndex(Tile) || Placed[Tile] || (Index > 0 && !Adjacency[Tile].Contains(Order[Index - 1])))
        {
            return false;
        }
        Placed[Tile] = true;
    }

    // Inserting between the two anchors gives every added tile an earlier and a later
    // neighbour. Orienting all edges by this order makes each fork option lead to finish.
    while (Order.Num() < RoadTileCount)
    {
        bool bInserted = false;
        for (int32 Index = 0; Index + 1 < Order.Num(); ++Index)
        {
            const TArray<int32> Detour = FindDetour(Order[Index], Adjacency, Placed);
            if (Detour.IsEmpty() || Order.IndexOfByKey(Detour.Last()) <= Index)
            {
                continue;
            }
            Order.Insert(Detour.GetData() + 1, Detour.Num() - 2, Index + 1);
            for (const int32 Tile : Detour)
            {
                Placed[Tile] = true;
            }
            bInserted = true;
            break;
        }
        if (!bInserted)
        {
            return false;
        }
    }

    TArray<int32> Rank;
    TArray<int32> Anchor;
    Rank.Init(INDEX_NONE, Adjacency.Num());
    Anchor.Init(INDEX_NONE, Adjacency.Num());
    for (int32 Index = 0; Index < Order.Num(); ++Index)
    {
        const int32 Tile = Order[Index];
        Rank[Tile] = Index;
        if (Tile == Road.Start || Tile == Road.Finish || Adjacency[Tile].Num() != 2)
        {
            Anchor[Tile] = Nodes.Num();
            Nodes.Add({Nodes.Num(), Road.TilePositions[Tile], Tile, Tile == Road.Finish});
        }
    }

    Start = Anchor[Road.Start];
    Finish = Anchor[Road.Finish];
    TArray<TArray<int32>> Outgoing;
    Outgoing.SetNum(Nodes.Num());
    TArray<FRoadChain> Chains;
    TSet<FIntPoint> EndpointPairs;
    const double MinSpacing = FMath::Max(1.0, static_cast<double>(Settings.MinimumNodeSpacing));
    const double MaxSpacing = FMath::Max(MinSpacing, static_cast<double>(Settings.MaximumNodeSpacing));
    for (const int32 Tile : Order)
    {
        if (Anchor[Tile] == INDEX_NONE)
        {
            continue;
        }
        for (int32 Next : Adjacency[Tile])
        {
            if (Rank[Next] <= Rank[Tile])
            {
                continue;
            }
            TArray<int32> Tiles{Tile, Next};
            while (Anchor[Next] == INDEX_NONE)
            {
                const TArray<int32>& Neighbours = Adjacency[Next];
                Next = Neighbours[Neighbours[0] == Tiles[Tiles.Num() - 2] ? 1 : 0];
                Tiles.Add(Next);
            }

            const FIntPoint Pair(Anchor[Tile], Anchor[Next]);
            FBoardRoadPath Path = MakeRoadPath(Tiles, Road.TilePositions);
            if (Path.Points.Num() < 2)
            {
                return false;
            }
            FRoadChain Chain{Pair.X, Pair.Y, MoveTemp(Path)};
            // Parallel roads must offer distinct clickable destinations at their fork.
            const int32 DistinctPieces = EndpointPairs.Contains(Pair) ? 2 : 1;
            EndpointPairs.Add(Pair);
            Chain.MinPieces = FMath::Max(DistinctPieces, FMath::CeilToInt(Chain.Path.Length() / MaxSpacing));
            Chain.MaxPieces = FMath::Max(Chain.MinPieces, FMath::FloorToInt(Chain.Path.Length() / MinSpacing));
            Outgoing[Pair.X].Add(Chains.Add(MoveTemp(Chain)));
        }
    }

    const int32 LowerTarget = FMath::Max(1, Settings.TypicalMinimumMoves);
    const int32 UpperTarget = FMath::Max(LowerTarget, Settings.TypicalMaximumMoves);
    const int32 Target = FMath::Clamp(Settings.TargetMoves, LowerTarget, UpperTarget);
    double BestScore = TNumericLimits<double>::Max();
    double BestSpacing = MaxSpacing;
    const auto ApplySpacing = [&Chains](double Spacing)
    {
        for (FRoadChain& Chain : Chains)
        {
            Chain.Pieces = FMath::Clamp(FMath::RoundToInt(Chain.Path.Length() / Spacing), Chain.MinPieces, Chain.MaxPieces);
        }
    };
    // Sample the allowed spacing band and favour a board that keeps both extreme routes
    // inside the typical range. A branch may still fall outside it if the geometry requires it.
    for (int32 Sample = 0; Sample <= 32; ++Sample)
    {
        const double Spacing = FMath::Lerp(MaxSpacing, MinSpacing, Sample / 32.0);
        ApplySpacing(Spacing);
        const FRoutePacing Pacing = Measure(Outgoing, Chains);
        const int32 Outside = FMath::Max(0, LowerTarget - Pacing.Shortest) + FMath::Max(0, Pacing.Longest - UpperTarget);
        const double Score = FMath::Abs(Pacing.Mean - Target) + 2.0 * Outside;
        if (Score < BestScore)
        {
            BestScore = Score;
            BestSpacing = Spacing;
        }
    }
    ApplySpacing(BestSpacing);
    const FRoutePacing Pacing = Measure(Outgoing, Chains);
    Shortest = Pacing.Shortest;
    Longest = Pacing.Longest;
    Mean = Pacing.Mean;

    Links.SetNum(Nodes.Num());
    for (const FRoadChain& Chain : Chains)
    {
        int32 Previous = Chain.From;
        double Begin = 0.0;
        for (int32 Piece = 1; Piece <= Chain.Pieces; ++Piece)
        {
            const double End = Chain.Path.Length() * Piece / Chain.Pieces;
            int32 Next = Chain.To;
            if (Piece < Chain.Pieces)
            {
                Next = Nodes.Num();
                Nodes.Add({Next, Chain.Path.At(End), INDEX_NONE, false});
                Links.AddDefaulted();
            }
            Links[Previous].Add({Next, Chain.Path.Slice(Begin, End)});
            Previous = Next;
            Begin = End;
        }
    }
    return true;
}
