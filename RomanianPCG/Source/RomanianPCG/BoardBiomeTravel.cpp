#include "BoardBiomeTravel.h"
#include "BoardPauseMenu.h"
#include "BoardRunRules.h"
#include "BoardRunSubsystem.h"
#include "BoardSfxBank.h"
#include "GraveyardBellTowerBlockout.h"
#include "GraveyardVisualTuning.h"
#include "TravellerLocomotionComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraActor.h"
#include "GameFramework/SpringArmComponent.h"
#include "Sound/SoundBase.h"
#include "BoardNavigationController.h"
#include "BoardVisualTransition.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TriggerBox.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWidget.h"

DEFINE_LOG_CATEGORY_STATIC(LogBoardBiomeTravel, Log, All);

namespace
{
const FName BoardMap(TEXT("/Game/TopDown/Lvl_TopDown"));
const FName GraveyardMap(TEXT("/Game/RomanianPCG/Maps/LVL_Biome_Graveyard"));
constexpr float TravelSettle = .2f;
constexpr float TravelClose = .7f;
constexpr float TravelHold = 1.8f;
constexpr float TravelOpen = .8f;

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
    if (BoardState.IsSet() || IsTravelTransitionActive())
    {
        return false;
    }
    const UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run->IsInitialized() || Run->GetState().Status != EBoardRunStatus::InProgress
        || Run->IsMovementCommitted() || Run->GetState().PendingRumorNodeID!=INDEX_NONE
        || Run->GetState().RecoveryOffer.Status==EBoardRecoveryOfferStatus::Pending
        || Run->GetState().Seed != State.Seed || Run->GetState().NodeID != State.NodeID) return false;
    const auto& EncounterSeeds=Run->GetState().GraveyardNodeSeeds;
    GraveyardSeed = EncounterSeeds.IsValidIndex(State.NodeID) && EncounterSeeds[State.NodeID]!=INDEX_NONE
        ? EncounterSeeds[State.NodeID] : FBoardRunRules::EncounterSeed(State.Seed, State.NodeID);
    BoardState = State;

    const FString Options = FString::Printf(TEXT("game=%s"), *AGraveyardTravelGameMode::StaticClass()->GetPathName());
    BeginTransition(World, GraveyardMap, Options, NSLOCTEXT("BiomeTravel", "Graveyard", "Graveyard"));
    return true;
}

bool UBoardBiomeTravel::DebugEnterGraveyardLayout(UWorld& World, const FBoardReturnState& State, int32 Layout)
{
#if !UE_BUILD_SHIPPING
    if(Layout<0 || Layout>=8) return false;
    int32 SelectedSeed=INDEX_NONE;
    for(int32 Candidate=0;Candidate<4096;++Candidate)
        if(FBoardRunRules::GraveyardLayoutForSeed(Candidate)==Layout)
        { SelectedSeed=Candidate; break; }
    if(SelectedSeed==INDEX_NONE || !EnterGraveyard(World,State)) return false;
    GraveyardSeed=SelectedSeed;
    UE_LOG(LogBoardBiomeTravel,Display,TEXT("Debug graveyard layout %d: seed %d"),Layout,GraveyardSeed);
    return true;
#else
    return false;
#endif
}

void UBoardBiomeTravel::ReturnToBoard(UWorld& World)
{
    if (IsInGraveyard() && Stage == EStage::Idle)
    {
        bReturning = true;
        BeginTransition(World, BoardMap, FString(), NSLOCTEXT("BiomeTravel", "SafeTravels", "Safe travels"));
    }
}

const FBoardReturnState* UBoardBiomeTravel::GetBoardReturn() const
{
    return bReturning && BoardState.IsSet() ? &BoardState.GetValue() : nullptr;
}

void UBoardBiomeTravel::CompleteBoardReturn()
{
    UE_LOG(LogBoardBiomeTravel, Display, TEXT("Board return restored; resuming the transition."));
    BoardState.Reset();
    bReturning = false;
    if (UWorld* World = GetWorld()) DestinationReady(*World);
}

UWorld* UBoardBiomeTravel::GetWorld() const
{
    const UGameInstance* Instance = GetGameInstance();
    return Instance ? Instance->GetWorld() : nullptr;
}

void UBoardBiomeTravel::HoldPlayer(UWorld& World)
{
    APlayerController* Player = World.GetFirstPlayerController();
    if (!Player || PausedPlayer.Get() == Player) return;
    ReleasePlayer();
    PausedPlayer = Player;
    Player->SetIgnoreMoveInput(true);
    if (APawn* Pawn = Player->GetPawn())
    {
        Pawn->ConsumeMovementInputVector();
        if (auto* Movement = Pawn->GetMovementComponent()) Movement->StopMovementImmediately();
    }
    if (auto* BoardPlayer = Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(true);
}

void UBoardBiomeTravel::ReleasePlayer()
{
    if (APlayerController* Player = PausedPlayer.Get())
    {
        Player->SetIgnoreMoveInput(false);
        if (auto* BoardPlayer = Cast<ABoardNavigationController>(Player)) BoardPlayer->SetTimeTransitionPaused(false);
    }
    PausedPlayer.Reset();
}

void UBoardBiomeTravel::BeginTransition(UWorld& World, FName Map, const FString& Options, const FText& Message)
{
    UE_LOG(LogBoardBiomeTravel, Display, TEXT("Beginning transition to %s (returning=%d, stage=%d)."), *Map.ToString(), bReturning ? 1 : 0, int32(Stage));
    if (UBoardVisualTransition* Visual = World.GetSubsystem<UBoardVisualTransition>()) Visual->CancelForTravel();
    DestinationMap = Map;
    DestinationOptions = Options;
    TransitionMessage = Message;
    bDestinationReady = false;
    LastTickTime = FPlatformTime::Seconds();
    HoldPlayer(World);
    if (UGameViewportClient* GameViewport = World.GetGameViewport())
    {
        Viewport = GameViewport;
        if (!Overlay)
        {
            Overlay = UBoardIrisWidget::MakeOverlay(TAttribute<float>::CreateLambda([this]() { return OpenFraction; }),
                TAttribute<FText>::CreateLambda([this]() { return TransitionMessage; }));
            GameViewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 10001);
        }
    }
    // Recovering from an invalid destination can reuse an already closed overlay.
    CloseAfter = LastTickTime + TravelSettle;
    Stage = OpenFraction == 0.f ? EStage::Covered : EStage::Settling;
}

void UBoardBiomeTravel::DestinationReady(UWorld& World)
{
    if (Stage != EStage::Loading) return;
    bDestinationReady = true;
    HoldPlayer(World); // The source controller was destroyed by map travel.
    HoldUntil = FPlatformTime::Seconds() + TravelHold;
    Stage = EStage::Holding;
}

void UBoardBiomeTravel::Tick(float DeltaTime)
{
    const double Now = FPlatformTime::Seconds();
    const float RealDelta = static_cast<float>(Now - LastTickTime);
    LastTickTime = Now;
    switch (Stage)
    {
    case EStage::Settling:
        if (Now >= CloseAfter) Stage = EStage::Closing;
        break;
    case EStage::Closing:
        OpenFraction = FMath::Max(0.f, OpenFraction - RealDelta / TravelClose);
        if (OpenFraction == 0.f) Stage = EStage::Covered;
        break;
    case EStage::Covered:
    {
        UWorld* World = GetWorld();
        if (!IsValid(World))
        {
            UE_LOG(LogBoardBiomeTravel, Error, TEXT("Transition aborted: no valid source world."));
            Stage = EStage::Idle;
            ReleasePlayer();
            RemoveOverlay();
            return;
        }
        Stage = EStage::Loading;
        UE_LOG(LogBoardBiomeTravel, Display, TEXT("Opening destination level %s."), *DestinationMap.ToString());
        UGameplayStatics::OpenLevel(World, DestinationMap, true, DestinationOptions);
        // OpenLevel can tear down the source world immediately. Do not continue
        // this tick or touch its viewport/widget state after the travel request.
        return;
    }
    case EStage::Holding:
        if (Now >= HoldUntil) Stage = EStage::Opening;
        break;
    case EStage::Opening:
        OpenFraction = FMath::Min(1.f, OpenFraction + RealDelta / TravelOpen);
        if (OpenFraction == 1.f)
        {
            Stage = EStage::Idle;
            ReleasePlayer();
            RemoveOverlay();
        }
        break;
    default: break;
    }
    if (Overlay) Overlay->Invalidate(EInvalidateWidgetReason::Paint);
}

void UBoardBiomeTravel::RemoveOverlay()
{
    if (Overlay && Viewport.IsValid()) Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Overlay.Reset();
    Viewport.Reset();
}

