#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Audio/DevourAudio.h"
#include "Audio/DevourSoundMix.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourSoundBoardTest, "Devour.Audio.SoundBoardMix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourSoundBoardTest::RunTest(const FString& Parameters)
{
	// the trims are the project's real settings, so they are put back at the end. nothing is saved
	UDevourSoundMix* Mix = GetMutableDefault<UDevourSoundMix>();
	const TMap<FName, float> Before = Mix->Volumes;
	Mix->Volumes.Reset();

	const FName Key(TEXT("A_Hit_Flesh"));
	TestEqual(TEXT("untouched sound is at 100%"), UDevourSoundMix::GetTrim(Key), 1.0f);
	UDevourSoundMix::SetTrim(Key, 0.5f);
	TestEqual(TEXT("trim is kept"), UDevourSoundMix::GetTrim(Key), 0.5f);
	UDevourSoundMix::SetTrim(Key, 9.0f);
	TestEqual(TEXT("trim is capped"), UDevourSoundMix::GetTrim(Key), UDevourSoundMix::MaxTrim);
	UDevourSoundMix::SetTrim(Key, 1.0f);
	TestFalse(TEXT("a sound back at 100% is not listed"), Mix->Volumes.Contains(Key));

	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();

	const TArray<DevourAudio::FMixEntry> Entries = DevourAudio::GetMixEntries(World);
	TestTrue(TEXT("every sound event has a control"), Entries.Num() >= static_cast<int32>(DevourAudio::ESound::Count));
	TSet<FName> Keys;
	for (const DevourAudio::FMixEntry& Entry : Entries)
	{
		TestFalse(FString::Printf(TEXT("%s has its own control"), *Entry.Key.ToString()), Keys.Contains(Entry.Key));
		Keys.Add(Entry.Key);
	}
	if (!Entries.IsEmpty())
	{
		const float Full = DevourAudio::GetPreviewVolume(World, Entries[0]);
		UDevourSoundMix::SetTrim(Entries[0].Key, 0.5f);
		TestEqual(TEXT("the trim scales the volume"), DevourAudio::GetPreviewVolume(World, Entries[0]), Full * 0.5f);
	}

	Mix->Volumes = Before;
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
