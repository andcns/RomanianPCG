#pragma once

#include "BoardNavigationTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BoardRunSubsystem.generated.h"

class UBoardNavigationSettings;
struct FBoardNavigationGraph;

// One conditions/resource clock for the board and encounter maps.
UCLASS()
class UBoardRunSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    bool BeginRun(int32 Seed, FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings);
    const FBoardRunState& GetState() const { return State; }
    const UBoardNavigationSettings& GetRules() const;
    bool IsInitialized() const { return Rules != nullptr; }
    void Arrive(const FBoardNavigationNode& Node, int32 Cost, int32 FoodCost = INDEX_NONE);
    bool AdjustResources(int32 BaniDelta, int32 FoodDelta);

    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardRunState GetRunState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardTravelTurn GetConditions() const;
    UFUNCTION(BlueprintPure, Category="Board Run")
    int32 GetMoveCost(EBoardTerrain Terrain) const;
    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardMoveQuote GetMoveQuote(EBoardTerrain Terrain) const;
    // Atomic payment helper for future authored offerings/travellers. It assigns no conditions.
    UFUNCTION(BlueprintCallable, Category="Board Run|Food")
    bool TrySpendFood(int32 Amount);

    // Calls the existing visual BP API on runtime actors only; never edits assets.
    void ApplyConditions(UWorld& World, bool bBoard) const;

private:
    UPROPERTY(Transient)
    FBoardRunState State;
    // Freeze tuning for this run so loading another map cannot change its rules.
    UPROPERTY(Transient)
    TObjectPtr<UBoardNavigationSettings> Rules;
};