void UBoardBiomeTravel::Deinitialize()
{
    Stage = EStage::Idle;
    ReleasePlayer();
    RemoveOverlay();
    Super::Deinitialize();
}

AGraveyardTravelGameMode::AGraveyardTravelGameMode()
{
    static ConstructorHelpers::FClassFinder<APawn> GraveyardPawn(
        TEXT("/Game/RomanianPCG/Characters/Player/BP_GraveyardTraveller_Test"));
    DefaultPawnClass = GraveyardPawn.Class;
    HUDClass = ABoardNavigationHUD::StaticClass();
    PlayerControllerClass = AGraveyardPauseController::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void AGraveyardTravelGameMode::StartPlay()
{
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->RecordEncounterEntry();
    GetGameInstance()->GetSubsystem<UBoardRunSubsystem>()->EnsureMusic(this,false);
    Super::StartPlay();
    GetWorldTimerManager().SetTimerForNextTick(this, &AGraveyardTravelGameMode::PrepareEncounter);
}

void AGraveyardTravelGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
    if (DeltaSeconds >= .10f)
    {
        static double LastHitchReport = -100.0;
        const double Now = FPlatformTime::Seconds();
        if (Now - LastHitchReport >= 5.0)
        {
            LastHitchReport = Now;
            UE_LOG(LogBoardBiomeTravel, Warning, TEXT("Graveyard hitch: %.1f ms, generated=%d."),
                DeltaSeconds * 1000.f, bEncounterGenerated ? 1 : 0);
        }
    }
#endif
    if(bBellMode && BellTower.IsValid())
    {
        uint8 PeakDirection=0;
        if(BellTower->AdvanceBellSwing(DeltaSeconds,PeakDirection))
            ResolveBellPeak(PeakDirection);
    }
    if(bGateOpening && BellGate.IsValid())
    {
        GateOpenElapsed=FMath::Min(1.f,GateOpenElapsed+DeltaSeconds/1.2f);
        const float Smooth=FMath::InterpEaseInOut(0.f,1.f,GateOpenElapsed,2.f);
        for(int32 Side=0;Side<2;++Side)
        {
            AStaticMeshActor* Door=Side==0 ? BellGate.Get() : BellGateRight.Get();
            if(!Door) continue;
            // Choose the swing direction from the cemetery interior to the exit,
            // regardless of how an artist rotated or swapped the two leaf meshes.
            const FVector Inward=(GateClosedTransforms[Side].GetLocation()-GateHingeLocations[Side]).GetSafeNormal2D();
            const FVector PositiveMotion=FVector(-Inward.Y,Inward.X,0.f);
            const FVector Outward=(ExitGateLocation-BellTower->GetActorLocation()).GetSafeNormal2D();
            const float Sign=FVector::DotProduct(PositiveMotion,Outward)>=0.f ? 1.f : -1.f;
            const float Yaw=Sign*95.f*Smooth;
            if(Door)
            {
                // Swing the leaf around its far bottom corner, not the mesh pivot.
                const FTransform& Closed=GateClosedTransforms[Side];
                const FQuat OpenRotation(FVector::UpVector,FMath::DegreesToRadians(Yaw));
                const FVector Hinge=GateHingeLocations[Side];
                Door->SetActorLocationAndRotation(Hinge+OpenRotation.RotateVector(Closed.GetLocation()-Hinge),
                    (OpenRotation*Closed.GetRotation()).Rotator());
                continue;
            }
            const float HalfWidth=GateLeafWidths[Side]*.5f;
            const FVector Hinge=ExitGateLocation+FVector(0,0,GateLeafBaseOffsets[Side])
                +ExitGateRotation.RotateVector(FVector(0.f,Sign*GateLeafWidths[Side],0.f));
            const FVector CentreOffset=FRotator(0.f,Yaw,0.f).RotateVector(
                ExitGateRotation.RotateVector(FVector(0.f,-Sign*HalfWidth,0.f)));
            const FRotator BaseRotation=GateMeshRotation+FRotator(0.f,Yaw+(Side==0 ? 0.f : 180.f),0.f);
            const FRotator DoorRotation=(BaseRotation.Quaternion()*GateLeafTuning[Side].GetRotation()).Rotator();
            const FVector TuningOffset=FRotator(0.f,Yaw,0.f).RotateVector(
                ExitGateRotation.RotateVector(GateLeafTuning[Side].GetLocation()));
            Door->SetActorLocationAndRotation(Hinge+CentreOffset+TuningOffset
                -DoorRotation.RotateVector(GateLeafMeshCenters[Side]*GateLeafTuning[Side].GetScale3D()),DoorRotation);
        }
        if(GateOpenElapsed>=1.f) bGateOpening=false;
    }
    if(bLadderClimbing)
    {
        APlayerController* Controller=GetWorld()->GetFirstPlayerController();
        ACharacter* Climber=Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
        USkeletalMeshComponent* Mesh=Climber ? Climber->GetMesh() : nullptr;
        if(!Climber || !Mesh)
        {
            bLadderClimbing=false;
            if(Controller) Controller->SetIgnoreMoveInput(false);
        }
        else
        {
            LadderElapsed+=DeltaSeconds;
            // The imported ladder clips have Hips as their skeleton root. Move the
            // capsule explicitly; never add root-motion displacement a second time.
            const float MountDuration=.35f;
            const float AscendDuration=2.3f;
            const float ExitDuration=.35f;
            if(LadderPhase==ELadderPhase::Mount)
            {
                // The pawn was snapped to its entry socket before the sequence began.
                if(LadderElapsed>=MountDuration)
                {
                    LadderPhase=ELadderPhase::Ascend;
                    LadderElapsed=0.f;
                }
            }
            else if(LadderPhase==ELadderPhase::Ascend)
            {
                const float Alpha=FMath::Clamp(LadderElapsed/AscendDuration,0.f,1.f);
                Climber->SetActorLocation(FMath::Lerp(LadderStart,LadderClimbEnd,Alpha),false,nullptr,ETeleportType::TeleportPhysics);
                if(Alpha>=1.f)
                {
                    LadderPhase=ELadderPhase::Dismount;
                    LadderElapsed=0.f;
                    // Hide the step off the ladder behind the camera blend.
                    if(bLadderDescending) Controller->SetViewTargetWithBlend(Climber,.35f);
                }
            }
            else if(LadderPhase==ELadderPhase::Dismount && LadderElapsed<ExitDuration)
            {
                // Hold the last climbing pose until the transition ends.
            }
            else if(LadderPhase==ELadderPhase::Dismount)
            {
                Climber->SetActorLocation(LadderEnd,false,nullptr,ETeleportType::TeleportPhysics);
                // Keep the camera behind the player on the cramped upper deck.
                // The normal spring-arm collision test was pushing it into their back.
                if(USpringArmComponent* Arm=Climber->FindComponentByClass<USpringArmComponent>())
                {
                    if(!bLadderDescending)
                    {
                        if(!bLadderCameraAdjusted)
                        {
                            LadderPreviousCameraArmLength=Arm->TargetArmLength;
                            bLadderPreviousCameraCollision=Arm->bDoCollisionTest;
                        }
                        Arm->TargetArmLength=FMath::Max(Arm->TargetArmLength,460.f);
                        Arm->bDoCollisionTest=false;
                        bLadderCameraAdjusted=true;
                    }
                    else if(bLadderCameraAdjusted)
                    {
                        Arm->TargetArmLength=LadderPreviousCameraArmLength;
                        Arm->bDoCollisionTest=bLadderPreviousCameraCollision;
                        bLadderCameraAdjusted=false;
                    }
                }
                Mesh->SetRelativeLocation(LadderMeshRestLocation);
                Mesh->SetRelativeRotation(LadderMeshRestRotation);
                if(LadderAnimClass)
                    Mesh->SetAnimInstanceClass(LadderAnimClass);
                if(UCharacterMovementComponent* Movement=Climber->GetCharacterMovement())
                {
                    Movement->StopMovementImmediately();
                    Movement->SetMovementMode(MOVE_Walking);
                    Movement->bOrientRotationToMovement=bLadderPreviousOrientToMovement;
                }
                bLadderClimbing=false;
                if(UTravellerLocomotionComponent* Locomotion=Climber->FindComponentByClass<UTravellerLocomotionComponent>())
                    Locomotion->SetTraversalAnimationLock(false);
                Controller->SetIgnoreMoveInput(false);
                // The return blend was started as soon as climbing finished.
            }
        }
    }
    if(!bTutorialControlsActive) return;
    APlayerController* Controller=GetWorld()->GetFirstPlayerController();
    APawn* Pawn=Controller ? Controller->GetPawn() : nullptr;
    if(!Pawn) return;
    const FVector Current=Pawn->GetActorLocation();
    const float FrameDistance=FVector::Dist2D(Current,TutorialLastLocation);
    bTutorialWalked|=FVector::Dist2D(Current,TutorialStartLocation)>120.f;
    bTutorialSprinted|=FrameDistance>1.5f && Controller->IsInputKeyDown(EKeys::LeftShift);
    TutorialLastLocation=Current;
    const FRotator Rotation=Controller->GetControlRotation();
    bTutorialLooked|=FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw,TutorialStartRotation.Yaw))>7.f
        || FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Pitch,TutorialStartRotation.Pitch))>7.f;
    if(bTutorialWalked && bTutorialLooked && bTutorialSprinted)
    {
        if(UBoardRunSubsystem* Run=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>())
            Run->MarkTutorialStep(128);
        bTutorialControlsActive=false;
    }
}

