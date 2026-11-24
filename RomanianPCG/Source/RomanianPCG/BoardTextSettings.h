#pragma once

#include "Engine/DeveloperSettings.h"
#include "BoardTextSettings.generated.h"

// Edit copy in Project Settings > Game > Romanian Text Content.
// These are presentation strings only; do not put gameplay costs or rules here.
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Romanian Text Content"))
class UBoardTextSettings final : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString CameraTitle = TEXT("Explore the Board");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString CameraBody = TEXT("Romania, early 1990s. You are lost, and your hosts are waiting. First learn to read the road. Use WASD or arrow keys to pan around your traveller, scroll the wheel to zoom, and hold right mouse button while moving the mouse to orbit. Try both pan AND zoom to continue. These controls do not consume time.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString DeadlineTitle = TEXT("Your Deadline");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString DeadlineBody = TEXT("The journey panel shows the time you have left, the day, the time of day and your difficulty. Every road takes time. Reaching your hosts before the deadline is your goal.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString WeatherTitle = TEXT("The Weather");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString WeatherBody = TEXT("The weather wheel shows today's conditions. Clear skies, rain and heavy fog change the cost of travelling. Look ahead and prepare before setting off.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString ResourcesTitle = TEXT("Food and Bani");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString ResourcesBody = TEXT("Food keeps you moving efficiently. Each journey requires supplies; travelling hungry takes longer. Bani is the local currency, used to buy useful equipment at local inns.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString BackpackTitle = TEXT("Your Backpack");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString BackpackBody = TEXT("Now try it yourself: open the backpack at the bottom-left, choose an owned item, then press Equip slot 1 or 2. You must equip something before continuing. The backpack holds five items, including the two you wear. You can change equipment only once per turn; travelling to the next stop refreshes your swap.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString RoadTitle = TEXT("Choose Your Road");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Board", meta=(MultiLine="true"))
    FString RoadBody = TEXT("Look for the highlighted arrow on the next road. Click it to travel to the next stop. During this lesson, the path guides you toward a villager, a local inn, and an encounter. In a normal run you choose between branches yourself.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString VillagerTitle = TEXT("Villager Interaction");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString VillagerBody = TEXT("Villagers can share advice about roads, weather and old local beliefs. Listen carefully; if you need supplies or equipment, look for a local inn.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString EncounterTitle = TEXT("Encounter");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString EncounterBody = TEXT("An encounter takes you off the board into a third-person location. Explore, observe clues and solve its puzzle. What happens there affects your journey when you return.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString TravelTitle = TEXT("Travel Stop");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString TravelBody = TEXT("Travel stops are ordinary points along the road. Their terrain, weather and your equipped items influence the time and food the journey will cost. Rest terrain offers a short pause.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString JournalTitle = TEXT("Your Travel Journal");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Stops", meta=(MultiLine="true"))
    FString JournalBody = TEXT("The villager's advice is now recorded in your journal. Click the book in the bottom-right to open it. Each page collects clues about the road, weather and Romanian folklore. Read the note before continuing.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString CameraPrompt = TEXT("Try WASD or arrow keys, then scroll the mouse wheel.");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString DeadlinePrompt = TEXT("↑ Look at the deadline panel above");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString ResourcesPrompt = TEXT("↑ Check Food and Bani above");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString BackpackPrompt = TEXT("↓ Open your backpack below");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString JournalPrompt = TEXT("↓ Open the journal below");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString WeatherPrompt = TEXT("↑ Check the weather wheel");

    UPROPERTY(Config, EditAnywhere, Category="Tutorial|Prompts", meta=(MultiLine="true"))
    FString ContinueLabel = TEXT("Continue");

    UPROPERTY(Config, EditAnywhere, Category="Journal", meta=(MultiLine="true"))
    FString RoadsideHeading = TEXT("ROADSIDE HINTS");

    UPROPERTY(Config, EditAnywhere, Category="Journal", meta=(MultiLine="true"))
    FString FolkloreHeading = TEXT("FOLKLORE");

    UPROPERTY(Config, EditAnywhere, Category="Journal", meta=(MultiLine="true"))
    FString NoNotes = TEXT("No notes yet. Talk to villagers and visit inns to collect their advice.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString GarlicHint = TEXT("Garlic: protects against Strigoi after dark.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString PelinHint = TEXT("Pelin: guards against Iele at evening crossroads.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString IronCrossHint = TEXT("Iron cross: helps in foggy forests late in the day.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString BlessingHint = TEXT("Garlic + pelin: a blessing when dangers overlap.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString EquipmentHint = TEXT("Equip charms to activate them; two slots.");

    UPROPERTY(Config, EditAnywhere, Category="Journal|Folklore Hints", meta=(MultiLine="true"))
    FString GeneralHint = TEXT("Watch burial grounds, crossroads and foggy woods.");

    UPROPERTY(Config, EditAnywhere, Category="UI|Headings", meta=(MultiLine="true"))
    FString BackpackHeading = TEXT("Backpack");

    UPROPERTY(Config, EditAnywhere, Category="UI|Headings", meta=(MultiLine="true"))
    FString JournalHeading = TEXT("Travel Journal");

    UPROPERTY(Config, EditAnywhere, Category="UI|Headings")
    FString JournalLeftTitle = TEXT("TRAVEL");

    UPROPERTY(Config, EditAnywhere, Category="UI|Headings")
    FString JournalRightTitle = TEXT("JOURNAL");
};
