#include "Modules/ModuleManager.h"
#include "CampAtlasPainterLibrary.h"
#include "Editor.h"
#include "Selection.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

static const FName AtlasPainterTabName(TEXT("CampAtlasPainterTab"));

class FCampAtlasPainterModule : public IModuleInterface
{
    int32 Island = 0, Tile = 0, AtlasFamily = 0;
    float RepeatU = 1, RepeatV = 1, Rotation = 0, OffsetU = 0, OffsetV = 0;
    FText Status = FText::FromString(TEXT("Select a Static Mesh asset in Content Browser, then Refresh."));
    TSharedPtr<STextBlock> StatusText;
    TStrongObjectPtr<UTexture2D> DisplayAtlas;
    TArray<FSlateBrush> CellBrushes;

    void RefreshAtlasThumbnails()
    {
        static const TCHAR* TexturePaths[] = {
            TEXT("/Game/RomanianPCG/Art/Atlas/T_Props_BaseColor.T_Props_BaseColor"),
            TEXT("/Game/RomanianPCG/Art/Atlas/T_Architecture_BaseColor.T_Architecture_BaseColor"),
            TEXT("/Game/RomanianPCG/Art/Atlas/T_Nature_BaseColor.T_Nature_BaseColor"),
            TEXT("/Game/RomanianPCG/Art/Atlas/T_Roofing_BaseColor.T_Roofing_BaseColor")
        };
        DisplayAtlas = TStrongObjectPtr<UTexture2D>(LoadObject<UTexture2D>(nullptr,
            TexturePaths[FMath::Clamp(AtlasFamily, 0, 3)]));
        CellBrushes.SetNum(16);
        for(int32 Index=0;Index<16;++Index)
        {
            FSlateBrush& Brush=CellBrushes[Index];
            Brush.DrawAs=ESlateBrushDrawType::Image;
            Brush.SetImageSize(FVector2D(72.f,72.f));
            Brush.SetResourceObject(DisplayAtlas.Get());
            const FVector2f Min((Index%4)*.25f,(Index/4)*.25f);
            Brush.SetUVRegion(FBox2f(Min,Min+FVector2f(.25f,.25f)));
        }
    }

    UStaticMesh* SelectedMesh() const
    {
        if (!GEditor) return nullptr;
        if (UStaticMesh* Asset = GEditor->GetSelectedObjects()->GetTop<UStaticMesh>()) return Asset;
        if (USelection* SelectedComponents = GEditor->GetSelectedComponents())
        {
            for (FSelectionIterator It(*SelectedComponents); It; ++It)
            {
                if (UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(*It))
                    if (UStaticMesh* Mesh = Component->GetStaticMesh()) return Mesh;
            }
        }
        if (AActor* Actor = GEditor->GetSelectedActors()->GetTop<AActor>())
        {
            if (AStaticMeshActor* StaticActor = Cast<AStaticMeshActor>(Actor))
                return StaticActor->GetStaticMeshComponent()->GetStaticMesh();
            TArray<UStaticMeshComponent*> Components;
            Actor->GetComponents<UStaticMeshComponent>(Components);
            if (Components.Num() == 1) return Components[0]->GetStaticMesh();
        }
        return nullptr;
    }

    void Report(const FString& Value)
    {
        Status = FText::FromString(Value);
        if (StatusText.IsValid()) StatusText->SetText(Status);
        UE_LOG(LogTemp, Display, TEXT("CampAtlasPainter: %s"), *Value);
    }

