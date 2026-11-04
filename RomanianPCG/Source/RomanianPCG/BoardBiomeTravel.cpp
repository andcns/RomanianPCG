#include "BoardBiomeTravel.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/TriggerBox.h"
#include "EngineUtils.h"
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
    if (!bSeedStreamInitialized)
    {
        BiomeSeeds.GenerateNewSeed();
        bSeedStreamInitialized = true;
    }
    GraveyardSeed = static_cast<int32>(BiomeSeeds.GetUnsignedInt() & MAX_int32);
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
}

void AGraveyardTravelGameMode::StartPlay()
{
    Super::StartPlay();
    GetWorldTimerManager().SetTimerForNextTick(this, &AGraveyardTravelGameMode::PrepareEncounter);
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
    APawn* Walker = Player ? Player->GetPawn() : nullptr;
    if (!Entrance || !Exit || !Walker)
    {
        UE_LOG(LogBoardBiomeTravel, Error, TEXT("Graveyard travel could not find its generator, entrance, exit or player."));
        Travel->ReturnToBoard(*GetWorld());
        return;
    }

    const UCapsuleComponent* Capsule = Walker->FindComponentByClass<UCapsuleComponent>();
    const double HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0;
    const FRotator EntranceRotation = Entrance->GetActorRotation();
    Walker->SetActorLocationAndRotation(Entrance->GetActorLocation(), EntranceRotation,
        false, nullptr, ETeleportType::TeleportPhysics);
    Player->SetControlRotation(EntranceRotation);
    Player->bShowMouseCursor = false;
    Player->SetInputMode(FInputModeGameOnly());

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
    UE_LOG(LogBoardBiomeTravel, Display, TEXT("Graveyard generated for seed %d. Entrance %s, pawn %s."),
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
