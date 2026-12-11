#include "GLSEnemy.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GLSCharacter.h"
#include "GLSData.h"
#include "GLSGameMode.h"
#include "GLSLevelBuilder.h"
#include "GLSWeaponArt.h"
#include "GLSEnemyArt.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

using namespace GLS;

static constexpr float HalfHeight = 90.f;

AGLSEnemy::AGLSEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(35.f, HalfHeight);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Capsule->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Capsule);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Capsule);
	Body->SetRelativeLocation(FVector(0, 0, -HalfHeight));
}

AGLSGameMode* AGLSEnemy::GM() const
{
	return GetWorld() ? Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
}

FVector2D AGLSEnemy::PlanPos() const
{
	return ToPlan(GetActorLocation());
}

template <typename T>
static T* LoadEnemyArt(const FString& Path)
{
	return Path.IsEmpty() ? nullptr : LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

static const FString& PickOne(const TArray<FString>& L)
{
	static const FString Empty;
	return L.Num() ? L[FMath::RandRange(0, L.Num() - 1)] : Empty;
}

void AGLSEnemy::Setup(bool bInElite, bool bInWalker)
{
	bElite = bInElite;
	bWalker = bInWalker && !bInElite;
	static const FName Pool[] = {TEXT("smg"), TEXT("smg"), TEXT("pistol"), TEXT("rifle")};
	GunId = bElite ? FName(TEXT("dmr")) : bWalker ? FName(TEXT("pistol")) : Pool[FMath::RandRange(0, 3)];
	MaxHp = Hp = bElite ? 170.f : bWalker ? 120.f : FMath::RoundToFloat(FMath::FRandRange(70.f, 100.f));
	Mag = Gun(GunId)->Mag;
	Home = PlanPos();
	Angle = FMath::FRand() * 2.f * PI;
	Wait = FMath::FRand() * 3.f;
	SetActorRotation(FRotator(0, FMath::RadiansToDegrees(Angle), 0));

	bArt = SetupArt();
	if (bArt) return;

	// Placeholder body: legs, torso, vest, head, helmet, arms and gun, built from cubes and spheres.
	const FLinearColor Cloth = bElite ? FLinearColor(0.045f, 0.05f, 0.06f) : FLinearColor(0.19f, 0.065f, 0.045f);
	const FLinearColor Vest = bElite ? FLinearColor(0.012f, 0.014f, 0.016f) : FLinearColor(0.04f, 0.025f, 0.018f);
	const FLinearColor Helm = bElite ? FLinearColor(0.008f, 0.009f, 0.011f) : FLinearColor(0.1f, 0.04f, 0.03f);
	const FLinearColor Band(1.f, 0.1f, 0.045f);
	const FLinearColor Skin(0.43f, 0.25f, 0.16f);
	const float K = 3.f; // browser model units -> cm (browser man is 60 tall, ours is 180)
	auto P = [&](UStaticMesh* M, float SX, float SY, float SZ, float X, float Y, float Z, const FLinearColor& C)
	{
		// Browser models face +X with height on Y; here height is Z.
		AddPart(this, Body, M, FVector(X * K, Y * K, Z * K), FVector(SX * K, SY * K, SZ * K), C);
	};
	P(CubeMesh(), 9, 7, 26, 0, -5, 13, FLinearColor(0.025f, 0.025f, 0.02f));
	P(CubeMesh(), 9, 7, 26, 0, 5, 13, FLinearColor(0.025f, 0.025f, 0.02f));
	P(CubeMesh(), 12, 22, 22, 0, 0, 37, Cloth);
	P(CubeMesh(), 14, 19, 16, 0, 0, 38, Vest);
	P(SphereMesh(), 14, 14, 14, 1, 0, 52, Skin);   // browser spheres are radius-scaled
	P(SphereMesh(), 16, 16, 12, 0, 0, 55, Helm);
	P(CubeMesh(), 15, 15, 2.5f, 0, 0, 54, Band);
	P(CubeMesh(), 16, 5, 5, 7, 8, 41, Cloth);
	if (!bWalker)
	{
		const float GL = Gun(GunId)->Length;
		P(CubeMesh(), GL + 10, 3, 4, (GL + 10) / 2 + 6, 5, 42, FLinearColor(0.008f, 0.008f, 0.008f));
	}
}

bool AGLSEnemy::SetupArt()
{
	const UGLSEnemyArt* Art = GetDefault<UGLSEnemyArt>();
	if (!Art->bUseEnemyArt) return false;
	USkeletalMesh* DriverAsset = LoadEnemyArt<USkeletalMesh>(Art->DriverMesh);
	const FString& MeshPath = bWalker ? PickOne(Art->WalkerMeshes) : (bElite && !Art->EliteMesh.IsEmpty()) ? Art->EliteMesh : PickOne(Art->SoldierMeshes);
	USkeletalMesh* VisualAsset = LoadEnemyArt<USkeletalMesh>(MeshPath);
	const FString& IdlePath = bWalker ? Art->WalkerIdle : Art->SoldierIdle;
	if (!DriverAsset || !VisualAsset || !LoadEnemyArt<UAnimationAsset>(IdlePath))
	{
		return false;
	}

	// The driver plays the animations; it is never drawn but must keep evaluating its pose.
	Driver = NewObject<USkeletalMeshComponent>(this);
	Driver->SetupAttachment(Capsule);
	Driver->SetSkeletalMeshAsset(DriverAsset);
	Driver->SetRelativeLocationAndRotation(Art->MeshOffset, Art->MeshRotation);
	Driver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Driver->SetVisibility(false);
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Driver->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Driver->RegisterComponent();
	AddInstanceComponent(Driver);

	Visual = NewObject<USkeletalMeshComponent>(this);
	Visual->SetupAttachment(Driver);
	Visual->SetSkeletalMeshAsset(VisualAsset);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetVisibility(true);
	Visual->SetLeaderPoseComponent(Driver);
	Visual->RegisterComponent();
	AddInstanceComponent(Visual);

	if (!bWalker)
	{
		// The enemy carries the same gun model the player gets for its gun type (long guns only,
		// since the body uses rifle animations); pistols and anything missing use SoldierGun.
		FString GunPath = Art->SoldierGun;
		FName PartsGun = TEXT("rifle"); // SoldierGun is the rifle body
		if (GunId != FName(TEXT("pistol")))
		{
			if (const FGLSGunArt* GA = GetDefault<UGLSWeaponArt>()->Find(GunId))
			{
				if (!GA->GunMesh.IsEmpty()) { GunPath = GA->GunMesh; PartsGun = GunId; }
			}
		}
		if (USkeletalMesh* SK = LoadEnemyArt<USkeletalMesh>(GunPath))
		{
			USkeletalMeshComponent* G = NewObject<USkeletalMeshComponent>(this);
			G->SetSkeletalMeshAsset(SK);
			G->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			GunProp = G;
		}
		else if (UStaticMesh* SM = LoadEnemyArt<UStaticMesh>(GunPath))
		{
			UStaticMeshComponent* G = NewObject<UStaticMeshComponent>(this);
			G->SetStaticMesh(SM);
			GunProp = G;
		}
		if (GunProp)
		{
			// Attach to the visible body's hand (it follows the driver's pose), not the hidden driver.
			GunProp->SetupAttachment(Visual, Art->GunSocket);
			GunProp->SetRelativeLocationAndRotation(Art->GunOffset, Art->GunRotation);
			GunProp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			GunProp->SetVisibility(true);
			GunProp->SetHiddenInGame(false);
			GunProp->RegisterComponent();
			AddInstanceComponent(GunProp);
			// Barrel and handguard complete the gun; the elite and some scavengers also run a red dot or a light.
			if (USkeletalMeshComponent* GunSk = Cast<USkeletalMeshComponent>(GunProp))
			{
				const bool bOptic = bElite || FMath::FRand() < .3f;
				const bool bLight = bElite || FMath::FRand() < .2f;
				GLSAttachGunParts(this, GunSk, PartsGun, [bOptic, bLight](FName Id)
				{
					return (Id == TEXT("optic") && bOptic) || (Id == TEXT("light") && bLight);
				}, GunParts);
			}
			UE_LOG(LogTemp, Log, TEXT("GLS enemy gun %s on %s socket %s: %s"), *GunPath, *GetNameSafe(Visual->GetSkeletalMeshAsset()),
				*Art->GunSocket.ToString(), Visual->DoesSocketExist(Art->GunSocket) ? TEXT("ok") : TEXT("MISSING"));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("GLS enemy gun failed to load: %s"), *GunPath);
		}
	}

	PlayAnim(IdlePath, true);
	CurrentLoop = IdlePath;
	return true;
}

