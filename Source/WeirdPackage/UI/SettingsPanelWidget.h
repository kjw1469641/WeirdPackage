// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "InputCoreTypes.h"
#include "SettingsPanelWidget.generated.h"

class UFont;

/**
 * Settings window in the paper look, used by the main menu and the pause menu (진우 2026-11-26: "싹 다 만들어줘").
 * Screen: window mode, resolution, quality, frame limit, vsync, brightness, field of view. Sound: master volume.
 * Controls: mouse sensitivity, invert Y, rebindable keys (click a key, press the new one; a key in use swaps). Game: name. Edits stay here until 적용 (apply + save);
 * 기본값 resets the edits, 닫기 drops them. Built directly in Slate (selectors and sliders need many callbacks).
 */
UCLASS()
class WEIRDPACKAGE_API USettingsPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Called after the panel removed itself (닫기). */
	TFunction<void()> OnClosed;

	void ClosePanel();

	/** Scrolls down to the key list (the auto test's picture). */
	void ScrollToKeys();

	UPROPERTY(EditDefaultsOnly, Category = "Settings")
	TSoftObjectPtr<UFont> BodyFont = TSoftObjectPtr<UFont>(FSoftObjectPath(TEXT("/Game/UI/Fonts/F_NotoSansKR.F_NotoSansKR")));

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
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
		FString PlayerName;
		/** Every rebindable key (WPKeyBindings::All), by binding id. */
		TMap<FName, FKey> Keys;
	};

	void LoadPending();
	void ApplyPending();
	void ResetToDefaults();
	FSlateFontInfo MakeFont(int32 Size, bool bBold = false) const;

	TSharedRef<SWidget> MakeHeading(const FText& Text) const;
	TSharedRef<SWidget> MakeSelectorRow(const FText& Label, TFunction<FText()> ValueText, TFunction<void(int32)> Step);
	TSharedRef<SWidget> MakeSliderRow(const FText& Label, float Min, float Max, float* Value, TFunction<FText()> ValueText);
	TSharedRef<SWidget> MakeTextRow(const FText& Label, FString* Value);
	TSharedRef<SWidget> MakeKeyRow(FName BindingId, const FText& Label);
	void FillDefaultKeys();
	/** Sets a pending key; when another binding has it, that one gets this binding's old key (swap). */
	void SetPendingKey(FName BindingId, const FKey& Key);

	/** The key row waiting for a key press, or none. */
	FName CapturingKeyId;
	TSharedRef<SWidget> MakeTextButton(const FText& Label, const FSlateBrush* Face, const FLinearColor& TextColor, TFunction<void()> OnClick);

	UPROPERTY(Transient)
	TObjectPtr<UFont> LoadedBodyFont;

	FPending Pending;
	TArray<FIntPoint> Resolutions;
	FText StatusText;

	FSlateBrush DimBrush;
	FSlateBrush PaperBrush;
	FSlateBrush ShadowBrush;
	FSlateBrush RuleBrush;
	FSlateBrush RedBrush;
	FSlateBrush InkBrush;
	FSlateBrush ClearBrush;
	FButtonStyle PlainButton;
	FButtonStyle StepButton;

	TSharedPtr<SWidget> PanelRoot;
	TSharedPtr<class SScrollBox> ScrollBox;
};
