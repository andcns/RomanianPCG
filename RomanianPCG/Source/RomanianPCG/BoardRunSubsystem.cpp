#include "BoardRunSubsystem.h"

#include "BoardNavigationSettings.h"
#include "BoardRunRules.h"
#include "BoardNavigationController.h"
#include "BoardBiomeTravel.h"
#include "BoardVisualTransition.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogBoardRun,Log,All);

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs BoardTravelEquipmentCommand(
    TEXT("Board.TravelEquipment"),
    TEXT("Two-slot bridge: Board.TravelEquipment <Boots 0|1> <Staff 0|1> <Lantern 0|1>. Maximum two items; new runs clear slots."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
    {
        if (Args.Num() != 3 || Args.ContainsByPredicate([](const FString& A) { return A != TEXT("0") && A != TEXT("1"); }))
        { UE_LOG(LogBoardRun,Display,TEXT("Use Board.TravelEquipment <Boots 0|1> <Staff 0|1> <Lantern 0|1>.")); return; }
        auto* Instance = World ? World->GetGameInstance() : nullptr;
        auto* Run = Instance ? Instance->GetSubsystem<UBoardRunSubsystem>() : nullptr;
        if (!Run || !Run->DebugSetTravelEquipment(Args[0] == TEXT("1"), Args[1] == TEXT("1"), Args[2] == TEXT("1")))
            UE_LOG(LogBoardRun,Display,TEXT("Equipment unchanged: use an active, idle run with no pending decision."));
    }));
#endif

bool UBoardRunSubsystem::CanEditEquipment() const
{
    return Rules && !PendingMovement.IsSet() && State.Status == EBoardRunStatus::InProgress
        && State.PendingRumorNodeID == INDEX_NONE && State.RecoveryOffer.Status != EBoardRecoveryOfferStatus::Pending;
}

EBoardItem UBoardRunSubsystem::GetEquippedItem(int32 Slot) const
{
    return Slot == 0 ? State.EquippedItems.Slot1 : Slot == 1 ? State.EquippedItems.Slot2 : EBoardItem::None;
}

bool UBoardRunSubsystem::EquipItem(int32 Slot, EBoardItem Item)
{
    if (!CanEditEquipment() || Slot < 0 || Slot > 1 || static_cast<uint8>(Item) > static_cast<uint8>(EBoardItem::Martisor))
    {
        UE_LOG(LogBoardRun,Display,TEXT("Inventory rejected: slot=%d item=%d initialized=%d committed=%d status=%d pendingRumor=%d recovery=%d"),
            Slot,static_cast<int32>(Item),IsInitialized(),IsMovementCommitted(),static_cast<int32>(State.Status),State.PendingRumorNodeID,static_cast<int32>(State.RecoveryOffer.Status));
        return false;
    }
    // Moving an already equipped item between slots empties its previous slot.
    EBoardItem& Target = Slot == 0 ? State.EquippedItems.Slot1 : State.EquippedItems.Slot2;
    EBoardItem& Other = Slot == 0 ? State.EquippedItems.Slot2 : State.EquippedItems.Slot1;
    Target = Item;
    if (Item != EBoardItem::None && Other == Item) Other = EBoardItem::None;
    const auto Flags = State.GetTravelEquipment();
    UE_LOG(LogBoardRun,Display,TEXT("Inventory changed: slots=[%s,%s] Boots=%d Staff=%d Lantern=%d node=%d elapsed=%d Food=%d; no swap cost."),
        *UEnum::GetValueAsString(State.EquippedItems.Slot1),*UEnum::GetValueAsString(State.EquippedItems.Slot2),
        Flags.bBoots,Flags.bStaff,Flags.bLantern,State.NodeID,State.ElapsedTimeUnits,State.Resources.Food);
    return true;
}

