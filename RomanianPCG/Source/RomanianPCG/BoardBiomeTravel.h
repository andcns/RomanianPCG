#pragma once

#include "CoreMinimal.h"
#include "BoardNavigationTypes.h"
#include "GameFramework/GameModeBase.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BoardBiomeTravel.generated.h"

struct FBoardReturnState
{
    int32 Seed;
    int32 NodeID;
    int32 MovesCompleted;
    FRotator PawnRotation;
    FBoardResources Resources;
};

UCLASS()
class UBoardBiomeTravel : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    bool EnterGraveyard(UWorld& World, const FBoardReturnState& State);
    void ReturnToBoard(UWorld& World);
    const FBoardReturnState* GetBoardReturn() const;
    void CompleteBoardReturn();
    int32 GetGraveyardSeed() const { return GraveyardSeed; }
    bool IsInGraveyard() const { return BoardState.IsSet() && !bReturning; }

private:
    TOptional<FBoardReturnState> BoardState;
    FRandomStream BiomeSeeds;
    int32 GraveyardSeed = 0;
    bool bSeedStreamInitialized = false;
    bool bReturning = false;
};

UCLASS()
class AGraveyardTravelGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AGraveyardTravelGameMode();
    virtual void StartPlay() override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

    UFUNCTION(BlueprintPure, Category="Graveyard")
    bool CanExitGraveyard() const { return true; }

private:
    void PrepareEncounter();

    UFUNCTION()
    void OnExitEntered(AActor* Trigger, AActor* OtherActor);
};
