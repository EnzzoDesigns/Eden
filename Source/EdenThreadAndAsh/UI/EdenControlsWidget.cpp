#include "UI/EdenControlsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Styling/CoreStyle.h"

namespace EdenCtl
{
	static const FLinearColor Gold(1.00f, 0.80f, 0.36f, 1.f);
	static const FLinearColor Cream(0.98f, 0.94f, 0.84f, 1.f);
	static const FLinearColor Muted(0.78f, 0.72f, 0.60f, 1.f);
	static const FLinearColor Warn(1.00f, 0.55f, 0.35f, 1.f);
	static FSlateBrush Rounded(const FLinearColor& Fill, const FLinearColor& Outline, float Width, float Radius)
	{
		FSlateRoundedBoxBrush B(Fill, Radius, Outline, Width);
		return B;
	}
	static FSlateFontInfo Font(const char* Style, int32 Size) { return FCoreStyle::GetDefaultFontStyle(Style, Size); }
	static const TCHAR* FixedLine = TEXT("Fixed (not remappable): Move WASD / left stick  -  Look mouse / right stick  -  Jump Space / A  -  Aim RMB / LT  -  Shoot LMB (pad: the Bow button)  -  Sprint Shift / L3  -  Crouch Alt / R3  -  Climb V / LB  -  Finisher R / RB  -  Melee X  -  Weapons 1-3 / D-Pad  -  Menu also Tab.  The Pierce key (E / Y) also interacts.");
}

void UEdenControlsCell::HandleClicked()
{
	if (Owner.IsValid()) { Owner->BeginCapture(Action, Device); }
}

UEdenControlsWidget::UEdenControlsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

TSharedRef<SWidget> UEdenControlsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget) { BuildTree(); }
	return Super::RebuildWidget();
}

UButton* UEdenControlsWidget::MakeButton(const FString& Text, int32 FontSize, UTextBlock*& OutLabel)
{
	using namespace EdenCtl;
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	Style.SetNormal(Rounded(FLinearColor(0.07f, 0.055f, 0.045f, 0.95f), FLinearColor(0.55f, 0.41f, 0.20f, 1.f), 1.5f, 8.f));
	Style.SetHovered(Rounded(FLinearColor(0.16f, 0.12f, 0.07f, 0.98f), Gold, 2.f, 8.f));
	Style.SetPressed(Rounded(FLinearColor(0.24f, 0.17f, 0.08f, 1.f), Gold, 2.f, 8.f));
	Style.SetDisabled(Rounded(FLinearColor(0.05f, 0.05f, 0.05f, 0.8f), FLinearColor(0.3f, 0.3f, 0.3f, 1.f), 1.f, 8.f));
	Style.SetNormalPadding(FMargin(10.f, 5.f));
	Style.SetPressedPadding(FMargin(10.f, 6.f, 10.f, 4.f));
	B->SetStyle(Style);
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetFont(Font("Bold", FontSize));
	T->SetColorAndOpacity(FSlateColor(Cream));
	T->SetJustification(ETextJustify::Center);
	B->AddChild(T);
	OutLabel = T;
	return B;
}

