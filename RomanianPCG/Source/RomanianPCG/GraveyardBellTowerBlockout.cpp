#include "GraveyardBellTowerBlockout.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AGraveyardBellTowerBlockout::AGraveyardBellTowerBlockout()
{
    PrimaryActorTick.bCanEverTick=false;
    TowerRoot=CreateDefaultSubobject<USceneComponent>(TEXT("TowerRoot"));
    RootComponent=TowerRoot;
    Tags.Add(TEXT("Graveyard.BellTower"));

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
    // 6 m footprint and 10.7 m roof, with ample player headroom above the deck.
    AddBlock(TEXT("Foundation"),FVector(0,0,25),FVector(600,600,50));
    AddBlock(TEXT("UpperDeck"),FVector(0,0,635),FVector(540,540,45));
    AddBlock(TEXT("Roof"),FVector(0,0,1050),FVector(600,600,35));
    for(int32 X=-1;X<=1;X+=2)
        for(int32 Y=-1;Y<=1;Y+=2)
        {
            const FString Name=FString::Printf(TEXT("Post_%d_%d"),X,Y);
            AddBlock(*Name,FVector(X*248.f,Y*248.f,540.f),FVector(44,44,1080));
        }
    // Open ladder-facing (negative X) side; rails on the other three sides.
    AddBlock(TEXT("RailBack"),FVector(0,270,705),FVector(540,28,105));
    AddBlock(TEXT("RailLeft"),FVector(270,0,705),FVector(28,540,105));
    AddBlock(TEXT("RailRight"),FVector(0,-270,705),FVector(540,28,105));
    AddBlock(TEXT("LadderRailNear"),FVector(-305,-62,345),FVector(22,24,630),false);
    AddBlock(TEXT("LadderRailFar"),FVector(-305,62,345),FVector(22,24,630),false);
    for(int32 I=0;I<11;++I)
    {
        const FString Name=FString::Printf(TEXT("LadderRung_%02d"),I);
        AddBlock(*Name,FVector(-305,0,76.f+I*52.f),FVector(23,128,17),false);
    }
    // A simple bell silhouette marks the interactable position above the deck.
    AddBlock(TEXT("BellFrameLeft"),FVector(0,-70,695),FVector(30,26,120));
    AddBlock(TEXT("BellFrameRight"),FVector(0,70,695),FVector(30,26,120));
    AddBlock(TEXT("BellBeam"),FVector(0,0,765),FVector(30,160,22));
    AddBlock(TEXT("BellPlaceholder"),FVector(0,0,708),FVector(95,90,85),false)->ComponentTags.Add(TEXT("Graveyard.Bell.Interact"));
    if(Cube.Succeeded())
        for(UStaticMeshComponent* Block:Blocks) Block->SetStaticMesh(Cube.Object);
}

FVector AGraveyardBellTowerBlockout::GetLadderFoot() const
{
    return GetActorTransform().TransformPosition(FVector(-420,0,95));
}
FVector AGraveyardBellTowerBlockout::GetLadderTop() const
{
    return GetActorTransform().TransformPosition(FVector(-170,0,735));
}
FVector AGraveyardBellTowerBlockout::GetBellLocation() const
{
    return GetActorTransform().TransformPosition(FVector(0,0,705));
}
