// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "InputCoreTypes.h"
#include "SettingsPanelWidget.generated.h"

/**
 * Settings screen used by the main menu and the pause menu. Six categories on the left (진우 2026-12-27: "설정 창은 더
 * 세분화해서 깔끔하게"), one short page each on the paper sheet: 화면 (window mode, resolution, frame limit, vsync), 그래픽
 * (quality, brightness, field of view), 소리 (master volume), 마우스 (sensitivity, invert Y), 키 (click a key, press the new
 * one; a key in use swaps), 글씨 · 이름 (text size of every screen with a sample, player name). Edits stay here until
 * 적용 (apply + save); 기본값 resets the edits, 닫기 drops them. Built directly in Slate (many callbacks).
 */
UCLASS()
class WEIRDPACKAGE_API USettingsPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called after the panel removed itself (닫기). */
	TFunction<void()> OnClosed;

	void ClosePanel();

	/** 0 화면, 1 그래픽, 2 소리, 3 마우스, 4 키, 5 글씨 · 이름. */
	void ShowCategory(int32 Index);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** While a key row waits for a key: the next key or mouse button press becomes that row's key (Esc cancels). */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	struct FPending
	{
		int32 WindowMode = 2;
		int32 ResolutionIndex = 0;
		int32 Quality = 2;
		int32 FrameRateIndex = 1;
		bool bVSync = false;
		float Brightness = 1.0f;
		float FieldOfView = 90.0f;
		float MasterVolume = 1.0f;
		float MouseSensitivity = 1.0f;
		bool bInvertY = false;
		/** 0 보통, 1 크게, 2 아주 크게. */
		int32 TextSize = 0;
		FString PlayerName;
		/** Every rebindable key (WPKeyBindings::All), by binding id. */
		TMap<FName, FKey> Keys;
	};

	void LoadPending();
	void ApplyPending();
	void ResetToDefaults();

	TSharedRef<SWidget> BuildPanel();
	TSharedRef<SWidget> BuildPage();
	TSharedRef<SWidget> MakeKeyPage();
	TSharedRef<SWidget> MakeTextSizePage();
	/** Label on the left, control on the right, a thin rule under them. */
	TSharedRef<SWidget> MakeRow(const FText& Label, TSharedRef<SWidget> Control) const;
	TSharedRef<SWidget> MakeSelectorRow(const FText& Label, TFunction<FText()> ValueText, TFunction<void(int32)> Step);
	TSharedRef<SWidget> MakeSliderRow(const FText& Label, float Min, float Max, float* Value, TFunction<FText()> ValueText);
	TSharedRef<SWidget> MakeTextRow(const FText& Label, FString* Value);
	TSharedRef<SWidget> MakeKeyRow(FName BindingId, const FText& Label);
	void FillDefaultKeys();
	/** Sets a pending key; when another binding has it, that one gets this binding's old key (swap). */
	void SetPendingKey(FName BindingId, const FKey& Key);

	/** The key row waiting for a key press, or none. */
	FName CapturingKeyId;

	FPending Pending;
	TArray<FIntPoint> Resolutions;
	FText StatusText;

	int32 Category = 0;
	bool bRebuildPending = false;

	FSlateBrush RuleBrush;
	FSlateBrush RedBrush;
	FSlateBrush ClearBrush;
	FSlateBrush SampleBrush;
	FButtonStyle StepButton;
	FEditableTextBoxStyle NameBox;

	TSharedPtr<class SBox> PanelBox;
	TSharedPtr<class SBox> PageBox;
};