void AGraveyardTravelGameMode::TryInteractWithLadder()
{
    if(bLadderClimbing || !BellTower.IsValid()) return;
    APlayerController* Controller=GetWorld()->GetFirstPlayerController();
    ACharacter* Traveller=Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    if(!Traveller) return;
    const FVector Position=Traveller->GetActorLocation();
    const FVector Foot=BellTower->GetLadderFoot();
    const FVector Top=BellTower->GetLadderTop();
    const bool bAtFoot=FVector::Dist(Position,Foot)<240.f;
    const bool bAtTop=FVector::Dist(Position,Top)<300.f;
    if(!bAtFoot && !bAtTop) return;

    // Climbing is a camera-blended teleport. The authored ladder opening is
    // covered by a safety floor and no physical traversal animation is needed.
    const FTransform TowerTransform=BellTower->GetActorTransform();
    const FVector CameraPos=TowerTransform.TransformPosition(FVector(-1150.f,0.f,1050.f));
    const FRotator CameraRot=(Top-CameraPos).Rotation();
    if(!LadderSideCamera.IsValid())
        LadderSideCamera=GetWorld()->SpawnActor<ACameraActor>(CameraPos,CameraRot);
    else
        LadderSideCamera->SetActorLocationAndRotation(CameraPos,CameraRot);
    if(!bAtTop && LadderSideCamera.IsValid())
        Controller->SetViewTargetWithBlend(LadderSideCamera.Get(),1.35f);

    if(bAtTop)
        Controller->SetViewTargetWithBlend(Traveller,1.1f);
    // A short black midpoint masks the instant teleport without showing the
    // avatar sliding through the floor while the longer camera blend plays.
    Controller->SetIgnoreMoveInput(true);
    if(APlayerCameraManager* Manager=Controller->PlayerCameraManager)
        Manager->StartCameraFade(0.f,1.f,.28f,FLinearColor::Black,false,true);
    TWeakObjectPtr<ACharacter> WeakTraveller=Traveller;
    TWeakObjectPtr<APlayerController> WeakController=Controller;
    const FVector Destination=bAtTop ? Foot : Top;
    const FRotator Facing=BellTower->GetActorRotation();
    FTimerHandle TeleportTimer;
    GetWorldTimerManager().SetTimer(TeleportTimer,FTimerDelegate::CreateWeakLambda(this,
        [WeakTraveller,WeakController,Destination,Facing]()
        {
            if(ACharacter* Character=WeakTraveller.Get())
            {
                if(UCharacterMovementComponent* Movement=Character->GetCharacterMovement())
                    Movement->StopMovementImmediately();
                Character->SetActorLocationAndRotation(Destination,Facing,false,nullptr,ETeleportType::TeleportPhysics);
            }
            if(APlayerController* PC=WeakController.Get())
            {
                PC->SetIgnoreMoveInput(false);
                if(APlayerCameraManager* Manager=PC->PlayerCameraManager)
                    Manager->StartCameraFade(1.f,0.f,.8f,FLinearColor::Black,false,false);
            }
        }),.32f,false);
    UE_LOG(LogBoardBiomeTravel,Display,TEXT("Bell ladder faded teleport: %s."),
        bAtTop ? TEXT("down") : TEXT("up"));
}

void AGraveyardTravelGameMode::InteractWithBellPuzzle()
{
    if(!bBellPuzzleReady || bLadderClimbing) return;
    if(bChurchMessageOpen) { bChurchMessageOpen=false; return; }
    APlayerController* Controller=GetWorld()->GetFirstPlayerController();
    APawn* Walker=Controller ? Controller->GetPawn() : nullptr;
    if(!Walker) return;
    if(bBellMode) { LeaveBellMode(); return; }
    const FVector Position=Walker->GetActorLocation();
    if(!BellSequence.bSolved && BellGate.IsValid() && FVector::Dist2D(Position,ExitGateLocation)<300.f)
    {
        BellFeedback=TEXT("The gate is closed. Perhaps the church holds a clue to opening it.");
        BellFeedbackUntil=GetWorld()->GetTimeSeconds()+7.;
        return;
    }
    if(bHasChurchInteraction && FVector::Dist2D(Position,ChurchInteractionLocation)<ChurchInteractionRadius)
    {
        bChurchMessageOpen=true;
        return;
    }
    if(FVector::Dist2D(Position,CryptHintLocation)<750.f)
    {
        bClueHeard=true;
        UGameplayStatics::PlaySound2D(this,BellHint,1.15f);
        BellFeedback=TEXT("Listen carefully. Remember the four bell notes.");
        BellFeedbackUntil=GetWorld()->GetTimeSeconds()+8.;
        return;
    }
    if(FVector::Dist(Position,BellTower->GetBellLocation())>150.f || !bClueHeard || BellSequence.bSolved) return;
    if(!BellCamera.IsValid())
    {
        const FVector Bell=BellTower->GetBellVisualLocation();
        // Keep the bell controls aligned with the tower front, with a lower upward-looking view.
        const FVector CameraPos=Bell+BellTower->GetActorRotation().RotateVector(FVector(-650.f,0.f,-340.f));
        const FRotator CameraRot=(Bell+FVector(0.f,0.f,75.f)-CameraPos).Rotation();
        BellCamera=GetWorld()->SpawnActor<ACameraActor>(CameraPos,CameraRot);
    }
    if(!BellCamera.IsValid()) return;
    bBellMode=true;
    Controller->SetIgnoreMoveInput(true);
    Controller->SetIgnoreLookInput(true);
    Controller->SetViewTargetWithBlend(BellCamera.Get(),.35f);
    BellFeedback=TEXT("Match the crypt melody: Up / Down / Left / Right. E to leave.");
    BellFeedbackUntil=GetWorld()->GetTimeSeconds()+3600.;
}

void AGraveyardTravelGameMode::LeaveBellMode()
{
    if(!bBellMode) return;
    bBellMode=false;
    if(BellTower.IsValid()) BellTower->CancelBellSwing();
    if(APlayerController* Controller=GetWorld()->GetFirstPlayerController())
    {
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        // Remain on the authored fixed camera while standing on the tower.
        if(Controller->GetPawn() && BellTower.IsValid() &&
           FVector::Dist(Controller->GetPawn()->GetActorLocation(),BellTower->GetLadderTop())<300.f)
        {
            if(LadderSideCamera.IsValid()) Controller->SetViewTargetWithBlend(LadderSideCamera.Get(),.3f);
        }
        else if(Controller->GetPawn()) Controller->SetViewTargetWithBlend(Controller->GetPawn(),.3f);
    }
}

void AGraveyardTravelGameMode::StrikeBellDirection(uint8 Direction)
{
    if(!bBellMode || !bBellPuzzleReady || Direction>3 || BellSequence.bSolved) return;
    if(BellTower.IsValid()) BellTower->BeginBellSwing(Direction);
}