float AGLSEnemy::PlayAnim(const FString& Path, bool bLoop)
{
	if (!Driver) return 0.f;
	UAnimationAsset* A = LoadEnemyArt<UAnimationAsset>(Path);
	if (!A) return 0.f;
	Driver->PlayAnimation(A, bLoop);
	CurrentLoop.Reset();
	const UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(A);
	return Seq ? Seq->GetPlayLength() : 0.f;
}

void AGLSEnemy::UpdateLoop(float SpeedPlan)
{
	if (!bArt || ActionT > 0.f) return;
	const UGLSEnemyArt* Art = GetDefault<UGLSEnemyArt>();
	const FString& Idle = bWalker ? Art->WalkerIdle : Art->SoldierIdle;
	const FString& Walk = bWalker ? Art->WalkerWalk : Art->SoldierWalk;
	const FString& Run = bWalker ? Art->WalkerRun : Art->SoldierRun;
	const FString& Want = SpeedPlan > 100.f && !Run.IsEmpty() ? Run : SpeedPlan > 5.f && !Walk.IsEmpty() ? Walk : Idle;
	if (Want != CurrentLoop)
	{
		PlayAnim(Want, true);
		CurrentLoop = Want;
	}
}

bool AGLSEnemy::IsHeadshot(const FVector& ImpactPoint) const
{
	// Browser: hit height above 48 of a 61-tall man counts as a head hit.
	return ImpactPoint.Z > GetActorLocation().Z - HalfHeight + 48.f * 3.f;
}

