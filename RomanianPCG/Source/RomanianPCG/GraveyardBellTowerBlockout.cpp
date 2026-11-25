#include "GraveyardBellTowerBlockout.h"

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
    LadderBottomStart=CreateDefaultSubobject<USceneComponent>(TEXT("LadderBottomStart"));
    LadderBottomStart->SetupAttachment(TowerRoot);
    LadderBottomStart->SetRelativeLocation(FVector(-380.f,0.f,95.f));
    LadderTopStart=CreateDefaultSubobject<USceneComponent>(TEXT("LadderTopStart"));
    LadderTopStart->SetupAttachment(TowerRoot);
    LadderTopStart->SetRelativeLocation(FVector(-380.f,0.f,555.f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto AddBlock=[this](const TCHAR* Name,const FVector& Position,const FVector& Dimensions,bool bSolid=true)
    {
        UStaticMeshComponent* Block=CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Block->SetupAttachment(TowerRoot);
        Block->SetRelativeLocation(Position);
        Block->SetRelativeScale3D(Dimensions/100.f);
        Block->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
        Blocks.Add(Block);
        return Block;
    };
    // Slightly wider 6.6 m footprint, with the roof raised to 12.7 m.
    AddBlock(TEXT("Foundation"),FVector(0,0,25),FVector(660,660,50));
    AddBlock(TEXT("UpperDeck"),FVector(0,0,635),FVector(600,600,45));
    AddBlock(TEXT("Roof"),FVector(0,0,1250),FVector(690,690,40));
    for(int32 X=-1;X<=1;X+=2)
        for(int32 Y=-1;Y<=1;Y+=2)
        {
            const FString Name=FString::Printf(TEXT("Post_%d_%d"),X,Y);
            AddBlock(*Name,FVector(X*277.f,Y*277.f,640.f),FVector(48,48,1280));
        }
    // Open ladder-facing (negative X) side; rails on the other three sides.
    AddBlock(TEXT("RailBack"),FVector(0,300,705),FVector(600,28,105));
    AddBlock(TEXT("RailLeft"),FVector(300,0,705),FVector(28,600,105));
    AddBlock(TEXT("RailRight"),FVector(0,-300,705),FVector(600,28,105));
    // Invisible player blockers protect the open-sided prototype deck.
    // The negative-X side also covers the ladder opening: only Space traversal passes it.
    for(int32 Side=0;Side<4;++Side)
    {
        const bool bXAxis=Side<2;
        const float Sign=(Side%2==0) ? -1.f : 1.f;
        UStaticMeshComponent* Barrier=AddBlock(
            *FString::Printf(TEXT("DeckSafetyBarrier_%d"),Side),
            bXAxis ? FVector(Sign*298.f,0.f,785.f) : FVector(0.f,Sign*298.f,785.f),
            bXAxis ? FVector(30.f,600.f,260.f) : FVector(600.f,30.f,260.f));
        Barrier->SetVisibility(false);
    }
    AddBlock(TEXT("LadderRailNear"),FVector(-338,-62,345),FVector(22,24,630),false);
    AddBlock(TEXT("LadderRailFar"),FVector(-338,62,345),FVector(22,24,630),false);
    for(int32 I=0;I<11;++I)
    {
        const FString Name=FString::Printf(TEXT("LadderRung_%02d"),I);
        AddBlock(*Name,FVector(-338,0,76.f+I*52.f),FVector(23,128,17),false);
    }
    // Bell hangs from its own pivot and swings under a higher timber beam.
    AddBlock(TEXT("BellFrameLeft"),FVector(0,-110,1000),FVector(32,30,250));
    AddBlock(TEXT("BellFrameRight"),FVector(0,110,1000),FVector(32,30,250));
    AddBlock(TEXT("BellBeam"),FVector(0,0,1120),FVector(32,250,28));
    BellPivot=CreateDefaultSubobject<USceneComponent>(TEXT("BellSwingPivot"));
    BellPivot->SetupAttachment(TowerRoot);
    BellPivot->SetRelativeLocation(FVector(0,0,1050));
    BellCylinder=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BellCylinder"));
    BellCylinder->SetupAttachment(BellPivot);
    BellCylinder->SetMobility(EComponentMobility::Movable);
    BellCylinder->SetRelativeLocation(FVector(0,0,-102));
    BellCylinder->SetRelativeScale3D(FVector(1.35f,1.35f,1.7f));
    BellCylinder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BellCylinder->ComponentTags.Add(TEXT("Graveyard.Bell.Interact"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if(Cylinder.Succeeded()) BellCylinder->SetStaticMesh(Cylinder.Object);
    BellFeedbackLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("BellFeedbackLight"));
    BellFeedbackLight->SetupAttachment(BellPivot);
    BellFeedbackLight->SetRelativeLocation(FVector(0,0,-125.f));
    BellFeedbackLight->SetIntensity(0.f);
    BellFeedbackLight->SetAttenuationRadius(350.f);
    BellFeedbackLight->SetCastShadows(false);
    if(Cube.Succeeded())
        for(UStaticMeshComponent* Block:Blocks) Block->SetStaticMesh(Cube.Object);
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
    return GetActorTransform().TransformPosition(FVector(-200,0,735));
}
FVector AGraveyardBellTowerBlockout::GetBellLocation() const
{
    return GetActorTransform().TransformPosition(FVector(0,0,735));
}

FVector AGraveyardBellTowerBlockout::GetBellVisualLocation() const
{
    return GetActorTransform().TransformPosition(FVector(0,0,950));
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
    // Keep the next strike behind the physical swing and the note attack, but
    // do not gate on the full recorded reverb tail (some samples ring for seconds).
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
    // Forward/back use pitch, left/right use roll.
    const float Pitch=SwingDirection==0 ? Angle : SwingDirection==1 ? -Angle : 0.f;
    const float Roll=SwingDirection==2 ? Angle : SwingDirection==3 ? -Angle : 0.f;
    BellPivot->SetRelativeRotation(FRotator(Pitch,0.f,Roll));
    if(SwingElapsed>=SwingMinimumDuration)
    {
        bSwinging=false;
        BellPivot->SetRelativeRotation(FRotator::ZeroRotator);
    }
    return bAtPeak;
}

void AGraveyardBellTowerBlockout::CancelBellSwing()
{
    bSwinging=false;
    if(BellPivot) BellPivot->SetRelativeRotation(FRotator::ZeroRotator);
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
    if(!BellCylinder) return;
    if(!BellMaterial)
        BellMaterial=BellCylinder->CreateAndSetMaterialInstanceDynamic(0);
    if(!BellMaterial) return;
    TintElapsed=FMath::Max(0.f,TintElapsed-DeltaSeconds);
    if(BellFeedbackLight) BellFeedbackLight->SetIntensity(26000.f*FMath::Clamp(TintElapsed/.65f,0.f,1.f));
    const float Blend=FMath::Clamp(TintElapsed/.6f,0.f,1.f);
    const FLinearColor Neutral(.74f,.63f,.37f);
    BellMaterial->SetVectorParameterValue(TEXT("Color"),FMath::Lerp(Neutral,TintColor,Blend));
}
