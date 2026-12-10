#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GLSEnemyArt.generated.h"

/**
 * Character art for enemies, read from Config/DefaultGame.ini under [/Script/GraylightSalvage.GLSEnemyArt].
 * A hidden "driver" mannequin plays the animations (all on the UE5 mannequin skeleton) and the visible
 * character mesh copies its pose (leader pose), so meshes with UE5 bone names need no retargeting.
 * Anything that doesn't load falls back to the placeholder cube body.
 */
UCLASS(config = Game)
class GRAYLIGHTSALVAGE_API UGLSEnemyArt : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(config) bool bUseEnemyArt = true;

	/** A mesh on the mannequin skeleton the animations were made for. Never shown. */
	UPROPERTY(config) FString DriverMesh;
	/** Mesh placement inside the capsule (feet at -90, facing +X). */
	UPROPERTY(config) FVector MeshOffset = FVector(0.f, 0.f, -90.f);
	UPROPERTY(config) FRotator MeshRotation = FRotator(0.f, -90.f, 0.f);

	// Shooters (scavengers) and the elite.
	UPROPERTY(config) TArray<FString> SoldierMeshes;
	UPROPERTY(config) FString EliteMesh;
	UPROPERTY(config) FString SoldierIdle;
	UPROPERTY(config) FString SoldierWalk;
	UPROPERTY(config) FString SoldierRun;
	UPROPERTY(config) FString SoldierFire;
	UPROPERTY(config) FString SoldierReload;
	/** Weapon prop in the soldier's hand (static or skeletal mesh). */
	UPROPERTY(config) FString SoldierGun;
	UPROPERTY(config) FName GunSocket = TEXT("hand_r");
	UPROPERTY(config) FVector GunOffset = FVector::ZeroVector;
	UPROPERTY(config) FRotator GunRotation = FRotator::ZeroRotator;

	// Walkers (melee zombies).
	UPROPERTY(config) TArray<FString> WalkerMeshes;
	UPROPERTY(config) FString WalkerIdle;
	UPROPERTY(config) FString WalkerWalk;
	UPROPERTY(config) FString WalkerRun;
	UPROPERTY(config) TArray<FString> WalkerAttacks;

	// Shared.
	UPROPERTY(config) TArray<FString> HitReacts;
	UPROPERTY(config) TArray<FString> Deaths;
};
