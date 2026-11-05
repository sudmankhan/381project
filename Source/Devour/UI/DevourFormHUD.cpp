#include "DevourFormHUD.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

namespace
{
	// has to match EDevourForm
	constexpr int32 NumForms = 5;
}

TSharedRef<SWidget> UDevourFormHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("FormRow"));
		if (UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row))
		{
			RowSlot->SetAnchors(FAnchors(0.5f, 1.0f));
			RowSlot->SetAlignment(FVector2D(0.5f, 1.0f));
			RowSlot->SetPosition(FVector2D(0.0f, -40.0f));
			RowSlot->SetAutoSize(true);
		}

		Labels.Reset();
		for (int32 i = 0; i < NumForms; ++i)
		{
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 26;
			Label->SetFont(Font);
			if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label))
			{
				LabelSlot->SetPadding(FMargin(16.0f, 0.0f));
			}
			Labels.Add(Label);
		}
	}

	return Super::RebuildWidget();
}

void UDevourFormHUD::InitForForms(UDevourFormComponent* InForms)
{
	Forms = InForms;
	if (Forms)
	{
		Forms->OnFormChanged.AddDynamic(this, &UDevourFormHUD::HandleFormChanged);
	}
	Refresh();
}

void UDevourFormHUD::HandleFormChanged(EDevourForm NewForm)
{
	Refresh();
}

void UDevourFormHUD::Refresh()
{
	if (!Forms)
	{
		return;
	}

	const EDevourForm Current = Forms->GetForm();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		UTextBlock* Label = Labels[i];
		if (!Label)
		{
			continue;
		}

		const EDevourForm Form = static_cast<EDevourForm>(i);
		const FDevourFormData* Data = Forms->Forms.Find(Form);
		const FText Name = Data ? Data->DisplayName : FText::FromString(TEXT("?"));
		const bool bActive = (Form == Current);

		Label->SetText(FText::Format(NSLOCTEXT("DevourHUD", "FormLabel", "[{0}] {1}"), FText::AsNumber(i), Name));
		Label->SetColorAndOpacity(FSlateColor(bActive ? FLinearColor(1.0f, 0.85f, 0.1f) : FLinearColor(0.5f, 0.5f, 0.5f, 0.7f)));
	}
}
