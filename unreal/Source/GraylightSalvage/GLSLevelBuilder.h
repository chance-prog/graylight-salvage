#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GLSLevelBuilder.generated.h"

/** A rectangle in plan units (browser pixels). Ht is its height for walls and cover. */
struct FGLSRect
{
	float X = 0, Y = 0, W = 0, H = 0, Ht = 0;
	int32 Kind = 0;
};

struct FGLSSpot
{
	FVector2D P;
	FName Kind; // crate, cabinet, safe (loot spots only)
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

	/** Same test as the browser's clear(): inside the map and at least M away from every solid. */
	bool IsClear(float X, float Y, float M) const;

	TArray<FGLSRect> Solid;
	TArray<FGLSRect> Buildings;
	TArray<FGLSRect> Cover;
	TArray<FGLSRect> Roads;
	TArray<FGLSSpot> LootSpots;
	TArray<FVector2D> EnemySpots;
	TArray<FVector2D> Spawns;
	TArray<FGLSExtractDef> ExtractDefs;

private:
	void GenPlan();
	void BuildGeometry();
	void BuildLighting();

	uint32 Seed = 0;
	float Rand(); // mulberry32, identical to the browser so the layout matches
};
