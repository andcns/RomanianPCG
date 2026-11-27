#include "GraveyardBellTowerBlockout.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AGraveyardBellTowerBlockout::AGraveyardBellTowerBlockout()
{
    PrimaryActorTick.bCanEverTick=true;
    TowerRoot=CreateDefaultSubobject<USceneComponent>(TEXT("TowerRoot"));
    RootComponent=TowerRoot;
    Tags.Add(TEXT("Graveyard.BellTower"));

    // All imported objects were exported together at the approved Blender size.
    // Individual FBX mesh pivots are kept so the three moving parts animate independently.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredTower(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_Tower.bellTower_Tower"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredLadder(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_Ladder.bellTower_Ladder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredHolder(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_bellHolder.bellTower_bellHolder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredBell(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_BellBody.bellTower_BellBody"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredClapper(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_bellClapper.bellTower_bellClapper"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> AuthoredRope(
        TEXT("/Game/RomanianPCG/Art/Authored/EnvModels/bellTower_bellRope.bellTower_bellRope"));

    TowerMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredTower"));
    TowerMesh->SetupAttachment(TowerRoot);
    if(AuthoredTower.Succeeded()) TowerMesh->SetStaticMesh(AuthoredTower.Object);
    TowerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    LadderMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredLadder"));
    LadderMesh->SetupAttachment(TowerRoot);
    // Exported mesh origin in Blender: (-0.836, 0.878, 0.014) metres.
    // Blender -Y forward maps to UE +X; use the same position for rung sockets.
    LadderMesh->SetRelativeLocation(FVector(52.f,88.f,0.f));
    if(AuthoredLadder.Succeeded()) LadderMesh->SetStaticMesh(AuthoredLadder.Object);
    LadderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    BellHolderMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredBellHolder"));
    BellHolderMesh->SetupAttachment(TowerRoot);
    // The imported holder vertices are already positioned in tower-local coordinates.
    if(AuthoredHolder.Succeeded()) BellHolderMesh->SetStaticMesh(AuthoredHolder.Object);
    BellHolderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    BellPivot=CreateDefaultSubobject<USceneComponent>(TEXT("BellSwingPivot"));
    BellPivot->SetupAttachment(TowerRoot);
    BellPivot->SetRelativeLocation(FVector(2.2f,.4f,1341.5f));
    BellCylinder=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredBellBody"));
    BellCylinder->SetupAttachment(BellPivot);
    BellCylinder->SetRelativeLocation(FVector(0.f,0.f,-1341.5f));
    BellCylinder->SetMobility(EComponentMobility::Movable);
    if(AuthoredBell.Succeeded()) BellCylinder->SetStaticMesh(AuthoredBell.Object);
    BellCylinder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BellCylinder->ComponentTags.Add(TEXT("Graveyard.Bell.Interact"));

    ClapperPivot=CreateDefaultSubobject<USceneComponent>(TEXT("ClapperLagPivot"));
    ClapperPivot->SetupAttachment(BellPivot);
    ClapperPivot->SetRelativeLocation(FVector(1.5f,-.3f,-166.f));
    ClapperMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredClapper"));
    ClapperMesh->SetupAttachment(ClapperPivot);
    ClapperMesh->SetRelativeLocation(FVector(0.f,0.f,-1175.5f));
    ClapperMesh->SetMobility(EComponentMobility::Movable);
    if(AuthoredClapper.Succeeded()) ClapperMesh->SetStaticMesh(AuthoredClapper.Object);
    ClapperMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    RopePivot=CreateDefaultSubobject<USceneComponent>(TEXT("RopeLagPivot"));
    RopePivot->SetupAttachment(ClapperPivot);
    // Start the flexible-looking rope at the bottom of the clapper, not inside the bell.
    RopePivot->SetRelativeLocation(FVector(0.f,0.f,-146.5f));
    RopeMesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredRope"));
    RopeMesh->SetupAttachment(RopePivot);
    RopeMesh->SetMobility(EComponentMobility::Movable);
    RopeMesh->SetRelativeScale3D(FVector(1.f,1.f,.55f));
    RopeMesh->SetRelativeLocation(FVector(0.f,0.f,-714.5f));
    if(AuthoredRope.Succeeded()) RopeMesh->SetStaticMesh(AuthoredRope.Object);
    RopeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    LadderBottomStart=CreateDefaultSubobject<USceneComponent>(TEXT("LadderBottomStart"));
    LadderBottomStart->SetupAttachment(TowerRoot);
    LadderBottomStart->SetRelativeLocation(FVector(0.f,0.f,95.f));
    LadderTopStart=CreateDefaultSubobject<USceneComponent>(TEXT("LadderTopStart"));
    LadderTopStart->SetupAttachment(TowerRoot);
    LadderTopStart->SetRelativeLocation(FVector(0.f,0.f,700.f));
    LadderTopLanding=CreateDefaultSubobject<USceneComponent>(TEXT("LadderTopLanding"));
    LadderTopLanding->SetupAttachment(TowerRoot);
    LadderTopLanding->SetRelativeLocation(FVector(0.f,0.f,785.f));

    // Use fitted primitive collision, NOT the imported one-piece convex hull.
    // Four columns leave the ground-level passage walkable; deck is traversable.
    auto AddCollider=[this](const TCHAR* Name,const FVector& Center,const FVector& HalfSize)
    {
        UBoxComponent* Box=CreateDefaultSubobject<UBoxComponent>(Name);
        Box->SetupAttachment(TowerRoot);
        Box->SetRelativeLocation(Center);
        Box->SetBoxExtent(HalfSize);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        CollisionPieces.Add(Box);
    };
    AddCollider(TEXT("TowerColumn_00"),FVector(-430,-430,340),FVector(70,70,340));
    AddCollider(TEXT("TowerColumn_01"),FVector(-430,430,340),FVector(70,70,340));
    AddCollider(TEXT("TowerColumn_10"),FVector(430,-430,340),FVector(70,70,340));
    AddCollider(TEXT("TowerColumn_11"),FVector(430,430,340),FVector(70,70,340));
    // Four strips leave a real central opening for the ladder (no invisible lid).
    AddCollider(TEXT("UpperDeck_North"),FVector(0,335,680),FVector(455,120,20));
    AddCollider(TEXT("UpperDeck_South"),FVector(0,-335,680),FVector(455,120,20));
    AddCollider(TEXT("UpperDeck_East"),FVector(335,0,680),FVector(120,215,20));
    AddCollider(TEXT("UpperDeck_West"),FVector(-335,0,680),FVector(120,215,20));
    // Safe invisible floor across the ladder opening. The climb is a scripted
    // teleport/traversal, so keeping this collision enabled prevents accidental falls.
    AddCollider(TEXT("LadderOpening_SafetyFloor"),FVector(0,0,680),FVector(215,215,20));
    // Guardrails are separate invisible blocking volumes and can be fitted to
    // the authored railings with preview gizmos in LVL_Biome_Graveyard.
    AddCollider(TEXT("Guard_North"),FVector(0,475,885),FVector(480,35,205));
    AddCollider(TEXT("Guard_South"),FVector(0,-475,885),FVector(480,35,205));
    AddCollider(TEXT("Guard_East"),FVector(475,0,885),FVector(35,480,205));
    AddCollider(TEXT("Guard_West"),FVector(-475,0,885),FVector(35,480,205));
    // The authored ladder mesh has no simple collision. A thin dedicated blocker
    // prevents walking straight through the rungs without closing the tower passage.
    // Append after existing pieces so saved manual collider indices remain stable.
    AddCollider(TEXT("Ladder_Rungs"),FVector(52.f,88.f,340.f),FVector(30.f,75.f,340.f));
    // The player is already placed above deck level after the ladder traversal.

    BellFeedbackLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("BellFeedbackLight"));
    BellFeedbackLight->SetupAttachment(BellPivot);
    BellFeedbackLight->SetRelativeLocation(FVector(0,0,-125.f));
    BellFeedbackLight->SetIntensity(0.f);
    BellFeedbackLight->SetAttenuationRadius(350.f);
    BellFeedbackLight->SetCastShadows(false);
}

