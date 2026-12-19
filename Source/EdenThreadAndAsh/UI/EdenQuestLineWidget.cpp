#include "UI/EdenQuestLineWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInterface.h"
#include "Styling/CoreStyle.h"
#include "UI/EdenQuestLineSubsystem.h"

UEdenQuestLineWidget::UEdenQuestLineWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	BackgroundMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Common/M_UIParchment.M_UIParchment")));
	HeaderLabel = NSLOCTEXT("Eden", "QuestHeader", "QUEST");
}

TSharedRef<SWidget> UEdenQuestLineWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildDefaultTree(); }
	return Super::RebuildWidget();
}

void UEdenQuestLineWidget::BuildDefaultTree()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QuestBox"));
	Box->SetWidthOverride(Width);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Box))
	{
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(ScreenOffset);
		S->SetAutoSize(true);
	}

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetPadding(FMargin(18.f, 8.f, 18.f, 10.f));
	Background->SetHorizontalAlignment(HAlign_Fill);
	Box->AddChild(Background);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Lines"));
	Background->SetContent(VB);

	HeaderText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HeaderText"));
	HeaderText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 11));
	HeaderText->SetJustification(ETextJustify::Center);
	HeaderText->SetColorAndOpacity(FSlateColor(TextColor * FLinearColor(1.f, 1.f, 1.f, 0.65f)));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(HeaderText)) { VS->SetHorizontalAlignment(HAlign_Fill); }

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	TitleText->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 20));
	TitleText->SetJustification(ETextJustify::Center);
	TitleText->SetColorAndOpacity(FSlateColor(TextColor));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(TitleText)) { VS->SetHorizontalAlignment(HAlign_Fill); }

	ObjectiveText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ObjectiveText"));
	ObjectiveText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 14));
	ObjectiveText->SetJustification(ETextJustify::Center);
	ObjectiveText->SetAutoWrapText(true);
	ObjectiveText->SetColorAndOpacity(FSlateColor(TextColor));
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(ObjectiveText))
	{
		VS->SetHorizontalAlignment(HAlign_Fill);
		VS->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}
}

void UEdenQuestLineWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (Background)
	{
		if (UMaterialInterface* M = BackgroundMaterial.LoadSynchronous()) { Background->SetBrushFromMaterial(M); }
		else { Background->SetBrushColor(FLinearColor(0.86f, 0.78f, 0.62f, 0.92f)); }
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UEdenQuestLineSubsystem* Quest = GI->GetSubsystem<UEdenQuestLineSubsystem>())
		{
			Quest->OnQuestChanged.AddUniqueDynamic(this, &UEdenQuestLineWidget::HandleQuestChanged);
		}
	}
	Refresh();
}

void UEdenQuestLineWidget::NativeDestruct()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UEdenQuestLineSubsystem* Quest = GI->GetSubsystem<UEdenQuestLineSubsystem>())
		{
			Quest->OnQuestChanged.RemoveDynamic(this, &UEdenQuestLineWidget::HandleQuestChanged);
		}
	}
	Super::NativeDestruct();
}

void UEdenQuestLineWidget::HandleQuestChanged() { Refresh(); }

void UEdenQuestLineWidget::Refresh()
{
	UEdenQuestLineSubsystem* Quest = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEdenQuestLineSubsystem>() : nullptr;
	const bool bHas = Quest && Quest->HasQuest();
	if (HeaderText) { HeaderText->SetText(HeaderLabel); HeaderText->SetVisibility(bHas ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
	if (TitleText)
	{
		TitleText->SetText(bHas ? Quest->GetTitle() : FText::GetEmpty());
		TitleText->SetVisibility((bHas && bShowQuestTitle && !Quest->GetTitle().IsEmpty()) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ObjectiveText)
	{
		// the quest line is the objective; fall back to the title only when a quest has no objective text
		const bool bUseTitle = bHas && Quest->GetObjective().IsEmpty() && !bShowQuestTitle;
		ObjectiveText->SetText(!bHas ? FText::GetEmpty() : (bUseTitle ? Quest->GetTitle() : Quest->GetObjective()));
	}
	SetVisibility(bHas ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
