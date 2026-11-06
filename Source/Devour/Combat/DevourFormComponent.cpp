#include "DevourFormComponent.h"
#include "Animation/AnimMontage.h"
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
}

UDevourFormComponent::UDevourFormComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// ctor-time lookups only work inside the constructor, so grab them all here
	static UAnimMontage* Punch = FindMontage(TEXT("/Game/Devour/Animations/AM_Base_Punch"));
	static UAnimMontage* Slash = FindMontage(TEXT("/Game/Devour/Animations/AM_Executioner_Slash"));
	static UAnimMontage* Claw = FindMontage(TEXT("/Game/Devour/Animations/AM_Beast_Claw"));
	static UAnimMontage* Slam = FindMontage(TEXT("/Game/Devour/Animations/AM_Mauler_Slam"));
	static UAnimMontage* Shove = FindMontage(TEXT("/Game/Devour/Animations/AM_Bulwark_Shove"));

	// placeholder numbers, tune in bp. windup is only the fallback when a montage has no hit notify
	//                                  name           dmg  range radius windup recov knock rate montage
	Forms.Add(EDevourForm::Base,        MakeForm(TEXT("Base"),        10.f, 100.f,  70.f, 0.20f, 0.10f,  300.f, 1.3f, Punch));
	// extra reach is cleave's job, keep this normal
	Forms.Add(EDevourForm::Executioner, MakeForm(TEXT("Executioner"), 35.f, 150.f, 100.f, 0.40f, 0.15f,  700.f, 1.0f, Slash));
	// no lifesteal here, flat lifesteal lives in feast
	Forms.Add(EDevourForm::Beast,       MakeForm(TEXT("Beast"),       12.f, 100.f,  80.f, 0.10f, 0.05f,  200.f, 2.0f, Claw));
	Forms.Add(EDevourForm::Mauler,      MakeForm(TEXT("Mauler"),      55.f, 130.f, 130.f, 0.60f, 0.30f, 1100.f, 0.9f, Slam));
	Forms.Add(EDevourForm::Bulwark,     MakeForm(TEXT("Bulwark"),     18.f,  90.f, 110.f, 0.25f, 0.10f, 1400.f, 1.8f, Shove));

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
	ApplyCurrentForm();
}

void UDevourFormComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearWeapon();
	Super::EndPlay(EndPlayReason);
}

bool UDevourFormComponent::SetForm(EDevourForm NewForm)
{
	if (NewForm == CurrentForm)
	{
		return false;
	}

	if (const AActor* Owner = GetOwner())
	{
		if (const UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>(); Melee && Melee->IsAttacking())
		{
			return false;
		}
	}

	CurrentForm = NewForm;
	ApplyCurrentForm();
	OnFormChanged.Broadcast(CurrentForm);
	return true;
}

void UDevourFormComponent::ApplyCurrentForm()
{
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
	if (!Body)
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
		Comp->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Part.Bone);
		Comp->SetRelativeTransform(Part.Offset);

		// no-op if the material has no Color param
		if (UMaterialInstanceDynamic* Material = Comp->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Part.Color);
		}

		WeaponComponents.Add(Comp);
	}
}