void AGraveyardTravelGameMode::ResolveBellPeak(uint8 Direction)
{
    if(!bBellMode || !bBellPuzzleReady || BellSequence.bSolved) return;
    const int32 SoundIndex=BellSequence.Notes.Find(Direction);
    float NoteSeconds=1.f;
    if(BellNotes.IsValidIndex(SoundIndex) && BellNotes[SoundIndex])
    {
        UGameplayStatics::PlaySound2D(this,BellNotes[SoundIndex],1.25f);
        const float Duration=BellNotes[SoundIndex]->GetDuration();
        if(FMath::IsFinite(Duration) && Duration>0.f) NoteSeconds=FMath::Clamp(Duration,.2f,8.f);
    }
    if(BellTower.IsValid()) BellTower->HoldBellUntilNoteEnds(NoteSeconds);
    const int32 PreviousProgress=BellSequence.Progress;
    if(BellSequence.Strike(Direction))
    {
        BellFeedback=TEXT("The four notes ring true! The exit gate is open.");
        BellFeedbackUntil=GetWorld()->GetTimeSeconds()+3.5f;
        if(BellGate.IsValid())
        {
            BellGate->SetActorEnableCollision(false);
            if(BellGateRight.IsValid()) BellGateRight->SetActorEnableCollision(false);
            bGateOpening=true;
            GateOpenElapsed=0.f;
            // Let the player watch both leaves swing outward from their hinges.
            if(APlayerController* Controller=GetWorld()->GetFirstPlayerController())
            {
                const FVector TowardBell=(BellTower->GetActorLocation()-ExitGateLocation).GetSafeNormal2D();
                const FVector CameraPos=ExitGateLocation+TowardBell*630.f+
                    FVector(-TowardBell.Y,TowardBell.X,0.f)*130.f+FVector(0,0,270.f);
                const FRotator CameraRot=(ExitGateLocation+FVector(0,0,155.f)-CameraPos).Rotation();
                if(!GateRevealCamera.IsValid())
                    GateRevealCamera=GetWorld()->SpawnActor<ACameraActor>(CameraPos,CameraRot);
                else GateRevealCamera->SetActorLocationAndRotation(CameraPos,CameraRot);
                if(GateRevealCamera.IsValid()) Controller->SetViewTargetWithBlend(GateRevealCamera.Get(),.25f);
            }
        }
        if(BellTower.IsValid()) BellTower->FlashBell(true);
        GetWorldTimerManager().SetTimer(BellCompletionTimer,this,
            // 1.2 seconds to open the leaves, then roughly one second to view the open gate.
            &AGraveyardTravelGameMode::LeaveBellMode,2.2f,false);
        UE_LOG(LogBoardBiomeTravel,Display,TEXT("Bell puzzle solved for this encounter."));
    }
    else if(BellSequence.Progress<PreviousProgress+1)
    {
        if(WrongBellSound)
        {
            UGameplayStatics::PlaySound2D(this,WrongBellSound);
            const float Duration=WrongBellSound->GetDuration();
            if(BellTower.IsValid() && FMath::IsFinite(Duration) && Duration>0.f)
                BellTower->HoldBellUntilNoteEnds(FMath::Max(NoteSeconds,FMath::Clamp(Duration,.2f,8.f)));
        }
        if(BellTower.IsValid()) BellTower->FlashBell(false);
    }
    else
    {
        if(BellTower.IsValid()) BellTower->FlashBell(true);
    }
}

FString AGraveyardTravelGameMode::GetChurchMessage() const
{
    return TEXT("In small Romanian villages, graveyards often have no warden.\nPeople trust one another.\n\nThe gates stay closed to keep wandering spirits inside.\nVillagers ring a melody on the bell to open them.\n\nLook elsewhere for the rhythm.\n\nPress E to close.");
}

FString AGraveyardTravelGameMode::GetBellPrompt() const
{
    if(!bBellPuzzleReady || bLadderClimbing || bChurchMessageOpen) return {};
    if(BellSequence.bSolved)
        return GetWorld() && GetWorld()->GetTimeSeconds()<BellFeedbackUntil ? BellFeedback : FString();
    if(bBellMode || (GetWorld() && GetWorld()->GetTimeSeconds()<BellFeedbackUntil)) return BellFeedback;
    const APlayerController* Controller=GetWorld()->GetFirstPlayerController();
    const APawn* Walker=Controller ? Controller->GetPawn() : nullptr;
    if(!Walker || !BellTower.IsValid()) return {};
    const FVector Position=Walker->GetActorLocation();
    if(!BellSequence.bSolved && BellGate.IsValid() && FVector::Dist2D(Position,ExitGateLocation)<300.f)
        return TEXT("E - Examine the closed graveyard gate");
    if(bHasChurchInteraction && FVector::Dist2D(Position,ChurchInteractionLocation)<ChurchInteractionRadius)
        return TEXT("E - Read about the graveyard bell tradition");
    if(FVector::Dist2D(Position,CryptHintLocation)<750.f) return TEXT("E — Listen to the crypt's bell melody");
    if(FVector::Dist(Position,BellTower->GetLadderFoot())<240.f) return TEXT("Space - Climb the bell tower ladder");
    if(FVector::Dist(Position,BellTower->GetLadderTop())<260.f)
        return bClueHeard ? TEXT("E - Enter bell mode / Space - Descend ladder") : TEXT("Find the crypt clue before ringing the bell");
    return {};
}

void AGraveyardTravelGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    GetWorldTimerManager().ClearTimer(BiomeOneShotTimer);
    GetWorldTimerManager().ClearTimer(BellCompletionTimer);
    if (UAudioComponent* Ambience = BiomeAmbience.Get()) Ambience->Stop();
    if (UAudioComponent* Rain = BiomeRainLoop.Get()) Rain->Stop();
    BiomeAmbience.Reset();
    BiomeRainLoop.Reset();
    Super::EndPlay(EndPlayReason);
}