bool UBoardRunSubsystem::DebugSetTravelEquipment(bool bBoots, bool bStaff, bool bLantern)
{
#if UE_BUILD_SHIPPING
    return false;
#else
    if (!CanEditEquipment() || int32(bBoots)+int32(bStaff)+int32(bLantern)>2) return false;
    TArray<EBoardItem> Items;
    if (bBoots) Items.Add(EBoardItem::Boots);
    if (bStaff) Items.Add(EBoardItem::Staff);
    if (bLantern) Items.Add(EBoardItem::Lantern);
    EquipItem(0,EBoardItem::None); EquipItem(1,EBoardItem::None);
    for (int32 I=0;I<Items.Num();++I) EquipItem(I,Items[I]);
    return true;
#endif
}

bool UBoardRunSubsystem::BeginRun(int32 Seed, FBoardNavigationGraph& Graph, const UBoardNavigationSettings& Settings)
{
    FString Error;
    FBoardRunState Prepared;
    if (!FBoardRunRules::PrepareBoard(Graph,Settings,Seed,Prepared,Error))
    {
        UE_LOG(LogBoardRun,Error,TEXT("Cannot certify board seed %d: %s"),Seed,*Error);
        return false;
    }
    Rules = DuplicateObject<UBoardNavigationSettings>(&Settings,this);
    State = MoveTemp(Prepared);
    RunGraph = Graph;
    PendingMovement.Reset();
    PendingArrival.Reset();
    return true;
}

const UBoardNavigationSettings& UBoardRunSubsystem::GetRules() const
{
    return Rules ? *Rules : *GetDefault<UBoardNavigationSettings>();
}

FBoardTravelTurn UBoardRunSubsystem::GetConditions() const { return FBoardRunRules::GetTurn(State); }
int32 UBoardRunSubsystem::GetMoveCost(EBoardTerrain Terrain) const
{
    return GetMoveQuote(Terrain).TimeCost;
}
FBoardMoveQuote UBoardRunSubsystem::GetMoveQuote(EBoardTerrain Terrain) const
{
    return Rules ? FBoardRunRules::QuoteMove(State,*Rules,Terrain) : FBoardMoveQuote{};
}
void UBoardRunSubsystem::Arrive(const FBoardNavigationNode& Node, int32 Cost, int32 FoodCost)
{
    if(!Rules) return;
    const int32 BeforeMoves=State.MovesCompleted,BeforeFood=State.Resources.Food;
    if(PendingMovement.IsSet())
    {
        if(PendingMovement->Destination!=Node.NodeID) return;
        Cost=PendingMovement->QuotedTime; FoodCost=PendingMovement->FoodSpent;
    }
    if (PendingMovement.IsSet() && PendingArrival.IsSet())
    {
        State = MoveTemp(PendingArrival.GetValue());
        PendingArrival.Reset();
    }
    else FBoardRunRules::Arrive(State,*Rules,Node,Cost,FoodCost);
    if(State.MovesCompleted==BeforeMoves || !PendingMovement.IsSet()) return;
    auto Record=PendingMovement.GetValue(); PendingMovement.Reset();
    Record.TimeCharged=State.ElapsedTimeUnits-Record.ElapsedBefore;
    Record.FoodSpent=FMath::Min(BeforeFood,Record.FoodSpent);
    Record.FoodReward=FMath::Max(0,State.Resources.Food-(BeforeFood-Record.FoodSpent));
    FBoardRunEvent Event; Event.Type=EBoardRunEventType::Movement; Event.NodeID=Node.NodeID;
    Event.SourceEventID=FString::Printf(TEXT("move/%d"),State.MovesCompleted);
    Event.Amount=State.MovementHistory.Num(); Event.ElapsedTimeUnits=State.ElapsedTimeUnits;
    Event.FoodAfter=State.Resources.Food;
    State.MovementHistory.Add(Record); FBoardRunRules::RecordEvent(State,MoveTemp(Event));
}
bool UBoardRunSubsystem::TrySpendFood(int32 Amount)
{
    if (!Rules || PendingMovement.IsSet() || State.Status!=EBoardRunStatus::InProgress || Amount<0 || State.Resources.Food<Amount) return false;
    State.Resources.Food-=Amount;
    if(Amount>0)
    {
        FBoardRunEvent Event; Event.Type=EBoardRunEventType::ResourceAdjustment;
        Event.NodeID=State.NodeID; Event.Amount=-Amount; Event.ElapsedTimeUnits=State.ElapsedTimeUnits;
        Event.FoodAfter=State.Resources.Food; FBoardRunRules::RecordEvent(State,MoveTemp(Event));
    }
    return true;
}
bool UBoardRunSubsystem::AdjustResources(int32 BaniDelta, int32 FoodDelta)
{
    if (!IsInitialized() || PendingMovement.IsSet() || State.Status != EBoardRunStatus::InProgress) return false;
    const FBoardResources Old = State.Resources;
    State.Resources.Bani = static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Old.Bani)+BaniDelta,0,MAX_int32));
    State.Resources.Food = static_cast<int32>(FMath::Clamp<int64>(static_cast<int64>(Old.Food)+FoodDelta,0,MAX_int32));
    const bool Changed=Old.Bani!=State.Resources.Bani || Old.Food!=State.Resources.Food;
    if(Changed)
    {
        FBoardRunEvent Event; Event.Type=EBoardRunEventType::ResourceAdjustment;
        Event.NodeID=State.NodeID; Event.Amount=State.Resources.Food-Old.Food; Event.BaniDelta=State.Resources.Bani-Old.Bani;
        Event.ElapsedTimeUnits=State.ElapsedTimeUnits; Event.FoodAfter=State.Resources.Food;
        FBoardRunRules::RecordEvent(State,MoveTemp(Event));
    }
    return Changed;
}