void UEdenControlsWidget::BuildTree()
{
	using namespace EdenCtl;
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.62f));
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Dim)) { S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); S->SetOffsets(FMargin(0.f)); }

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetWidthOverride(860.f);
	if (UCanvasPanelSlot* S = Root->AddChildToCanvas(PanelSize)) { S->SetAnchors(FAnchors(0.5f, 0.5f)); S->SetAlignment(FVector2D(0.5f, 0.5f)); S->SetAutoSize(true); }

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrush(Rounded(FLinearColor(0.035f, 0.028f, 0.022f, 0.97f), FLinearColor(0.72f, 0.53f, 0.24f, 1.f), 2.f, 14.f));
	Panel->SetPadding(FMargin(30.f, 22.f));
	PanelSize->AddChild(Panel);

	UVerticalBox* VB = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Rows"));
	Panel->SetContent(VB);

	auto AddText = [&](const FString& S, const char* Style, int32 Size, const FLinearColor& C, FMargin Pad, ETextJustify::Type J) -> UTextBlock*
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S)); T->SetFont(Font(Style, Size)); T->SetColorAndOpacity(FSlateColor(C)); T->SetJustification(J);
		T->SetAutoWrapText(true);
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(T)) { VS->SetPadding(Pad); VS->SetHorizontalAlignment(HAlign_Fill); }
		return T;
	};
	AddText(TEXT("CONTROLS"), "Bold", 26, Gold, FMargin(0.f, 0.f, 0.f, 4.f), ETextJustify::Center);
	AddText(TEXT("Pick a slot, then press the new button or key. A key that's already taken swaps with that action. Esc cancels."), "Regular", 12, Muted, FMargin(0.f, 0.f, 0.f, 14.f), ETextJustify::Center);

	auto AddRow = [&](UWidget* A, UWidget* B, UWidget* C, float Pad)
	{
		UHorizontalBox* HB = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const float Fill[3] = { 1.3f, 1.f, 1.f };
		UWidget* W[3] = { A, B, C };
		for (int32 i = 0; i < 3; ++i)
		{
			if (UHorizontalBoxSlot* HS = HB->AddChildToHorizontalBox(W[i]))
			{
								FSlateChildSize Sz(ESlateSizeRule::Fill); Sz.Value = Fill[i]; HS->SetSize(Sz);
				HS->SetPadding(FMargin(6.f, 0.f)); HS->SetVerticalAlignment(VAlign_Center); HS->SetHorizontalAlignment(HAlign_Fill);
			}
		}
		if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(HB)) { VS->SetPadding(FMargin(0.f, Pad)); }
	};
	auto Header = [&](const TCHAR* S, ETextJustify::Type J)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(S)); T->SetFont(Font("Bold", 12)); T->SetColorAndOpacity(FSlateColor(Muted)); T->SetJustification(J);
		return T;
	};
	AddRow(Header(TEXT("ACTION"), ETextJustify::Left), Header(TEXT("CONTROLLER"), ETextJustify::Center), Header(TEXT("KEYBOARD / MOUSE"), ETextJustify::Center), 4.f);

	const EEdenBarAction Order[] = { EEdenBarAction::Bow, EEdenBarAction::Volley, EEdenBarAction::Pierce, EEdenBarAction::Dash, EEdenBarAction::Ward, EEdenBarAction::Vessel, EEdenBarAction::Menu };
	for (EEdenBarAction A : Order)
	{
		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Name->SetText(FEdenBindingSet::Def(A).DisplayName);
		Name->SetFont(Font("Bold", 15)); Name->SetColorAndOpacity(FSlateColor(Cream));
		UWidget* Btns[2] = { nullptr, nullptr };
		for (int32 d = 0; d < 2; ++d)
		{
			UEdenControlsCell* Cell = NewObject<UEdenControlsCell>(this);
			Cell->Owner = this; Cell->Action = A; Cell->Device = d == 0 ? EEdenInputDevice::Gamepad : EEdenInputDevice::KeyboardMouse;
			UTextBlock* L = nullptr;
			Cell->Button = MakeButton(TEXT("-"), 14, L);
			Cell->Label = L;
			Cell->Button->OnClicked.AddDynamic(Cell, &UEdenControlsCell::HandleClicked);
			Cells.Add(Cell);
			Btns[d] = Cell->Button;
		}
		AddRow(Name, Btns[0], Btns[1], 3.f);
	}

	StatusText = AddText(TEXT(" "), "Bold", 13, Gold, FMargin(0.f, 14.f, 0.f, 6.f), ETextJustify::Center);
	AddText(FixedLine, "Regular", 10, Muted, FMargin(0.f, 0.f, 0.f, 12.f), ETextJustify::Center);

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UTextBlock* L1 = nullptr; UTextBlock* L2 = nullptr;
	ResetButton = MakeButton(TEXT("RESET TO DEFAULTS"), 13, L1);
	BackButton = MakeButton(TEXT("BACK"), 13, L2);
	ResetButton->OnClicked.AddDynamic(this, &UEdenControlsWidget::HandleReset);
	BackButton->OnClicked.AddDynamic(this, &UEdenControlsWidget::HandleBack);
	if (UHorizontalBoxSlot* HS = Bottom->AddChildToHorizontalBox(ResetButton)) { HS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f)); }
	Bottom->AddChildToHorizontalBox(BackButton);
	if (UVerticalBoxSlot* VS = VB->AddChildToVerticalBox(Bottom)) { VS->SetHorizontalAlignment(HAlign_Center); }
}

void UEdenControlsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
	if (UGameInstance* GI = GetGameInstance()) { Bindings = GI->GetSubsystem<UEdenInputBindingsSubsystem>(); }
	Refresh();
	SetStatus(TEXT(" "), false);
}

void UEdenControlsWidget::NativeDestruct()
{
	if (Bindings.IsValid()) { Bindings->SetCaptureActive(false); }
	bCapturing = false;
	Super::NativeDestruct();
}

UButton* UEdenControlsWidget::GetFirstFocusTarget() const
{
	return Cells.Num() > 0 ? Cells[0]->Button.Get() : nullptr;
}