void AGraveyardTravelGameMode::PlayBiomeOneShot()
{
    const UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    if (!Run || !Run->IsInitialized()) return;
    const FBoardTravelTurn Conditions = Run->GetConditions();
    const bool bNight = Conditions.Phase == EBoardTimePhase::Evening;
    const bool bHarsh = Conditions.Weather != EBoardWeather::Clear;
    static const FName Calm[] = {TEXT("BiomeWindLight"), TEXT("BiomeWindMedium"), TEXT("BiomeWindCemetery")};
    static const FName Rough[] = {TEXT("BiomeWindMedium"), TEXT("BiomeWindHarsh"), TEXT("BiomeWindMax")};
    const FName Cue = bNight && FMath::RandRange(0, 2) == 0
        ? TEXT("BiomeCrickets")
        : bHarsh ? Rough[FMath::RandRange(0, 2)] : Calm[FMath::RandRange(0, 2)];
    UBoardSfxBank::Play(this, Cue);
    GetWorldTimerManager().SetTimer(BiomeOneShotTimer, this,
        &AGraveyardTravelGameMode::PlayBiomeOneShot, FMath::FRandRange(22.f, 42.f), false);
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
    if (Generator && !bEncounterGenerated)
    {
        const auto* SeedProperty = FindFProperty<FIntProperty>(Generator->GetClass(), TEXT("Seed"));
        SeedProperty->SetPropertyValue_InContainer(Generator, Travel->GetGraveyardSeed());
        Generator->ProcessEvent(Generator->FindFunction(TEXT("RegenerateTerrain")), nullptr);
        bEncounterGenerated=true;
        EntranceReadyDeadline=FPlatformTime::Seconds()+8.0;
    }
    const auto* SpawnProperty = Generator
        ? FindFProperty<FObjectPropertyBase>(Generator->GetClass(), TEXT("PreviewPlayerStart")) : nullptr;
    const APlayerStart* Entrance = SpawnProperty
        ? Cast<APlayerStart>(SpawnProperty->GetObjectPropertyValue_InContainer(Generator)) : nullptr;
    const USceneComponent* Exit = Generator ? FindLandmark(*Generator, TEXT("Biome.Landmark.Exit")) : nullptr;
    AGraveyardVisualTuning* VisualTuning=nullptr;
    for(TActorIterator<AGraveyardVisualTuning> It(GetWorld());It;++It) { VisualTuning=*It; break; }
    if(VisualTuning) VisualTuning->SetActorHiddenInGame(true);
    const FGraveyardLayoutTuning* LayoutTuning=nullptr;
    if(VisualTuning && Generator)
        if(const FIntProperty* LayoutProperty=FindFProperty<FIntProperty>(Generator->GetClass(),TEXT("LayoutVariant")))
            LayoutTuning=VisualTuning->GetLayoutProfile(LayoutProperty->GetPropertyValue_InContainer(Generator));
    // Each seeded layout owns its offsets. Uncaptured variants use generator defaults.
    const bool bTunedObjects=LayoutTuning ? LayoutTuning->bObjectsCaptured
        : VisualTuning && VisualTuning->bCapturedObjectPlacement;
    const bool bTunedLamps=LayoutTuning ? LayoutTuning->bLampsCaptured
        : VisualTuning && VisualTuning->bCapturedLampPlacement;
    const FTransform CryptOffset=LayoutTuning ? LayoutTuning->CryptOffset
        : (VisualTuning ? VisualTuning->CapturedCryptOffset : FTransform::Identity);
    const FTransform GateOffset=LayoutTuning ? LayoutTuning->GateOffset
        : (VisualTuning ? VisualTuning->CapturedGateOffset : FTransform::Identity);
    const FTransform ChurchOffset=LayoutTuning ? LayoutTuning->ChurchOffset
        : (VisualTuning ? VisualTuning->CapturedChurchOffset : FTransform::Identity);
    const FTransform BellOffset=LayoutTuning ? LayoutTuning->BellOffset
        : (VisualTuning ? VisualTuning->CapturedBellTowerOffset : FTransform::Identity);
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
        // Cold editor/async mesh loads can finish collision after RegenerateTerrain returns.
        // Keep the existing loading cover and retry the same generated entrance, never reroll it.
        if(Capsule && FPlatformTime::Seconds()<EntranceReadyDeadline)
        {
            FTimerHandle Retry;
            GetWorldTimerManager().SetTimer(Retry,this,&AGraveyardTravelGameMode::PrepareEncounter,.1f,false);
            return;
        }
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
    // Keep the capsule grounded by the entrance sweep; lower only the imported
    // traveller visuals to correct the apparent gap above the graveyard paving.
    if (ACharacter* Traveller=Cast<ACharacter>(Walker))
    {
        Traveller->JumpMaxCount=0; // No jumping over the tower's safety edge in this encounter.
        if (USkeletalMeshComponent* Mesh=Traveller->GetMesh())
            Mesh->AddLocalOffset(FVector(0,0,-10.f));
    }
    Player->SetControlRotation(EntranceRotation);
    Player->bShowMouseCursor = false;
    Player->SetInputMode(FInputModeGameOnly());
    if(const UBoardRunSubsystem* TutorialRun=GetGameInstance()->GetSubsystem<UBoardRunSubsystem>())
    {
        bTutorialControlsActive=TutorialRun->IsTutorialActive() && !TutorialRun->HasTutorialStep(128);
        TutorialStartLocation=Walker->GetActorLocation();
        TutorialLastLocation=TutorialStartLocation;
        TutorialStartRotation=Player->GetControlRotation();
    }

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
    ExitGateLocation=Exit->GetComponentLocation();
    ExitGateRotation=Exit->GetComponentRotation();
    if(bTunedObjects)
    {
        const FTransform GateFrame=GateOffset*Exit->GetComponentTransform();
        ExitGateLocation=GateFrame.GetLocation();
        ExitGateRotation=GateFrame.GetRotation().Rotator();
    }
    ATriggerBox* ExitTrigger = GetWorld()->SpawnActor<ATriggerBox>(ExitCenter, Exit->GetComponentRotation());
    if (ExitTrigger)
    {
        // Keep the interaction volume proportional to the authored biome footprint.
        ExitTrigger->SetActorScale3D(Generator->GetActorScale3D().GetAbs());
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
    // Replace the generator's undersized bell-tower prototype with a walkable
    // 6 m box-blockout, using its authored bell landmark in every layout.
    if(const USceneComponent* BellAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Bell")))
    {
        TInlineComponentArray<UPrimitiveComponent*> Parts;
        Generator->GetComponents(Parts);
        for(UPrimitiveComponent* Part:Parts)
        {
            const FString PartName=Part->GetName();
            if(PartName.StartsWith(TEXT("BellTower")) || PartName.StartsWith(TEXT("BellPlaceholder")))
            {
                Part->SetVisibility(false,true);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            }
        }
        FVector TowerLocation=BellAnchor->GetComponentLocation();
        FHitResult Ground;
        const FVector Top=TowerLocation+FVector(0,0,1500);
        const FVector Bottom=TowerLocation-FVector(0,0,2000);
        FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(BellTowerGround),false);
        if(GetWorld()->LineTraceSingleByChannel(Ground,Top,Bottom,ECC_Visibility,GroundQuery))
            TowerLocation.Z=Ground.ImpactPoint.Z;
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // The authored landmark/visual-tuning anchor owns the ladder orientation.
        // Do not auto-face the entrance: the artist rotates the tower manually.
        FRotator TowerFacing=BellAnchor->GetComponentRotation();
        FVector TowerScale=FVector::OneVector;
        if(bTunedObjects)
        {
            const FTransform Desired=BellOffset*BellAnchor->GetComponentTransform();
            // The viewport bell-tower anchor represents the blockout's floor-level root.
            // The source landmark may be elevated; combining its ground snap with this
            // offset applied the height correction twice and buried the ladder.
            TowerLocation=Desired.GetLocation();
            // Never let an artist offset put the foundation below the walkable floor.
            FHitResult TunedGround;
            if(GetWorld()->LineTraceSingleByChannel(TunedGround,TowerLocation+FVector(0,0,500),
                TowerLocation-FVector(0,0,1500),ECC_Visibility,GroundQuery))
                TowerLocation.Z=FMath::Max(TowerLocation.Z,TunedGround.ImpactPoint.Z);
            TowerFacing=Desired.GetRotation().Rotator();
            TowerScale=Desired.GetScale3D();
        }
        BellTower=GetWorld()->SpawnActor<AGraveyardBellTowerBlockout>(TowerLocation,TowerFacing,Spawn);
        if(BellTower.IsValid())
        {
            BellTower->SetActorScale3D(TowerScale);
            if(VisualTuning)
            {
                TArray<FTransform> ColliderEdits=VisualTuning->GetTowerPreviewCollisionAdjustments();
                // Legacy numeric adjustments remain additive for existing saved maps.
                for(int32 Index=0;Index<ColliderEdits.Num() && Index<VisualTuning->TowerColliderAdjustments.Num();++Index)
                    ColliderEdits[Index]=VisualTuning->TowerColliderAdjustments[Index]*ColliderEdits[Index];
                BellTower->ApplyManualTuning(VisualTuning->LadderPlacementOffset+
                    VisualTuning->GetLadderPreviewOffset(),ColliderEdits);
            }
        }
        if(!BellTower.IsValid())
            UE_LOG(LogBoardBiomeTravel,Error,TEXT("Could not spawn bell tower blockout at authored landmark."));
    }
    else UE_LOG(LogBoardBiomeTravel,Warning,TEXT("Graveyard generator has no unique bell landmark; tower blockout skipped."));

    // Four authored melody sets, selected deterministically from this encounter.
    // Each clue plays its A-B-C-D melody; the seed shuffles which direction
    // strikes each of those four notes, so the player must match by ear.
    const int32 BellSeed=Travel->GetGraveyardSeed();
    const int32 MelodySet=(static_cast<uint32>(BellSeed)%4u)+1;
    BellSequence.Reset(BellSeed);
    const USceneComponent* HintAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Hint"));
    if(HintAnchor)
    {
        CryptHintLocation=HintAnchor->GetComponentLocation();
        const FTransform HintFrame=HintAnchor->GetComponentTransform();
        const FTransform CryptFrame=(bTunedObjects)
            ? CryptOffset*HintFrame : HintFrame;
        TInlineComponentArray<UStaticMeshComponent*> CryptParts;
        Generator->GetComponents(CryptParts);
        if(VisualTuning && VisualTuning->CryptPreview && VisualTuning->CryptPreview->GetStaticMesh())
        {
            // The generator can own its crypt as separate spawned actors, not just
            // components on the generator itself. Remove all nearby old crypt
            // render/collision before spawning the larger tuned mesh.
            int32 RemovedOldCrypts=0;
            for(TActorIterator<AActor> It(GetWorld());It;++It)
            {
                AActor* Actor=*It;
                if(!Actor || Actor==Generator || Actor==VisualTuning) continue;
                TInlineComponentArray<UStaticMeshComponent*> ActorMeshes;
                Actor->GetComponents(ActorMeshes);
                for(UStaticMeshComponent* Part:ActorMeshes)
                {
                    const UStaticMesh* Mesh=Part->GetStaticMesh();
                    if(!Mesh || !Mesh->GetName().Contains(TEXT("crypt"),ESearchCase::IgnoreCase)) continue;
                    Part->SetVisibility(false,true);
                    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    ++RemovedOldCrypts;
                }
            }
            UE_LOG(LogBoardBiomeTravel,Display,TEXT("Disabled %d old standalone crypt meshes"),RemovedOldCrypts);
            // Keep the gameplay hint at the same landmark-relative position.
            for(UStaticMeshComponent* Part:CryptParts)
                if((Part->GetName().Contains(TEXT("Crypt")) ||
                    (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().Contains(TEXT("crypt"),ESearchCase::IgnoreCase))) &&
                   true)
                {
                    Part->SetVisibility(false,true);
                    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                }
            const FTransform CryptVisual=VisualTuning->CryptPreview->GetRelativeTransform()*CryptFrame;
            FActorSpawnParameters CryptSpawn;
            CryptSpawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if(AStaticMeshActor* Crypt=GetWorld()->SpawnActor<AStaticMeshActor>(
                CryptVisual.GetLocation(),CryptVisual.GetRotation().Rotator(),CryptSpawn))
            {
                UStaticMeshComponent* Mesh=Crypt->GetStaticMeshComponent();
                Mesh->SetMobility(EComponentMobility::Movable);
                Mesh->SetStaticMesh(VisualTuning->CryptPreview->GetStaticMesh());
                Mesh->SetCollisionProfileName(TEXT("BlockAll"));
                Crypt->SetActorScale3D(CryptVisual.GetScale3D());
                Crypt->Tags.Add(TEXT("Graveyard.Crypt"));
            }
        }
        else
        {
            // Never leave a legacy crypt visible, even in an uncaptured layout.
            for(UStaticMeshComponent* Part:CryptParts)
            {
                if(!Part->GetName().Contains(TEXT("Crypt")) &&
                   !(Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().Contains(TEXT("crypt"),ESearchCase::IgnoreCase))) continue;
                Part->SetVisibility(false,true);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);

            }
        }
        CryptHintLocation=CryptFrame.GetLocation();
    }
    // Authored church replaces the generator's placeholder, keeping the per-layout
    // landmark and the artist-captured transform as the source of truth.
    const USceneComponent* ChurchVisualAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Church"));
    if(!ChurchVisualAnchor) ChurchVisualAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Chapel"));
    UStaticMesh* AuthoredChurch=LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/SM_Church_UVd.SM_Church_UVd"));
    if(ChurchVisualAnchor && AuthoredChurch)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts;
        Generator->GetComponents(Parts);
        int32 HiddenParts=0;
        for(UStaticMeshComponent* Part:Parts)
        {
            const UStaticMesh* Mesh=Part->GetStaticMesh();
            const FString MeshName=Mesh ? Mesh->GetName() : FString();
            if(!Part->GetName().Contains(TEXT("Church")) && !Part->GetName().Contains(TEXT("Chapel")) &&
               !MeshName.Contains(TEXT("Church")) && !MeshName.Contains(TEXT("Chapel"))) continue;
            Part->SetVisibility(false,true);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            ++HiddenParts;
        }
        UStaticMeshComponent* ChurchMesh=NewObject<UStaticMeshComponent>(
            Generator,TEXT("AuthoredChurchMesh"));
        ChurchMesh->SetStaticMesh(AuthoredChurch);
        ChurchMesh->SetMobility(EComponentMobility::Movable);
        ChurchMesh->SetupAttachment(Generator->GetRootComponent());
        Generator->AddInstanceComponent(ChurchMesh);
        ChurchMesh->RegisterComponent();
        const FTransform Source=ChurchVisualAnchor->GetComponentTransform();
        const FTransform Target=bTunedObjects ? ChurchOffset*Source : Source;
        ChurchMesh->SetWorldTransform(Target);
        // Imported church forward is opposite the tuning preview's forward arrow.
        // This is a local mesh correction; the captured landmark yaw remains authored.
        ChurchMesh->SetWorldRotation(Target.GetRotation()*FQuat(FRotator(0.f,180.f,0.f)));
        // The static mesh uses its own imported collision. No invisible placeholder hulls.
        ChurchMesh->SetCollisionProfileName(TEXT("BlockAll"));
        UE_LOG(LogBoardBiomeTravel,Display,TEXT("Authored church at %s; disabled %d generated components"),
            *Target.GetLocation().ToCompactString(),HiddenParts);
    }
    else if(!AuthoredChurch)
        UE_LOG(LogBoardBiomeTravel,Warning,TEXT("Authored SM_Church missing; generator placeholder retained."));
    bHasChurchInteraction=false;
    ChurchInteractionRadius=400.f;
    if(const USceneComponent* ChurchAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Church")))
    {
        ChurchInteractionLocation=ChurchAnchor->GetComponentLocation();
        bHasChurchInteraction=true;
    }
    else if(const USceneComponent* ChapelAnchor=FindLandmark(*Generator,TEXT("Biome.Landmark.Chapel")))
    {
        ChurchInteractionLocation=ChapelAnchor->GetComponentLocation();
        bHasChurchInteraction=true;
    }
    else
    {
        TInlineComponentArray<UPrimitiveComponent*> ChurchParts;
        Generator->GetComponents(ChurchParts);
        for(const UPrimitiveComponent* Part:ChurchParts)
        {
            const FString Name=Part->GetName();
            if(Name.Contains(TEXT("Church")) || Name.Contains(TEXT("Chapel")))
            {
                ChurchInteractionLocation=Part->Bounds.Origin;
                bHasChurchInteraction=true;
                break;
            }
        }
    }
    if(ChurchVisualAnchor && bTunedObjects)
        ChurchInteractionLocation=(ChurchOffset*ChurchVisualAnchor->GetComponentTransform()).GetLocation();
    if(AuthoredChurch && ChurchVisualAnchor)
    {
        // Large authored churches have pivots far from their doorway. Use a
        // footprint-aware interaction radius instead of the old 400 cm point.
        const FVector Half=AuthoredChurch->GetBounds().BoxExtent;
        const FVector Scale=(bTunedObjects ? (ChurchOffset*ChurchVisualAnchor->GetComponentTransform())
            : ChurchVisualAnchor->GetComponentTransform()).GetScale3D().GetAbs();
        ChurchInteractionRadius=FMath::Max(600.f,FMath::Max(Half.X*Scale.X,Half.Y*Scale.Y)+300.f);
    }
    UE_LOG(LogBoardBiomeTravel,Display,TEXT("Graveyard church interaction: %s at %s"),
        bHasChurchInteraction ? TEXT("located") : TEXT("no church component found"),*ChurchInteractionLocation.ToCompactString());

    // Fixed authored points of interest in each generated layout. Ground traces adapt
    // the five lantern markers to terrain variation without affecting puzzle logic.
    UStaticMesh* LanternMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern.post_lantern"));
    UStaticMesh* LanternHead=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/post_lantern_lantern.post_lantern_lantern"));
    if(LanternMesh && LanternHead)
    {
        struct FGuideSite { FName Name; FVector Position; FVector LookAt; };
        TArray<FGuideSite> LanternSites;
        const FVector EntranceForward=Entrance->GetActorForwardVector();
        const FVector EntranceRight=Entrance->GetActorRightVector();
        // Inside the graveyard, beside the approach path (not outside the entrance fence).
        LanternSites.Add({TEXT("Entrance"),Entrance->GetActorLocation()+EntranceForward*420.f+EntranceRight*300.f,Entrance->GetActorLocation()+EntranceForward*550.f});
        const FVector ExitRight=ExitGateRotation.RotateVector(FVector(0,1,0));
        LanternSites.Add({TEXT("Exit"),ExitGateLocation-ExitRight*410.f-ExitGateRotation.Vector()*100.f,ExitGateLocation});
        if(HintAnchor)
        {
            const FVector TowardPath=(Entrance->GetActorLocation()-CryptHintLocation).GetSafeNormal2D();
            LanternSites.Add({TEXT("Crypt"),CryptHintLocation+TowardPath*350.f+FVector(-TowardPath.Y,TowardPath.X,0)*180.f,CryptHintLocation});
        }
        if(BellTower.IsValid())
        {
            const FVector Foot=BellTower->GetLadderFoot();
            const FVector TowardPath=(Entrance->GetActorLocation()-Foot).GetSafeNormal2D();
            LanternSites.Add({TEXT("BellTower"),Foot+TowardPath*270.f+FVector(-TowardPath.Y,TowardPath.X,0)*220.f,Foot});
        }
        if(bHasChurchInteraction)
        {
            const FVector TowardPath=(Entrance->GetActorLocation()-ChurchInteractionLocation).GetSafeNormal2D();
            LanternSites.Add({TEXT("Church"),ChurchInteractionLocation+TowardPath*470.f+FVector(-TowardPath.Y,TowardPath.X,0)*230.f,ChurchInteractionLocation});
        }
        // A saved editor preview supplies landmark-relative transforms for all seeds.
        // Fall back to calculated locations until the artist presses Capture Preview Lamp Placements.
        const TArray<FTransform>* ActiveLampOffsets=LayoutTuning ? &LayoutTuning->LampOffsets
            : (VisualTuning ? &VisualTuning->CapturedLampOffsets : nullptr);
        const bool bUseCapturedLamps=bTunedLamps && ActiveLampOffsets && ActiveLampOffsets->Num()==5;
        FTransform LandmarkFrames[5]={
            Entrance->GetActorTransform(),Exit->GetComponentTransform(),
            HintAnchor ? HintAnchor->GetComponentTransform() : FTransform::Identity,
            FTransform::Identity,FTransform::Identity
        };
        if(const USceneComponent* BellReference=FindLandmark(*Generator,TEXT("Biome.Landmark.Bell")))
            LandmarkFrames[3]=BellReference->GetComponentTransform();
        if(const USceneComponent* ChurchReference=FindLandmark(*Generator,TEXT("Biome.Landmark.Church")))
            LandmarkFrames[4]=ChurchReference->GetComponentTransform();
        else if(const USceneComponent* ChapelReference=FindLandmark(*Generator,TEXT("Biome.Landmark.Chapel")))
            LandmarkFrames[4]=ChapelReference->GetComponentTransform();
        else
        {
            TInlineComponentArray<USceneComponent*> Parts;
            Generator->GetComponents(Parts);
            for(const USceneComponent* Part:Parts)
                if(Part->GetName().Contains(TEXT("Church")) || Part->GetName().Contains(TEXT("Chapel")))
                { LandmarkFrames[4]=Part->GetComponentTransform(); break; }
        }
        constexpr float LampScale=1.4f;
        for(int32 SiteIndex=0;SiteIndex<LanternSites.Num();++SiteIndex)
        {
            const FGuideSite& Site=LanternSites[SiteIndex];
            UStaticMeshComponent* PostTemplate=VisualTuning ? VisualTuning->GetPost(SiteIndex) : nullptr;
            UStaticMeshComponent* HeadTemplate=VisualTuning ? VisualTuning->GetLantern(SiteIndex) : nullptr;
            UPointLightComponent* LightTemplate=VisualTuning ? VisualTuning->GetLight(SiteIndex) : nullptr;
            const FTransform PostAdjustment=PostTemplate ? PostTemplate->GetRelativeTransform() : FTransform(FRotator::ZeroRotator,FVector::ZeroVector,FVector(LampScale));
            const FTransform CapturedPlacement=bUseCapturedLamps
                ? (*ActiveLampOffsets)[SiteIndex]*LandmarkFrames[SiteIndex] : FTransform::Identity;
            FVector Base=bUseCapturedLamps ? CapturedPlacement.GetLocation() : Site.Position;
            FHitResult Floor;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(GraveyardLanternGround),false);
            if(GetWorld()->LineTraceSingleByChannel(Floor,Base+FVector(0,0,800),Base-FVector(0,0,1100),ECC_Visibility,Query))
                Base.Z=Floor.ImpactPoint.Z;
            const FBoxSphereBounds MeshBounds=LanternMesh->GetBounds();
            const FVector FinalPostScale=PostAdjustment.GetScale3D()*(bUseCapturedLamps ? CapturedPlacement.GetScale3D() : FVector::OneVector);
            Base.Z-=(MeshBounds.Origin.Z-MeshBounds.BoxExtent.Z)*FinalPostScale.Z;
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FRotator Facing=(Site.LookAt-Base).Rotation();
            const FRotator SiteRotation=bUseCapturedLamps ? CapturedPlacement.GetRotation().Rotator() : FRotator(0,Facing.Yaw-90.f,0);
            Base+=SiteRotation.RotateVector(PostAdjustment.GetLocation());
            const FRotator LampRotation=(SiteRotation.Quaternion()*PostAdjustment.GetRotation()).Rotator();
            AStaticMeshActor* Lamp=GetWorld()->SpawnActor<AStaticMeshActor>(Base,LampRotation,Params);
            if(!Lamp) continue;
            UStaticMeshComponent* Mesh=Lamp->GetStaticMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetStaticMesh(LanternMesh);
            // The asset's simple collision includes the horizontal arm. Only the narrow
            // upright shaft should obstruct a walking character.
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Lamp->SetActorScale3D(FinalPostScale);
            UBoxComponent* PostCollision=NewObject<UBoxComponent>(Lamp,*FString::Printf(TEXT("PostCollision_%s"),*Site.Name.ToString()));
            Lamp->AddInstanceComponent(PostCollision);
            PostCollision->SetupAttachment(Mesh);
            PostCollision->SetBoxExtent(FVector(17.f,17.f,125.f));
            PostCollision->SetRelativeLocation(FVector(0.f,0.f,125.f));
            PostCollision->SetCollisionProfileName(TEXT("BlockAll"));
            PostCollision->RegisterComponent();
            Lamp->Tags.Add(TEXT("Graveyard.GuideLantern"));
            UStaticMeshComponent* Hanging=NewObject<UStaticMeshComponent>(Lamp,*FString::Printf(TEXT("HangingLantern_%s"),*Site.Name.ToString()));
            Lamp->AddInstanceComponent(Hanging);
            Hanging->SetupAttachment(Mesh);
            Hanging->SetStaticMesh(LanternHead);
            Hanging->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Hanging->SetRelativeTransform(HeadTemplate ? HeadTemplate->GetRelativeTransform() : FTransform(FRotator::ZeroRotator,FVector(0,70.f,170.f)));
            Hanging->RegisterComponent();
            UPointLightComponent* Light=NewObject<UPointLightComponent>(Lamp,*FString::Printf(TEXT("GuideLight_%s"),*Site.Name.ToString()));
            Lamp->AddInstanceComponent(Light);
            Light->SetupAttachment(Hanging);
            Light->SetRelativeTransform(LightTemplate ? LightTemplate->GetRelativeTransform() : FTransform(FRotator::ZeroRotator,FVector(0,0,-10.f)));
            Light->SetLightColor(LightTemplate ? LightTemplate->GetLightColor() : FLinearColor(1.f,.68f,.34f));
            Light->SetIntensity(LightTemplate ? LightTemplate->Intensity : 4200.f);
            Light->SetAttenuationRadius(LightTemplate ? LightTemplate->AttenuationRadius : 900.f);
            Light->SetCastShadows(false);
            Light->RegisterComponent();
            UE_LOG(LogBoardBiomeTravel,Display,TEXT("Graveyard lantern %s at %s"),*Site.Name.ToString(),*Base.ToCompactString());
        }
    }
    else UE_LOG(LogBoardBiomeTravel,Warning,TEXT("KayKit lantern post/head meshes missing; guide lights skipped."));
    const TCHAR* NoteFiles[4][4]={
        {TEXT("1-A_c4"),TEXT("1-B_a4"),TEXT("1-C_e4"),TEXT("1-D_g4")},
        {TEXT("2-A_d4"),TEXT("2-B_g4"),TEXT("2-C_ad4"),TEXT("2-D_fd4")},
        {TEXT("3-A_f4"),TEXT("3-B_cd4"),TEXT("3-C_gd4"),TEXT("3-D_fd4")},
        {TEXT("4-A_gd4"),TEXT("4-B_dd4"),TEXT("4-C_b4"),TEXT("4-D_f4")}
    };
    const FString MelodyFolder=FString::Printf(TEXT("/Game/RomanianPCG/Encounters/Bells/%d/"),MelodySet);
    const FString HintName=FString::Printf(TEXT("%d-hint"),MelodySet);
    BellHint=LoadObject<USoundBase>(nullptr,*(MelodyFolder+HintName+TEXT(".")+HintName));
    static const TCHAR* WrongNames[]={TEXT("ad3"),TEXT("b3"),TEXT("c5"),TEXT("cd5")};
    const FString WrongName=WrongNames[static_cast<uint32>(BellSeed)%4u];
    const FString WrongPath=FString(TEXT("/Game/RomanianPCG/Encounters/Bells/wrong_notes/"))+WrongName+TEXT(".")+WrongName;
    WrongBellSound=LoadObject<USoundBase>(nullptr,*WrongPath);
    BellNotes.Reset(4);
    for(int32 I=0;I<4;++I)
    {
        const FString Name=NoteFiles[MelodySet-1][I];
        BellNotes.Add(LoadObject<USoundBase>(nullptr,*(MelodyFolder+Name+TEXT(".")+Name)));
    }
    bBellPuzzleReady=BellTower.IsValid() && HintAnchor && BellHint && BellNotes.Num()==4;
    for(const USoundBase* Note:BellNotes) bBellPuzzleReady&=Note!=nullptr;
    if(!bBellPuzzleReady)
    {
        UE_LOG(LogBoardBiomeTravel,Error,TEXT("Bell puzzle unavailable; encounter exit remains unlocked to avoid a softlock."));
    }
    {
        if(bBellPuzzleReady)
            UE_LOG(LogBoardBiomeTravel,Display,TEXT("Bell puzzle ready: set %d, encounter seed %d."),MelodySet,BellSeed);
        // Spawn the visible gate regardless of audio availability; collision is locked only
        // when the bell puzzle is available, so an asset failure cannot softlock a run.
        // Two independent KayKit arch leaves, hinged outwards like double doors.
        UStaticMesh* Leaves[2]={
            LoadObject<UStaticMesh>(nullptr,TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_right.arch_gate_right")),
            LoadObject<UStaticMesh>(nullptr,TEXT("/Game/RomanianPCG/Art/ThirdParty/KayKit/graveyard/fbx/arch_gate_left.arch_gate_left"))};
        FActorSpawnParameters GateSpawn;
        GateSpawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        bGateUsesCapturedAssembly=bTunedObjects && VisualTuning->GatesPreviewAnchor;
        for(int32 Side=0;Side<2;++Side)
        {
            if(!Leaves[Side]) continue;
            if(bGateUsesCapturedAssembly && VisualTuning->GetGateLeaf(Side))
            {
                // What the artist assembles in the viewport is exactly what appears in-game.
                // No implicit 90/180 degree rotation or automatic centering.
                const FTransform LeafLocal=VisualTuning->GetGateLeaf(Side)->GetRelativeTransform();
                const FTransform LeafWorld=LeafLocal*FTransform(ExitGateRotation,ExitGateLocation,
                    GateOffset.GetScale3D());
                AStaticMeshActor* Door=GetWorld()->SpawnActor<AStaticMeshActor>(
                    LeafWorld.GetLocation(),LeafWorld.GetRotation().Rotator(),GateSpawn);
                if(!Door) continue;
                UStaticMeshComponent* DoorMesh=Door->GetStaticMeshComponent();
                DoorMesh->SetMobility(EComponentMobility::Movable);
                DoorMesh->SetStaticMesh(Leaves[Side]);
                DoorMesh->SetCollisionProfileName(TEXT("BlockAll"));
                Door->SetActorScale3D(LeafWorld.GetScale3D());
                Door->SetActorEnableCollision(bBellPuzzleReady);
                Door->Tags.Add(TEXT("Graveyard.Bell.LockedGate"));
                GateClosedTransforms[Side]=Door->GetActorTransform();
                // Find the outer bottom corner in the leaf's own mesh bounds.
                // Its pivot is not guaranteed to lie at the centre or align with world Y.
                const FBox MeshBox=Leaves[Side]->GetBoundingBox();
                const bool bAlongX=MeshBox.GetSize().X>MeshBox.GetSize().Y;
                FVector Low=MeshBox.GetCenter(),High=Low;
                if(bAlongX) { Low.X=MeshBox.Min.X; High.X=MeshBox.Max.X; }
                else { Low.Y=MeshBox.Min.Y; High.Y=MeshBox.Max.Y; }
                Low.Z=MeshBox.Min.Z;
                High.Z=MeshBox.Min.Z;
                const FVector CornerA=LeafWorld.TransformPosition(Low);
                const FVector CornerB=LeafWorld.TransformPosition(High);
                GateHingeLocations[Side]=FVector::DistSquared2D(CornerA,ExitGateLocation)>
                    FVector::DistSquared2D(CornerB,ExitGateLocation) ? CornerA : CornerB;
                if(Side==0) BellGate=Door; else BellGateRight=Door;
                continue;
            }
            const float Sign=Side==0 ? -1.f : 1.f;
            const FBoxSphereBounds Bounds=Leaves[Side]->GetBounds();
            const FVector Size=Bounds.BoxExtent*2.f;
            // Preserve the artist's proportions; never stretch the mesh per-axis.
            GateLeafTuning[Side]=(VisualTuning && VisualTuning->GetGateLeaf(Side))
                ? VisualTuning->GetGateLeaf(Side)->GetRelativeTransform() : FTransform::Identity;
            if(bTunedObjects)
                GateLeafTuning[Side].SetScale3D(GateLeafTuning[Side].GetScale3D()*GateOffset.GetScale3D());
            const float UniformScale=290.f/FMath::Max(1.f,Size.Z);
            const bool bWidthAlongX=Size.X>Size.Y;
            // The mesh's long axis is X: one quarter-turn places it along the fence.
            // Left/right assets are swapped so the tall arch tips meet at the seam.
            // Keep the leaf plane aligned with the fence, but face its decorative front toward the exit approach.
            const FRotator LeafRotation=ExitGateRotation+FRotator(0.f,(bWidthAlongX ? 90.f : 0.f)+(Side==0 ? 180.f : 0.f),0.f);
            if(Side==0) GateMeshRotation=LeafRotation;
            const float Width=(bWidthAlongX ? Size.X*GateLeafTuning[Side].GetScale3D().X : Size.Y*GateLeafTuning[Side].GetScale3D().Y)*UniformScale;
            GateLeafWidths[Side]=Width;
            GateLeafBaseOffsets[Side]=Size.Z*UniformScale*GateLeafTuning[Side].GetScale3D().Z*.5f;
            GateLeafMeshCenters[Side]=Bounds.Origin*UniformScale;
            const FVector Offset=ExitGateRotation.RotateVector(FVector(0.f,Sign*Width*.5f,0.f));
            const FRotator AdjustedRotation=(LeafRotation.Quaternion()*GateLeafTuning[Side].GetRotation()).Rotator();
            const FVector TuningOffset=ExitGateRotation.RotateVector(GateLeafTuning[Side].GetLocation());
            AStaticMeshActor* Door=GetWorld()->SpawnActor<AStaticMeshActor>(
                ExitGateLocation+Offset+TuningOffset+FVector(0,0,GateLeafBaseOffsets[Side])
                    -AdjustedRotation.RotateVector(GateLeafMeshCenters[Side]*GateLeafTuning[Side].GetScale3D()),AdjustedRotation,GateSpawn);
            if(!Door) continue;
            UStaticMeshComponent* DoorMesh=Door->GetStaticMeshComponent();
            DoorMesh->SetMobility(EComponentMobility::Movable);
            DoorMesh->SetStaticMesh(Leaves[Side]);
            // AStaticMeshActor's mesh IS its root. Never apply a relative offset here:
            // that moves the actor itself and breaks the door placement/hinge math.
            // The mesh bounds origin is accounted for in the actor world transform.
            DoorMesh->SetCollisionProfileName(TEXT("BlockAll"));
            DoorMesh->SetVisibility(true);
            Door->SetActorScale3D(FVector(UniformScale)*GateLeafTuning[Side].GetScale3D());
            if(!bBellPuzzleReady) Door->SetActorEnableCollision(false);
            UE_LOG(LogBoardBiomeTravel,Display,TEXT("Bell gate leaf %d at %s, dimensions %s, mesh %s"),
                Side,*Door->GetActorLocation().ToCompactString(),*(Size*UniformScale).ToCompactString(),*Leaves[Side]->GetPathName());
            Door->Tags.Add(TEXT("Graveyard.Bell.LockedGate"));
            // The closed pose and farthest bottom mesh corner define the real hinge.
            GateClosedTransforms[Side]=Door->GetActorTransform();
            const FBox MeshBox=Leaves[Side]->GetBoundingBox();
            const bool bAlongX=MeshBox.GetSize().X>MeshBox.GetSize().Y;
            FVector Low=MeshBox.GetCenter(),High=Low;
            if(bAlongX) { Low.X=MeshBox.Min.X; High.X=MeshBox.Max.X; }
            else { Low.Y=MeshBox.Min.Y; High.Y=MeshBox.Max.Y; }
            Low.Z=MeshBox.Min.Z;
            High.Z=MeshBox.Min.Z;
            const FVector CornerA=GateClosedTransforms[Side].TransformPosition(Low);
            const FVector CornerB=GateClosedTransforms[Side].TransformPosition(High);
            GateHingeLocations[Side]=FVector::DistSquared2D(CornerA,ExitGateLocation)>
                FVector::DistSquared2D(CornerB,ExitGateLocation) ? CornerA : CornerB;
            if(Side==0) BellGate=Door; else BellGateRight=Door;
        }
        if(!BellGate.IsValid() || !BellGateRight.IsValid())
        {
            UE_LOG(LogBoardBiomeTravel,Error,TEXT("Bell gate could not spawn; leaving exit unlocked for safety."));
            bBellPuzzleReady=false;
            if(BellGate.IsValid()) BellGate->SetActorEnableCollision(false);
            if(BellGateRight.IsValid()) BellGateRight->SetActorEnableCollision(false);
        }
    }

    UBoardRunSubsystem* Run = GetGameInstance()->GetSubsystem<UBoardRunSubsystem>();
    Run->ApplyConditions(*GetWorld(), false);
    const bool bNight = Run->GetConditions().Phase == EBoardTimePhase::Evening;
    BiomeAmbience = UBoardSfxBank::StartLoop(this, bNight ? TEXT("BiomeNight") : TEXT("BiomeDay"), .14f);
    // Board time and weather do not advance during the encounter. Reuse the
    // same rain loop and level as the board, stopping it on biome exit.
    if (Run->GetConditions().Weather == EBoardWeather::Rain)
        BiomeRainLoop = UBoardSfxBank::StartLoop(this, TEXT("Rain"), .20f);
    GetWorldTimerManager().SetTimer(BiomeOneShotTimer, this,
        &AGraveyardTravelGameMode::PlayBiomeOneShot, FMath::FRandRange(12.f, 24.f), false);
    Travel->DestinationReady(*GetWorld());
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
