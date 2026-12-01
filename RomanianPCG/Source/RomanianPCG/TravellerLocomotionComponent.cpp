#include "TravellerLocomotionComponent.h"
#include "BoardNavigationController.h"
#include "BoardSfxBank.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

UTravellerLocomotionComponent::UTravellerLocomotionComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAsset(
        TEXT("/Game/RomanianPCG/Characters/Player/Anims/Anim_Traveller_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAsset(
        TEXT("/Game/RomanianPCG/Characters/Player/Anims/Anim_Traveller_Walk"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAsset(
        TEXT("/Game/RomanianPCG/Characters/Player/Anims/Anim_Traveller_Run"));
    Idle = IdleAsset.Object;
    Walk = WalkAsset.Object;
    Run = RunAsset.Object;
    static ConstructorHelpers::FObjectFinder<UAnimSequence> CelebrateAsset(
        TEXT("/Game/RomanianPCG/Characters/Player/Anims/Anim_Traveller_Celebrate"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> SadAsset(
        TEXT("/Game/RomanianPCG/Characters/Player/Anims/Anim_Traveller_Sad"));
    Celebrate = CelebrateAsset.Object;
    Sad = SadAsset.Object;
}

void UTravellerLocomotionComponent::BeginPlay()
{
    Super::BeginPlay();
    PreviousLocation = GetOwner()->GetActorLocation();
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    TargetMesh = Character ? Character->GetMesh() : GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
    if (TargetMesh && Idle)
    {
        OriginalMeshRotation = TargetMesh->GetRelativeRotation();
        TargetMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        TargetMesh->PlayAnimation(Idle, true);
        CurrentSequence = Idle;
    }
}

float UTravellerLocomotionComponent::PlayOutcome(bool bWon, const FVector& CameraLocation)
{
    if (!TargetMesh) return 0.0f;
    UAnimSequence* Clip = bWon ? Celebrate.Get() : Sad.Get();
    if (!Clip) return 0.0f;

    bOutcomeActive = true;
    // The imported mesh already uses a -90 degree facing correction. Retain that correction
    // while rotating just the mesh toward the camera, leaving actor/camera navigation intact.
    const FVector ToCamera = CameraLocation - GetOwner()->GetActorLocation();
    if (!ToCamera.GetSafeNormal2D().IsNearlyZero())
    {
        const float DeltaYaw = FMath::FindDeltaAngleDegrees(
            GetOwner()->GetActorRotation().Yaw, ToCamera.Rotation().Yaw);
        TargetMesh->SetRelativeRotation(FRotator(
            OriginalMeshRotation.Pitch, OriginalMeshRotation.Yaw + DeltaYaw, OriginalMeshRotation.Roll));
    }
    TargetMesh->PlayAnimation(Clip, true);
    CurrentSequence = Clip;
    return Clip->GetPlayLength();
}

void UTravellerLocomotionComponent::ClearOutcome()
{
    if (!bOutcomeActive) return;
    bOutcomeActive = false;
    if (TargetMesh)
    {
        TargetMesh->SetRelativeRotation(OriginalMeshRotation);
        if (Idle) TargetMesh->PlayAnimation(Idle, true);
    }
    CurrentSequence = Idle;
    SmoothedSpeed = 0.0f;
    PreviousLocation = GetOwner()->GetActorLocation();
}

void UTravellerLocomotionComponent::SetTraversalAnimationLock(bool bLocked)
{
    bTraversalAnimationLocked=bLocked;
    PreviousLocation=GetOwner()->GetActorLocation();
    SmoothedSpeed=0.f;
    BiomeStepDistance=0.f;
    if(!bLocked)
    {
        CurrentSequence=nullptr; // Force idle on the next ordinary locomotion tick.
        if(TargetMesh && Idle) TargetMesh->PlayAnimation(Idle,true);
    }
}

void UTravellerLocomotionComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!TargetMesh || bOutcomeActive || bTraversalAnimationLocked || DeltaTime <= SMALL_NUMBER)
    {
        return;
    }
    // Graveyard uses normal walking by default. Hold Shift to sprint.
    // Board movement is driven separately by its navigation controller.
    if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        if (!Cast<ABoardNavigationController>(Character->GetController()))
        {
            const APlayerController* PC = Cast<APlayerController>(Character->GetController());
            const bool bSprint = PC && (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
            Character->GetCharacterMovement()->MaxWalkSpeed = bSprint ? 650.0f : 230.0f;
        }
    }
    const FVector CurrentLocation = GetOwner()->GetActorLocation();
    const FVector Delta = CurrentLocation - PreviousLocation;
    PreviousLocation = CurrentLocation;

    // Ignore transition teleports. Board movement is path-driven rather than velocity-based.
    const float Speed = Delta.Size2D() > 500.0f ? 0.0f : Delta.Size2D() / DeltaTime;
    SmoothedSpeed = FMath::FInterpTo(SmoothedSpeed, FMath::Clamp(Speed, 0.0f, 600.0f), DeltaTime, 8.0f);
    // Discrete biome footfalls, distance-based so sprinting cannot flood audio.
    const ACharacter* Traveller = Cast<ACharacter>(GetOwner());
    if (Traveller && Traveller->GetController()
        && !Cast<ABoardNavigationController>(Traveller->GetController())
        && Speed > 35.f && Delta.Size2D() <= 500.f)
    {
        BiomeStepDistance += Delta.Size2D();
        if (BiomeStepDistance >= (Speed > 420.f ? 280.f : 145.f))
        {
            BiomeStepDistance = 0.f;
            static const FName Steps[] = {TEXT("BiomeFootstep1"), TEXT("BiomeFootstep2"), TEXT("BiomeFootstep3")};
            UBoardSfxBank::Play(this, Steps[BiomeStepIndex++ % UE_ARRAY_COUNT(Steps)]);
        }
    }
    else if (Speed <= 35.f) BiomeStepDistance = 0.f;
    UAnimSequence* Desired = SmoothedSpeed > 460.0f && Run ? Run.Get()
        : SmoothedSpeed > 10.0f && Walk ? Walk.Get() : Idle.Get();
    if (Desired && CurrentSequence != Desired)
    {
        TargetMesh->PlayAnimation(Desired, true);
        CurrentSequence = Desired;
    }
}