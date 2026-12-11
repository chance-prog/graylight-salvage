// Game data and small helpers shared by every class. Numbers are ported 1:1 from the browser game
// (play/index.html). The browser works in "plan" pixels on a 2600 x 2000 map; S converts them to cm.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMesh;
class UStaticMeshComponent;
class USceneComponent;

namespace GLS
{
	constexpr float S = 2.5f;              // plan px -> Unreal cm
	constexpr float WW = 6000.f;           // map width (plan px): 150 m
	constexpr float WH = 7400.f;           // map height (plan px): 185 m (base 90 m + village)
	constexpr float BaseW = 4800.f;        // the walled airbase (120 x 90 m); open desert east of it
	constexpr float BaseH = 3600.f;        // the village of real houses lies south of the base
	constexpr float WallT = 14.f;          // wall thickness
	constexpr float DoorW = 78.f;          // door gap
	constexpr float WallH = 110.f;         // wall height
	constexpr int32 BagSize = 16;
	constexpr float ExtractHold = 7.f;     // seconds inside an extract
	constexpr float RaidLength = 480.f;    // 8 minute raid
	constexpr float ExtractRadius = 85.f;
	constexpr float InteractRange = 64.f;  // plan px
	constexpr float LootCloseRange = 92.f;

	struct FItemDef
	{
		FName Id;
		FString Name;
		int32 Rarity;     // 0 common .. 4 legendary
		int32 Value;      // credits
		int32 Heal;       // HP restored (meds)
		float HealTime;   // seconds to apply
		int32 Ammo;       // rounds added (ammo box)
		bool bGun;
	};

	struct FGunDef
	{
		FName Id;
		FString Name;
		float Damage;
		float Rate;       // shots per second
		bool bAuto;
		int32 Mag;
		float Spread;     // radians
		float Reload;     // seconds
		float Range;      // plan px
		float Length;     // viewmodel length (plan px)
		float Kick;       // radians of recoil per shot
		float ZoomFov;    // browser vertical FOV when aiming (75 = no zoom)
	};

	struct FShopEntry
	{
		FName Id;
		int32 Price;
		FString Desc;
	};

	const TArray<FItemDef>& Items();
	const FItemDef* Item(FName Id);
	const FGunDef* Gun(FName Id);
	const TArray<FShopEntry>& Shop();
	FLinearColor RarityColor(int32 Rarity);

	/** Rolls a loot table: "crate", "cabinet" or "safe". */
	TArray<FName> Roll(FName Table);
	/** Gear that mounts on your gun while it's in your backpack (the weapon light). */
	bool IsAttachment(FName Id);
	int32 ValueOf(const TArray<FName>& Ids);
	FString Fmt(int32 Credits);
	FString FmtTime(float Seconds);

	inline FVector ToWorld(float X, float Y, float Z = 0.f) { return FVector(X * S, Y * S, Z); }
	inline FVector2D ToPlan(const FVector& W) { return FVector2D(W.X / S, W.Y / S); }
	inline float AngDiff(float A, float B) { return FMath::FindDeltaAngleRadians(B, A); } // A - B, wrapped
	inline float Turn(float From, float To, float MaxStep) { return From + FMath::Clamp(AngDiff(To, From), -MaxStep, MaxStep); }

	// Placeholder geometry: engine basic shapes tinted through BasicShapeMaterial's "Color" parameter.
	UStaticMesh* CubeMesh();
	UStaticMesh* SphereMesh();
	UStaticMesh* CylinderMesh();

	/** Loads an art-pack mesh by object path. Returns null if the path is empty, the pack is off, or it isn't installed. */
	UStaticMesh* PackMesh(const FString& Path);
	UStaticMesh* PackMesh(const TArray<FString>& Paths, int32 Pick);

	/**
	 * Adds a pack mesh stretched to fill a box: BottomCenter is the box's floor center (relative to Parent),
	 * SizeCm its size along the parent's X, Y and Z. The mesh is turned 90 degrees when its long side
	 * doesn't match the box's. No collision: gameplay keeps using the plan's boxes.
	 */
	UStaticMeshComponent* AddFitted(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& BottomCenter,
		const FVector& SizeCm, float YawDeg = 0.f);

	/** Adds a tinted mesh part. SizeCm is the final size in cm (the basic shapes are 100 cm). */
	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& RelLoc,
		const FVector& SizeCm, const FLinearColor& Color, bool bCollide = false, const FRotator& RelRot = FRotator::ZeroRotator);
}
