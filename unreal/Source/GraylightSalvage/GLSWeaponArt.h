#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
class USkeletalMeshComponent;
class UStaticMeshComponent;

#include "GLSWeaponArt.generated.h"

/** Art for one of the game's four guns: weapon mesh, arm/gun animations, sound and muzzle flash. */
USTRUCT()
struct FGLSGunPart
{
	GENERATED_BODY()

	UPROPERTY() FName Gun;
	UPROPERTY() FString Mesh;
	UPROPERTY() FName Socket;
	UPROPERTY() FVector Offset = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() FName Requires;
	/** Raises the aim line by this many cm while shown (a red dot sits higher than iron sights). */
	UPROPERTY() float AdsLift = 0.f;
};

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
	/** Body with a drum magazine built in, used while a drum magazine is carried. */
	UPROPERTY() FString DrumGunMesh;
	/** Muzzle socket while a suppressor is fitted (suppressor tip); empty = MuzzleSocket. */
	UPROPERTY() FName SuppressedMuzzleSocket;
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

	/** Static-mesh parts that complete each gun body (barrels, handguards) and the loot attachments.
	 *  Requires: empty = always on; an item id (optic, supp, light) = only while that item is carried;
	 *  "-optic" = only while it is NOT carried (iron sights). */
	UPROPERTY(config) TArray<FGLSGunPart> Parts;

	/** Calls Fn for each part of gun Id whose requirement Has() satisfies. */
	template <typename FHas, typename FFn>
	void ForEachPart(FName Id, FHas&& Has, FFn&& Fn) const
	{
		for (const FGLSGunPart& P : Parts)
		{
			if (P.Gun != Id || P.Mesh.IsEmpty()) continue;
			const FString Req = P.Requires.ToString();
			if (P.Requires.IsNone() || Req.IsEmpty()) { Fn(P); continue; }
			if (Req.StartsWith(TEXT("-"))) { if (!Has(FName(*Req.Mid(1)))) Fn(P); continue; }
			if (Has(P.Requires)) Fn(P);
		}
	}

	const FGLSGunArt* Find(FName Id) const
	{
		return Guns.FindByPredicate([Id](const FGLSGunArt& G) { return G.Id == Id; });
	}
};

/** Builds gun Id's parts (barrel, handguard, and the attachments Has() says are carried) onto GunMesh's
 *  sockets, replacing any in Parts. Returns how far the parts raise the aim line (cm). */
GRAYLIGHTSALVAGE_API float GLSAttachGunParts(AActor* Owner, USkeletalMeshComponent* GunMesh, FName GunId, TFunctionRef<bool(FName)> Has,
	TArray<TObjectPtr<UStaticMeshComponent>>& Parts);
