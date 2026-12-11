#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GLSLevelBuilder.generated.h"

/** A rectangle in plan units (browser pixels). Ht is its height for walls and cover. */
struct FGLSRect
{
	float X = 0, Y = 0, W = 0, H = 0, Ht = 0;
	/** Walls: 0 building, 1 hangar, 2 house (roofed). Buildings: 3 = a pack house. Cover: see EGLSCover. */
	int32 Kind = 0;
	bool bWall = false;
	/** Plan-only (enemy sight, minimap): the art provides the real geometry and collision. */
	bool bVirtual = false;
};

/** Cover kinds, each with its own mesh list in UGLSArtSettings. */
namespace EGLSCover
{
	enum Type { Barrier = 0, Crates = 1, Container = 2, Sandbag = 3, Vehicle = 4, Tent = 5, Tower = 6, Hesco = 7, Count = 8 };
}

struct FGLSSpot
{
	FVector2D P;
	FName Kind; // crate, cabinet, safe (loot spots only)
};

/** A ladder: walk into it facing the ladder holding W to climb; at the top you step off onto the platform. */
struct FGLSLadder
{
	FVector Bottom;   // world cm, ground at the ladder's foot
	float TopZ = 0.f; // world cm, platform floor
	FVector Exit;     // horizontal unit vector from the ladder onto the platform
	float Radius = 70.f;
};

/** A whole house from the art pack, read from Data/Houses.json (see Build). Units: cm, house frame. */
struct FGLSHousePart
{
	FString Mesh;
	FTransform T;
};
struct FGLSHouseDef
{
	FString Name;
	FBox Bounds;
	TArray<FVector> Doors;   // x, y, yaw of exterior doorways
	TArray<FGLSHousePart> Parts;
	TArray<FVector> Spots;   // open floor points
	TArray<FBox2D> Walls2D;  // exterior walls with doorway gaps
};
struct FGLSPlacedHouse
{
	int32 Def = 0;
	FTransform T;            // house frame -> world
};

struct FGLSExtractDef
{
	FVector2D P;
	FString Name;
};

/**
 * Builds the raid map at runtime from the same seeded layout as the browser version
 * (9 buildings with doors, 46 pieces of cover, roads), plus lights, sky and fog.
 * It also keeps the plan data the game mode needs for spawning.
 */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSLevelBuilder : public AActor
{
	GENERATED_BODY()

public:
	AGLSLevelBuilder();

	void Build();

	/** Inside the map and at least M away from every solid. */
	bool IsClear(float X, float Y, float M) const;

	TArray<FGLSRect> Solid;
	TArray<FGLSRect> Buildings;
	TArray<FGLSRect> Cover;
	TArray<FGLSRect> Roads;
	TArray<FGLSSpot> LootSpots;
	TArray<FVector2D> EnemySpots;   // all patrol homes (inside + outside)
	TArray<FVector2D> InsideSpots;  // inside buildings
	TArray<FVector2D> OutsideSpots; // open ground
	TArray<FVector2D> EliteSpots;   // where the elite can start
	TArray<FGLSLadder> Ladders;
	TArray<FVector2D> Spawns;
	TArray<FGLSExtractDef> ExtractDefs;

private:
	void GenPlan();
	/** Reads Data/Houses.json; false if missing (the plan-built village is used instead). */
	bool LoadHouses();
	/** Lays the pack houses out on two rows along the village street. */
	void PlaceVillage(float StreetY);
	void BuildHouses();
	void AddTowerLadder(const FGLSRect& W, const class UStaticMeshComponent* Tower);
	TArray<FGLSHouseDef> HouseDefs;
	TArray<FGLSPlacedHouse> PlacedHouses;
	/** Resize the plan's cover and walls to the art meshes' real sizes, so nothing is stretched. */
	void FitPlanToArt();
	void BuildGeometry();
	void BuildLighting();

	uint32 Seed = 0;
	float Rand(); // mulberry32 (the browser game's RNG), seeded so the layout is the same every raid
};
