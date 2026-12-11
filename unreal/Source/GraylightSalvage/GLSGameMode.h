#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GLSGameMode.generated.h"

class ACameraActor;
class AGLSCharacter;
class AGLSEnemy;
class AGLSExtractZone;
class AGLSLevelBuilder;
class AGLSLootContainer;
class UGLSSaveGame;

UENUM()
enum class EGLSPhase : uint8 { Hideout, Raid, Summary };

/**
 * Runs the whole loop: hideout (stash, sell, trader, loadout) -> raid -> summary -> hideout.
 * Menus and the HUD only read state from here and call these functions.
 */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGLSGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	// --- State -------------------------------------------------------------
	EGLSPhase Phase = EGLSPhase::Hideout;
	bool bPaused = false;
	float TimeLeft = 0.f;
	float ExtractHoldT = 0.f;
	FString Banner;
	FString BannerSub;
	float BannerT = 0.f;
	/** Bumped whenever a menu should be rebuilt. */
	int32 UiVersion = 0;

	TWeakObjectPtr<AGLSLootContainer> OpenLoot;
	bool bInventoryOpen = false;

	// Last raid, for the summary screen.
	FName LastEnd;
	TArray<FName> LastCarried;
	int32 LastNet = 0;
	int32 LastKills = 0;
	float LastTimeInZone = 0.f;
	int32 ResetClicks = 0;

	bool IsRaidLive() const { return Phase == EGLSPhase::Raid && !bPaused; }
	AGLSCharacter* GetRaider() const;
	AGLSLevelBuilder* GetLevelBuilder() const { return LevelBuilder; }
	ACameraActor* GetMenuCamera() const { return MenuCam; }
	const TArray<TObjectPtr<AGLSExtractZone>>& GetExtracts() const { return Extracts; }
	UGLSSaveGame* Save() const;
	void Persist();
	/** World Z of the floor under a plan point, searching down from FromZ (cm). Falls back to 0. */
	float FloorZ(const FVector2D& Plan, float FromZ = 220.f) const;

	// --- Screenshot mode (for checking the world without a person at the keyboard) ---
	// Launch with -GLSShots="x,y,z,yaw,pitch;..." (plan px, cm above the floor, degrees). The game deploys
	// with no enemies, takes one screenshot per view into Saved/Screenshots, then quits.
	TArray<FVector> ShotPos;
	TArray<FRotator> ShotRot;
	int32 ShotIndex = -1;
	float ShotT = 0.f;
	bool bShotMode = false;
	void TickShots(float Dt);

	// --- Hideout -----------------------------------------------------------
	void Deploy();
	void SellItem(int32 StashIndex);
	void SellAllLoot();
	void Buy(FName Id);
	void Equip(FName Id);
	void ResetProgress();
	void GoHome();
	TArray<FName> LoadoutGuns() const;
	TArray<FName> MedsToBring() const;

	// --- Raid --------------------------------------------------------------
	void EndRaid(FName Kind); // ext, dead, mia, quit
	void SetPaused(bool bPause);
	void Interact();
	void ToggleInventory();
	void CloseLoot();
	AGLSLootContainer* FindNearestContainer() const;
	void TakeItem(int32 Index);
	void TakeAll();
	void DropItem(int32 BagIndex);
	void UseItem(int32 BagIndex);

	void OnEnemyKilled(AGLSEnemy* Enemy);
	void OnGunshot(const FVector& Where, float Radius = 620.f);

private:
	AGLSLootContainer* SpawnContainer(const FVector2D& Plan, FName Kind, const TArray<FName>& Items, bool bOpen);
	void ClearRaidActors();
	void Touch() { ++UiVersion; }

	UPROPERTY() TObjectPtr<AGLSLevelBuilder> LevelBuilder;
	UPROPERTY() TObjectPtr<ACameraActor> MenuCam;
	UPROPERTY() TArray<TObjectPtr<AGLSEnemy>> Enemies;
	UPROPERTY() TArray<TObjectPtr<AGLSLootContainer>> Containers;
	UPROPERTY() TArray<TObjectPtr<AGLSExtractZone>> Extracts;
	TArray<FName> Brought;
	float Clock = 0.f;
};
