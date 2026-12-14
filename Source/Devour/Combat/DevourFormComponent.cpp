#include "DevourFormComponent.h"
#include "DevourCharacter.h"
#include "DevourCharacterMovement.h"
#include "DevourHealthComponent.h"
#include "Core/DevourGameInstance.h"
#include "Audio/DevourAudio.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	FDevourFormData MakeForm(const TCHAR* Name, float Damage, float Range, float Radius, float Windup, float Recovery, float Knockback, float PlayRate, UAnimMontage* Montage)
	{
		FDevourFormData Data;
		Data.DisplayName = FText::FromString(Name);
		Data.Attack.Damage = Damage;
		Data.Attack.Range = Range;
		Data.Attack.Radius = Radius;
		Data.Attack.WindupTime = Windup;
		Data.Attack.RecoveryTime = Recovery;
		Data.Attack.KnockbackImpulse = Knockback;
		Data.Attack.PlayRate = PlayRate;
		Data.Attack.Montage = Montage;
		return Data;
	}

	// scale is in engine-shape units (100cm), so 0.9 = 90cm
	FDevourWeaponPart MakePart(const TCHAR* MeshPath, FName Bone, FVector Location, FRotator Rotation, FVector Scale, FLinearColor Color)
	{
		FDevourWeaponPart Part;
		Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
		Part.Bone = Bone;
		Part.Offset = FTransform(Rotation, Location, Scale);
		Part.Color = Color;
		return Part;
	}

	UAnimMontage* FindMontage(const TCHAR* Path)
	{
		ConstructorHelpers::FObjectFinder<UAnimMontage> Finder(Path);
		return Finder.Succeeded() ? Finder.Object : nullptr;
	}

	FDevourFormTiming MakeTiming(float Transition, float Reset, float Recovery, TArray<float> Steps)
	{
		FDevourFormTiming Timing;
		Timing.TransitionFraction = Transition;
		Timing.ComboResetTime = Reset;
		Timing.RecoveryTime = Recovery;
		Timing.StepIntervalScales = MoveTemp(Steps);
		return Timing;
	}
}