void UEdenControlsWidget::Refresh()
{
	const FEdenBindingSet Set = Bindings.IsValid() ? Bindings->GetBindings() : FEdenBindingSet::Defaults();
	for (UEdenControlsCell* C : Cells)
	{
		if (!C || !C->Label) { continue; }
		const bool bThis = bCapturing && C->Action == CaptureAction && C->Device == CaptureDevice;
		C->Label->SetText(FText::FromString(bThis ? (CaptureDevice == EEdenInputDevice::Gamepad ? TEXT("press a button...") : TEXT("press a key..."))
		                                           : FEdenBindingSet::BadgeText(Set.Get(C->Action, C->Device))));
		C->Label->SetColorAndOpacity(FSlateColor(bThis ? EdenCtl::Gold : EdenCtl::Cream));
	}
}

void UEdenControlsWidget::SetStatus(const FString& S, bool bWarn)
{
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(S));
		StatusText->SetColorAndOpacity(FSlateColor(bWarn ? EdenCtl::Warn : EdenCtl::Gold));
	}
}

void UEdenControlsWidget::BeginCapture(EEdenBarAction Action, EEdenInputDevice Device)
{
	bCapturing = true;
	CaptureAction = Action;
	CaptureDevice = Device;
	CaptureTimeLeft = 8.f;
	IgnoreInputFor = 0.15f;   // the release of the click / A press that opened capture must not count
	if (Bindings.IsValid()) { Bindings->SetCaptureActive(true); }
	SetKeyboardFocus();
	SetStatus(FString::Printf(TEXT("%s: press the new %s (Esc cancels)"), *FEdenBindingSet::Def(Action).DisplayName.ToString(),
		Device == EEdenInputDevice::Gamepad ? TEXT("controller button") : TEXT("key or mouse button")), false);
	Refresh();
}

void UEdenControlsWidget::CancelCapture(const FString& Why)
{
	if (!bCapturing) { return; }
	bCapturing = false;
	if (Bindings.IsValid()) { Bindings->SetCaptureActive(false); }
	SetStatus(Why, false);
	Refresh();
	for (UEdenControlsCell* C : Cells)
	{
		if (C && C->Action == CaptureAction && C->Device == CaptureDevice && C->Button) { C->Button->SetKeyboardFocus(); }
	}
}

void UEdenControlsWidget::ApplyCapturedKey(const FKey& Key)
{
	if (!bCapturing) { return; }
	if (!FEdenBindingSet::IsKeyAllowedForDevice(Key, CaptureDevice))
	{
		SetStatus(FString::Printf(TEXT("%s doesn't fit this column. Press a %s, or Esc."), *FEdenBindingSet::BadgeText(Key),
			CaptureDevice == EEdenInputDevice::Gamepad ? TEXT("controller button") : TEXT("key")), true);
		return;   // keep waiting
	}
	FString Msg;
	const EEdenRebindResult R = Bindings.IsValid() ? Bindings->Rebind(CaptureAction, CaptureDevice, Key, &Msg) : EEdenRebindResult::Unchanged;
	if (R == EEdenRebindResult::RefusedFixed)
	{
		SetStatus(Msg, true);
		return;   // keep waiting for a usable key
	}
	CancelCapture(Msg);
}

void UEdenControlsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	IgnoreInputFor = FMath::Max(0.f, IgnoreInputFor - InDeltaTime);
	if (bCapturing)
	{
		CaptureTimeLeft -= InDeltaTime;
		if (CaptureTimeLeft <= 0.f) { CancelCapture(TEXT("No key pressed, nothing changed.")); }
	}
}

FReply UEdenControlsWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bCapturing)
	{
		const FKey Key = InKeyEvent.GetKey();
		if (IgnoreInputFor > 0.f || InKeyEvent.IsRepeat()) { return FReply::Handled(); }
		if (Key == EKeys::Escape) { CancelCapture(TEXT("Cancelled, nothing changed.")); return FReply::Handled(); }
		ApplyCapturedKey(Key);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UEdenControlsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (!bCapturing && (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right))
	{
		Close();
		return FReply::Handled();
	}
	// The page is opened with FInputModeUIOnly, so unhandled keys (navigation) never reach the game.
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UEdenControlsWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bCapturing && IgnoreInputFor <= 0.f)
	{
		const FKey Btn = InMouseEvent.GetEffectingButton();
		if (Btn == EKeys::LeftMouseButton) { CancelCapture(TEXT("Cancelled, nothing changed.")); return FReply::Handled(); }
		if (CaptureDevice == EEdenInputDevice::KeyboardMouse) { ApplyCapturedKey(Btn); return FReply::Handled(); }
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

void UEdenControlsWidget::HandleReset()
{
	if (bCapturing) { CancelCapture(TEXT(" ")); }
	if (Bindings.IsValid()) { Bindings->ResetToDefaults(); }
	Refresh();
	SetStatus(TEXT("All bindings back to defaults."), false);
}

void UEdenControlsWidget::HandleBack()
{
	Close();
}

void UEdenControlsWidget::Close()
{
	if (bCapturing) { CancelCapture(TEXT(" ")); }
	RemoveFromParent();
	OnClosed.Broadcast();
}
