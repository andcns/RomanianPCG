#include "BoardBiomeTravel.h"
#include "BoardRunRules.h"
#include "BoardRunSubsystem.h"
#include "BoardNavigationController.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/TriggerBox.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogBoardBiomeTravel, Log, All);

namespace
{
const FName BoardMap(TEXT("/Game/TopDown/Lvl_TopDown"));
const FName GraveyardMap(TEXT("/Game/RomanianPCG/Maps/LVL_Biome_Graveyard"));

AActor* FindGraveyardGenerator(UWorld& World)
{
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        if (It->FindFunction(TEXT("RegenerateTerrain")) && FindFProperty<FIntProperty>(It->GetClass(), TEXT("Seed")))
        {
            return *It;
        }
    }
    return nullptr;
}

bool FindEntranceFloor(UWorld& World, const APlayerStart& Entrance,
    const UCapsuleComponent& Capsule, FVector& SpawnLocation)
{
    const FVector Forward = FRotator(0, Entrance.GetActorRotation().Yaw, 0).Vector();
    const FVector Start = Entrance.GetActorLocation();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(),
        Capsule.GetScaledCapsuleHalfHeight());
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(GraveyardEntrance), false);

    // Probe along the entrance road when the authored start is just beyond a terrain edge.
    for (int32 Step = 0; Step <= 20; ++Step)
    {
        const FVector Probe = Start + Forward * (Step * 60.0);
        FHitResult Floor;
        if (World.SweepSingleByChannel(Floor, Probe + FVector(0, 0, 220), Probe - FVector(0, 0, 350),
            FQuat::Identity, ECC_Pawn, Shape, Query)
            && !Floor.bStartPenetrating && Floor.ImpactNormal.Z >= 0.7)
        {
            SpawnLocation = Floor.Location + FVector(0, 0, 2);
            return true;
        }
    }
    return false;
}
const USceneComponent* FindLandmark(const AActor& Generator, FName Tag)
{
    const USceneComponent* Found = nullptr;
    TInlineComponentArray<USceneComponent*> Components;
    Generator.GetComponents(Components);
    for (const USceneComponent* Component : Components)
    {
        if (Component->ComponentHasTag(Tag))
        {
            if (Found)
            {
                return nullptr;
            }
            Found = Component;
        }
    }
    return Found;
}
}

bool UBoardBiomeTravel::EnterGraveyard(UWorld& World, const FBoardReturnState& State)
{
    if (BoardState.IsSet())
    {
        return false;
    }
    const UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run->IsInitialized() || Run->GetState().Status != EBoardRunStatus::InProgress
        || Run->IsMovementCommitted() || Run->GetState().PendingRumorNodeID!=INDEX_NONE
        || Run->GetState().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || Run->GetState().Seed != State.Seed || Run->GetState().NodeID != State.NodeID) return false;
    GraveyardSeed = FBoardRunRules::EncounterSeed(State.Seed, State.NodeID);
    BoardState = State;

    const FString Options = FString::Printf(TEXT("game=%s"), *AGraveyardTravelGameMode::StaticClass()->GetPathName());
    UGameplayStatics::OpenLevel(&World, GraveyardMap, true, Options);
    return true;
}

void UBoardBiomeTravel::ReturnToBoard(UWorld& World)
{
    if (IsInGraveyard())
    {
        bReturning = true;
        UGameplayStatics::OpenLevel(&World, BoardMap);
    }
}

const FBoardReturnState* UBoardBiomeTravel::GetBoardReturn() const
{
    return bReturning && BoardState.IsSet() ? &BoardState.GetValue() : nullptr;
}

void UBoardBiomeTravel::CompleteBoardReturn()
{
    BoardState.Reset();
    bReturning = false;
}

AGraveyardTravelGameMode::AGraveyardTravelGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> GraveyardPawn(
        TEXT("/Game/RomanianPCG/Biomes/Graveyard/BP_GraveyardPreviewCharacter"));
    DefaultPawnClass = GraveyardPawn.Class;
    HUDClass = ABoardNavigationHUD::StaticClass();
}

void AGraveyardTravelGameMode::StartPlay()
{
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->RecordEncounterEntry();
    Super::StartPlay();
    GetWorldTimerManager().SetTimerForNextTick(this, &AGraveyardTravelGameMode::PrepareEncounter);
}

void AGraveyardTravelGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    const UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if (!Travel || !Travel->IsInGraveyard())
    {
        Super::HandleStartingNewPlayer_Implementation(NewPlayer);
    }
    // Encounter players are spawned after the seeded terrain and floor are ready.
}

