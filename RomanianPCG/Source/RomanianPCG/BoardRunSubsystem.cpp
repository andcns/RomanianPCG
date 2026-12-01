#include "BoardRunSubsystem.h"
#include "BoardAudioSettings.h"

#include "BoardNavigationSettings.h"
#include "Components/AudioComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/MeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "BoardRunRules.h"
#include "BoardNavigationController.h"
#include "BoardBiomeTravel.h"
#include "BoardVisualTransition.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "UObject/UObjectIterator.h"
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

// Usage: Board.Visuals Rain Evening | Board.Visuals Keep Noon | Board.Visuals Reset
// Overrides are visual only; the authoritative run weather/phase are unchanged.
static const auto VisualsCheatHandler = [](const TArray<FString>& Args, UWorld* World)
    {
        auto* Game=World ? World->GetGameInstance() : nullptr;
        auto* Run=Game ? Game->GetSubsystem<UBoardRunSubsystem>() : nullptr;
        if(!Run || !Run->IsInitialized()) { UE_LOG(LogBoardRun,Warning,TEXT("Board.Visuals requires an active run.")); return; }
        if(Args.Num()==1 && Args[0].Equals(TEXT("Reset"),ESearchCase::IgnoreCase))
        {
            Run->SetVisualCheat({}, {});
        }
        else
        {
            if(Args.Num()!=2)
            {
                UE_LOG(LogBoardRun,Display,TEXT("Usage: Board.Visuals Rain Evening | Board.Visuals Keep Noon | Board.Visuals Reset"));
                return;
            }
            auto Same=[](const FString& A,const TCHAR* B){return A.Equals(B,ESearchCase::IgnoreCase);};
            TOptional<EBoardWeather> Weather;
            TOptional<EBoardTimePhase> Phase;
            if(Same(Args[0],TEXT("Clear"))) Weather=EBoardWeather::Clear;
            else if(Same(Args[0],TEXT("Rain"))) Weather=EBoardWeather::Rain;
            else if(Same(Args[0],TEXT("Fog")) || Same(Args[0],TEXT("HeavyFog"))) Weather=EBoardWeather::HeavyFog;
            else if(!Same(Args[0],TEXT("Keep")) && !Same(Args[0],TEXT("Reset"))) { UE_LOG(LogBoardRun,Warning,TEXT("Unknown weather: %s"),*Args[0]); return; }
            if(Same(Args[1],TEXT("Morning"))) Phase=EBoardTimePhase::Morning;
            else if(Same(Args[1],TEXT("Noon"))) Phase=EBoardTimePhase::Noon;
            else if(Same(Args[1],TEXT("Afternoon"))) Phase=EBoardTimePhase::Afternoon;
            else if(Same(Args[1],TEXT("Evening"))) Phase=EBoardTimePhase::Evening;
            else if(!Same(Args[1],TEXT("Keep")) && !Same(Args[1],TEXT("Reset"))) { UE_LOG(LogBoardRun,Warning,TEXT("Unknown phase: %s"),*Args[1]); return; }
            const auto Previous=Run->GetVisualConditions(Run->GetConditions());
            if(Same(Args[0],TEXT("Keep"))) Weather=Previous.Weather;
            if(Same(Args[1],TEXT("Keep"))) Phase=Previous.Phase;
            Run->SetVisualCheat(Weather,Phase);
        }
        auto* Travel=Game->GetSubsystem<UBoardBiomeTravel>();
        // A direct graveyard PIE launch may not have the travel subsystem's
        // BoardState populated. The actual loaded world is the safer signal.
        const bool bBiomeWorld=World->GetMapName().Contains(TEXT("LVL_Biome_Graveyard"))
            || (World->GetAuthGameMode() && World->GetAuthGameMode()->IsA<AGraveyardTravelGameMode>());
        const bool bBoard=!bBiomeWorld && !(Travel && Travel->IsInGraveyard());
        const auto Preview=Run->GetVisualConditions(Run->GetConditions());
        UBoardRunSubsystem::ApplyVisualSnapshot(*World,bBoard,Preview);
        UE_LOG(LogBoardRun,Display,TEXT("%s visual preview: weather=%s phase=%s (gameplay clock and forecast unchanged)."),
            bBoard ? TEXT("Board") : TEXT("Biome"),*UEnum::GetValueAsString(Preview.Weather),*UEnum::GetValueAsString(Preview.Phase));
    };

