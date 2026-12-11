#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SBox.h"
#include "GLSPlayerController.generated.h"

class AGLSGameMode;
class AGLSCharacter;

/**
 * Reads input by polling keys (no input assets needed) and owns the Slate menus:
 * hideout, summary, pause, loot and backpack panels.
 */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float Dt) override;

	float MouseSensitivity = 1.f;

private:
	AGLSGameMode* GM() const;
	AGLSCharacter* Raider() const;

	void HandleRaidInput(float Dt);
	void RebuildUI();
	void ApplyInputMode();

	TSharedRef<SWidget> BuildHideout();
	TSharedRef<SWidget> BuildSummary();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildLootPanel();
	TSharedRef<SWidget> BuildInventoryPanel();

	TSharedPtr<SBox> Root;
	TSharedPtr<SWidget> RootHolder;
	int32 BuiltVersion = -1;
	int32 BuiltBag = -1;
	int32 BuiltLootCount = -1;
	FString InputModeKey;
};
