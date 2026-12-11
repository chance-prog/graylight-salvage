#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GLSCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UAnimationAsset;
struct FGLSGunArt;
class AGLSGameMode;

/** One frame of player input, gathered by the controller. */
struct FGLSInput
{
	float Forward = 0.f;
	float Right = 0.f;
	bool bFire = false;
	bool bAim = false;
	bool bSprint = false;
	bool bJump = false;
	bool bBlocked = false; // a panel is open: no shooting
};

/** The raider: first-person camera, flashlight, a placeholder gun viewmodel, and all raid state. */
UCLASS(config = Game)
class GRAYLIGHTSALVAGE_API AGLSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AGLSCharacter();
	virtual void BeginPlay() override;

	void StartRaid(FName InGun, const TArray<FName>& Meds, const FVector& Location, float YawDeg);
	void StopRaid();
	void TickRaid(float Dt, const FGLSInput& In);

	void Reload();
	void ToggleTorch();
	bool HasLight() const { return Bag.Contains(TEXT("light")); }
	/** Gun attachments work while they're in the backpack: optic (tighter aim), supp (quiet), drum (bigger mag), light. */
	bool HasItem(FName Id) const { return Bag.Contains(Id); }
	int32 MagSize() const;
	bool bTorchOn = true;

	// Lighting tuning, editable in DefaultGame.ini under [/Script/GraylightSalvage.GLSCharacter].
	UPROPERTY(config) float TorchLumens = 220.f;
	UPROPERTY(config) float TorchRange = 1800.f;
	UPROPERTY(config) float ExposureBias = -0.5f;
	UPROPERTY(config) float BloomIntensity = 0.15f;
	void Heal(FName Specific = NAME_None);
	void ApplyHit(float Damage, const FVector& FromWorld);
	void Message(const FString& Text, float Seconds = 1.2f);

	bool IsMoving() const { return bMoving; }
	bool IsAiming() const { return bAim; }
	float CurrentSpread() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Torch;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ViewModel;
	/** First-person arms and weapon from the weapon art pack (see UGLSWeaponArt). */
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Arms;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> GunMesh;

	// Raid state (read by the HUD and menus).
	bool bInRaid = false;
	float Hp = 100.f;
	FName GunId = TEXT("pistol");
	int32 Mag = 0;
	int32 Reserve = 0;
	float ReloadT = 0.f;
	float HealT = 0.f;
	float HealTotal = 0.f;
	TArray<FName> Bag;
	int32 Kills = 0;
	float HurtT = 0.f;
	FVector HurtFrom = FVector::ZeroVector;
	float HitMarkerT = 0.f;
	bool bHitMarkerKill = false;
	FString Flash;
	float FlashT = 0.f;

private:
	void Fire();
	void BuildViewModel();
	void UpdateViewModel(float Dt);
	AGLSGameMode* GM() const;
	bool SetupArms();
	float PlayArms(const FString& Path, bool bLoop, float DesiredLength = 0.f);
	void PlayGun(const FString& Path, float DesiredLength = 0.f);
	FVector MuzzleLocation() const;

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ViewModelParts;
	/** Barrel, handguard and attachment meshes on the pack gun. */
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GunParts;
	uint8 AttachMask = 0;
	uint8 CurrentAttachMask() const;
	FName MuzzleSocketName() const;
	float AdsLift = 0.f;

	int32 HealAmount = 0;
	float Cooldown = 0.f;
	float Recoil = 0.f;   // degrees of temporary pitch kick still applied
	float KickBack = 0.f;
	float Bob = 0.f;
	float AimAlpha = 0.f;
	bool bUseArms = false;
	const FGLSGunArt* GunArt = nullptr;
	float ActionT = 0.f;
	FString CurrentLoop;
	bool bTriggerUsed = false;
	bool bAim = false;
	bool bSprint = false;
	bool bMoving = false;
	bool bOnLadder = false;
	/** Climbs a ladder if we're at one; returns true while climbing (normal movement is skipped). */
	bool UpdateLadder(float Dt, const FGLSInput& In);
};