bool AGLSEnemy::TakeHit(float Damage, const FVector& FromWorld)
{
	if (IsDead()) return false;
	Hp -= Damage;
	if (State != EGLSEnemyState::Fight)
	{
		State = EGLSEnemyState::Hunt;
		LastKnown = ToPlan(FromWorld);
		Lost = 0.f;
	}
	React = FMath::Max(React, .3f);
	if (bArt)
	{
		const UGLSEnemyArt* Art = GetDefault<UGLSEnemyArt>();
		ActionT = PlayAnim(PickOne(Hp <= 0.f ? Art->Deaths : Art->HitReacts), false) * .8f;
	}
	if (Hp <= 0.f)
	{
		Hp = 0.f;
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (AGLSGameMode* G = GM()) G->OnEnemyKilled(this);
		return true;
	}
	return false;
}

void AGLSEnemy::Alert(const FVector2D& NearPlan)
{
	if (IsDead() || State != EGLSEnemyState::Patrol) return;
	State = EGLSEnemyState::Hunt;
	LastKnown = NearPlan + FVector2D(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f));
	Lost = 0.f;
}

void AGLSEnemy::Tick(float Dt)
{
	Super::Tick(Dt);
	ActionT -= Dt;
	if (IsDead())
	{
		if (!bArt && Fall < 1.f)
		{
			Fall = FMath::Min(1.f, Fall + Dt * 3.5f);
			Body->SetRelativeRotation(FRotator(0, 0, Fall * 90.f));
		}
		return;
	}
	AGLSGameMode* G = GM();
	if (G && G->IsRaidLive())
	{
		Think(Dt);
	}
}