    bool Save(UStaticMesh* Mesh)
    {
        if (!Mesh) return false;
        UPackage* Package = Mesh->GetOutermost();
        if (!Package) return false;
        const FString Filename = FPackageName::LongPackageNameToFilename(
            Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        Args.SaveFlags = SAVE_None;
        return UPackage::SavePackage(Package, Mesh, *Filename, Args);
    }

    UMaterialInterface* AtlasMaterial() const
    {
        static const TCHAR* Paths[] = {
            TEXT("/Game/RomanianPCG/Art/Atlas/MI_CampAtlas_Props.MI_CampAtlas_Props"),
            TEXT("/Game/RomanianPCG/Art/Atlas/MI_CampAtlas_Architecture.MI_CampAtlas_Architecture"),
            TEXT("/Game/RomanianPCG/Art/Atlas/MI_CampAtlas_Nature.MI_CampAtlas_Nature"),
            TEXT("/Game/RomanianPCG/Art/Atlas/MI_CampAtlas_Roofing.MI_CampAtlas_Roofing")
        };
        return LoadObject<UMaterialInterface>(nullptr, Paths[FMath::Clamp(AtlasFamily, 0, 3)]);
    }

    FReply Refresh()
    {
        UStaticMesh* Mesh = SelectedMesh();
        if (!Mesh) Report(TEXT("Select a Static Mesh asset; generated ISM actors have multiple meshes."));
        else Report(FString::Printf(TEXT("%s: %d source UV islands, %d material slots. Indices begin at 0."),
             *Mesh->GetName(), UCampAtlasPainterLibrary::GetUVIslandCount(Mesh),
             Mesh->GetStaticMaterials().Num()));
        return FReply::Handled();
    }

    bool Paint(UStaticMesh* Mesh, int32 IslandIndex, FString& Result)
    {
        const bool OK=UCampAtlasPainterLibrary::PaintUVIsland(
            Mesh, IslandIndex, Tile, RepeatU, RepeatV, Rotation, OffsetU, OffsetV, Result);
        if(!OK) return false;
        if(Mesh->GetStaticMaterials().Num()==1)
        {
            if(UMaterialInterface* Material=AtlasMaterial())
            {
                Mesh->SetMaterial(0,Material);
                Result+=FString::Printf(TEXT(" Material: %s."),*Material->GetName());
            }
        }
        else Result+=TEXT(" Multiple material slots: assign the appropriate atlas to its slot separately.");
        return true;
    }

    FReply Apply()
    {
        UStaticMesh* Mesh = SelectedMesh();
        if (!Mesh) { Report(TEXT("No Static Mesh selected.")); return FReply::Handled(); }
        FString Result;
        const bool OK = Paint(Mesh, Island, Result);
        const bool Saved = OK && Save(Mesh);
        Report((OK && Saved ? TEXT("PAINTED AND SAVED: ") : TEXT("ERROR: ")) + Result
            + (OK ? TEXT(" ") + UCampAtlasPainterLibrary::DescribeUVIsland(Mesh, Island) : TEXT(""))
            + (OK && !Saved ? TEXT(" Mesh save failed.") : TEXT("")));
        return FReply::Handled();
    }

    FReply ApplyAll()
    {
        UStaticMesh* Mesh = SelectedMesh();
        if (!Mesh) { Report(TEXT("No Static Mesh selected.")); return FReply::Handled(); }
        if (Mesh->GetNumLODs() != 1)
        {
            Report(TEXT("Multiple LODs detected. Paint manually or create a safe LOD0-only duplicate."));
            return FReply::Handled();
        }
        const int32 Count = UCampAtlasPainterLibrary::GetUVIslandCount(Mesh);
        if (Count <= 0 || Count > 500)
        {
            Report(TEXT("Invalid island count or over 500; aborted."));
            return FReply::Handled();
        }
        FString Result;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            if (!Paint(Mesh, Index, Result))
            {
                Report(FString::Printf(TEXT("Stopped at island %d: %s"), Index, *Result));
                return FReply::Handled();
            }
        }
        const bool Saved = Save(Mesh);
        Report(FString::Printf(TEXT("Painted %d islands on %s. %s"),
            Count, *Mesh->GetName(), Saved ? TEXT("Saved.") : TEXT("SAVE FAILED.")));
        return FReply::Handled();
    }

