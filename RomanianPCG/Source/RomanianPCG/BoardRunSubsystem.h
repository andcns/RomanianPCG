#pragma once

#include "BoardNavigationGraph.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BoardRunSubsystem.generated.h"

class UBoardNavigationSettings;
class UAudioComponent;
class USoundWave;
struct FBoardNavigationGraph;

// One conditions/resource clock for the board and encounter maps.
UCLASS()
class UBoardRunSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UBoardRunSubsystem();
    virtual void Deinitialize() override;
    void EnsureMusic(const UObject* Context,bool bMenu);
    void SetInnMusic(bool bInside);
    void PauseMusicForStudioIntro(bool bPaused);
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    UFUNCTION(BlueprintPure, Category="Board Run|Inventory")
    int32 GetOwnedItemCapacity() const;
    UFUNCTION(BlueprintPure, Category="Board Run|Inventory")
    FString GetPurchaseBlockReason(EBoardItem Item, EBoardItem ItemToReplace = EBoardItem::None) const;
    UFUNCTION(BlueprintCallable, Category="Board Run|Inventory")
    bool PurchaseItem(EBoardItem Item, EBoardItem ItemToReplace = EBoardItem::None);
    UFUNCTION(BlueprintCallable, Category="Board Run|Inventory")
    void CloseVillagerShop();
    bool PurchaseInnFood();
    bool ResolveVillagerFoodOffer(bool bAccept);
    // Compiled as a refusal in Shipping; no public-build override.
    UFUNCTION(BlueprintCallable, Category="Board Run|Debug Equipment")
    bool DebugUnlockInventory();
    // Procedural journeys never select the explicit tutorial preset or repeat the current seed.
    UFUNCTION(BlueprintCallable, Category="Board Run")
    int32 ChooseNewRunSeed();
    bool BeginRun(int32 Seed, FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings);
    const FBoardRunState& GetState() const { return State; }
    const TSet<FIntPoint>& GetMarkedBlockedRoadLinks() const { return MarkedBlockedRoadLinks; }
    void MarkBlockedRoadLink(const FIntPoint& Link) { MarkedBlockedRoadLinks.Add(Link); }
    const UBoardNavigationSettings& GetRules() const;
    bool IsInitialized() const { return Rules != nullptr; }
    void SetTutorialActive(bool bActive) { bTutorialActive=bActive; TutorialMask=0; }
    bool IsTutorialActive() const { return bTutorialActive; }
    bool HasTutorialStep(int32 Bit) const { return (TutorialMask & Bit)!=0; }
    void MarkTutorialStep(int32 Bit) { TutorialMask |= Bit; }
    bool IsMovementCommitted() const { return PendingMovement.IsSet(); }
    void Arrive(const FBoardNavigationNode& Node, int32 Cost, int32 FoodCost = INDEX_NONE);
    FBoardMoveQuote CommitMove(const FBoardNavigationNode& Node);
    // Prepared once at commitment; presentation reads it, physical arrival applies it.
    const FBoardRunState* GetCommittedArrival() const { return PendingArrival.IsSet() ? &PendingArrival.GetValue() : nullptr; }
    void CancelCommittedMove() { PendingMovement.Reset(); PendingArrival.Reset(); }
    // Restore generated metadata from the authoritative run; never reroll on map return.
    void RestoreFolklore(FBoardNavigationGraph& Graph) const;
    void RecordEncounterEntry();
    UFUNCTION(BlueprintCallable, Category="Board Run|Recovery")
    bool EvaluateRecovery();
    UFUNCTION(BlueprintPure, Category="Board Run|Recovery")
    bool CanAcceptRecovery() const;
    UFUNCTION(BlueprintCallable, Category="Board Run|Recovery")
    bool ResolveRecovery(bool bAccept);
    bool AdjustResources(int32 BaniDelta, int32 FoodDelta);

    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardRunState GetRunState() const { return State; }
    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardTravelTurn GetConditions() const;
    UFUNCTION(BlueprintPure, Category="Board Run")
    int32 GetMoveCost(EBoardTerrain Terrain) const;
    UFUNCTION(BlueprintPure, Category="Board Run")
    FBoardMoveQuote GetMoveQuote(EBoardTerrain Terrain) const;
    UFUNCTION(BlueprintPure, Category="Board Run|Equipment")
    bool CanEditEquipment() const;
    UFUNCTION(BlueprintCallable, Category="Board Run|Equipment")
    bool EquipItem(int32 Slot, EBoardItem Item);
    UFUNCTION(BlueprintPure, Category="Board Run|Equipment")
    EBoardItem GetEquippedItem(int32 Slot) const;
    UFUNCTION(BlueprintPure, Category="Board Run|Equipment")
    bool HasEquipmentSwapAvailable() const;
    // Legacy debug command bridges to the same two slots. Three items are refused.
    UFUNCTION(BlueprintCallable, Category="Board Run|Debug Equipment")
    bool DebugSetTravelEquipment(bool bBoots, bool bStaff, bool bLantern);
    // Atomic payment helper for future authored offerings/travellers. It assigns no conditions.
    UFUNCTION(BlueprintCallable, Category="Board Run|Food")
    bool TrySpendFood(int32 Amount);

    UFUNCTION(BlueprintPure, Category="Board Run|Rumor")
    bool CanPayRumor() const;
    UFUNCTION(BlueprintCallable, Category="Board Run|Rumor")
    bool ResolveRumor(bool bPay);
    UFUNCTION(BlueprintCallable, Category="Board Run")
    bool TryGrantAdditionalDays(int32 Days, const FString& SourceEventID);
    UFUNCTION(BlueprintPure, Category="Board Run|Assessment")
    FBoardRouteAssessment AssessRemaining() const;
    UFUNCTION(BlueprintPure, Category="Board Run|Assessment")
    FBoardRecoveryAssessment AssessRecovery() const;

    // Calls the existing visual BP API on runtime actors only; never edits assets.
    void ApplyConditions(UWorld& World, bool bBoard) const;

    // Presentation snapshots only: the iris never delays or modifies the run clock.
    static void ApplyVisualSnapshot(UWorld& World, bool bBoard, const FBoardTravelTurn& Conditions);
    static FString VisualTimeKey(UWorld& World, bool bBoard, const FBoardTravelTurn& Conditions);
    // Non-shipping art preview only; never changes travel costs, time or the forecast.
    void SetVisualCheat(TOptional<EBoardWeather> Weather, TOptional<EBoardTimePhase> Phase);
    FBoardTravelTurn GetVisualConditions(const FBoardTravelTurn& Authored) const;

private:
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> MusicComponent;
    UPROPERTY() TObjectPtr<USoundWave> MenuSong;
    UPROPERTY() TObjectPtr<USoundWave> PlaySongA;
    UPROPERTY() TObjectPtr<USoundWave> PlaySongB;
    int32 PlaySongIndex=INDEX_NONE;
    bool bMenuMusic=false;
    TOptional<EBoardWeather> VisualCheatWeather;
    TOptional<EBoardTimePhase> VisualCheatPhase;
    FBoardNavigationGraph RunGraph;
    bool bTutorialActive=false;
    int32 TutorialMask=0;
    // One meaningful slot change per completed board move; survives map transitions.
    int32 LastEquipmentSwapMove=INDEX_NONE;
    TSet<FIntPoint> MarkedBlockedRoadLinks;
    TOptional<FBoardMovementRecord> PendingMovement;
    TOptional<FBoardRunState> PendingArrival;
    UPROPERTY(Transient)
    FBoardRunState State;
    // Freeze tuning for this run so loading another map cannot change its rules.
    UPROPERTY(Transient)
    TObjectPtr<UBoardNavigationSettings> Rules;
};