void AGLSEnemy::Think(float Dt)
{
	AGLSGameMode* G = GM();
	AGLSCharacter* Player = G ? G->GetRaider() : nullptr;
	if (!Player) return;

	const FVector2D Me = PlanPos();
	const FVector2D PP = ToPlan(Player->GetActorLocation());
	const FVector2D Delta = PP - Me;
	const float D = FMath::Max(Delta.Size(), 0.001f);

	bool bVis = false;
	if (D < 780.f)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(GLSEnemyLOS), false, this);
		const FVector Eye = GetActorLocation() + FVector(0, 0, 60.f);
		const FVector To = Player->GetActorLocation() + FVector(0, 0, 50.f);
		bVis = !GetWorld()->LineTraceSingleByChannel(Hit, Eye, To, ECC_Visibility, Q) || Hit.GetActor() == Player;
	}
	const float ToPlayer = FMath::Atan2(Delta.Y, Delta.X);
	const bool bSee = bVis && D < (bElite ? 900.f : bWalker ? 600.f : 650.f) &&
		(State != EGLSEnemyState::Patrol || FMath::Abs(AngDiff(ToPlayer, Angle)) < 1.2f || D < 170.f);

	Cool -= Dt;
	T -= Dt;
	FVector2D Mv(0, 0);
	float Spd = 70.f;

	// A walker's swing lands a moment after the attack starts, if the player is still in reach.
	if (AttackHitT > 0.f)
	{
		AttackHitT -= Dt;
		if (AttackHitT <= 0.f && D < 80.f) Player->ApplyHit(18.f, GetActorLocation());
	}

	if (bSee && bWalker)
	{
		// Walkers shamble at you and swing when close. You can outrun them at a walk.
		State = EGLSEnemyState::Fight;
		LastKnown = PP;
		Lost = 0.f;
		Angle = Turn(Angle, ToPlayer, 6.f * Dt);
		if (D > 48.f) { Mv = Delta / D; Spd = 130.f; }
		if (D < 64.f && Cool <= 0.f)
		{
			Cool = 1.4f;
			AttackHitT = .45f;
			if (bArt) ActionT = PlayAnim(PickOne(GetDefault<UGLSEnemyArt>()->WalkerAttacks), false) * .9f;
		}
	}
	else if (bSee)
	{
		if (State != EGLSEnemyState::Fight) { State = EGLSEnemyState::Fight; React = FMath::Min(React, .2f); }
		LastKnown = PP;
		Lost = 0.f;
		React += Dt;
		Angle = Turn(Angle, ToPlayer, 5.f * Dt);
		if (T <= 0.f) { T = .8f + FMath::FRand() * 1.4f; StrafeDir = FMath::FRand() < .5f ? -1.f : 1.f; }
		const FVector2D U = Delta / D;
		if (D > (bElite ? 650.f : 420.f)) Mv = U;
		else if (D < 190.f) Mv = -U;
		else Mv = FVector2D(-U.Y * StrafeDir * .8f, U.X * StrafeDir * .8f);
		Spd = bElite ? 70.f : 110.f;

		const FGunDef* GD = Gun(GunId);
		if (React > (bElite ? 1.f : .7f) && Cool <= 0.f && FMath::Abs(AngDiff(ToPlayer, Angle)) < .25f)
		{
			if (Mag > 0)
			{
				FireAtPlayer();
				if (bArt) ActionT = FMath::Min(PlayAnim(GetDefault<UGLSEnemyArt>()->SoldierFire, false), .25f);
				--Mag;
				Cool = 1.f / GD->Rate * (GD->bAuto ? 1.6f : 2.f);
				if (--Burst <= 0)
				{
					Cool += .8f + FMath::FRand() * .8f;
					Burst = GD->bAuto ? 3 + FMath::RandRange(0, 2) : 1;
				}
			}
			else
			{
				Mag = GD->Mag;
				Cool = GD->Reload + .4f;
				if (bArt) ActionT = PlayAnim(GetDefault<UGLSEnemyArt>()->SoldierReload, false);
			}
		}
	}
	else if (State != EGLSEnemyState::Patrol)
	{
		State = EGLSEnemyState::Hunt;
		React = FMath::Max(0.f, React - Dt * .5f);
		const FVector2D H = LastKnown - Me;
		const float HD = H.Size();
		if (HD > 30.f)
		{
			Mv = H / HD;
			Angle = Turn(Angle, FMath::Atan2(H.Y, H.X), 4.f * Dt);
		}
		else
		{
			Lost += Dt;
			Angle += Dt * 1.6f;
			if (Lost > 4.f) { State = EGLSEnemyState::Patrol; bHasTarget = false; }
		}
		Spd = bWalker ? 100.f : 120.f;
	}
	else
	{
		if (!bHasTarget || T <= 0.f || FVector2D::Distance(Target, Me) < 20.f)
		{
			Target = Home;
			bHasTarget = true;
			const AGLSLevelBuilder* L = G->GetLevelBuilder();
			for (int32 i = 0; i < 8; ++i)
			{
				const FVector2D Try = Home + FVector2D(FMath::FRandRange(-360.f, 360.f), FMath::FRandRange(-360.f, 360.f));
				if (L && L->IsClear(Try.X, Try.Y, 22.f)) { Target = Try; break; }
			}
			T = 4.f + FMath::FRand() * 5.f;
			Wait = FMath::FRand() * 2.5f;
		}
		if (Wait > 0.f)
		{
			Wait -= Dt;
		}
		else
		{
			const FVector2D H = Target - Me;
			const float HD = FMath::Max(H.Size(), 1.f);
			Mv = H / HD;
			Angle = Turn(Angle, FMath::Atan2(H.Y, H.X), 3.f * Dt);
		}
	}

	if (bWalker && State == EGLSEnemyState::Patrol) Spd = 45.f;
	Move(Mv, Spd, Dt);
	UpdateLoop(Mv.Size() * Spd);
	SetActorRotation(FRotator(0, FMath::RadiansToDegrees(Angle), 0));
}