void AGraveyardBellTowerBlockout::ApplyManualTuning(const FVector& LadderOffset, const TArray<FTransform>& ColliderAdjustments)
{
    LadderMesh->AddRelativeLocation(LadderOffset);
    LadderBottomStart->AddRelativeLocation(LadderOffset);
    LadderTopStart->AddRelativeLocation(LadderOffset);
    LadderTopLanding->AddRelativeLocation(LadderOffset);
    for(int32 Index=0;Index<CollisionPieces.Num() && Index<ColliderAdjustments.Num();++Index)
    {
        UBoxComponent* Box=CollisionPieces[Index];
        if(Box) Box->SetRelativeTransform(ColliderAdjustments[Index]*Box->GetRelativeTransform());
    }
    // Fit the ladder blocker to the actual imported mesh bounds, rather than
    // guessing which axis the Blender export used for the ladder's depth.
    // The authored ladder is a separate static mesh; its bounds follow manual offsets.
    if(!CollisionPieces.IsEmpty() && CollisionPieces.Last() && LadderMesh->GetStaticMesh())
    {
        FVector Min,Max;
        LadderMesh->GetLocalBounds(Min,Max);
        UBoxComponent* LadderBox=CollisionPieces.Last();
        LadderBox->SetRelativeLocation(LadderMesh->GetRelativeTransform().TransformPosition((Min+Max)*.5f));
        LadderBox->SetRelativeRotation(LadderMesh->GetRelativeRotation());
        LadderBox->SetBoxExtent((Max-Min)*.5f+FVector(5.f,5.f,5.f));
    }
}

FVector AGraveyardBellTowerBlockout::GetLadderFoot() const
{
    return LadderBottomStart->GetComponentLocation();
}

