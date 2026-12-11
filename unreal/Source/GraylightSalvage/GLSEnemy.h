#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GLSEnemy.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class AGLSGameMode;

UENUM()
enum class EGLSEnemyState : uint8 { Patrol, Hunt, Fight };

/**
 * A scavenger (or the elite). Same state machine as the browser: patrol around a home point,
 * hunt the last known position, fight with strafing and bursts. Moves by sweeping its capsule,
 * so it needs no navmesh or AI controller.
 */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSEnemy : public APawn
{
	GENERATED_BODY()

public:
	AGLSEnemy();

	/** bWalker: a melee zombie instead of a shooter. */
	void Setup(bool bInElite, bool bInWalker = false);
	virtual void Tick(float Dt) override;

	/** Damage from the player. Returns true if this shot killed it. */
	bool TakeHit(float Damage, const FVector& FromWorld);
	/** Gunfire nearby: patrolling enemies come to look. */
	void Alert(const FVector2D& NearPlan);

	bool IsDead() const { return Hp <= 0.f; }
	bool IsHeadshot(const FVector& ImpactPoint) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	/** Character art (see UGLSEnemyArt): hidden animation driver + visible mesh following its pose. */
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Driver;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Visual;
	UPROPERTY() TObjectPtr<UPrimitiveComponent> GunProp;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> GunParts;

	FName GunId;
	bool bElite = false;
	bool bWalker = false;
	float Hp = 100.f;
	float MaxHp = 100.f;

private:
	void Think(float Dt);
	bool SetupArt();
	/** Plays an animation on the driver; returns its length. */
	float PlayAnim(const FString& Path, bool bLoop);
	void UpdateLoop(float SpeedPlan);
	void FireAtPlayer();
	void Move(const FVector2D& Dir, float SpeedPlan, float Dt);
	FVector2D PlanPos() const;
	AGLSGameMode* GM() const;

	EGLSEnemyState State = EGLSEnemyState::Patrol;
	FVector2D Home;
	FVector2D Target;
	bool bHasTarget = false;
	FVector2D LastKnown;
	float Angle = 0.f;      // radians, plan space (same as UE yaw)
	float Cool = 0.f;
	float T = 0.f;
	float Wait = 0.f;
	float React = 0.f;
	float Lost = 0.f;
	float StrafeDir = 1.f;
	float Stuck = 0.f;
	float Fall = 0.f;
	int32 Mag = 0;
	int32 Burst = 3;
	bool bArt = false;
	float ActionT = 0.f;
	FString CurrentLoop;
	float AttackHitT = 0.f;
};
