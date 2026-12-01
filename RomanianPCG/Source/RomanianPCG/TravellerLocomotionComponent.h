#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TravellerLocomotionComponent.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;

/** Native Mixamo locomotion for both board travel and Graveyard movement. */
UCLASS(ClassGroup=(Animation), meta=(BlueprintSpawnableComponent))
class ROMANIANPCG_API UTravellerLocomotionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTravellerLocomotionComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /** Play the board outcome once, facing the active camera; returns clip duration. */
    float PlayOutcome(bool bWon, const FVector& CameraLocation);
    void ClearOutcome();
    /** Temporarily yield mesh animation ownership to a scripted traversal. */
    void SetTraversalAnimationLock(bool bLocked);

private:
    UPROPERTY()
    TObjectPtr<UAnimSequence> Idle;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Walk;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Run;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Celebrate;
    UPROPERTY()
    TObjectPtr<UAnimSequence> Sad;
    UPROPERTY()
    TObjectPtr<USkeletalMeshComponent> TargetMesh;
    UPROPERTY()
    TObjectPtr<UAnimSequence> CurrentSequence;
    FVector PreviousLocation = FVector::ZeroVector;
    float SmoothedSpeed = 0.0f;
    float BiomeStepDistance = 0.0f;
    int32 BiomeStepIndex = 0;
    FRotator OriginalMeshRotation = FRotator::ZeroRotator;
    bool bOutcomeActive = false;
    bool bTraversalAnimationLocked = false;
};