FVector AGraveyardBellTowerBlockout::GetLadderClimbStart(bool bDescending) const
{
    return (bDescending ? LadderTopStart : LadderBottomStart)->GetComponentLocation();
}

FVector AGraveyardBellTowerBlockout::GetLadderTop() const
{
    return LadderTopLanding->GetComponentLocation();
}

FVector AGraveyardBellTowerBlockout::GetBellLocation() const
{
    return GetActorTransform().TransformPosition(FVector(0,0,785));
}

FVector AGraveyardBellTowerBlockout::GetBellVisualLocation() const
{
    return BellPivot->GetComponentLocation()+FVector(0,0,-160.f);
}

bool AGraveyardBellTowerBlockout::BeginBellSwing(uint8 Direction)
{
    if(bSwinging || Direction>3) return false;
    bSwinging=true;
    bPeakPlayed=false;
    SwingDirection=Direction;
    SwingElapsed=0.f;
    SwingMinimumDuration=1.f;
    return true;
}

void AGraveyardBellTowerBlockout::HoldBellUntilNoteEnds(float Seconds)
{
    SwingMinimumDuration=FMath::Max(1.2f,SwingElapsed+FMath::Clamp(Seconds*.35f,.2f,.8f));
}

bool AGraveyardBellTowerBlockout::AdvanceBellSwing(float DeltaSeconds,uint8& PeakDirection)
{
    if(!bSwinging || !BellPivot) return false;
    SwingElapsed+=DeltaSeconds;
    float Angle=0.f;
    if(SwingElapsed<.34f)
        Angle=28.f*FMath::Sin((SwingElapsed/.34f)*HALF_PI);
    else if(SwingElapsed<.70f)
        Angle=28.f*FMath::Cos(((SwingElapsed-.34f)/.36f)*HALF_PI);
    else if(SwingElapsed<1.f)
        Angle=-7.f*FMath::Sin(((SwingElapsed-.70f)/.30f)*PI);
    const bool bAtPeak=!bPeakPlayed && SwingElapsed>=.34f;
    if(bAtPeak) { bPeakPlayed=true; PeakDirection=SwingDirection; }
    const float Pitch=SwingDirection==0 ? Angle : SwingDirection==1 ? -Angle : 0.f;
    const float Roll=SwingDirection==2 ? Angle : SwingDirection==3 ? -Angle : 0.f;
    BellPivot->SetRelativeRotation(FRotator(Pitch,0.f,Roll));
    // The clapper moves with a delay and briefly counter-swings. The rope
    // is a separate rigid segment with lighter lag; a deforming rig can follow later.
    const float Lag=-Angle*.55f+FMath::Sin(SwingElapsed*12.f)*5.f*FMath::Clamp(1.f-SwingElapsed,0.f,1.f);
    if(ClapperPivot) ClapperPivot->SetRelativeRotation(FRotator(Pitch!=0.f ? Lag : 0.f,0.f,Roll!=0.f ? Lag : 0.f));
    if(RopePivot) RopePivot->SetRelativeRotation(FRotator(Pitch!=0.f ? -Lag*.25f : 0.f,0.f,Roll!=0.f ? -Lag*.25f : 0.f));
    if(SwingElapsed>=SwingMinimumDuration)
    {
        bSwinging=false;
        CancelBellSwing();
    }
    return bAtPeak;
}

void AGraveyardBellTowerBlockout::CancelBellSwing()
{
    bSwinging=false;
    if(BellPivot) BellPivot->SetRelativeRotation(FRotator::ZeroRotator);
    if(ClapperPivot) ClapperPivot->SetRelativeRotation(FRotator::ZeroRotator);
    if(RopePivot) RopePivot->SetRelativeRotation(FRotator::ZeroRotator);
}

void AGraveyardBellTowerBlockout::FlashBell(bool bCorrect)
{
    TintColor=bCorrect ? FLinearColor(.15f,1.f,.23f) : FLinearColor(1.f,.12f,.09f);
    TintElapsed=1.1f;
    if(BellFeedbackLight)
    {
        BellFeedbackLight->SetLightColor(TintColor);
        BellFeedbackLight->SetIntensity(26000.f);
    }
}

void AGraveyardBellTowerBlockout::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    TintElapsed=FMath::Max(0.f,TintElapsed-DeltaSeconds);
    if(BellFeedbackLight) BellFeedbackLight->SetIntensity(26000.f*FMath::Clamp(TintElapsed/.65f,0.f,1.f));
    if(!BellCylinder) return;
    if(!BellMaterial) BellMaterial=BellCylinder->CreateAndSetMaterialInstanceDynamic(0);
    if(!BellMaterial) return;
    const float Blend=FMath::Clamp(TintElapsed/.6f,0.f,1.f);
    const FLinearColor Neutral(.74f,.63f,.37f);
    BellMaterial->SetVectorParameterValue(TEXT("Color"),FMath::Lerp(Neutral,TintColor,Blend));
}