bool UBoardRunSubsystem::CanPayRumor() const { return Rules && FBoardRunRules::CanPayRumor(State); }
bool UBoardRunSubsystem::ResolveRumor(bool bPay) { return Rules && !PendingMovement.IsSet() && FBoardRunRules::ResolveRumor(State,bPay); }
bool UBoardRunSubsystem::TryGrantAdditionalDays(int32 Days, const FString& SourceEventID)
{ return Rules && !PendingMovement.IsSet() && FBoardRunRules::TryGrantAdditionalDays(State,*Rules,Days,SourceEventID); }
FBoardRouteAssessment UBoardRunSubsystem::AssessRemaining() const
{ return Rules ? FBoardRunRules::AssessRemaining(RunGraph,*Rules,State) : FBoardRouteAssessment{}; }
FBoardRecoveryAssessment UBoardRunSubsystem::AssessRecovery() const
{ return FBoardRunRules::AssessRecovery(State,AssessRemaining()); }

namespace
{
// Existing BP contract: E_WeatherType has Clear=0, Rain=1, HeavyFog=2;
// board lighting uses zero-based Morning/Noon/Afternoon/Evening integers.
bool CallVisual(AActor& Actor, const TCHAR* Name, const FBoardTravelTurn& Conditions)
{
    UFunction* Function = Actor.FindFunction(FName(Name));
    if (!Function) return false;
    FStructOnScope Parameters(Function);
    for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
    {
        FProperty* P = *It;
        void* Value = P->ContainerPtrToValuePtr<void>(Parameters.GetStructMemory());
        if (P->GetFName() == TEXT("bIsNight"))
        {
            const auto* Bool = CastField<FBoolProperty>(P);
            if (!Bool) return false;
            Bool->SetPropertyValue(Value,Conditions.Phase == EBoardTimePhase::Evening);
        }
        else if (P->GetFName() == TEXT("TimePhase") || P->GetFName() == TEXT("Weather"))
        {
            const int64 Number = P->GetFName() == TEXT("TimePhase") ?
                static_cast<int64>(Conditions.Phase) : static_cast<int64>(Conditions.Weather);
            const auto* Enum = CastField<FEnumProperty>(P);
            const auto* Numeric = Enum ? Enum->GetUnderlyingProperty() : CastField<FNumericProperty>(P);
            if (!Numeric || !Numeric->IsInteger()) return false;
            Numeric->SetIntPropertyValue(Value,Number);
        }
        else return false; // Fail safely if the Blueprint API changes.
    }
    Actor.ProcessEvent(Function,Parameters.GetStructMemory());
    return true;
}
}

