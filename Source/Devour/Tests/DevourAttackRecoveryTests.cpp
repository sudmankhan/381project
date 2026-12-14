#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	void AdvanceRecoveryTest(UWorld* World, float Seconds)
	{
		// Contact triggers hit-stop. Advance the gameplay clock, not undilated
		// wall time, so timer assertions also cover swings that actually hit.
		const double StopAt = World->GetTimeSeconds() + Seconds;
		for (int32 Tick = 0; Tick < 20000 && World->GetTimeSeconds() < StopAt - KINDA_SMALL_NUMBER; ++Tick)
		{
			const float Dilation = FMath::Max(World->GetWorldSettings()->GetEffectiveTimeDilation(), 0.001f);
			const float Delta = FMath::Min(static_cast<float>(StopAt - World->GetTimeSeconds()) / Dilation, 0.01f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Delta);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourAttackRecoveryTest, "Devour.Animation.AttackRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourAttackRecoveryTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass)) return false;
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Player spawns"), Player))
	{
		Player->GetCharacterMovement()->DisableMovement();
		UDevourFormComponent* Forms = Player->GetForms();
		UDevourMeleeComponent* Melee = Player->GetMelee();
		UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
		FActorSpawnParameters TargetParams;
		TargetParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADevourEnemy* Target = World->SpawnActor<ADevourEnemy>(ADevourEnemy::StaticClass(), FVector(120, 0, 200), FRotator::ZeroRotator, TargetParams);
		if (Target)
		{
			Target->GetCharacterMovement()->DisableMovement();
			if (Target->GetController()) Target->GetController()->UnPossess();
			Target->GetHealth()->AddMaxHealth(10000.0f);
		}
		Forms->bDebugUnlockAllForms = true;
		// this walks every form back to back, the switch cooldown has its own test
		Forms->SwitchCooldown = 0.0f;
		// bulwark's spear string is authored on the knight with no return clips, its own test covers it
		for (EDevourForm Form : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler })
		{
			Melee->CancelAttack();
			TestTrue(TEXT("Form switches"), Forms->SetForm(Form));
			const FDevourComboRecovery* Recovery = Forms->ComboRecoveries.Find(Form);
			if (!TestNotNull(TEXT("Form inherits recovery defaults without resaving the blueprint"), Recovery)) continue;
			const int32 Steps = Form == EDevourForm::Beast ? 4 : 3;
			TestEqual(TEXT("Every combo step has a return clip"), Recovery->Sequences.Num(), Steps);
			for (int32 Index = 0; Index < Steps; ++Index)
			{
				AddInfo(FString::Printf(TEXT("Checking form %d, swing %d"), static_cast<int32>(Form), Index + 1));
				TestTrue(TEXT("Swing starts"), Melee->TryAttack());
				const FDevourMeleeAttack Swing = Melee->GetActiveAttack();
				if (!TestNotNull(TEXT("Attack montage exists"), Swing.Montage.Get())) break;
				const TArray<FAnimSegment>& Segments = Swing.Montage->SlotAnimTracks[0].AnimTrack.AnimSegments;
				if (!TestEqual(TEXT("Attack and recovery share one continuous montage"), Segments.Num(), 2)) break;
				UAnimSequence* Return = Recovery->Sequences[Index];
				TestTrue(TEXT("Each step selects its own matching return"), Segments[1].GetAnimReference() == Return);
				TestEqual(TEXT("No gap before the return segment"), Segments[1].StartPos, Swing.AttackAnimationLength);
				TestTrue(TEXT("Return has no hit notifies"), Return && Return->Notifies.IsEmpty());
				const float LinkTime = Melee->GetSwingTime();
				const float ExpectedInterval = (Form == EDevourForm::Executioner ? Forms->ExecutionerAttackInterval :
					Form == EDevourForm::Beast ? Forms->BeastAttackInterval : Form == EDevourForm::Mauler ?
					Forms->MaulerAttackInterval : Forms->BulwarkAttackInterval) * Forms->FormTimings[Form].StepIntervalScales[Index];
				TestTrue(TEXT("Return does not slow the existing combo cadence"), FMath::IsNearlyEqual(LinkTime, ExpectedInterval, 0.001f));
				// A queued transition in the previous iteration may already have advanced
				// this montage by part of a frame; measure the remaining window.
				const float Elapsed = Anim ? Anim->Montage_GetPosition(Swing.Montage) / Swing.PlayRate : 0.0f;
				TestTrue(TEXT("Queued input is accepted during windup"), Melee->TryAttack());
				AdvanceRecoveryTest(World, FMath::Max(LinkTime - Elapsed - 0.03f, 0.0f));
				TestTrue(TEXT("Queued swing waits for its original transition window"), Melee->GetActiveAttack().Montage == Swing.Montage);
				AdvanceRecoveryTest(World, 0.07f);
				const bool bNeedsLink = (Form == EDevourForm::Executioner && Index == 2)
					|| (Form == EDevourForm::Beast && (Index == 1 || Index == 3));
				if (bNeedsLink)
				{
					if (TestNotNull(TEXT("Loop/direction change has a connector montage"), Swing.ComboLinkMontage.Get()))
					{
						if (Form == EDevourForm::Beast)
							TestTrue(TEXT("Beast side changes use the shorter configured duration without truncating their motion"),
								FMath::IsNearlyEqual(Swing.ComboLinkMontage->GetPlayLength(), Forms->BeastDirectionChangeDuration, 0.001f));
						TestTrue(TEXT("Queued boundary plays repositioning before the next attack"), Melee->IsComboLinking());
						TestTrue(TEXT("Connector is playing on the animation instance"), Anim && Anim->Montage_IsPlaying(Swing.ComboLinkMontage));
						TestTrue(TEXT("Connector keeps the outgoing hit resolved"), Melee->IsInRecovery());
						const float BeforeLinkHit = Target ? Target->GetHealth()->GetHealth() : 0.0f;
						Melee->ResolveHit();
						if (Target) TestEqual(TEXT("Repositioning cannot deal an extra hit"), Target->GetHealth()->GetHealth(), BeforeLinkHit);
						TestTrue(TEXT("Clicks made during the connector remain buffered"), Melee->TryAttack());
						TestTrue(TEXT("A spam click does not restart or skip the connector"), Melee->IsComboLinking());
						AdvanceRecoveryTest(World, Swing.ComboLinkMontage->GetPlayLength() + 0.04f);
						TestFalse(TEXT("Connector finishes automatically without another required click"), Melee->IsComboLinking());
					}
				}
				else TestFalse(TEXT("Other swing pairs do not gain an extra pause"), Melee->IsComboLinking());
				TestTrue(TEXT("Queued swing skips the return animation immediately"), Melee->GetActiveAttack().Montage != Swing.Montage);
			}
			if (Form == EDevourForm::Executioner || Form == EDevourForm::Beast)
			{
				Melee->CancelAttack();
				for (int32 Step = 0; Step < Steps && !Melee->IsComboLinking(); ++Step)
				{
					Melee->TryAttack();
					const float Window = Melee->GetSwingTime();
					Melee->TryAttack();
					AdvanceRecoveryTest(World, Window + 0.04f);
				}
				TestTrue(TEXT("Reached a connector for cancellation"), Melee->IsComboLinking());
				Melee->CancelAttack();
				TestFalse(TEXT("Dodge cancellation drops the connector state"), Melee->IsComboLinking());
				AdvanceRecoveryTest(World, 0.6f);
				TestFalse(TEXT("Cancelled connector cannot launch a ghost attack later"), Melee->IsAttacking());
			}

			Melee->CancelAttack();
			TestTrue(TEXT("A fresh single swing starts"), Melee->TryAttack());
			const FDevourMeleeAttack Swing = Melee->GetActiveAttack();
			const float AttackSeconds = Swing.AttackAnimationLength / Swing.PlayRate;
			AdvanceRecoveryTest(World, AttackSeconds + 0.04f);
			TestTrue(TEXT("Without another click, recovery stays animated after the attack ends"), Anim && Anim->Montage_IsPlaying(Swing.Montage));
			if (Anim)
			{
				TestTrue(TEXT("Playback reached the return section"), Anim->Montage_GetPosition(Swing.Montage) > Swing.AttackAnimationLength);
			}
			// A late click during the visual return must also be responsive.
			TestTrue(TEXT("A click can interrupt the return with the next swing"), Melee->TryAttack());
			TestTrue(TEXT("Late click transitions immediately"), Melee->GetActiveAttack().Montage != Swing.Montage);
			Melee->CancelAttack();
			Melee->TryAttack();
			const FDevourMeleeAttack Complete = Melee->GetActiveAttack();
			AdvanceRecoveryTest(World, Complete.Montage->GetPlayLength() / Complete.PlayRate + Complete.RecoveryTime + 0.1f);
			TestFalse(TEXT("Recovery completes and releases the attack state"), Melee->IsAttacking());
			AdvanceRecoveryTest(World, Melee->ComboResetTime + 0.1f);
			Melee->TryAttack();
			const UAnimSequenceBase* Restarted = Melee->GetActiveAttack().Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[1].GetAnimReference();
			TestTrue(TEXT("A long pause still resets the attack string to its opener"), Restarted == Recovery->Sequences[0]);
			Melee->CancelAttack();
		}
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