UDevourFormComponent::UDevourFormComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	FormTimings.Add(EDevourForm::Base, MakeTiming(0.55f, 0.8f, 0.12f, {}));
	FormTimings.Add(EDevourForm::Executioner, MakeTiming(0.52f, 0.95f, 0.12f, { 1.0f, 1.05f, 1.15f }));
	FormTimings.Add(EDevourForm::Beast, MakeTiming(0.48f, 0.65f, 0.05f, { 1.0f, 0.95f, 1.0f, 0.95f }));
	FormTimings.Add(EDevourForm::Mauler, MakeTiming(0.62f, 1.15f, 0.22f, { 1.0f, 1.08f, 1.20f }));
	FormTimings.Add(EDevourForm::Bulwark, MakeTiming(0.56f, 1.0f, 0.14f, { 1.0f, 1.05f, 1.15f }));

	// ctor-time lookups only work inside the constructor, so grab them all here
	static UAnimMontage* Punch = FindMontage(TEXT("/Game/Devour/Animations/AM_Base_Punch"));
	static UAnimMontage* Slash = FindMontage(TEXT("/Game/Devour/Animations/AM_Executioner_Slash"));
	static UAnimMontage* Claw = FindMontage(TEXT("/Game/Devour/Animations/AM_Beast_Claw"));
	static UAnimMontage* Slam = FindMontage(TEXT("/Game/Devour/Animations/AM_Mauler_Slam"));
	static UAnimMontage* Shove = FindMontage(TEXT("/Game/Devour/Animations/AM_Bulwark_Shove"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackA(TEXT("/Game/Devour/Animations/Attack_A_Med"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackB(TEXT("/Game/Devour/Animations/Attack_B_Med"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackC(TEXT("/Game/Devour/Animations/Attack_C_Med"));
	ExecutionerAttackSequences = { AttackA.Object, AttackB.Object, AttackC.Object };
	ExecutionerHitFractions = { 0.31f, 0.20f, 0.16f };
	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeA(TEXT("/Game/Devour/Animations/Melee_A"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeB(TEXT("/Game/Devour/Animations/Melee_B"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeAMirrored(TEXT("/Game/Devour/Animations/Beast_Mirrored/Melee_A_Mirrored"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeBMirrored(TEXT("/Game/Devour/Animations/Beast_Mirrored/Melee_B_Mirrored"));
	BeastAttackSequences = { MeleeA.Object, MeleeB.Object };
	BeastMirroredAttackSequences = { MeleeAMirrored.Object, MeleeBMirrored.Object };
	BeastHitFractions = { 0.27f, 0.16f };
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Swing1(TEXT("/Game/Devour/Animations/Mauler_ExecutionerLegs/Swing1_Slow_120fps_ExecutionerLegs"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Swing2(TEXT("/Game/Devour/Animations/Mauler_ExecutionerLegs/Swing2_Slow_120fps_ExecutionerLegs"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Swing3(TEXT("/Game/Devour/Animations/Mauler_AbilityR/Swing3_Slow_120fps_AbilityRKneel"));
	MaulerAttackSequences = { Swing1.Object, Swing2.Object, Swing3.Object };
	MaulerHitFractions = { 0.30f, 0.28f, 0.35f };
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SpearA(TEXT("/Game/Devour/Animations/Spear_A_Med"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SpearB(TEXT("/Game/Devour/Animations/Spear_B_Med"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> SpearC(TEXT("/Game/Devour/Animations/Spear_C_Med"));
	BulwarkAttackSequences = { SpearA.Object, SpearB.Object, SpearC.Object };
	BulwarkHitFractions = { 0.21f, 0.15f, 0.27f };

	// New properties inherit these defaults even on existing player blueprints.
	for (const auto& Entry : { TPair<EDevourForm, const TCHAR*>(EDevourForm::Executioner, TEXT("Executioner")),
		TPair<EDevourForm, const TCHAR*>(EDevourForm::Beast, TEXT("Beast")),
		TPair<EDevourForm, const TCHAR*>(EDevourForm::Mauler, TEXT("Mauler")),
		TPair<EDevourForm, const TCHAR*>(EDevourForm::Bulwark, TEXT("Bulwark")) })
	{
		FDevourComboRecovery Recovery;
		Recovery.BlendOutTime = Entry.Key == EDevourForm::Beast ? 0.12f : 0.18f;
		const int32 Steps = Entry.Key == EDevourForm::Beast ? 4 : 3;
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const FString Path = FString::Printf(TEXT("/Game/Devour/Animations/Recovery/%s_Return_%d"), Entry.Value, Step);
			ConstructorHelpers::FObjectFinder<UAnimSequence> Return(*Path);
			Recovery.Sequences.Add(Return.Object);
		}
		ComboRecoveries.Add(Entry.Key, MoveTemp(Recovery));
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ExecutionerLoop(TEXT("/Game/Devour/Animations/ComboLinks/Executioner_3_To_1"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BeastChangeSide(TEXT("/Game/Devour/Animations/ComboLinks/Beast_2_To_3"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BeastLoop(TEXT("/Game/Devour/Animations/ComboLinks/Beast_4_To_1"));
	FDevourComboLinks ExecutionerLinks;
	ExecutionerLinks.Sequences = { nullptr, nullptr, ExecutionerLoop.Object };
	ComboLinks.Add(EDevourForm::Executioner, MoveTemp(ExecutionerLinks));
	FDevourComboLinks BeastLinks;
	BeastLinks.Sequences = { nullptr, BeastChangeSide.Object, nullptr, BeastLoop.Object };
	ComboLinks.Add(EDevourForm::Beast, MoveTemp(BeastLinks));

	// placeholder numbers, tune in bp. windup is only the fallback when a montage has no hit notify
	// only bulwark knocks back, every other form is 0. hit shapes run smallest to largest: beast, bulwark, executioner, mauler
	//                                  name           dmg  range radius windup recov knock rate montage
	Forms.Add(EDevourForm::Base,        MakeForm(TEXT("Base"),        10.f, 100.f,  70.f, 0.20f, 0.10f,    0.f, 1.3f, Punch));
	// wide short arc, the cleave aberration scales this up
	Forms.Add(EDevourForm::Executioner, MakeForm(TEXT("Executioner"), 22.f, 120.f,  90.f, 0.40f, 0.15f,    0.f, 1.0f, Slash));
	// minimal AOE, the nearest one or two. damage up since the shape shrank
	Forms.Add(EDevourForm::Beast,       MakeForm(TEXT("Beast"),       14.f,  80.f,  45.f, 0.10f, 0.05f,    0.f, 2.0f, Claw));
	// long narrow strip, quake-like but small. radius is only what the cleave aberration scales from
	Forms.Add(EDevourForm::Mauler,      MakeForm(TEXT("Mauler"),      45.f, 130.f, 100.f, 0.60f, 0.30f,    0.f, 0.9f, Slam));
	// thin piercing line that carries on behind the first targets
	Forms.Add(EDevourForm::Bulwark,     MakeForm(TEXT("Bulwark"),     24.f,  90.f,  90.f, 0.25f, 0.10f,  700.f, 1.8f, Shove));

	// hit shapes are data, tune length / width / cap here or in the bp
	Forms[EDevourForm::Beast].Attack.MaxTargets = 2;
	Forms[EDevourForm::Mauler].Attack.Shape = EDevourHitShape::Box;
	Forms[EDevourForm::Mauler].Attack.BoxLength = 380.0f;
	Forms[EDevourForm::Mauler].Attack.BoxWidth = 110.0f;
	Forms[EDevourForm::Bulwark].Attack.Shape = EDevourHitShape::Box;
	Forms[EDevourForm::Bulwark].Attack.BoxLength = 260.0f;
	Forms[EDevourForm::Bulwark].Attack.BoxWidth = 70.0f;
	Forms[EDevourForm::Bulwark].Attack.MaxTargets = 3;

	// weapon offsets are guesses until we see them on the mesh. tweak in the bp details panel
	const FRotator AlongX(90.0f, 0.0f, 0.0f);

	// executioner: blade arm
	Forms[EDevourForm::Executioner].Weapon.Add(MakePart(CubePath, TEXT("hand_r"), FVector(55, 0, 0), FRotator::ZeroRotator, FVector(1.0f, 0.04f, 0.12f), FLinearColor(0.75f, 0.78f, 0.85f)));

	// beast: three claws per hand
	for (const TCHAR* Hand : { TEXT("hand_r"), TEXT("hand_l") })
	{
		for (int32 i = -1; i <= 1; ++i)
		{
			Forms[EDevourForm::Beast].Weapon.Add(MakePart(CubePath, Hand, FVector(22, 0, i * 3.0f), FRotator::ZeroRotator, FVector(0.3f, 0.015f, 0.015f), FLinearColor(0.9f, 0.85f, 0.7f)));
		}
	}

	// mauler: hammer, handle then head
	Forms[EDevourForm::Mauler].Weapon.Add(MakePart(CylinderPath, TEXT("hand_r"), FVector(40, 0, 0), AlongX, FVector(0.05f, 0.05f, 0.8f), FLinearColor(0.35f, 0.22f, 0.12f)));
	Forms[EDevourForm::Mauler].Weapon.Add(MakePart(CubePath, TEXT("hand_r"), FVector(85, 0, 0), FRotator::ZeroRotator, FVector(0.3f, 0.3f, 0.3f), FLinearColor(0.4f, 0.4f, 0.45f)));

	// bulwark: spear in the right hand, shield on the left
	Forms[EDevourForm::Bulwark].Weapon.Add(MakePart(CylinderPath, TEXT("hand_r"), FVector(55, 0, 0), AlongX, FVector(0.03f, 0.03f, 1.2f), FLinearColor(0.5f, 0.4f, 0.25f)));
	Forms[EDevourForm::Bulwark].Weapon.Add(MakePart(CubePath, TEXT("hand_l"), FVector(15, 0, 0), FRotator::ZeroRotator, FVector(0.04f, 0.45f, 0.6f), FLinearColor(0.3f, 0.35f, 0.5f)));
}

void UDevourFormComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		UnlockedForms = GI->UnlockedForms;
		// the hud can be built before this runs, so tell it what carried over
		for (const EDevourForm Form : UnlockedForms)
		{
			OnFormUnlocked.Broadcast(Form);
		}
	}
	ApplyCurrentForm();
}

bool UDevourFormComponent::UnlockForm(EDevourForm Form)
{
	if (IsFormUnlocked(Form))
	{
		return false;
	}
	UnlockedForms.Add(Form);
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->UnlockedForms = UnlockedForms;
	}
	OnFormUnlocked.Broadcast(Form);
	return true;
}

void UDevourFormComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearWeapon();
	Super::EndPlay(EndPlayReason);
}

float UDevourFormComponent::GetSwitchCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, static_cast<float>(SwitchReadyTime - World->GetTimeSeconds())) : 0.0f;
}

bool UDevourFormComponent::SetForm(EDevourForm NewForm)
{
	// base is only what you are before taking a form, there is no way back to it
	if (NewForm == EDevourForm::Base || NewForm == CurrentForm || GetSwitchCooldownRemaining() > 0.0f)
	{
		return false;
	}

	if (const AActor* Owner = GetOwner())
	{
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>(); Melee && Melee->IsAttacking())
		{
			// an aberration's swing is waited out, so its cooldown isn't wasted
			if (Melee->IsAberrationSwing())
			{
				return false;
			}
			// like the roll, switching drops your own attack. every other refusal is above, so a refused press keeps the swing
			Melee->CancelAttack();
		}
	}

	CurrentForm = NewForm;
	if (const UWorld* World = GetWorld())
	{
		SwitchReadyTime = World->GetTimeSeconds() + SwitchCooldown;
	}
	ApplyCurrentForm();
	// bulwark's passive: a fresh roll on the way in
	if (ADevourCharacter* Player = Cast<ADevourCharacter>(GetOwner()); Player && CurrentForm == EDevourForm::Bulwark)
	{
		Player->RefreshRollCooldown();
	}
	if (DevourAudio::Classify(GetOwner()) == DevourAudio::EKind::Player)
	{
		DevourAudio::Play2D(this, DevourAudio::ESound::FormSwitch);
	}
	OnFormChanged.Broadcast(CurrentForm);
	return true;
}

void UDevourFormComponent::ApplyPassives()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
	{
		Melee->SetFormDamageMultiplier(CurrentForm == EDevourForm::Executioner ? 1.0f + ExecutionerDamageBonus : 1.0f);
	}
	if (UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
	{
		Health->SetFormDamageTakenMultiplier(CurrentForm == EDevourForm::Mauler ? 1.0f - MaulerDamageReduction : 1.0f);
	}
	if (UDevourCharacterMovement* Move = Owner->FindComponentByClass<UDevourCharacterMovement>())
	{
		Move->FormSpeedMultiplier = CurrentForm == EDevourForm::Beast ? 1.0f + BeastMoveSpeedBonus : 1.0f;
	}
}

void UDevourFormComponent::ApplyCurrentForm()
{
	ApplyPassives();

	const AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	const FDevourFormData* Data = Forms.Find(CurrentForm);
	if (!Data)
	{
		return;
	}

	if (Melee)
	{
		Melee->Attack = Data->Attack;
		// only bulwark knocks back. enforced here because a Forms map saved in the player bp keeps the old per form numbers
		if (CurrentForm != EDevourForm::Bulwark)
		{
			Melee->Attack.KnockbackImpulse = 0.0f;
		}
		const FDevourFormTiming* Timing = FormTimings.Find(CurrentForm);
		if (Timing)
		{
			Melee->ComboTransitionFraction = FMath::Clamp(Timing->TransitionFraction, 0.1f, 0.95f);
			Melee->ComboResetTime = FMath::Max(Timing->ComboResetTime, 0.0f);
			Melee->Attack.RecoveryTime = FMath::Max(Timing->RecoveryTime, 0.0f);
		}
		if (CurrentForm == EDevourForm::Base)
		{
			const float ClipTime = FMath::Max(BaseAttackInterval - Melee->Attack.RecoveryTime, 0.15f);
			Melee->Attack.PlayRate = Melee->Attack.Montage ? Melee->Attack.Montage->GetPlayLength() / ClipTime : 1.0f;
			Melee->Attack.WindupTime = 0.16f;
		}
		TArray<FDevourMeleeAttack> Combo;
		TArray<TObjectPtr<UAnimSequence>> BeastComboSequences;
		TArray<float> BeastComboHitFractions;
		const TArray<TObjectPtr<UAnimSequence>>* Sequences = nullptr;
		const TArray<float>* HitFractions = nullptr;
		float AttackInterval = ExecutionerAttackInterval;
		float ComboBlendTime = ExecutionerBlendTime;
		switch (CurrentForm)
		{
		case EDevourForm::Executioner:
			Sequences = &ExecutionerAttackSequences;
			HitFractions = &ExecutionerHitFractions;
			break;
		case EDevourForm::Beast:
			BeastComboSequences = BeastAttackSequences;
			BeastComboSequences.Append(BeastMirroredAttackSequences);
			for (int32 Index = 0; Index < BeastComboSequences.Num(); ++Index)
			{
				const int32 SourceIndex = Index < BeastAttackSequences.Num() ? Index : Index - BeastAttackSequences.Num();
				BeastComboHitFractions.Add(BeastHitFractions.IsValidIndex(SourceIndex) ? BeastHitFractions[SourceIndex] : 0.45f);
			}
			Sequences = &BeastComboSequences;
			HitFractions = &BeastComboHitFractions;
			AttackInterval = BeastAttackInterval;
			ComboBlendTime = BeastBlendTime;
			break;
		case EDevourForm::Mauler:
			Sequences = &MaulerAttackSequences;
			HitFractions = &MaulerHitFractions;
			AttackInterval = MaulerAttackInterval;
			ComboBlendTime = MaulerBlendTime;
			break;
		case EDevourForm::Bulwark:
			Sequences = &BulwarkAttackSequences;
			HitFractions = &BulwarkHitFractions;
			AttackInterval = BulwarkAttackInterval;
			ComboBlendTime = BulwarkBlendTime;
			break;
		default:
			break;
		}
		if (Sequences)
		{
			const FDevourComboRecovery* Recovery = ComboRecoveries.Find(CurrentForm);
			const FDevourComboLinks* Links = ComboLinks.Find(CurrentForm);
			// Reuse the slot of the form's existing attack.
			const FName Slot = Data->Attack.Montage && !Data->Attack.Montage->SlotAnimTracks.IsEmpty()
				? Data->Attack.Montage->SlotAnimTracks[0].SlotName : FName(TEXT("DefaultSlot"));
			for (int32 Index = 0; Index < Sequences->Num(); ++Index)
			{
				UAnimSequence* Sequence = (*Sequences)[Index];
				if (!Sequence)
				{
					continue;
				}
				FDevourMeleeAttack Step = Melee->Attack;
				// Match each step's real queued-attack spacing, including finisher weight.
				const float LinkFraction = FMath::Clamp(Melee->ComboTransitionFraction, 0.1f, 1.0f);
				const float StepScale = Timing && Timing->StepIntervalScales.IsValidIndex(Index)
					? FMath::Max(Timing->StepIntervalScales[Index], 0.1f) : 1.0f;
				Step.PlayRate = FMath::Max(Sequence->GetPlayLength() * LinkFraction / FMath::Max(AttackInterval * StepScale, 0.15f), 0.1f);
				const float BlendTime = FMath::Clamp(ComboBlendTime, 0.02f, 0.25f);
				UAnimSequence* Return = Recovery && Recovery->Sequences.IsValidIndex(Index) ? Recovery->Sequences[Index].Get() : nullptr;
				const bool bHasReturn = Return && Return->GetSkeleton() == Sequence->GetSkeleton() && Return->GetPlayLength() > 0.0f;
				const float BlendOut = bHasReturn ? FMath::Clamp(Recovery->BlendOutTime, 0.02f, 0.5f) : BlendTime;
				Step.Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, Slot, BlendTime, BlendOut);
				if (!Step.Montage)
				{
					continue;
				}
				Step.AttackAnimationLength = Sequence->GetPlayLength();
				Step.ComboLinkMontage = nullptr;
				if (Links && Links->Sequences.IsValidIndex(Index))
				{
					UAnimSequence* Link = Links->Sequences[Index];
					if (Link && Link->GetSkeleton() == Sequence->GetSkeleton() && Link->GetPlayLength() > 0.0f)
					{
						const float LinkBlend = CurrentForm == EDevourForm::Beast ? FMath::Min(BlendTime, 0.04f) : BlendTime;
						Step.ComboLinkMontage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Link, Slot, LinkBlend, LinkBlend);
						if (Step.ComboLinkMontage && CurrentForm == EDevourForm::Beast)
						{
							// Keep the entire side-change motion, but remove the long pause before the next claw strike.
							// Shorten the montage track too, so the combo timer matches what the player sees.
							FAnimTrack& LinkTrack = Step.ComboLinkMontage->SlotAnimTracks[0].AnimTrack;
							LinkTrack.AnimSegments[0].AnimPlayRate = Link->GetPlayLength() / FMath::Clamp(BeastDirectionChangeDuration, 0.05f, 0.5f);
							Step.ComboLinkMontage->SetCompositeLength(LinkTrack.GetLength());
						}
						// Hold its destination pose until the next attack takes over, without fading through idle.
						if (Step.ComboLinkMontage) Step.ComboLinkMontage->bEnableAutoBlendOut = false;
					}
				}
				if (bHasReturn)
				{
					// A continuous second segment avoids fading through idle at the attack/return seam.
					// Counter the attack's play rate so the return retains its authored duration.
					FAnimSegment Segment;
					Segment.SetAnimReference(Return, true);
					Segment.StartPos = Sequence->GetPlayLength();
					Segment.AnimPlayRate = 1.0f / Step.PlayRate;
					FAnimTrack& Track = Step.Montage->SlotAnimTracks[0].AnimTrack;
					Track.AnimSegments.Add(Segment);
					Step.Montage->SetCompositeLength(Track.GetLength());
				}
				const float Fraction = HitFractions->IsValidIndex(Index) ? (*HitFractions)[Index] : 0.45f;
				Step.WindupTime = Sequence->GetPlayLength() * FMath::Clamp(Fraction, 0.0f, 1.0f) / FMath::Max(Step.PlayRate, 0.1f);
				Combo.Add(Step);
			}
		}
		Melee->ConfigureCombo(Combo);
	}

	ClearWeapon();
	SpawnWeapon(Data->Weapon);
}

void UDevourFormComponent::ClearWeapon()
{
	for (UStaticMeshComponent* Part : WeaponComponents)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	WeaponComponents.Reset();
}

void UDevourFormComponent::SpawnWeapon(const TArray<FDevourWeaponPart>& Parts)
{
	AActor* Owner = GetOwner();
	const ACharacter* Character = Cast<ACharacter>(Owner);
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (const ADevourCharacter* Player = Cast<ADevourCharacter>(Owner))
	{
		Body = Player->GetVisualMesh();
	}
	AttachWeaponParts(Owner, Body, Parts, WeaponComponents);
}

void UDevourFormComponent::AttachWeaponParts(AActor* Owner, USkeletalMeshComponent* Body, const TArray<FDevourWeaponPart>& Parts, TArray<TObjectPtr<UStaticMeshComponent>>& OutComponents)
{
	if (!Owner || !Body)
	{
		return;
	}

	for (const FDevourWeaponPart& Part : Parts)
	{
		UStaticMesh* Mesh = Part.Mesh.LoadSynchronous();
		if (!Mesh)
		{
			continue;
		}

		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner);
		Comp->SetStaticMesh(Mesh);

		// visual only, hits come from the melee sphere
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
		Comp->RegisterComponent();
		FName Bone = Part.Bone;
		if (Body->GetBoneIndex(Bone) == INDEX_NONE)
		{
			if (Bone == TEXT("hand_r")) Bone = TEXT("RightHand");
			else if (Bone == TEXT("hand_l")) Bone = TEXT("LeftHand");
		}
		Comp->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Bone);
		Comp->SetRelativeTransform(Part.Offset);

		// no-op if the material has no Color param
		if (UMaterialInstanceDynamic* Material = Comp->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Part.Color);
		}

		OutComponents.Add(Comp);
	}
}