void AGLSEnemy::Move(const FVector2D& Dir, float SpeedPlan, float Dt)
{
	const float Want = SpeedPlan * Dt * Dir.Size();
	if (Want <= 0.f) { Stuck = FMath::Max(0.f, Stuck - Dt); return; }

	const FVector Start = GetActorLocation();
	const FVector Step(Dir.X * SpeedPlan * S * Dt, Dir.Y * SpeedPlan * S * Dt, 0.f);
	// Step up (porches, stairs), move, then settle back onto the floor, like a character's walk.
	const float StepUp = 45.f;
	FHitResult UpHit;
	AddActorWorldOffset(FVector(0, 0, StepUp), true, &UpHit);
	const float Raised = GetActorLocation().Z - Start.Z;
	FHitResult Hit;
	AddActorWorldOffset(Step, true, &Hit);
	if (Hit.bBlockingHit)
	{
		// Slide along whatever we bumped into, like the browser's circle-vs-box push out.
		FVector Rest = FVector::VectorPlaneProject(Step * (1.f - Hit.Time), Hit.Normal);
		Rest.Z = 0.f;
		AddActorWorldOffset(Rest, true);
	}
	// Down by what we rose plus a little, so enemies follow the ground and drop off ledges gradually.
	FHitResult DownHit;
	AddActorWorldOffset(FVector(0, 0, -(Raised + 60.f)), true, &DownHit);
	const float Moved = FVector::Dist2D(Start, GetActorLocation()) / S;
	if (Moved < Want * .3f) Stuck += Dt; else Stuck = FMath::Max(0.f, Stuck - Dt);
	if (Stuck > .7f)
	{
		Stuck = 0.f;
		if (State == EGLSEnemyState::Fight) StrafeDir *= -1.f;
		else { State = EGLSEnemyState::Patrol; bHasTarget = false; }
	}
}

void AGLSEnemy::FireAtPlayer()
{
	AGLSGameMode* G = GM();
	AGLSCharacter* Player = G ? G->GetRaider() : nullptr;
	if (!Player) return;
	const FGunDef* GD = Gun(GunId);

	const float Spread = GD->Spread * 1.5f + .05f + (Player->IsMoving() ? .035f : 0.f);
	const float Yaw = Angle + FMath::FRandRange(-1.f, 1.f) * Spread;
	const FVector Eye = GetActorLocation() + FVector(0, 0, 60.f);
	const FVector Chest = Player->GetActorLocation() + FVector(0, 0, 20.f);
	const float Pitch = FMath::Atan2(Chest.Z - Eye.Z, FVector::Dist2D(Chest, Eye));
	const FVector Dir(FMath::Cos(Yaw) * FMath::Cos(Pitch), FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch));
	const FVector Start = Eye + Dir * 55.f;
	const FVector End = Eye + Dir * GD->Range * S;

	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(GLSEnemyShot), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Q);
	const FVector Stop = bHit ? Hit.ImpactPoint : End;
	DrawDebugLine(GetWorld(), Start, Stop, FColor(255, 154, 120), false, .07f, 0, 1.2f);

	const FString& SoundPath = GetDefault<UGLSWeaponArt>()->EnemyShotSound;
	if (!SoundPath.IsEmpty())
	{
		if (USoundBase* Snd = LoadObject<USoundBase>(nullptr, *SoundPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			// Louder the closer it is, like the browser's distance falloff.
			const float Vol = FMath::Max(0.f, 1.f - FVector::Dist(GetActorLocation(), Player->GetActorLocation()) / (1100.f * S)) * .6f;
			if (Vol > 0.01f) UGameplayStatics::PlaySoundAtLocation(this, Snd, GetActorLocation(), Vol);
		}
	}

	if (bHit && Hit.GetActor() == Player)
	{
		Player->ApplyHit(GD->Damage * .35f, GetActorLocation());
	}
}