static FAutoConsoleCommandWithWorldAndArgs BoardVisualsCommand(
    TEXT("Board.Visuals"),
    TEXT("Preview weather and phase on the board OR biome. Example: Board.Visuals Rain Evening. Reset clears both."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(VisualsCheatHandler));

static FAutoConsoleCommandWithWorldAndArgs BiomeVisualsCommand(
    TEXT("Biome.Visuals"),
    TEXT("Same visual-only preview as Board.Visuals, for use in the graveyard. Example: Biome.Visuals Fog Morning."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(VisualsCheatHandler));
#endif

UBoardRunSubsystem::UBoardRunSubsystem()
{
    static ConstructorHelpers::FObjectFinder<USoundWave> Menu(TEXT("/Game/RomanianPCG/Audio/Music/MenuMusic_GypsyFolk"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Song1(TEXT("/Game/RomanianPCG/Audio/Music/BGMusic_BalkanFolkRock1"));
    static ConstructorHelpers::FObjectFinder<USoundWave> Song2(TEXT("/Game/RomanianPCG/Audio/Music/BGMusic_BalkanFolkRock2"));
    MenuSong=Menu.Object;PlaySongA=Song1.Object;PlaySongB=Song2.Object;
}

void UBoardRunSubsystem::Deinitialize()
{
    if(MusicComponent) { MusicComponent->Stop(); MusicComponent->DestroyComponent();MusicComponent=nullptr; }
    Super::Deinitialize();
}

void UBoardRunSubsystem::EnsureMusic(const UObject* Context,bool bMenu)
{
    if(MusicComponent && MusicComponent->IsPlaying() && bMenuMusic==bMenu) return;
    if(!bMenu && PlaySongIndex==INDEX_NONE) PlaySongIndex=FMath::RandBool() ? 0 : 1;
    USoundWave* Track=bMenu ? MenuSong.Get() : (PlaySongIndex==0 ? PlaySongA.Get() : PlaySongB.Get());
    if(!Track || !Context)
    {
        UE_LOG(LogBoardRun,Warning,TEXT("Music missing: menu=%d track=%d context=%d"),bMenu,PlaySongIndex,Context!=nullptr);
        return;
    }
    if(MusicComponent) { MusicComponent->Stop();MusicComponent->DestroyComponent();MusicComponent=nullptr; }
    Track->bLooping=true;
    // Persist the currently selected gameplay song through Board <-> Graveyard.
    UBoardAudioSettings* Audio=GetGameInstance() ? GetGameInstance()->GetSubsystem<UBoardAudioSettings>() : nullptr;
    const float AuthoredVolume=bMenu ? .36f : .23f;
    const float UserVolume=Audio ? Audio->GetVolume(EBoardAudioCategory::Music) : 1.f;
    MusicComponent=UGameplayStatics::SpawnSound2D(Context,Track,AuthoredVolume*UserVolume,1.0f,0.0f,nullptr,true,false);
    if(MusicComponent)
    {
        bMenuMusic=bMenu;
        // The fade level is a separate multiplier. Keep it at 1 so a slider
        // returning to 100% restores the exact authored gain, not gain squared.
        MusicComponent->FadeIn(1.5f,1.f);
        if(Audio) Audio->RegisterComponent(MusicComponent,EBoardAudioCategory::Music,AuthoredVolume);
        UE_LOG(LogBoardRun,Display,TEXT("Music started: %s (%s)"),*Track->GetName(),bMenu ? TEXT("menu") : TEXT("gameplay"));
    }
    else UE_LOG(LogBoardRun,Warning,TEXT("SpawnSound2D failed for music %s"),*Track->GetName());
}

void UBoardRunSubsystem::PauseMusicForStudioIntro(bool bPaused)
{
    if(MusicComponent) MusicComponent->SetPaused(bPaused);
}

void UBoardRunSubsystem::SetInnMusic(bool bInside)
{
    if(!MusicComponent || bMenuMusic) return;
    MusicComponent->SetLowPassFilterEnabled(bInside);
    MusicComponent->SetLowPassFilterFrequency(bInside ? 1400.f : 20000.f);
    // The inn attenuation is a fade factor relative to the regular .27 music
    // gain; the user's slider is applied independently by BoardAudioSettings.
    constexpr float RegularVolume=.27f;
    constexpr float InnVolume=.07f;
    MusicComponent->AdjustVolume(.65f,bInside ? InnVolume/RegularVolume : 1.f);
}

void UBoardRunSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
#if UE_BUILD_SHIPPING
    if(GEngine) GEngine->bEnableOnScreenDebugMessages=false;
#endif
}

int32 UBoardRunSubsystem::GetOwnedItemCapacity() const { return FBoardRunRules::OwnedItemCapacity(State); }
FString UBoardRunSubsystem::GetPurchaseBlockReason(EBoardItem Item,EBoardItem ItemToReplace) const
{
    if(!Rules || PendingMovement.IsSet()) return TEXT("Wait for travel to finish.");
    const auto* Travel=GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if(Travel && (Travel->IsInGraveyard() || Travel->IsTravelTransitionActive())) return TEXT("Shop is available on the board.");
    return FBoardRunRules::PurchaseBlockReason(State,Item,ItemToReplace);
}
bool UBoardRunSubsystem::PurchaseItem(EBoardItem Item,EBoardItem ItemToReplace)
{
    return GetPurchaseBlockReason(Item,ItemToReplace).IsEmpty() && FBoardRunRules::TryPurchaseItem(State,Item,ItemToReplace);
}
void UBoardRunSubsystem::CloseVillagerShop() { State.VillagerShopNodeID=INDEX_NONE; }

// A small fixed food parcel at the inn. No inventory slot or free resource exchange.
bool UBoardRunSubsystem::PurchaseInnFood()
{
    constexpr int32 Price=3;
    constexpr int32 FoodParcel=6;
    const auto* Travel=GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if(!Rules || PendingMovement.IsSet() || (Travel && (Travel->IsInGraveyard() || Travel->IsTravelTransitionActive()))
        || State.Status!=EBoardRunStatus::InProgress || State.PendingRumorNodeID!=INDEX_NONE
        || State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || State.VillagerShopNodeID!=State.NodeID || State.ActiveLocalInnNodeID!=State.NodeID
        || State.Resources.Bani<Price || State.Resources.Food>MAX_int32-FoodParcel) return false;
    State.Resources.Bani-=Price;
    State.Resources.Food+=FoodParcel;
    FBoardRunEvent Event; Event.Type=EBoardRunEventType::ResourceAdjustment;
    Event.SourceEventID=FString::Printf(TEXT("inn-food/%d/%d"),State.NodeID,State.EventHistory.Num());
    Event.NodeID=State.NodeID; Event.Amount=FoodParcel; Event.BaniDelta=-Price;
    Event.ElapsedTimeUnits=State.ElapsedTimeUnits; Event.FoodAfter=State.Resources.Food;
    FBoardRunRules::RecordEvent(State,MoveTemp(Event));
    return true;
}

bool UBoardRunSubsystem::ResolveVillagerFoodOffer(bool bAccept)
{
    if (!IsInitialized() || PendingMovement.IsSet() || State.Status!=EBoardRunStatus::InProgress
        || State.VillagerFoodOfferNodeID!=State.NodeID || State.PendingRumorNodeID!=INDEX_NONE) return false;
    if (bAccept && State.Resources.Food<State.VillagerFoodOfferAmount) return false;
    const int32 Food=bAccept ? State.VillagerFoodOfferAmount : 0;
    const int32 Bani=bAccept ? State.VillagerBaniReward : 0;
    State.VillagerFoodOfferNodeID=INDEX_NONE;
    State.VillagerFoodOfferAmount=0;
    State.VillagerBaniReward=0;
    if (bAccept)
    {
        State.Resources.Food-=Food;
        State.Resources.Bani=static_cast<int32>(FMath::Min<int64>(MAX_int32,int64(State.Resources.Bani)+Bani));
        FBoardRunEvent Event;
        Event.Type=EBoardRunEventType::ResourceAdjustment;
        Event.SourceEventID=FString::Printf(TEXT("villager-food/%d"),State.NodeID);
        Event.NodeID=State.NodeID;Event.Amount=-Food;Event.BaniDelta=Bani;
        Event.ElapsedTimeUnits=State.ElapsedTimeUnits;Event.FoodAfter=State.Resources.Food;
        FBoardRunRules::RecordEvent(State,MoveTemp(Event));
    }
    return true;
}
bool UBoardRunSubsystem::DebugUnlockInventory()
{
#if UE_BUILD_SHIPPING
    return false;
#else
    const auto* Travel=GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if(!CanEditEquipment() || (Travel && Travel->IsTravelTransitionActive())) return false;
    State.OwnedItems.Reset();
    for(int32 I=1;I<=7;++I) State.OwnedItems.Add(static_cast<EBoardItem>(I));
    State.bDebugInventoryActive=true;
    return true;
#endif
}

bool UBoardRunSubsystem::CanEditEquipment() const
{
    const auto* Travel=GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    return (!Travel || !Travel->IsTravelTransitionActive()) && Rules && !PendingMovement.IsSet() && State.Status == EBoardRunStatus::InProgress
        && State.PendingRumorNodeID == INDEX_NONE && State.RecoveryOffer.Status != EBoardRecoveryOfferStatus::Pending;
}

bool UBoardRunSubsystem::HasEquipmentSwapAvailable() const
{
    return LastEquipmentSwapMove!=State.MovesCompleted;
}

EBoardItem UBoardRunSubsystem::GetEquippedItem(int32 Slot) const
{
    return Slot == 0 ? State.EquippedItems.Slot1 : Slot == 1 ? State.EquippedItems.Slot2 : EBoardItem::None;
}

bool UBoardRunSubsystem::EquipItem(int32 Slot, EBoardItem Item)
{
    if (!CanEditEquipment() || Slot < 0 || Slot > 1 || static_cast<uint8>(Item) > static_cast<uint8>(EBoardItem::Martisor)
        || (Item!=EBoardItem::None && !State.OwnedItems.Contains(Item)))
    {
        UE_LOG(LogBoardRun,Display,TEXT("Inventory rejected: slot=%d item=%d initialized=%d committed=%d status=%d pendingRumor=%d recovery=%d"),
            Slot,static_cast<int32>(Item),IsInitialized(),IsMovementCommitted(),static_cast<int32>(State.Status),State.PendingRumorNodeID,static_cast<int32>(State.RecoveryOffer.Status));
        return false;
    }
    // Re-selecting the identical slot is a harmless no-op, not another swap.
    if (GetEquippedItem(Slot)==Item) return true;
    if (!HasEquipmentSwapAvailable())
    {
        UE_LOG(LogBoardRun,Display,TEXT("Inventory rejected: one equipment swap already used on board move %d."),State.MovesCompleted);
        return false;
    }
    // Moving an already equipped item between slots empties its previous slot.
    EBoardItem& Target = Slot == 0 ? State.EquippedItems.Slot1 : State.EquippedItems.Slot2;
    EBoardItem& Other = Slot == 0 ? State.EquippedItems.Slot2 : State.EquippedItems.Slot1;
    Target = Item;
    if (Item != EBoardItem::None && Other == Item) Other = EBoardItem::None;
    LastEquipmentSwapMove=State.MovesCompleted;
    const auto Flags = State.GetTravelEquipment();
    UE_LOG(LogBoardRun,Display,TEXT("Inventory changed: slots=[%s,%s] Boots=%d Staff=%d Lantern=%d node=%d elapsed=%d Food=%d; swap used this move."),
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
    for(auto Item:Items) if(!State.OwnedItems.Contains(Item)) return false;
    // Developer override is atomic and intentionally bypasses the player swap allowance.
    State.EquippedItems.Slot1=Items.IsValidIndex(0) ? Items[0] : EBoardItem::None;
    State.EquippedItems.Slot2=Items.IsValidIndex(1) ? Items[1] : EBoardItem::None;
    return true;
#endif
}

int32 UBoardRunSubsystem::ChooseNewRunSeed()
{
    const auto* S=GetDefault<UBoardNavigationSettings>();
    FRandomStream Random; Random.GenerateNewSeed();int32 Seed=int32(Random.GetUnsignedInt() & MAX_int32);
    while(Seed==State.Seed || Seed==S->TutorialSeed) Seed=Seed==MAX_int32 ? 0 : Seed+1;
    return Seed;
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
    LastEquipmentSwapMove=INDEX_NONE;
    VisualCheatWeather.Reset();
    VisualCheatPhase.Reset();
    MarkedBlockedRoadLinks.Reset();
    RunGraph = Graph;
    PendingMovement.Reset();
    PendingArrival.Reset();
    for (const auto& N : Graph.Nodes)
        UE_LOG(LogBoardRun,Verbose,TEXT("Folklore generated seed=%d node=%d assignment=%d type=%d tags=%s Crossroads=%d present[S=%d I=%d M=%d]; activation evaluated only on committed arrival."),
            Seed,N.NodeID,N.FolklorePresence.AssignmentSeed,static_cast<int32>(N.NodeType),*N.EnvironmentalTags.ToStringSimple(),
            N.bAtCrossroads,N.FolklorePresence.bStrigoi,N.FolklorePresence.bIele,N.FolklorePresence.bMuma);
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
    // Runtime arrivals require a valid commitment. Replays/callback duplicates do nothing.
    if(!Rules || !PendingMovement.IsSet()) return;
    const int32 BeforeMoves=State.MovesCompleted,BeforeFood=State.Resources.Food;
    if(PendingMovement->Destination!=Node.NodeID) return;
    Cost=PendingMovement->QuotedTime; FoodCost=PendingMovement->FoodSpent;
    if (PendingArrival.IsSet())
    {
        State = MoveTemp(PendingArrival.GetValue());
        PendingArrival.Reset();
    }
    else FBoardRunRules::Arrive(State,*Rules,Node,Cost,FoodCost);
    if(State.MovesCompleted==BeforeMoves) return;
    auto Record=PendingMovement.GetValue(); PendingMovement.Reset();
    Record.TimeCharged=State.ElapsedTimeUnits-Record.ElapsedBefore;
    Record.FoodSpent=FMath::Min(BeforeFood,Record.FoodSpent);
    Record.ResolvedNodeID=State.NodeID;
    if(Record.FolkloreTimeCost>0) UE_LOG(LogBoardRun,Display,TEXT("Muma delay consumed once: move %d -> %d, hunger +%d then folklore +%d time; Food cost unchanged at %d."),
        Record.Origin,Record.Destination,Record.HungerPenalty,Record.FolkloreTimeCost,Record.FoodSpent);
    const auto* Lore=State.FolkloreHistory.FindByPredicate([&](const auto& R){return R.NodeID==Record.Destination;});
    // A visited node has no new folklore result. It also has no repeat supplies.
    const bool bFirstArrival=!State.MovementHistory.ContainsByPredicate([&](const auto& M){return M.Destination==Record.Destination;});
    Record.FolkloreFoodDelta=bFirstArrival && Lore ? Lore->FoodDelta : 0;
    Record.FoodReward=FMath::Max(0,Record.ArrivalFood.FoodDelta);
    if(!Record.ArrivalFood.Reason.IsEmpty()) UE_LOG(LogBoardRun,Display,TEXT("Arrival Food node=%d departure phase=%d travel Food=%d arrival delta=%d final Food=%d: %s"),
        Record.Destination,static_cast<int32>(Record.Phase),Record.FoodSpent,Record.ArrivalFood.FoodDelta,State.Resources.Food,*Record.ArrivalFood.Reason);
    if(bFirstArrival && Lore) UE_LOG(LogBoardRun,Display,TEXT("Folklore node=%d present[S=%d I=%d M=%d] active[S=%d I=%d M=%d] departure phase=%d weather=%d slots=[%s,%s]: %s"),
        Node.NodeID,Lore->Presence.bStrigoi,Lore->Presence.bIele,Lore->Presence.bMuma,
        Lore->bStrigoiActive,Lore->bIeleActive,Lore->bMumaActive,static_cast<int32>(Record.Phase),static_cast<int32>(Record.Weather),
        *UEnum::GetValueAsString(Record.EquippedItemsSnapshot.Slot1),*UEnum::GetValueAsString(Record.EquippedItemsSnapshot.Slot2),*Lore->Reason);
    FBoardRunRules::RecordMovement(State,Record);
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
bool UBoardRunSubsystem::ResolveRumor(bool bPay)
{
    if(!Rules || PendingMovement.IsSet()) return false;
    const int32 NodeID=State.PendingRumorNodeID;
    if(!FBoardRunRules::ResolveRumor(State,bPay)) return false;
    if(bPay && !State.PaidVillagerAdvice.ContainsByPredicate([&](const auto& A){return A.NodeID==NodeID;}))
    {
        auto Advice=FBoardRunRules::BuildVillagerAdvice(RunGraph,*Rules,State,NodeID);
        UE_LOG(LogBoardRun,Display,TEXT("Paid villager seed=%d origin=%d elapsed=%d FoodAfterPayment=%d target=%d moves=%d day=%d phase=%d weather=%d time=%d Food=%d complete=%d: %s"),
            Advice.Seed,NodeID,Advice.PurchaseElapsedTime,Advice.FoodAfterPayment,Advice.TargetNodeID,Advice.RouteNodeIDs.Num(),
            Advice.DepartureDay,static_cast<int32>(Advice.Phase),static_cast<int32>(Advice.Weather),Advice.Quote.TimeCost,Advice.Quote.FoodCost,
            Advice.bSearchComplete,*Advice.Text);
        State.PaidVillagerAdvice.Add(MoveTemp(Advice));
    }
    return true;
}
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

// The existing Blueprint applies DayPreset for all non-evening biome phases.
// Temporarily feed it phase-specific values, then restore the authored DayPreset.
// This keeps weather overrides and the Blueprint's material/light bindings intact.
static bool ApplyBiomePhaseVisuals(AActor& Actor, const FBoardTravelTurn& Conditions)
{
    if (Conditions.Phase == EBoardTimePhase::Noon || Conditions.Phase == EBoardTimePhase::Evening)
        return CallVisual(Actor, TEXT("ApplyEnvironmentVisuals"), Conditions);

    const auto* Day = CastField<FStructProperty>(Actor.GetClass()->FindPropertyByName(TEXT("DayPreset")));
    if (!Day || !Day->Struct) return CallVisual(Actor, TEXT("ApplyEnvironmentVisuals"), Conditions);

    void* Original = Day->ContainerPtrToValuePtr<void>(&Actor);
    FStructOnScope Backup(Day->Struct);
    Day->Struct->CopyScriptStruct(Backup.GetStructMemory(), Original);

    const bool bMorning = Conditions.Phase == EBoardTimePhase::Morning;
    const auto SetFloat = [&](const TCHAR* Name, double Value)
    {
        for (TFieldIterator<FProperty> It(Day->Struct); It; ++It)
            if (It->GetName().StartsWith(Name))
                if (auto* Numeric = CastField<FNumericProperty>(*It))
                    Numeric->SetFloatingPointPropertyValue(Numeric->ContainerPtrToValuePtr<void>(Original), Value);
    };
    const auto SetStruct = [&](const TCHAR* Name, const void* Value)
    {
        for (TFieldIterator<FProperty> It(Day->Struct); It; ++It)
            if (It->GetName().StartsWith(Name))
                if (const auto* Struct = CastField<FStructProperty>(*It))
                    Struct->Struct->CopyScriptStruct(Struct->ContainerPtrToValuePtr<void>(Original), Value);
    };

    // Unreal +X is east, +Y north. Directional-light forward vectors point
    // along the rays: east-origin morning => yaw 180; west-origin afternoon => yaw 0.
    // Negative pitch aims downward. Noon stays the authored high sun.
    const FRotator SunRotation(bMorning ? -25.0 : -32.0, bMorning ? 180.0 : 0.0, 0.0);
    const FLinearColor SunColor = bMorning
        ? FLinearColor(1.0f, 0.86f, 0.74f, 1.0f)
        : FLinearColor(1.0f, 0.61f, 0.34f, 1.0f);
    SetStruct(TEXT("DirectionalRotation"), &SunRotation);
    SetStruct(TEXT("DirectionalColor"), &SunColor);
    SetFloat(TEXT("DirectionalIntensity"), bMorning ? 3.7 : 4.4);
    SetFloat(TEXT("SkyLightIntensity"), bMorning ? 0.9 : 1.05);
    SetFloat(TEXT("ExposureCompensation"), bMorning ? -0.05 : 0.05);
    if (!bMorning)
    {
        auto* Sunset = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/RomanianPCG/Materials/MI_StylizedSky_Afternoon.MI_StylizedSky_Afternoon"));
        for (TFieldIterator<FProperty> It(Day->Struct); It; ++It)
            if (It->GetName().StartsWith(TEXT("SkyMaterial")))
            {
                if (auto* Soft=CastField<FSoftObjectProperty>(*It))
                    if(Sunset) Soft->SetPropertyValue(Soft->ContainerPtrToValuePtr<void>(Original),FSoftObjectPtr(Sunset));
                if (auto* Hard=CastField<FObjectPropertyBase>(*It))
                    if(Sunset) Hard->SetObjectPropertyValue(Hard->ContainerPtrToValuePtr<void>(Original),Sunset);
            }
    }

    const bool bApplied = CallVisual(Actor, TEXT("ApplyEnvironmentVisuals"), Conditions);
    Day->Struct->CopyScriptStruct(Original, Backup.GetStructMemory());
    return bApplied;
}

void UBoardRunSubsystem::SetVisualCheat(TOptional<EBoardWeather> Weather,TOptional<EBoardTimePhase> Phase)
{
#if !UE_BUILD_SHIPPING
    VisualCheatWeather=Weather;
    VisualCheatPhase=Phase;
#endif
}

FBoardTravelTurn UBoardRunSubsystem::GetVisualConditions(const FBoardTravelTurn& Authored) const
{
    FBoardTravelTurn Visual=Authored;
#if !UE_BUILD_SHIPPING
    if(VisualCheatWeather.IsSet()) Visual.Weather=VisualCheatWeather.GetValue();
    if(VisualCheatPhase.IsSet()) Visual.Phase=VisualCheatPhase.GetValue();
#endif
    return Visual;
}

void UBoardRunSubsystem::ApplyConditions(UWorld& World, bool bBoard) const
{
    if (!IsInitialized()) return;
    // A deferred startup/refresh request must not retarget a committed turn back
    // to departure conditions while its presentation (or road walk) is active.
    const auto Conditions=bBoard && PendingArrival.IsSet() ? FBoardRunRules::GetTurn(PendingArrival.GetValue()) : GetConditions();
    World.GetSubsystem<UBoardVisualTransition>()->Request(GetVisualConditions(Conditions), bBoard);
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
        if (!bBoard) Key += FString::Printf(TEXT("/BiomePhase=%d"), Phase);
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

void UBoardRunSubsystem::ApplyVisualSnapshot(UWorld& World, bool bBoard, const FBoardTravelTurn& AuthoredConditions)
{
    // Also cover pending iris snapshots initiated before a visual cheat was entered.
    UGameInstance* Game=World.GetGameInstance();
    const UBoardRunSubsystem* Run=Game ? Game->GetSubsystem<UBoardRunSubsystem>() : nullptr;
    const FBoardTravelTurn Conditions=Run ? Run->GetVisualConditions(AuthoredConditions) : AuthoredConditions;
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
        else bApplied = ApplyBiomePhaseVisuals(**It,Conditions);
        if (!bApplied) UE_LOG(LogBoardRun,Warning,TEXT("Lighting API mismatch on %s."),*It->GetName());
    }

    // Only the Graveyard generator's path ISMs receive the matte atlas copy.
    // The original Kenney atlas instance remains assigned to all other meshes.
    if(!bBoard)
        if(UMaterialInterface* MattePath=LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/RomanianPCG/Biomes/Graveyard/MI_GraveyardPath_Matte.MI_GraveyardPath_Matte")))
            for(TActorIterator<AActor> It(&World);It;++It)
            {
                TArray<UInstancedStaticMeshComponent*> Instances;
                It->GetComponents<UInstancedStaticMeshComponent>(Instances);
                for(UInstancedStaticMeshComponent* Component:Instances)
                {
                    const FString ComponentName=Component->GetName();
                    if(!ComponentName.StartsWith(TEXT("PathStraight")) &&
                       !ComponentName.StartsWith(TEXT("PathCurve")) &&
                       !ComponentName.StartsWith(TEXT("PathJunction"))) continue;
                    if(UMaterialInterface* Current=Component->GetMaterial(0))
                        if(Current->GetName()==TEXT("colormap1")) Component->SetMaterial(0,MattePath);
                }
            }

    // A restrained coloured skylight supplies diffuse light inside cast shadows.
    // The old evening clamp (0.32) and nearly black-blue tint crushed detail.
    // Keep the same palette on the board and in the graveyard, while leaving
    // the directional light and authored weather presets in charge of mood.
    FLinearColor BounceTint(.92f,.96f,1.0f);
    float MinimumFill=.72f;
    switch(Conditions.Phase)
    {
        case EBoardTimePhase::Morning:
            BounceTint=bBoard ? FLinearColor(1.0f,.89f,.78f) : FLinearColor(1.0f,.94f,.87f); MinimumFill=.86f; break;
        case EBoardTimePhase::Afternoon:
            BounceTint=FLinearColor(.88f,.83f,.94f); MinimumFill=bBoard ? .90f : 1.30f; break;
        case EBoardTimePhase::Evening:
            BounceTint=bBoard ? FLinearColor(.78f,.84f,.96f) : FLinearColor(.84f,.87f,.92f); MinimumFill=bBoard ? .62f : 1.18f; break;
        default: break;
    }
    for(TActorIterator<ASkyLight> It(&World);It;++It)
        if(USkyLightComponent* Sky=It->GetLightComponent())
        {
            Sky->SetLightColor(BounceTint);
            Sky->SetIntensity(bBoard && Conditions.Phase==EBoardTimePhase::Noon
                ? FMath::Min(Sky->Intensity,.75f)
                : bBoard && Conditions.Phase==EBoardTimePhase::Evening
                    ? FMath::Min(Sky->Intensity,.66f)
                    : FMath::Max(Sky->Intensity,MinimumFill));
        }

    // Lift only the dark tonal range. This also works with Lumen/GI disabled;
    // black shadow pixels receive a tiny coloured offset instead of staying black.
    FVector4 ShadowOffset(.015f,.017f,.019f,0.f);
    FVector4 ShadowGain(1.f,1.f,1.f,1.f);
    switch(Conditions.Phase)
    {
        case EBoardTimePhase::Morning:
            ShadowOffset=FVector4(.023f,.020f,.016f,0.f);
            ShadowGain=FVector4(1.03f,1.0f,.98f,1.f); break;
        case EBoardTimePhase::Afternoon:
            ShadowOffset=bBoard ? FVector4(.027f,.024f,.032f,0.f) : FVector4(.050f,.042f,.055f,0.f);
            ShadowGain=FVector4(1.0f,.99f,1.025f,1.f); break;
        case EBoardTimePhase::Evening:
            ShadowOffset=bBoard ? FVector4(.029f,.032f,.038f,0.f) : FVector4(.027f,.030f,.036f,0.f);
            ShadowGain=FVector4(.99f,1.0f,1.025f,1.f); break;
        default: break;
    }
    for(TActorIterator<APostProcessVolume> It(&World);It;++It)
    {
        It->Settings.bOverride_ColorOffsetShadows=true;
        It->Settings.ColorOffsetShadows=ShadowOffset;
        It->Settings.bOverride_ColorGainShadows=true;
        It->Settings.ColorGainShadows=ShadowGain;
        // The board's authored evening preset remains too luminous, especially in rain.
        // Darken the whole image via exposure while preserving the phase's shadow tint.
        if(bBoard && Conditions.Phase==EBoardTimePhase::Evening)
        {
            It->Settings.bOverride_AutoExposureBias=true;
            It->Settings.AutoExposureBias=FMath::Min(It->Settings.AutoExposureBias,
                Conditions.Weather==EBoardWeather::Rain ? -.65f : -.50f);
        }
        // Raise detail within the shadowed tonal range without making every surface
        // receive more flat ambient light. Keep the board's grading untouched.
        if(!bBoard)
        {
            It->Settings.bOverride_ColorGammaShadows=true;
            It->Settings.ColorGammaShadows=Conditions.Phase==EBoardTimePhase::Evening
                ? FVector4(1.045f,1.045f,1.04f,1.f) : FVector4(1.f,1.f,1.f,1.f);
        }
    }
    // The board uses cascaded shadow maps, not virtual shadow maps. At wide zoom,
    // small shadow casters can be rejected by the renderer's screen-radius cutoff.
    if(bBoard)
        if(IConsoleVariable* Radius=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.RadiusThreshold")))
            Radius->Set(0.005f,ECVF_SetByCode);

    // Respect both mobility paths: stationary lights use a separate CSM cutoff.
    // A zoomed-out board camera can otherwise leave the authored shadow range.
    for(TActorIterator<ADirectionalLight> It(&World);It;++It)
        if(UDirectionalLightComponent* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
        {
            const float Distance=bBoard ? 32000.f : 14000.f;
            Sun->SetDynamicShadowDistanceMovableLight(FMath::Max(Sun->DynamicShadowDistanceMovableLight,Distance));
            Sun->SetDynamicShadowDistanceStationaryLight(FMath::Max(Sun->DynamicShadowDistanceStationaryLight,Distance));
            if(bBoard && Conditions.Phase==EBoardTimePhase::Noon)
                Sun->SetIntensity(FMath::Min(Sun->Intensity,2.8f));
        }

    if (Conditions.Phase == EBoardTimePhase::Evening || (bBoard && Conditions.Phase == EBoardTimePhase::Afternoon))
        for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
            if (UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>())
            {
                if (Conditions.Phase==EBoardTimePhase::Evening)
                {
                    Sun->SetLightColor(FLinearColor(.87f,.90f,.96f));
                    Sun->SetIntensity(FMath::Min(Sun->Intensity,bBoard ? 0.48f : 2.7f));
                }
                else Sun->SetLightColor(FLinearColor(1.f,.81f,.68f));
            }

    // Consistent shadow-free bounce across biome phases; the authored sun
    // remains the primary directional light and sole shadow caster.
    static const FName BiomeFillTag(TEXT("BoardBiomeEveningFill"));
    ADirectionalLight* BiomeFill=nullptr;
    for(TActorIterator<ADirectionalLight> It(&World);It;++It)
        if(It->ActorHasTag(BiomeFillTag)) { BiomeFill=*It; break; }
    if(!bBoard)
    {
        if(!BiomeFill)
        {
            BiomeFill=World.SpawnActor<ADirectionalLight>();
            if(BiomeFill) BiomeFill->Tags.Add(BiomeFillTag);
        }
        for(TActorIterator<ADirectionalLight> It(&World);It;++It)
            if(!It->ActorHasTag(BiomeFillTag))
                if(UDirectionalLightComponent* Sun=It->FindComponentByClass<UDirectionalLightComponent>())
                    Sun->SetForwardShadingPriority(1);
        if(BiomeFill)
            if(UDirectionalLightComponent* Fill=BiomeFill->FindComponentByClass<UDirectionalLightComponent>())
            {
                Fill->SetMobility(EComponentMobility::Movable);
                Fill->SetForwardShadingPriority(0);
                Fill->SetCastShadows(false);
                FLinearColor Tint(1.f,1.f,.97f);
                float Strength=.35f;
                switch(Conditions.Phase)
                {
                    case EBoardTimePhase::Morning:
                        Tint=FLinearColor(1.f,.93f,.86f); Strength=.50f; break;
                    case EBoardTimePhase::Afternoon:
                        Tint=FLinearColor(.95f,.89f,.91f); Strength=.68f; break;
                    case EBoardTimePhase::Evening:
                        Tint=FLinearColor(.94f,.91f,.86f); Strength=.85f; break;
                    default: break;
                }
                Fill->SetLightColor(Tint);
                Fill->SetIntensity(Strength);
                BiomeFill->SetActorRotation(FRotator(-62.f,90.f,0.f));
            }
    }
    else if(BiomeFill) BiomeFill->Destroy();

    // Cool evening haze softens the landscape without adding a separate blue light.
    // The existing Blueprint remains authoritative for non-evening weather/fog.
    if (bBoard && Conditions.Phase == EBoardTimePhase::Evening)
        for (TActorIterator<AExponentialHeightFog> It(&World); It; ++It)
            if (UExponentialHeightFogComponent* Fog = It->GetComponent())
            {
                Fog->SetFogInscatteringColor(FLinearColor(0.065f, 0.070f, 0.095f));
                Fog->SetFogDensity(FMath::Max(Fog->FogDensity, 0.012f));
            }

    if(!bBoard)
    {
        // The older biome Blueprint can ignore the DayPreset's sky material field.
        // Apply the authored material to the actual stylised sky mesh after its call.
        const TCHAR* SkyName = Conditions.Weather != EBoardWeather::Clear
            ? (Conditions.Phase==EBoardTimePhase::Evening ? TEXT("MI_StylizedSky_Overcast_Night") : TEXT("MI_StylizedSky_Overcast"))
            : Conditions.Phase==EBoardTimePhase::Evening ? TEXT("MI_StylizedSky_Night")
            : Conditions.Phase==EBoardTimePhase::Afternoon ? TEXT("MI_StylizedSky_Afternoon")
            : TEXT("MI_StylizedSky_Day");
        const FString AssetPath=FString::Printf(TEXT("/Game/RomanianPCG/Materials/%s.%s"),SkyName,SkyName);
        if(UMaterialInterface* SkyMaterial=LoadObject<UMaterialInterface>(nullptr,*AssetPath))
            for(TActorIterator<AActor> It(&World);It;++It)
            {
                TArray<UMeshComponent*> Meshes;
                It->GetComponents<UMeshComponent>(Meshes);
                for(UMeshComponent* Mesh:Meshes)
                    for(int32 Slot=0;Mesh && Slot<Mesh->GetNumMaterials();++Slot)
                        if(UMaterialInterface* Current=Mesh->GetMaterial(Slot))
                            if(Current->GetName().Contains(TEXT("StylizedSky")))
                                if(Current!=SkyMaterial) Mesh->SetMaterial(Slot,SkyMaterial);
            }
    }
    // Niagara sprite renderers are not mesh material slots (GetNumMaterials is zero).
    // Select authored material-instance presets on the actual renderer, separately
    // for board and biome. These eight MIs expose independent RainOpacity and
    // RainBrightness scalars editable in the Content Browser.
    const TCHAR* PhaseName = TEXT("Morning");
    switch(Conditions.Phase)
    {
        case EBoardTimePhase::Noon: PhaseName=TEXT("Noon"); break;
        case EBoardTimePhase::Afternoon: PhaseName=TEXT("Afternoon"); break;
        case EBoardTimePhase::Evening: PhaseName=TEXT("Evening"); break;
        default: break;
    }
    const FString PresetName = FString::Printf(TEXT("MI_RainStreak_%s_%s"),
        bBoard ? TEXT("Board") : TEXT("Biome"),PhaseName);
    const FString PresetPath = FString::Printf(
        TEXT("/Game/RomanianPCG/Materials/%s.%s"),*PresetName,*PresetName);
    UMaterialInterface* RainPreset = LoadObject<UMaterialInterface>(nullptr,*PresetPath);
    if(RainPreset)
    {
        for(TObjectIterator<UNiagaraComponent> It;It;++It)
        {
            UNiagaraComponent* Rain=*It;
            if(!Rain || Rain->GetWorld()!=&World || !Rain->GetAsset()
                || !Rain->GetAsset()->GetName().Contains(TEXT("Rain"))) continue;
            bool bNeedsRefresh=false;
            for(const FNiagaraEmitterHandle& Handle:Rain->GetAsset()->GetEmitterHandles())
            {
                const FVersionedNiagaraEmitterData* Data=Handle.GetEmitterData();
                if(!Data) continue;
                for(UNiagaraRendererProperties* Renderer:Data->GetRenderers())
                {
                    UNiagaraSpriteRendererProperties* Sprite=Cast<UNiagaraSpriteRendererProperties>(Renderer);
                    if(!Sprite) continue;
                    // FaceCamera is explicit even if an emitter has SpriteFacing data.
                    if(Sprite->FacingMode!=ENiagaraSpriteFacingMode::FaceCamera)
                    {
                        Sprite->FacingMode=ENiagaraSpriteFacingMode::FaceCamera;
                        bNeedsRefresh=true;
                    }
                    if(Sprite->Material!=RainPreset)
                    {
                        Sprite->Material=RainPreset;
                        bNeedsRefresh=true;
                    }
                }
            }
            if(bNeedsRefresh) Rain->ReinitializeSystem();
        }
    }

    // Weather may advance through several authored days before this snapshot.
    // Enforce the final committed weather after renderer refreshes: Niagara
    // reinitialisation can otherwise leave rain emitting in clear/fog weather.
    const bool bShouldRain = Conditions.Weather == EBoardWeather::Rain;
    for (TObjectIterator<UNiagaraComponent> It; It; ++It)
    {
        UNiagaraComponent* Rain = *It;
        if (!Rain || Rain->GetWorld() != &World || !Rain->GetAsset()
            || !Rain->GetAsset()->GetName().Contains(TEXT("Rain"))) continue;
        if (!bShouldRain)
            Rain->DeactivateImmediate(); // Clear already spawned streaks, too.
        else if (!Rain->IsActive())
            Rain->Activate(true);
    }
}

FBoardMoveQuote UBoardRunSubsystem::CommitMove(const FBoardNavigationNode& Node)
{
    if(!Rules || PendingMovement.IsSet() || State.Status!=EBoardRunStatus::InProgress
        || State.PendingRumorNodeID!=INDEX_NONE || State.VillagerShopNodeID!=INDEX_NONE || State.RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || !RunGraph.Links.IsValidIndex(State.NodeID) || !RunGraph.Links[State.NodeID].ContainsByPredicate(
            [&](const auto& L){return L.Destination==Node.NodeID;})) return {};
    if (!RunGraph.Nodes.IsValidIndex(Node.NodeID)) return {};
    const auto& Destination=RunGraph.Nodes[Node.NodeID]; // Ignore caller-supplied mutable metadata.
    const auto Quote=GetMoveQuote(Destination.Terrain); if(Quote.TimeCost<=0) return {};
    const auto Turn=GetConditions();
    PendingArrival=State;
    const auto Record=FBoardRunRules::ProjectMove(PendingArrival.GetValue(),*Rules,Destination,true);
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
void UBoardRunSubsystem::RestoreFolklore(FBoardNavigationGraph& Graph) const
{
    for (auto& N : Graph.Nodes)
    {
        if (RunGraph.Nodes.IsValidIndex(N.NodeID))
        {
            N.EnvironmentalTags=RunGraph.Nodes[N.NodeID].EnvironmentalTags;
            N.bBeforeCrossroads=RunGraph.Nodes[N.NodeID].bBeforeCrossroads;
            N.bAtCrossroads=RunGraph.Nodes[N.NodeID].bAtCrossroads;
        }
        if (const auto* P=State.FolkloreAssignments.FindByPredicate([&](const auto& F){return F.NodeID==N.NodeID;}))
            N.FolklorePresence=*P;
    }
}

void UBoardRunSubsystem::RecordEncounterEntry()
{
    if(!Rules || !GetWorld() || !GetWorld()->GetAuthGameMode<AGraveyardTravelGameMode>()
        || State.Status!=EBoardRunStatus::InProgress || State.EncounterNodeIDs.Contains(State.NodeID)) return;
    FBoardRunRules::RecordEncounterEntry(State);
}
