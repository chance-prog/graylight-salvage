#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GLSArtSettings.generated.h"

/**
 * Which art-pack meshes replace the placeholder cubes. Paths live in Config/DefaultGame.ini
 * under [/Script/GraylightSalvage.GLSArtSettings], so they can be changed without recompiling.
 * Any path that is empty or doesn't load falls back to the tinted cube, so the game still runs
 * when the pack isn't in Content/ (it is too big for git).
 */
UCLASS(config = Game)
class GRAYLIGHTSALVAGE_API UGLSArtSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(config) bool bUseArtPack = true;

	/** Wall pieces, one per ~SegmentLength cm of wall, stretched to fit. */
	UPROPERTY(config) TArray<FString> Walls;
	UPROPERTY(config) float WallSegmentLength = 400.f;

	/** Floor tiles laid inside buildings. */
	UPROPERTY(config) FString BuildingFloor;
	UPROPERTY(config) float FloorTileSize = 400.f;

	/** Cover, by the browser's four cover kinds. */
	UPROPERTY(config) TArray<FString> CoverBarrier;
	UPROPERTY(config) TArray<FString> CoverCrates;
	UPROPERTY(config) TArray<FString> CoverContainer;
	UPROPERTY(config) TArray<FString> CoverSandbag;
	UPROPERTY(config) TArray<FString> CoverVehicle;
	UPROPERTY(config) TArray<FString> CoverTent;
	UPROPERTY(config) TArray<FString> CoverTower;
	UPROPERTY(config) TArray<FString> CoverHesco;

	/** Hangar wall pieces (falls back to Walls). */
	UPROPERTY(config) TArray<FString> HangarWalls;
	/** Village houses: wall pieces (falls back to Walls) and a flat roof piece (falls back to a plain slab). */
	UPROPERTY(config) TArray<FString> HouseWalls;
	UPROPERTY(config) FString HouseRoof;
	UPROPERTY(config) FString HouseFloor;

	/** Use each art mesh's own collision (when it has any) instead of the plan's box. */
	UPROPERTY(config) bool bUseMeshCollision = true;
	/** Watchtower ladder, in the tower mesh's frame (cm from its footprint center): foot, platform floor height,
	 *  and the direction you step off onto the platform. TowerPlatformZ 0 = climb the plan box instead. */
	UPROPERTY(config) bool bTowerHasStairs = true;
	UPROPERTY(config) FVector TowerLadderFoot = FVector::ZeroVector;
	UPROPERTY(config) float TowerPlatformZ = 0.f;
	UPROPERTY(config) FVector TowerLadderExit = FVector(0.f, -1.f, 0.f);

	/** Loot containers. A "Top" piece shares its base's transform (lids authored in place). */
	UPROPERTY(config) FString Crate;
	UPROPERTY(config) FString CrateTop;
	UPROPERTY(config) FString Cabinet;
	UPROPERTY(config) FString Safe;
	UPROPERTY(config) FString SafeTop;
	UPROPERTY(config) FString Pile;

	/** Extra props scattered for set dressing (no collision). */
	UPROPERTY(config) TArray<FString> Dressing;
};
