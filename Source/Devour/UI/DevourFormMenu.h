#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourPosePreview.h"
#include "DevourFormMenu.generated.h"

class ADevourCharacter;
class ADevourPosePreview;
class UBorder;
class UButton;
class UImage;
class UTextBlock;
class UMediaPlayer;
class UMediaTexture;
class UDevourSkillPreview;

/** Captures input on the preview itself; decorative children cannot swallow the drag. */
UCLASS()
class UDevourFormTurntable : public UUserWidget
{
	GENERATED_BODY()
public:
	UDevourFormTurntable(const FObjectInitializer& ObjectInitializer);
	/** Select this widget in Designer to edit these presets and see the pose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Character Preview") TMap<EDevourForm, FDevourMenuPose> FormPoses;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Character Preview") EDevourForm PreviewForm = EDevourForm::Executioner;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Character Preview", meta=(ClampMin="0.01", ClampMax="2")) float RotationSpeed = .28f;
	void SetPreview(ADevourPosePreview* InPreview, EDevourForm Form = EDevourForm::Executioner);
	void ShowForm(EDevourForm Form);
	const FDevourMenuPose* GetPose(EDevourForm Form) const { return FormPoses.Find(Form); }
	void RefreshImage();
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Character Preview") void RefreshDesignerPose();
	bool IsDragging() const { return bDragging; }
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
	virtual FReply NativeOnMouseMove(const FGeometry&, const FPointerEvent&) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent&) override;
	virtual void NativeTick(const FGeometry&, float DeltaSeconds) override;
	virtual void SynchronizeProperties() override;
private:
	void UpdateDesignerPreview();
	UPROPERTY(Transient) TObjectPtr<ADevourPosePreview> Preview;
	UPROPERTY(Transient) TObjectPtr<UImage> Image;
	bool bDragging = false;
	bool bImageDirty = false;
	float ImageAge = 0;
	uint32 DesignerPoseHash = 0;
	bool bHasDesignerImage = false;
};

/** Runtime backing for WBP_FormMenu. Uses the same character, grafts and powers as gameplay. */
UCLASS()
class UDevourFormMenu : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Uses the same logo, card frames and buttons as the main menu and HUD. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") bool bUseGameArtwork = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance") FVector2D LogoPosition = FVector2D(56, 24);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="1")) float LogoWidth = 330.f;
	/** Editor utility used once to transfer the completed layout into the Widget Blueprint. */
	UFUNCTION(BlueprintCallable, Category="Editor|Form Menu") static bool InstallDesignerLayout(UObject* BlueprintAsset);
	static UDevourFormMenu* Show(const UObject* WorldContext);
	UFUNCTION(BlueprintCallable, Category="Form menu") void SelectForm(int32 Index);
	UFUNCTION(BlueprintCallable, Category="Form menu") void PreviewSkill(int32 Index);
	UFUNCTION(BlueprintCallable, Category="Form menu") void CloseMenu();
	int32 GetSelectedForm() const { return Selected; }
	int32 GetPreviewedSkill() const { return Hovered; }
	ADevourPosePreview* GetPreview() const { return Preview; }
	UDevourSkillPreview* GetSkillDemo() const { return Demo; }
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry&, float DeltaSeconds) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent&) override;
private:
	void BuildPage();
	void BindPage();
	void ApplyGameArtwork();
	void RefreshSelection();
	void RefreshSkillRanks();
	FString SkillRankText(int32 Index, bool bIncludeStatus = true) const;
	void ReleasePreview();
	void RestoreInput();
	void StartLivePreview();
	void PinSkill(int32 Index) { Pinned = Pinned == Index ? INDEX_NONE : Index; if (Pinned == INDEX_NONE) SetKeyboardFocus(); PreviewSkill(Pinned); }
	UFUNCTION() void Form0() { SelectForm(0); }
	UFUNCTION() void Form1() { SelectForm(1); }
	UFUNCTION() void Form2() { SelectForm(2); }
	UFUNCTION() void Form3() { SelectForm(3); }
	UFUNCTION() void Skill0() { PinSkill(0); }
	UFUNCTION() void Skill1() { PinSkill(1); }
	UFUNCTION() void Skill2() { PinSkill(2); }
	UFUNCTION() void Skill3() { PinSkill(3); }
	UFUNCTION() void ResetView();
	UFUNCTION() void EquipForm();
	UFUNCTION() void EquipSkill();
	UFUNCTION() void VideoOpened(FString Url);
	UFUNCTION() void VideoFailed(FString Url);
	UPROPERTY(Transient) TObjectPtr<ADevourCharacter> Player;
	UPROPERTY(Transient) TObjectPtr<ADevourPosePreview> Preview;
	UPROPERTY(Transient) TObjectPtr<UDevourFormTurntable> Turntable;
	UPROPERTY(Transient) TObjectPtr<UDevourSkillPreview> Demo;
	UPROPERTY(Transient) TObjectPtr<UMediaPlayer> Video;
	UPROPERTY(Transient) TObjectPtr<UMediaTexture> VideoTexture;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> FormChoices;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> SkillChoices;
	UPROPERTY(Transient) TArray<TObjectPtr<UBorder>> FormMarks;
	UPROPERTY(Transient) TArray<FLinearColor> FrameColors;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormDescription;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FormStatus;
	UPROPERTY(Transient) TObjectPtr<UButton> FormEquipButton;
	UPROPERTY(Transient) TObjectPtr<UBorder> Popup;
	UPROPERTY(Transient) TObjectPtr<UImage> VideoImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillDescription;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviewCaption;
	UPROPERTY(Transient) TObjectPtr<UButton> SkillEquipButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillEquipLabel;
	int32 Selected = 0;
	int32 Hovered = INDEX_NONE;
	int32 PendingHover = INDEX_NONE;
	int32 Pinned = INDEX_NONE;
	float HoverAge = 0;
	bool bOwnsPause = false;
	bool bOwnsInput = false;
	bool bClosed = false;
	bool bPreviousCursor = false;
};