void AGraveyardTravelGameMode::PrepareEncounter()
{
    UBoardBiomeTravel* Travel = GetGameInstance()->GetSubsystem<UBoardBiomeTravel>();
    if (!Travel || !Travel->IsInGraveyard())
    {
        return;
    }

    AActor* Generator = FindGraveyardGenerator(*GetWorld());
    if (Generator)
    {
        const auto* SeedProperty = FindFProperty<FIntProperty>(Generator->GetClass(), TEXT("Seed"));
        SeedProperty->SetPropertyValue_InContainer(Generator, Travel->GetGraveyardSeed());
        Generator->ProcessEvent(Generator->FindFunction(TEXT("RegenerateTerrain")), nullptr);
    }
    const auto* SpawnProperty = Generator
        ? FindFProperty<FObjectPropertyBase>(Generator->GetClass(), TEXT("PreviewPlayerStart")) : nullptr;
    const APlayerStart* Entrance = SpawnProperty
        ? Cast<APlayerStart>(SpawnProperty->GetObjectPropertyValue_InContainer(Generator)) : nullptr;
    const USceneComponent* Exit = Generator ? FindLandmark(*Generator, TEXT("Biome.Landmark.Exit")) : nullptr;
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    const UClass* PawnClass = Player ? GetDefaultPawnClassForController(Player) : nullptr;
    const ACharacter* PawnDefaults = PawnClass ? PawnClass->GetDefaultObject<ACharacter>() : nullptr;
    if (!Entrance || !Exit || !Player || !PawnDefaults)
    {
        UE_LOG(LogBoardBiomeTravel, Error, TEXT("Graveyard travel could not find its generator, entrance, exit or player."));
        Travel->ReturnToBoard(*GetWorld());
        return;
    }

    const UCapsuleComponent* Capsule = PawnDefaults->GetCapsuleComponent();
    FVector SpawnLocation;
    if (!Capsule || !FindEntranceFloor(*GetWorld(), *Entrance, *Capsule, SpawnLocation))
    {
        UE_LOG(LogBoardBiomeTravel, Error, TEXT("No walkable entrance floor for graveyard seed %d."), Travel->GetGraveyardSeed());
        Travel->ReturnToBoard(*GetWorld());
        return;
    }

    const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const FRotator EntranceRotation = Entrance->GetActorRotation();
    RestartPlayerAtTransform(Player, FTransform(FRotator(0, EntranceRotation.Yaw, 0), SpawnLocation));
    APawn* Walker = Player->GetPawn();
    if (!Walker)
    {
        UE_LOG(LogBoardBiomeTravel, Error, TEXT("Could not spawn the player at the graveyard entrance."));
        Travel->ReturnToBoard(*GetWorld());
        return;
    }
    Player->SetControlRotation(EntranceRotation);
    Player->bShowMouseCursor = false;
    Player->SetInputMode(FInputModeGameOnly());

    // The authored rain BeginPlay runs before this deliberately delayed pawn spawn.
    // Reuse its original snap-to-player + 800 cm offset, rather than replacing weather.
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (UFunction* Attach = It->FindFunction(TEXT("AttachToPlayer")))
        {
            It->ProcessEvent(Attach, nullptr);
        }
    }

    const FVector ExitCenter = Exit->GetComponentLocation() + FVector(0, 0, HalfHeight);
    ATriggerBox* ExitTrigger = GetWorld()->SpawnActor<ATriggerBox>(ExitCenter, Exit->GetComponentRotation());
    if (ExitTrigger)
    {
        UBoxComponent* Box = CastChecked<UBoxComponent>(ExitTrigger->GetCollisionComponent());
        Box->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
        Box->SetBoxExtent(FVector(170, 170, 45));
        ExitTrigger->Tags.Add(TEXT("Graveyard.EncounterExit"));
        ExitTrigger->OnActorBeginOverlap.AddDynamic(this, &AGraveyardTravelGameMode::OnExitEntered);
    }
    else
    {
        UE_LOG(LogBoardBiomeTravel, Error, TEXT("Graveyard travel could not create the exit trigger."));
        Travel->ReturnToBoard(*GetWorld());
        return;
    }
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->ApplyConditions(*GetWorld(), false);
    UE_LOG(LogBoardBiomeTravel, Display, TEXT("Graveyard generated for seed %d. Entrance %s, grounded spawn %s."),
        Travel->GetGraveyardSeed(), *Entrance->GetActorLocation().ToCompactString(),
        *Walker->GetActorLocation().ToCompactString());
}

void AGraveyardTravelGameMode::OnExitEntered(AActor* Trigger, AActor* OtherActor)
{
    const APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (Player && OtherActor == Player->GetPawn() && CanExitGraveyard())
    {
        GetGameInstance()->GetSubsystem<UBoardBiomeTravel>()->ReturnToBoard(*GetWorld());
    }
}