    FReply AssignMaterial()
    {
        UStaticMesh* Mesh = SelectedMesh();
        if (!Mesh) { Report(TEXT("No Static Mesh selected.")); return FReply::Handled(); }
        UMaterialInterface* Material = AtlasMaterial();
        if (!Material) { Report(TEXT("Atlas material asset missing.")); return FReply::Handled(); }
        if (Mesh->GetNumLODs() != 1)
        {
            Report(TEXT("Multiple LODs detected; refusing automatic conversion."));
            return FReply::Handled();
        }
        for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
            Mesh->SetMaterial(Slot, Material);
        const bool Saved = Save(Mesh);
        Report(FString::Printf(TEXT("Assigned %s to %s. %s"),
            *Material->GetName(), *Mesh->GetName(), Saved ? TEXT("Saved.") : TEXT("SAVE FAILED.")));
        return FReply::Handled();
    }

    FReply PaintSelectedAssets()
    {
        if (!GEditor) return FReply::Handled();
        TArray<UStaticMesh*> Meshes;
        for (FSelectionIterator It(*GEditor->GetSelectedObjects()); It; ++It)
        {
            if (UStaticMesh* Mesh = Cast<UStaticMesh>(*It))
                Meshes.AddUnique(Mesh);
        }
        if (Meshes.IsEmpty() || Meshes.Num() > 50)
        {
            Report(TEXT("Content Browser: select 1..50 Static Mesh assets for batch painting."));
            return FReply::Handled();
        }
        UMaterialInterface* Material = AtlasMaterial();
        if (!Material) { Report(TEXT("Atlas material not found.")); return FReply::Handled(); }
        const FString BackupDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("CampAtlasPainterBackups"));
        IFileManager::Get().MakeDirectory(*BackupDir, true);
        int32 Painted = 0, Skipped = 0;
        for (UStaticMesh* Mesh : Meshes)
        {
            const FString PackageName = Mesh->GetOutermost()->GetName();
            if (PackageName.Contains(TEXT("/Kenney_HexKit/")) || Mesh->GetNumLODs() != 1)
            { ++Skipped; continue; }
            const int32 Count = UCampAtlasPainterLibrary::GetUVIslandCount(Mesh);
            if (Count <= 0 || Count > 120) { ++Skipped; continue; }
            const FString Source = FPackageName::LongPackageNameToFilename(
                PackageName, FPackageName::GetAssetPackageExtension());
            FString SafeName = PackageName;
            SafeName.ReplaceInline(TEXT("/"), TEXT("_"));
            const FString Backup = FPaths::Combine(BackupDir, SafeName + TEXT(".uasset"));
            if (!IFileManager::Get().FileExists(*Source) ||
                (IFileManager::Get().FileExists(*Backup) == false &&
                 IFileManager::Get().Copy(*Backup, *Source) != COPY_OK))
            { ++Skipped; continue; }
            bool OK = true;
            FString Result;
            for (int32 Index = 0; Index < Count; ++Index)
            {
                if (!Paint(Mesh, Index, Result)) { OK = false; break; }
            }
            if (OK)
            {
                for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
                    Mesh->SetMaterial(Slot, Material);
                OK = Save(Mesh);
            }
            if (OK) ++Painted; else ++Skipped;
        }
        Report(FString::Printf(TEXT("Batch: painted/saved %d assets, skipped %d. Backups in Saved/CampAtlasPainterBackups. "
            "Does not override ISM component materials."), Painted, Skipped));
        return FReply::Handled();
    }

    FReply SaveMesh()
    {
        UStaticMesh* Mesh = SelectedMesh();
        Report(Mesh && Save(Mesh)
            ? FString::Printf(TEXT("Saved %s."), *Mesh->GetPathName())
            : TEXT("Save failed. Check project source control/read-only status."));
        return FReply::Handled();
    }

    TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs&)
    {
        TSharedRef<SVerticalBox> Controls = SNew(SVerticalBox);
        auto AddLabel = [&Controls](const FString& Label)
        {
            Controls->AddSlot().AutoHeight().Padding(5, 8, 5, 2)
            [SNew(STextBlock).Text(FText::FromString(Label))];
        };
        auto AddInt = [&Controls](int32& Target, int32 Min, int32 Max)
        {
            Controls->AddSlot().AutoHeight().Padding(5)
            [SNew(SSpinBox<int32>).MinValue(Min).MaxValue(Max)
                .Value_Lambda([&Target](){return Target;})
                .OnValueChanged_Lambda([&Target](int32 V){Target=V;})];
        };
        auto AddFloat = [&Controls](float& Target, float Min, float Max)
        {
            Controls->AddSlot().AutoHeight().Padding(5)
            [SNew(SSpinBox<float>).MinValue(Min).MaxValue(Max)
                .Value_Lambda([&Target](){return Target;})
                .OnValueChanged_Lambda([&Target](float V){Target=V;})];
        };

        AddLabel(TEXT("1. Select a mesh asset OR an ISM/Static Mesh component in the level Details panel."));
        Controls->AddSlot().AutoHeight().Padding(5)
        [SNew(SButton).Text(FText::FromString(TEXT("Refresh selected mesh / count islands")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::Refresh)];
        AddLabel(TEXT("2. Choose an atlas family and CLICK its texture cell"));
        RefreshAtlasThumbnails();
        TSharedRef<SHorizontalBox> Families=SNew(SHorizontalBox);
        static const TCHAR* FamilyNames[]={TEXT("Props"),TEXT("Architecture"),TEXT("Nature"),TEXT("Roofing")};
        for(int32 Index=0;Index<4;++Index)
        {
            Families->AddSlot().FillWidth(1).Padding(2)
            [SNew(SButton)
                .ButtonColorAndOpacity_Lambda([this,Index]()
                    { return AtlasFamily==Index ? FLinearColor(.12f,.6f,.9f,1) : FLinearColor(.25f,.25f,.25f,1); })
                .Text(FText::FromString(FamilyNames[Index]))
                .OnClicked_Lambda([this,Index]()
                {
                    AtlasFamily=Index;
                    RefreshAtlasThumbnails();
                    Report(FString::Printf(TEXT("Atlas: %d %s; selected cell %d"),
                        Index,Index==0?TEXT("Props"):Index==1?TEXT("Architecture"):Index==2?TEXT("Nature"):TEXT("Roofing"),Tile));
                    return FReply::Handled();
                })];
        }
        Controls->AddSlot().AutoHeight().Padding(3)[Families];
        TSharedRef<SUniformGridPanel> AtlasGrid=SNew(SUniformGridPanel).SlotPadding(FMargin(2.f));
        for(int32 Index=0;Index<16;++Index)
        {
            AtlasGrid->AddSlot(Index%4,Index/4)
            [SNew(SButton)
                .ButtonColorAndOpacity_Lambda([this,Index]()
                    { return Tile==Index?FLinearColor(.38f,.85f,1.f,1.f):FLinearColor::White; })
                .OnClicked_Lambda([this,Index]()
                {
                    Tile=Index;
                    Report(FString::Printf(TEXT("Selected atlas cell %d (column %d, row %d)."),
                        Index,Index%4,Index/4));
                    return FReply::Handled();
                })
                [SNew(SOverlay)
                    +SOverlay::Slot()[SNew(SImage).Image(&CellBrushes[Index])]
                    +SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
                    [SNew(STextBlock).Text(FText::AsNumber(Index))
                        .ColorAndOpacity(FLinearColor::Black)]
                ]];
        }
        Controls->AddSlot().AutoHeight().Padding(4)[AtlasGrid];
        AddLabel(TEXT("Cell selection is visual; the 3D mesh updates when you paint an island."));
        AddLabel(TEXT("3. Choose UV island (0-based; use arrows to browse)"));
        TSharedRef<SHorizontalBox> IslandControls=SNew(SHorizontalBox);
        IslandControls->AddSlot().AutoWidth().Padding(3)
        [SNew(SButton).Text(FText::FromString(TEXT("< Previous"))).OnClicked_Lambda([this]()
        { Island=FMath::Max(0,Island-1); return Refresh(); })];
        IslandControls->AddSlot().FillWidth(1).Padding(3)
        [SNew(SSpinBox<int32>).MinValue(0).MaxValue(100000)
            .Value_Lambda([this](){return Island;})
            .OnValueChanged_Lambda([this](int32 V){Island=V;})];
        IslandControls->AddSlot().AutoWidth().Padding(3)
        [SNew(SButton).Text(FText::FromString(TEXT("Next >"))).OnClicked_Lambda([this]()
        { Island=FMath::Min(100000,Island+1); return Refresh(); })];
        Controls->AddSlot().AutoHeight().Padding(3)[IslandControls];
        Controls->AddSlot().AutoHeight().Padding(3)
        [SNew(SButton).Text(FText::FromString(TEXT("Inspect current island / cell")))
            .OnClicked_Lambda([this]()
            {
                if(UStaticMesh* Mesh=SelectedMesh()) Report(UCampAtlasPainterLibrary::DescribeUVIsland(Mesh,Island));
                else Report(TEXT("No mesh selected."));
                return FReply::Handled();
            })];
        AddLabel(TEXT("Repeat U (horizontal)"));
        AddFloat(RepeatU, 0.1f, 64.f);
        AddLabel(TEXT("Repeat V (vertical)"));
        AddFloat(RepeatV, 0.1f, 64.f);
        AddLabel(TEXT("Rotation in degrees"));
        AddFloat(Rotation, -360.f, 360.f);
        AddLabel(TEXT("Offset U"));
        AddFloat(OffsetU, -100.f, 100.f);
        AddLabel(TEXT("Offset V"));
        AddFloat(OffsetV, -100.f, 100.f);

        Controls->AddSlot().AutoHeight().Padding(5, 8)
        [SNew(SButton).Text(FText::FromString(TEXT("Paint selected UV island")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::Apply)];
        Controls->AddSlot().AutoHeight().Padding(5)
        [SNew(SButton).Text(FText::FromString(TEXT("Paint ALL UV islands (same cell & tiling)")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::ApplyAll)];
        Controls->AddSlot().AutoHeight().Padding(5)
        [SNew(SButton).Text(FText::FromString(TEXT("Assign selected atlas material to ALL slots")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::AssignMaterial)];
        Controls->AddSlot().AutoHeight().Padding(5)
        [SNew(SButton).Text(FText::FromString(TEXT("Save Mesh")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::SaveMesh)];
        AddLabel(TEXT("4. Batch: multi-select Static Mesh assets in Content Browser. Same cell/repeats/material on each."));
        Controls->AddSlot().AutoHeight().Padding(5)
        [SNew(SButton).Text(FText::FromString(TEXT("Paint + assign + SAVE selected mesh assets (max 50)")))
            .OnClicked_Raw(this, &FCampAtlasPainterModule::PaintSelectedAssets)];
        Controls->AddSlot().AutoHeight().Padding(5, 8)
        [SAssignNew(StatusText, STextBlock).Text(Status).AutoWrapText(true)];
        Controls->AddSlot().AutoHeight().Padding(5, 12)
        [SNew(STextBlock).Text(FText::FromString(
          TEXT("Non-destructive source UV2 backup only; working UV0/UV3 are overwritten. "
               "Always use backed-up mesh assets. Do not assign one atlas to mixed-material foliage or "
               "Kenney HexKit palette meshes. Painting all islands applies the SAME cell to every island.")))
          .AutoWrapText(true)];

        return SNew(SDockTab).TabRole(ETabRole::NomadTab)
           [SNew(SScrollBox) + SScrollBox::Slot() [Controls]];
    }
public:
    virtual void StartupModule() override
    {
        FGlobalTabmanager::Get()->RegisterNomadTabSpawner(AtlasPainterTabName,
            FOnSpawnTab::CreateRaw(this, &FCampAtlasPainterModule::SpawnTab))
            .SetDisplayName(FText::FromString(TEXT("Camp n Tale Atlas Painter")))
            .SetMenuType(ETabSpawnerMenuType::Enabled);
    }
    virtual void ShutdownModule() override
    {
        FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(AtlasPainterTabName);
    }
};
IMPLEMENT_MODULE(FCampAtlasPainterModule, CampAtlasPainter)