void UBoardRunSubsystem::ApplyConditions(UWorld& World, bool bBoard) const
{
    if (!IsInitialized()) return;
    // A deferred startup/refresh request must not retarget a committed turn back
    // to departure conditions while its presentation (or road walk) is active.
    const auto Conditions=bBoard && PendingArrival.IsSet() ? FBoardRunRules::GetTurn(PendingArrival.GetValue()) : GetConditions();
    World.GetSubsystem<UBoardVisualTransition>()->Request(Conditions, bBoard);
}

FString UBoardRunSubsystem::VisualTimeKey(UWorld& World, bool bBoard, const FBoardTravelTurn& Conditions)
{
    FString Key;
    const TCHAR* BoardPresets[] = {TEXT("BoardMorningPreset"), TEXT("BoardLunchPreset"),
        TEXT("BoardAfternoonPreset"), TEXT("BoardEveningPreset")};
    const int32 Phase = FMath::Clamp(static_cast<int32>(Conditions.Phase), 0, 3);
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        if (!It->FindFunction(TEXT("ApplyEnvironmentVisuals"))) continue;
        const FName Preset(bBoard ? BoardPresets[Phase] : Phase == 3 ? TEXT("NightPreset") : TEXT("DayPreset"));
        if (const FProperty* Property = It->GetClass()->FindPropertyByName(Preset))
        {
            FString PresetText;
            Property->ExportText_InContainer(0, PresetText, *It, nullptr, *It, PPF_None);
            Key += PresetText;
        }
        // The board backdrop has its own authored time artwork and brightness.
        const auto* Backdrop = FindFProperty<FBoolProperty>(It->GetClass(), TEXT("bUseBackdrop"));
        if (bBoard && Backdrop && Backdrop->GetPropertyValue_InContainer(*It))
            Key += FString::Printf(TEXT("/BackdropPhase=%d"), Phase);
    }
    return Key;
}

void UBoardRunSubsystem::ApplyVisualSnapshot(UWorld& World, bool bBoard, const FBoardTravelTurn& Conditions)
{
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        if (!It->FindFunction(TEXT("ApplyEnvironmentVisuals"))) continue;
        // ApplyBoardWeather reads the preview phase when updating the backdrop.
        if (auto* Phase = FindFProperty<FIntProperty>(It->GetClass(),TEXT("PreviewTimePhase")))
            Phase->SetPropertyValue_InContainer(*It,static_cast<int32>(Conditions.Phase));
        bool bApplied;
        if (bBoard)
        {
            bApplied = CallVisual(**It,TEXT("ApplyBoardLighting"),Conditions);
            bApplied &= CallVisual(**It,TEXT("ApplyBoardWeather"),Conditions);
            bApplied &= CallVisual(**It,TEXT("UpdateBoardBackdrop"),Conditions);
        }
        else bApplied = CallVisual(**It,TEXT("ApplyEnvironmentVisuals"),Conditions);
        if (!bApplied) UE_LOG(LogBoardRun,Warning,TEXT("Lighting API mismatch on %s."),*It->GetName());
    }
}

