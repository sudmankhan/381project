#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Core/DevourGameInstance.h"
#include "Core/DevourLore.h"
#include "Combat/DevourFormComponent.h"
#include "UI/DevourTutorialCard.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourPauseSourcesTest, "Devour.Narrative.PauseSourcesStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDevourPauseSourcesTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* GI = NewObject<UDevourGameInstance>();
	TestFalse(TEXT("Not paused to begin with"), GI->IsPauseHeld());

	// a lore card and the pause menu can be open together, the world stays paused until both let go
	GI->PushPause("LoreCard");
	GI->PushPause("PauseMenu");
	TestTrue(TEXT("Paused with two sources"), GI->IsPauseHeld());
	GI->PopPause("LoreCard");
	TestTrue(TEXT("Still paused, the menu is open"), GI->IsPauseHeld());
	GI->PopPause("PauseMenu");
	TestFalse(TEXT("Released once both are gone"), GI->IsPauseHeld());

	// popping something that was never pushed must not go negative or unpause someone else
	GI->PushPause("LoreCard");
	GI->PopPause("Nothing");
	TestTrue(TEXT("Unknown pop is ignored"), GI->IsPauseHeld());

	// a level change throws everything away
	GI->PushPause("PauseMenu");
	GI->ClearPauses();
	TestFalse(TEXT("Clear releases every source"), GI->IsPauseHeld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourAudioSettingsTest, "Devour.Narrative.AudioSettingsClamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDevourAudioSettingsTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* GI = NewObject<UDevourGameInstance>();
	int32 Broadcasts = 0;
	GI->OnVolumesChanged.AddLambda([&Broadcasts]() { ++Broadcasts; });

	GI->MasterVolume = 3.0f;
	GI->SfxVolume = -1.0f;
	GI->MusicVolume = 0.4f;
	GI->ApplyAudioSettings();
	TestEqual(TEXT("Master clamps to 1"), GI->MasterVolume, 1.0f);
	TestEqual(TEXT("Effects clamps to 0"), GI->SfxVolume, 0.0f);
	TestEqual(TEXT("Music is untouched in range"), GI->MusicVolume, 0.4f);
	TestEqual(TEXT("Listeners hear about it"), Broadcasts, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourLoreTextTest, "Devour.Narrative.LoreText",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDevourLoreTextTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Level : { TEXT("Lvl_Tutorial"), TEXT("Lvl_Level2"), TEXT("Lvl_Level3") })
	{
		DevourLore::FLevelCard Card;
		TestTrue(*FString::Printf(TEXT("%s has a card"), Level), DevourLore::GetLevelCard(Level, Card));
		TestFalse(*FString::Printf(TEXT("%s title is filled in"), Level), Card.Title.IsEmpty());
		TestFalse(*FString::Printf(TEXT("%s line is filled in"), Level), Card.Line.IsEmpty());
	}
	DevourLore::FLevelCard Menu;
	TestFalse(TEXT("The main menu has no card"), DevourLore::GetLevelCard(TEXT("Lvl_MainMenu"), Menu));

	// any seed, even a negative one, picks a real line
	for (int32 Seed = -3; Seed < 6; ++Seed)
	{
		TestFalse(TEXT("Death line exists"), DevourLore::GetDeathLine(TEXT("Lvl_Tutorial"), Seed).IsEmpty());
		TestFalse(TEXT("Deep death line exists"), DevourLore::GetDeathLine(TEXT("Lvl_Level3"), Seed).IsEmpty());
	}
	TestFalse(TEXT("Wave 1 has a threat line"), DevourLore::GetThreatLine(1).IsEmpty());
	TestTrue(TEXT("Wave 2 is quiet"), DevourLore::GetThreatLine(2).IsEmpty());
	TestFalse(TEXT("Wave 9 has a threat line"), DevourLore::GetThreatLine(9).IsEmpty());

	for (const EDevourForm Order : { EDevourForm::Base, EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
	{
		TestFalse(TEXT("Every order has a devour line"), DevourLore::GetDevourLine(Order).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourTutorialCardTest, "Devour.Narrative.TutorialCardContent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDevourTutorialCardTest::RunTest(const FString& Parameters)
{
	// each of the four orders teaches its power, the base form has nothing to teach
	for (const EDevourForm Order : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
	{
		UDevourTutorialCard::FContent Content;
		TestTrue(TEXT("Order has a card"), UDevourTutorialCard::GetContent(Order, Content));
		TestFalse(TEXT("Power name is filled in"), Content.Power.IsEmpty());
		TestFalse(TEXT("Description is filled in"), Content.Body.IsEmpty());
		TestFalse(TEXT("Controls are filled in"), Content.Controls.IsEmpty());
		const FString Path = UDevourTutorialCard::GetVideoPath(Order);
		TestTrue(TEXT("Clip is an mp4 under Movies/Tutorial"), Path.EndsWith(TEXT(".mp4")) && Path.Contains(TEXT("Movies/Tutorial")));
	}
	UDevourTutorialCard::FContent Base;
	TestFalse(TEXT("Base form has no card"), UDevourTutorialCard::GetContent(EDevourForm::Base, Base));
	TestTrue(TEXT("Base form has no clip"), UDevourTutorialCard::GetVideoPath(EDevourForm::Base).IsEmpty());

	// the clip names are one per order
	TestNotEqual(TEXT("Clips differ"), UDevourTutorialCard::GetVideoPath(EDevourForm::Beast), UDevourTutorialCard::GetVideoPath(EDevourForm::Mauler));

	// a card is shown once per order, tracked on the game instance
	UDevourGameInstance* GI = NewObject<UDevourGameInstance>();
	TestFalse(TEXT("Nothing seen at first"), GI->TutorialCardsSeen.Contains(EDevourForm::Executioner));
	GI->TutorialCardsSeen.Add(EDevourForm::Executioner);
	TestTrue(TEXT("Seen after it is shown"), GI->TutorialCardsSeen.Contains(EDevourForm::Executioner));
	TestFalse(TEXT("Other orders still unseen"), GI->TutorialCardsSeen.Contains(EDevourForm::Beast));
	return true;
}
#endif
