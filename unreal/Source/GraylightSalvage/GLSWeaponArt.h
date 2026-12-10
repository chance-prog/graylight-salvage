#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GLSWeaponArt.generated.h"

/** Art for one of the game's four guns: weapon mesh, arm/gun animations, sound and muzzle flash. */
USTRUCT()
struct FGLSGunArt
{
	GENERATED_BODY()

	/** Game gun id: pistol, smg, rifle or dmr. */
	UPROPERTY() FName Id;

	/** Weapon skeletal mesh, attached to the arms at HandSocket. */
	UPROPERTY() FString GunMesh;
	UPROPERTY() FName HandSocket;
	UPROPERTY() FVector GunOffset = FVector::ZeroVector;
	UPROPERTY() FRotator GunRotation = FRotator::ZeroRotator;
	/** Socket on the weapon mesh for the muzzle flash and tracer start. */
	UPROPERTY() FName MuzzleSocket;

	/** Arm animations (non-additive AnimSequences or montages). Idle is required; the rest are optional. */
	UPROPERTY() FString Idle;
	UPROPERTY() FString Walk;
	UPROPERTY() FString Sprint;
	UPROPERTY() FString Fire;
	UPROPERTY() FString Reload;
	UPROPERTY() FString ReloadEmpty;
	UPROPERTY() FString Equip;

	/** Matching animations played on the weapon mesh (slide, bolt, magazine). Optional. */
	UPROPERTY() FString GunFire;
	UPROPERTY() FString GunReload;
	UPROPERTY() FString GunReloadEmpty;

	UPROPERTY() FString ShotSound;
	UPROPERTY() FString ReloadSound;
	UPROPERTY() FString MuzzleFlash;

	/** Where the arms sit relative to the camera when aiming down sights (hip uses the global ArmsOffset). */
	UPROPERTY() FVector AdsOffset = FVector::ZeroVector;
};

/**
 * First-person arms and weapons from an art pack (the CGr Weapon Pack Vol 1). Read from
 * Config/DefaultGame.ini under [/Script/GraylightSalvage.GLSWeaponArt]. If the arms or a gun's
 * mesh or idle animation doesn't load, that gun falls back to the placeholder cube viewmodel.
 */
UCLASS(config = Game)
class GRAYLIGHTSALVAGE_API UGLSWeaponArt : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(config) bool bUseWeaponArt = true;

	/** Arms skeletal mesh (a headless mannequin) and where it sits relative to the camera at the hip. */
	UPROPERTY(config) FString ArmsMesh;
	UPROPERTY(config) FVector ArmsOffset = FVector(0.f, 0.f, -160.f);
	UPROPERTY(config) FRotator ArmsRotation = FRotator(0.f, -90.f, 0.f);

	UPROPERTY(config) FString ImpactFX;
	UPROPERTY(config) FString HitCharacterFX;
	/** Played for enemy gunfire, quieter with distance. */
	UPROPERTY(config) FString EnemyShotSound;

	UPROPERTY(config) TArray<FGLSGunArt> Guns;

	const FGLSGunArt* Find(FName Id) const
	{
		return Guns.FindByPredicate([Id](const FGLSGunArt& G) { return G.Id == Id; });
	}
};