FBoardMoveQuote UBoardRunSubsystem::CommitMove(const FBoardNavigationNode& Node)
{
    if(!Rules || PendingMovement.IsSet() || State.Status!=EBoardRunStatus::InProgress
        || State.PendingRumorNodeID!=INDEX_NONE || State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || !RunGraph.Links.IsValidIndex(State.NodeID) || !RunGraph.Links[State.NodeID].ContainsByPredicate(
            [&](const auto& L){return L.Destination==Node.NodeID;})) return {};
    const auto Quote=GetMoveQuote(Node.Terrain); if(Quote.TimeCost<=0) return {};
    FBoardMovementRecord Record; const auto Turn=GetConditions();
    Record.Origin=State.NodeID; Record.Destination=Node.NodeID; Record.Terrain=Node.Terrain;
    Record.Weather=Turn.Weather; Record.Phase=Turn.Phase; Record.DepartureDay=Turn.TravelDay;
    Record.ElapsedBefore=State.ElapsedTimeUnits; Record.BaseTime=Quote.BaseTimeCost;
    Record.AuthoredBaseTime=Quote.AuthoredBaseTimeCost; Record.EquipmentReduction=Quote.EquipmentReduction;
    Record.EquipmentSnapshot=Quote.EquipmentSnapshot; Record.EquippedItemsSnapshot=Quote.EquippedItemsSnapshot; Record.EquipmentExplanation=Quote.EquipmentExplanation;
    Record.QuotedTime=Quote.TimeCost; Record.HungerPenalty=Quote.TimeCost-Quote.BaseTimeCost; Record.FoodSpent=Quote.FoodCost;
    PendingArrival=State;
    FBoardRunRules::Arrive(PendingArrival.GetValue(),*Rules,Node,Quote.TimeCost,Quote.FoodCost);
    if (PendingArrival->MovesCompleted == State.MovesCompleted) { PendingArrival.Reset(); return {}; }
    PendingMovement=Record;
    UE_LOG(LogBoardRun,Display,TEXT("Inventory commit: %d -> %d slots=[%s,%s] terrain=%d weather=%d phase=%d authored=%d reduction=%d adjusted=%d time=%d Food=%d. %s"),
        Record.Origin,Record.Destination,*UEnum::GetValueAsString(Record.EquippedItemsSnapshot.Slot1),*UEnum::GetValueAsString(Record.EquippedItemsSnapshot.Slot2),
        static_cast<int32>(Node.Terrain),static_cast<int32>(Turn.Weather),static_cast<int32>(Turn.Phase),
        Quote.AuthoredBaseTimeCost,Quote.EquipmentReduction,Quote.BaseTimeCost,Quote.TimeCost,Quote.FoodCost,*Quote.EquipmentExplanation);
    UE_LOG(LogBoardRun,Verbose,TEXT("Move %d -> %d: authored=%d reduction=%d adjusted=max(1,authored-reduction)=%d; required Food=%d; time=%d Food=%d. %s"),
        Record.Origin,Record.Destination,Quote.AuthoredBaseTimeCost,Quote.EquipmentReduction,Quote.BaseTimeCost,
        Node.Terrain==EBoardTerrain::Rest ? 0 : 3*Quote.BaseTimeCost,Quote.TimeCost,Quote.FoodCost,*Quote.EquipmentExplanation);
    return Quote;
}

bool UBoardRunSubsystem::EvaluateRecovery()
{
    // World boundary belongs here; pure rules cannot know which map is active.
    return Rules && !PendingMovement.IsSet() && GetWorld() && GetWorld()->GetAuthGameMode<ABoardNavigationGameMode>()
        && FBoardRunRules::TryOfferRecovery(State,RunGraph,*Rules);
}
bool UBoardRunSubsystem::CanAcceptRecovery() const { return Rules && FBoardRunRules::CanAcceptRecovery(State); }
bool UBoardRunSubsystem::ResolveRecovery(bool bAccept)
{
    return Rules && !PendingMovement.IsSet() && GetWorld() && GetWorld()->GetAuthGameMode<ABoardNavigationGameMode>()
        && FBoardRunRules::ResolveRecovery(State,*Rules,bAccept);
}
void UBoardRunSubsystem::RecordEncounterEntry()
{
    if(!Rules || !GetWorld() || !GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()
        || State.Status!=EBoardRunStatus::InProgress || State.EncounterNodeIDs.Contains(State.NodeID)) return;
    State.EncounterNodeIDs.Add(State.NodeID);
    FBoardRunEvent Event; Event.Type=EBoardRunEventType::EncounterEntered; Event.NodeID=State.NodeID;
    Event.SourceEventID=FString::Printf(TEXT("graveyard/%d"),State.NodeID);
    Event.ElapsedTimeUnits=State.ElapsedTimeUnits; Event.FoodAfter=State.Resources.Food;
    FBoardRunRules::RecordEvent(State,MoveTemp(Event));
}
