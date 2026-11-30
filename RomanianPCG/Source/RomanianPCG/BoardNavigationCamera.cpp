#include "BoardNavigationController.h"
#include "BoardNavigationSettings.h"
#include "BoardInventoryWidget.h"
#include "Components/InputComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"

bool ABoardNavigationController::CanControlBoardCamera() const
{
    return bCameraInitialized && IsNavigationReady() && GetPawn()
        && !bTimeTransitionPaused && !IsTurnResolving() && !IsRumorOpen() && !DecisionWidget
        && !bBiomeTravelPending && !bRunRestartPending
        && !(InventoryWidget && InventoryWidget->BlocksBoardPointer());
}

void ABoardNavigationController::PanBoardCamera(FVector2D Direction, float DeltaSeconds)
{
    if(!CanControlBoardCamera() || !FMath::IsFinite(Direction.X) || !FMath::IsFinite(Direction.Y)
        || !FMath::IsFinite(DeltaSeconds) || DeltaSeconds<=0) return;
    auto* Boom=GetPawn()->FindComponentByClass<USpringArmComponent>();
    if(!Boom) return;
    const auto* S=GetDefault<UBoardNavigationSettings>();
    Direction=Direction.GetClampedToMaxSize(1.f);
    const FRotationMatrix Yaw(FRotator(0,Boom->GetComponentRotation().Yaw,0));
    const FVector Move=Yaw.GetUnitAxis(EAxis::X)*Direction.X+Yaw.GetUnitAxis(EAxis::Y)*Direction.Y;
    const FVector2D PreviousPan=CameraPan;
    CameraPan=(CameraPan+FVector2D(Move.X,Move.Y)*FMath::Max(1.f,S->CameraPanSpeed)*FMath::Clamp(S->CameraPanSensitivity,.5f,2.f)*FMath::Min(DeltaSeconds,.1f))
        .GetClampedToMaxSize(FMath::Max(0.f,S->CameraPanRadius));
    if (!CameraPan.Equals(PreviousPan,1.f)) bTutorialPanned=true;
    // The spring arm follows a smoothed target in TickBoardCamera.
}

void ABoardNavigationController::OrbitBoardCamera(FVector2D Degrees)
{
    if(!CanControlBoardCamera() || !FMath::IsFinite(Degrees.X) || !FMath::IsFinite(Degrees.Y)) return;
    auto* Boom=GetPawn()->FindComponentByClass<USpringArmComponent>();
    if(!Boom) return;
    CameraOrbit.X=FMath::Clamp(CameraOrbit.X+Degrees.X,-70.f,70.f);
    const float Pitch=FMath::Clamp(CameraHomeRotation.Pitch+CameraOrbit.Y+Degrees.Y,
        FMath::Max(-85.f,CameraHomeRotation.Pitch-25.f),FMath::Min(-20.f,CameraHomeRotation.Pitch+25.f));
    CameraOrbit.Y=Pitch-CameraHomeRotation.Pitch;
    Boom->SetWorldRotation(FRotator(Pitch,CameraHomeRotation.Yaw+CameraOrbit.X,CameraHomeRotation.Roll));
}

void ABoardNavigationController::ZoomBoardCamera(float Steps)
{
    if(!CanControlBoardCamera() || !FMath::IsFinite(Steps)) return;
    const auto* S=GetDefault<UBoardNavigationSettings>();
    const float PreviousZoom=CameraZoom;
    CameraZoom=FMath::Clamp(CameraZoom-Steps*.1f,FMath::Clamp(S->CameraMinimumZoom,.4f,1.f),FMath::Clamp(S->CameraMaximumZoom,1.f,2.5f));
    if (!FMath::IsNearlyEqual(CameraZoom,PreviousZoom)) bTutorialZoomed=true;
}

void ABoardNavigationController::ResetBoardCamera()
{
    // Home always restores the pawn-centred original isometric view, even with a panel open.
    if(!bCameraInitialized || !GetPawn()) return;
    CameraPan=CameraPanSmoothed=CameraOrbit=FVector2D::ZeroVector; CameraZoom=1.f;
    if(auto* Boom=GetPawn()->FindComponentByClass<USpringArmComponent>())
    {
        Boom->TargetOffset=CameraHomeOffset;
        Boom->SetWorldRotation(CameraHomeRotation);
        Boom->TargetArmLength=CameraHomeLength;
    }
}

void ABoardNavigationController::TickBoardCamera(float DeltaSeconds)
{
    if(!bCameraInitialized || !GetPawn()) return;
    if(CanControlBoardCamera())
    {
        const float Forward=float(IsInputKeyDown(EKeys::W)||IsInputKeyDown(EKeys::Up))-float(IsInputKeyDown(EKeys::S)||IsInputKeyDown(EKeys::Down));
        const float Right=float(IsInputKeyDown(EKeys::D)||IsInputKeyDown(EKeys::Right))-float(IsInputKeyDown(EKeys::A)||IsInputKeyDown(EKeys::Left));
        if(Forward!=0 || Right!=0) PanBoardCamera(FVector2D(Forward,Right),DeltaSeconds);
        if(IsInputKeyDown(EKeys::RightMouseButton))
        {
            float X,Y; GetInputMouseDelta(X,Y);
            OrbitBoardCamera(FVector2D(X*.2f,-Y*.15f));
        }
    }
    if(auto* Boom=GetPawn()->FindComponentByClass<USpringArmComponent>())
    {
        CameraPanSmoothed=FMath::Vector2DInterpTo(CameraPanSmoothed,CameraPan,DeltaSeconds,9.f);
        Boom->TargetOffset=CameraHomeOffset+FVector(CameraPanSmoothed.X,CameraPanSmoothed.Y,0);
        Boom->TargetArmLength=FMath::FInterpTo(Boom->TargetArmLength,CameraHomeLength*CameraZoom,DeltaSeconds,8.f);
    }
}
