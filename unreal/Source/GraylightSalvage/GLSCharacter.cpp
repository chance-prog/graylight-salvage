#include "GLSCharacter.h"

#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GLSData.h"
#include "GLSEnemy.h"
#include "GLSGameMode.h"
#include "GLSLevelBuilder.h"
#include "GLSWeaponArt.h"

using namespace GLS;

static constexpr float BaseFov = 90.f;

/** Loads an art-pack asset quietly; null for an empty path or a missing pack. */
template <typename T>
static T* LoadArt(const FString& Path)
{
	return Path.IsEmpty() ? nullptr : LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
}
static const FVector HipPos(34.f, 11.f, -11.f);
static const FVector AdsPos(27.f, 0.f, -4.2f);

AGLSCharacter::AGLSCharacter()
{
	PrimaryActorTick.bCanEverTick = false; // driven by AGLSPlayerController::PlayerTick

	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(BaseFov);

	Torch = CreateDefaultSubobject<USpotLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(Camera);
	Torch->SetRelativeLocation(FVector(10.f, 15.f, -10.f));
	Torch->SetIntensityUnits(ELightUnits::Lumens);
	Torch->SetIntensity(220.f);
	Torch->SetLightColor(FLinearColor(1.f, 0.94f, 0.82f));
	Torch->SetAttenuationRadius(1800.f);
	Torch->SetInnerConeAngle(8.f);
	Torch->SetOuterConeAngle(30.f);
	Torch->SetSourceRadius(4.f);

	ViewModel = CreateDefaultSubobject<USceneComponent>(TEXT("ViewModel"));
	ViewModel->SetupAttachment(Camera);
	ViewModel->SetRelativeLocation(HipPos);

	Arms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms"));
	Arms->SetupAttachment(Camera);
	Arms->SetCastShadow(false);
	Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arms->SetVisibility(false);
	Arms->bCastHiddenShadow = false;

	GunMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("GunMesh"));
	GunMesh->SetupAttachment(Arms);
	GunMesh->SetCastShadow(false);
	GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunMesh->SetVisibility(false);

	bUseControllerRotationYaw = true;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 175.f * S;
	Move->BrakingDecelerationWalking = 3000.f;
	Move->GroundFriction = 10.f;
	Move->MaxAcceleration = 3500.f;
	Move->JumpZVelocity = 430.f;   // about a 1 m hop: over sandbags and low barriers
	Move->AirControl = 0.35f;
	Move->MaxStepHeight = 50.f;
	Move->SetWalkableFloorAngle(50.f);
}

AGLSGameMode* AGLSCharacter::GM() const
{
	return GetWorld() ? Cast<AGLSGameMode>(GetWorld()->GetAuthGameMode()) : nullptr;
}

void AGLSCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Config values are loaded after the constructor, so apply them here.
	Torch->SetIntensity(TorchLumens);
	Torch->SetAttenuationRadius(TorchRange);

	// Keep auto exposure from over-brightening the dusk scene (which made the flashlight blow out).
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = ExposureBias;
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.AutoExposureSpeedUp = 1.5f;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedDown = 1.5f;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = BloomIntensity;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = 0.f;

	StopRaid();
}

void AGLSCharacter::StartRaid(FName InGun, const TArray<FName>& Meds, const FVector& Location, float YawDeg)
{
	const FGunDef* G = Gun(InGun);
	GunId = G->Id;
	Bag = Meds;
	Mag = MagSize();
	Reserve = G->Mag * 4;
	Hp = 100.f;
	Kills = 0;
	ReloadT = HealT = Cooldown = Recoil = KickBack = HurtT = HitMarkerT = FlashT = 0.f;
	bTriggerUsed = bAim = bSprint = bMoving = false;

	SetActorEnableCollision(true);
	SetActorLocationAndRotation(Location, FRotator(0.f, YawDeg, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(0.f, YawDeg, 0.f));
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	BuildViewModel();
	ViewModel->SetVisibility(true, true);
	bUseArms = SetupArms();
	if (bUseArms)
	{
		ViewModel->SetVisibility(false, true);
		ActionT = GunArt ? PlayArms(GunArt->Equip, false) : 0.f;
	}
	bTorchOn = true; // the flashlight is a gun attachment now: lit only while a weapon light is in the backpack
	Torch->SetVisibility(HasLight());
	Camera->SetFieldOfView(BaseFov);
	bInRaid = true;
}

void AGLSCharacter::StopRaid()
{
	bInRaid = false;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);
	ViewModel->SetVisibility(false, true);
	Arms->SetVisibility(false, true);
	Torch->SetVisibility(false);
	bUseArms = false;
}

float AGLSCharacter::CurrentSpread() const
{
	const FGunDef* G = Gun(GunId);
	const float AimMul = HasItem(TEXT("optic")) ? .18f : .3f;
	return G->Spread * (bAim ? AimMul : bMoving ? 1.6f : 1.f);
}

int32 AGLSCharacter::MagSize() const
{
	const int32 Base = Gun(GunId)->Mag;
	return HasItem(TEXT("drum")) ? FMath::RoundToInt(Base * 1.6f) : Base;
}

uint8 AGLSCharacter::CurrentAttachMask() const
{
	return (HasItem(TEXT("optic")) ? 1 : 0) | (HasItem(TEXT("supp")) ? 2 : 0) | (HasItem(TEXT("drum")) ? 4 : 0) | (HasItem(TEXT("light")) ? 8 : 0);
}

FName AGLSCharacter::MuzzleSocketName() const
{
	if (!GunArt) return NAME_None;
	if (HasItem(TEXT("supp")) && !GunArt->SuppressedMuzzleSocket.IsNone() && GunMesh->DoesSocketExist(GunArt->SuppressedMuzzleSocket))
	{
		return GunArt->SuppressedMuzzleSocket;
	}
	return GunArt->MuzzleSocket;
}

void AGLSCharacter::Message(const FString& Text, float Seconds)
{
	Flash = Text;
	FlashT = Seconds;
}

void AGLSCharacter::TickRaid(float Dt, const FGLSInput& In)
{
	if (!bInRaid) return;
	const FGunDef* G = Gun(GunId);
	AController* C = GetController();

	FlashT -= Dt;
	HurtT -= Dt;
	HitMarkerT -= Dt;
	Cooldown -= Dt;

	const bool bFireHeld = In.bFire && !In.bBlocked;
	if (!bFireHeld) bTriggerUsed = false;
	bAim = In.bAim && !In.bBlocked;
	bSprint = In.bSprint && !bFireHeld && !bAim && HealT <= 0.f && In.Forward > 0.f;

	// Movement (speeds are the browser's, in plan px per second).
	const float Speed = HealT > 0.f ? 90.f : bAim ? 110.f : bSprint ? 265.f : 175.f;
	GetCharacterMovement()->MaxWalkSpeed = Speed * S;
	const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
	if (!UpdateLadder(Dt, In))
	{
		AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), In.Forward);
		AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), In.Right);
		if (In.bJump && !In.bBlocked && HealT <= 0.f) Jump();
		else StopJumping();
	}
	bMoving = GetVelocity().Size2D() > 25.f;
	if (bMoving) Bob += Dt * (bSprint ? 14.f : 10.f);

	// Recoil recovers the way the browser's P.rec does.
	const float NewRecoil = Recoil * FMath::Pow(.004f, Dt);
	if (C && !FMath::IsNearlyZero(Recoil))
	{
		FRotator R = C->GetControlRotation();
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + (NewRecoil - Recoil), -85.f, 85.f);
		C->SetControlRotation(R);
	}
	Recoil = NewRecoil;
	KickBack *= FMath::Pow(.0005f, Dt);

	if (ReloadT > 0.f)
	{
		ReloadT -= Dt;
		if (ReloadT <= 0.f)
		{
			const int32 N = FMath::Min(MagSize() - Mag, Reserve);
			Mag += N;
			Reserve -= N;
		}
	}
	if (HealT > 0.f)
	{
		HealT -= Dt;
		if (HealT <= 0.f) Hp = FMath::Min(100.f, Hp + HealAmount);
	}

	if (bFireHeld && Cooldown <= 0.f && ReloadT <= 0.f && HealT <= 0.f && !(bTriggerUsed && !G->bAuto) && !bSprint)
	{
		if (Mag > 0)
		{
			Fire();
			--Mag;
			Cooldown = 1.f / G->Rate;
			bTriggerUsed = true;
		}
		else if (Reserve > 0)
		{
			Reload();
		}
		else if (!bTriggerUsed)
		{
			bTriggerUsed = true;
			Message(TEXT("Out of ammo"));
		}
	}

	Torch->SetVisibility(bTorchOn && HasLight());

	// Picking up or dropping an attachment refits the gun (a drum magazine swaps the gun body).
	if (bUseArms && CurrentAttachMask() != AttachMask)
	{
		const bool bDrumChanged = ((CurrentAttachMask() ^ AttachMask) & 4) != 0;
		if (bDrumChanged)
		{
			bUseArms = SetupArms();
			if (bUseArms && GunArt) ActionT = PlayArms(GunArt->Equip, false);
		}
		else
		{
			AttachMask = CurrentAttachMask();
			AdsLift = GLSAttachGunParts(this, GunMesh, GunId, [this](FName Id) { return HasItem(Id); }, GunParts);
		}
		Mag = FMath::Min(Mag, MagSize());
	}

	// Aim zoom.
	const float TargetFov = bAim ? BaseFov * G->ZoomFov / 75.f : BaseFov;
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, Dt, 14.f));
	UpdateViewModel(Dt);
}

void AGLSCharacter::Fire()
{
	const FGunDef* G = Gun(GunId);
	const float Sp = CurrentSpread();
	FRotator Aim = GetControlRotation();
	Aim.Yaw += FMath::RadiansToDegrees(FMath::FRandRange(-1.f, 1.f) * Sp);
	Aim.Pitch += FMath::RadiansToDegrees(FMath::FRandRange(-1.f, 1.f) * Sp * .6f);

	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Aim.Vector() * G->Range * S;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(GLSPlayerShot), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Q);
	const FVector Stop = bHit ? Hit.ImpactPoint : End;

	const UGLSWeaponArt* Art = GetDefault<UGLSWeaponArt>();
	if (bHit)
	{
		const bool bEnemy = Cast<AGLSEnemy>(Hit.GetActor()) != nullptr;
		if (UParticleSystem* FX = LoadArt<UParticleSystem>((bEnemy ? Art->HitCharacterFX : Art->ImpactFX)))
		{
			UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), FX, Stop, Hit.ImpactNormal.Rotation());
		}
	}
	if (bUseArms && GunArt)
	{
		ActionT = PlayArms(GunArt->Fire, false);
		PlayGun(GunArt->GunFire);
		const bool bSupp = HasItem(TEXT("supp"));
		if (USoundBase* Snd = LoadArt<USoundBase>(GunArt->ShotSound))
		{
			UGameplayStatics::PlaySound2D(this, Snd, bSupp ? .35f : 1.f, bSupp ? .8f : 1.f);
		}
		UParticleSystem* MuzzleFX = LoadArt<UParticleSystem>(GunArt->MuzzleFlash);
		if (MuzzleFX && !bSupp)
		{
			UGameplayStatics::SpawnEmitterAttached(MuzzleFX, GunMesh, MuzzleSocketName());
		}
	}

	if (bHit)
	{
		if (AGLSEnemy* E = Cast<AGLSEnemy>(Hit.GetActor()))
		{
			const bool bHead = E->IsHeadshot(Hit.ImpactPoint);
			const bool bKill = E->TakeHit(G->Damage * (bHead ? 2.f : 1.f), GetActorLocation());
			if (bKill) ++Kills;
			HitMarkerT = .15f;
			bHitMarkerKill = bKill || bHead;
			DrawDebugPoint(GetWorld(), Stop, 10.f, FColor(255, 70, 50), false, .12f);
		}
		else
		{
			DrawDebugPoint(GetWorld(), Stop, 6.f, FColor(255, 220, 150), false, .12f);
		}
	}

	// Tracer from the muzzle (debug lines are a placeholder for a real tracer/Niagara effect).
	const FVector Muzzle = MuzzleLocation();
	DrawDebugLine(GetWorld(), Muzzle, Stop, FColor(255, 230, 160), false, .06f, 0, .8f);

	// Kick.
	const float KickDeg = FMath::RadiansToDegrees(G->Kick);
	Recoil += KickDeg;
	if (AController* C = GetController())
	{
		FRotator R = C->GetControlRotation();
		R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + KickDeg, -85.f, 85.f);
		C->SetControlRotation(R);
	}
	KickBack = 2.5f;

	if (AGLSGameMode* M = GM()) M->OnGunshot(GetActorLocation(), HasItem(TEXT("supp")) ? 260.f : 620.f);
}

void AGLSCharacter::ToggleTorch()
{
	if (!bInRaid) return;
	if (!HasLight()) { Message(TEXT("No weapon light. Find one in the zone")); return; }
	bTorchOn = !bTorchOn;
}

void AGLSCharacter::Reload()
{
	const FGunDef* G = Gun(GunId);
	if (ReloadT > 0.f || Mag >= MagSize() || Reserve <= 0 || HealT > 0.f) return;
	ReloadT = G->Reload;
	if (bUseArms && GunArt)
	{
		const bool bEmpty = Mag == 0 && !GunArt->ReloadEmpty.IsEmpty();
		ActionT = PlayArms(bEmpty ? GunArt->ReloadEmpty : GunArt->Reload, false, G->Reload);
		PlayGun(bEmpty ? GunArt->GunReloadEmpty : GunArt->GunReload, G->Reload);
		if (USoundBase* Snd = LoadArt<USoundBase>(GunArt->ReloadSound))
		{
			UGameplayStatics::PlaySound2D(this, Snd);
		}
	}
}

void AGLSCharacter::Heal(FName Specific)
{
	if (HealT > 0.f || Hp >= 100.f) return;
	FName Id = Specific;
	if (Id.IsNone())
	{
		const FName Band(TEXT("band")), Kit(TEXT("kit"));
		const float Missing = 100.f - Hp;
		Id = (Missing <= 35.f && Bag.Contains(Band)) ? Band : Bag.Contains(Kit) ? Kit : Bag.Contains(Band) ? Band : NAME_None;
	}
	const FItemDef* D = Item(Id);
	if (!D || !D->Heal || !Bag.Contains(Id))
	{
		if (Specific.IsNone()) Message(TEXT("No meds"));
		return;
	}
	Bag.RemoveSingle(Id);
	HealT = HealTotal = D->HealTime;
	HealAmount = D->Heal;
	ReloadT = 0.f;
}

void AGLSCharacter::ApplyHit(float Damage, const FVector& FromWorld)
{
	if (!bInRaid) return;
	Hp -= Damage;
	HurtT = .8f;
	HurtFrom = FromWorld;
	if (Hp <= 0.f)
	{
		Hp = 0.f;
		if (AGLSGameMode* M = GM()) M->EndRaid(TEXT("dead"));
	}
}

void AGLSCharacter::BuildViewModel()
{
	for (UStaticMeshComponent* P : ViewModelParts)
	{
		if (P) P->DestroyComponent();
	}
	ViewModelParts.Reset();

	const FGunDef* G = Gun(GunId);
	const float L = G->Length * 1.3f;
	const FLinearColor Dark(0.012f, 0.012f, 0.012f), Mid(0.03f, 0.03f, 0.03f), Sight(0.3f, 0.9f, 0.75f);
	auto Part = [&](const FVector& Pos, const FVector& Size, const FLinearColor& Col)
	{
		UStaticMeshComponent* C = AddPart(this, ViewModel, CubeMesh(), Pos, Size, Col);
		C->SetCastShadow(false);
		ViewModelParts.Add(C);
	};
	Part(FVector(L / 2 - 4.f, 0.f, 0.f), FVector(L, 2.6f, 3.6f), Dark);             // receiver + barrel
	Part(FVector(-1.f, 0.f, -4.f), FVector(2.6f, 2.2f, 6.f), Mid);                    // grip
	Part(FVector(L * .45f, 0.f, 2.3f), FVector(2.f, .6f, 1.2f), Sight);               // front sight
	if (G->Id != TEXT("pistol"))
	{
		Part(FVector(L * .3f, 0.f, -4.f), FVector(2.4f, 2.f, 6.f), Mid);              // magazine
		Part(FVector(-6.f, 0.f, -1.f), FVector(7.f, 2.2f, 3.f), Mid);                 // stock
	}
	if (G->Id == TEXT("dmr"))
	{
		Part(FVector(4.f, 0.f, 3.2f), FVector(10.f, 2.4f, 2.4f), Dark);               // scope
	}
}

void AGLSCharacter::UpdateViewModel(float Dt)
{
	const FGunDef* G = Gun(GunId);
	AimAlpha = FMath::FInterpTo(AimAlpha, bAim ? 1.f : 0.f, Dt, 16.f);
	const float ReloadDip = ReloadT > 0.f ? FMath::Sin(PI * (1.f - ReloadT / G->Reload)) * 6.f : 0.f;
	const float HealDip = HealT > 0.f && HealTotal > 0.f ? FMath::Sin(PI * (1.f - HealT / HealTotal)) * 8.f : 0.f;
	const float BobZ = bMoving ? FMath::Abs(FMath::Sin(Bob)) * (1.f - AimAlpha) * .8f : 0.f;
	const float BobY = bMoving ? FMath::Cos(Bob * .5f) * (1.f - AimAlpha) * .4f : 0.f;

	FVector Pos = FMath::Lerp(HipPos, AdsPos, AimAlpha);
	Pos += FVector(-KickBack * .6f, BobY, BobZ - ReloadDip - HealDip);
	ViewModel->SetRelativeLocation(Pos);
	ViewModel->SetRelativeRotation(FRotator(-ReloadDip * 3.f + KickBack, 0.f, 0.f));
	// The DMR is aimed through a scope overlay drawn by the HUD.
	const bool bScoped = G->Id == TEXT("dmr") && AimAlpha > .85f;
	if (!bUseArms)
	{
		ViewModel->SetVisibility(!bScoped, true);
		return;
	}

	// Pack arms: same procedural offsets, on top of the hip/ADS placement.
	const UGLSWeaponArt* Art = GetDefault<UGLSWeaponArt>();
	const FVector Ads = (GunArt && !GunArt->AdsOffset.IsZero() ? GunArt->AdsOffset : Art->ArmsOffset) - FVector(0.f, 0.f, AdsLift);
	FVector ArmsPos = FMath::Lerp(Art->ArmsOffset, Ads, AimAlpha);
	ArmsPos += FVector(-KickBack * 1.2f, BobY * 2.f, (BobZ - HealDip) * 2.f);
	Arms->SetRelativeLocation(ArmsPos);
	Arms->SetVisibility(!bScoped, true);

	// Loop idle / walk / sprint between one-shot actions (fire, reload, equip).
	ActionT -= Dt;
	if (ActionT <= 0.f && GunArt)
	{
		const FString& Loop = bSprint && !GunArt->Sprint.IsEmpty() ? GunArt->Sprint
			: bMoving && !GunArt->Walk.IsEmpty() ? GunArt->Walk : GunArt->Idle;
		if (Loop != CurrentLoop)
		{
			PlayArms(Loop, true);
			CurrentLoop = Loop;
		}
	}
}

bool AGLSCharacter::SetupArms()
{
	const UGLSWeaponArt* Art = GetDefault<UGLSWeaponArt>();
	GunArt = Art->bUseWeaponArt ? Art->Find(GunId) : nullptr;
	if (!GunArt) return false;
	USkeletalMesh* ArmsAsset = LoadArt<USkeletalMesh>(Art->ArmsMesh);
	USkeletalMesh* GunAsset = HasItem(TEXT("drum")) && !GunArt->DrumGunMesh.IsEmpty() ? LoadArt<USkeletalMesh>(GunArt->DrumGunMesh) : nullptr;
	if (!GunAsset) GunAsset = LoadArt<USkeletalMesh>(GunArt->GunMesh);
	UAnimationAsset* Idle = LoadArt<UAnimationAsset>(GunArt->Idle);
	if (!ArmsAsset || !GunAsset || !Idle)
	{
		UE_LOG(LogTemp, Warning, TEXT("GLS: weapon art for %s incomplete (arms %d, gun %d, idle %d); using placeholder gun"),
			*GunId.ToString(), ArmsAsset != nullptr, GunAsset != nullptr, Idle != nullptr);
		return false;
	}

	Arms->SetSkeletalMeshAsset(ArmsAsset);
	Arms->SetRelativeLocationAndRotation(Art->ArmsOffset, Art->ArmsRotation);
	Arms->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GunMesh->SetSkeletalMeshAsset(GunAsset);
	GunMesh->AttachToComponent(Arms, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunArt->HandSocket);
	GunMesh->SetRelativeLocationAndRotation(GunArt->GunOffset, GunArt->GunRotation);
	GunMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	AttachMask = CurrentAttachMask();
	AdsLift = GLSAttachGunParts(this, GunMesh, GunId, [this](FName Id) { return HasItem(Id); }, GunParts);
	Arms->SetVisibility(true, true);
	CurrentLoop.Reset();

	// Load this gun's animations, sounds and effects now (behind the deploy) rather than on first use mid-fight.
	for (const FString* P : {&GunArt->Walk, &GunArt->Sprint, &GunArt->Fire, &GunArt->Reload, &GunArt->ReloadEmpty, &GunArt->Equip,
		&GunArt->GunFire, &GunArt->GunReload, &GunArt->GunReloadEmpty})
	{
		LoadArt<UAnimationAsset>(*P);
	}
	LoadArt<USoundBase>(GunArt->ShotSound);
	LoadArt<USoundBase>(GunArt->ReloadSound);
	LoadArt<UParticleSystem>(GunArt->MuzzleFlash);
	LoadArt<UParticleSystem>(Art->ImpactFX);
	LoadArt<UParticleSystem>(Art->HitCharacterFX);
	return true;
}

float AGLSCharacter::PlayArms(const FString& Path, bool bLoop, float DesiredLength)
{
	if (Path.IsEmpty()) return 0.f;
	UAnimationAsset* A = LoadArt<UAnimationAsset>(Path);
	if (!A) return 0.f;
	Arms->PlayAnimation(A, bLoop);
	CurrentLoop.Reset();
	const UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(A);
	const float Len = Seq ? Seq->GetPlayLength() : 0.f;
	if (DesiredLength > 0.f && Len > 0.f)
	{
		Arms->SetPlayRate(Len / DesiredLength);
		return DesiredLength;
	}
	Arms->SetPlayRate(1.f);
	return Len;
}

void AGLSCharacter::PlayGun(const FString& Path, float DesiredLength)
{
	if (Path.IsEmpty()) return;
	UAnimationAsset* A = LoadArt<UAnimationAsset>(Path);
	if (!A) return;
	GunMesh->PlayAnimation(A, false);
	const UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(A);
	const float Len = Seq ? Seq->GetPlayLength() : 0.f;
	GunMesh->SetPlayRate(DesiredLength > 0.f && Len > 0.f ? Len / DesiredLength : 1.f);
}

FVector AGLSCharacter::MuzzleLocation() const
{
	if (bUseArms && GunArt && GunMesh->DoesSocketExist(MuzzleSocketName()))
	{
		return GunMesh->GetSocketLocation(MuzzleSocketName());
	}
	const float L = Gun(GunId)->Length * 1.3f;
	return ViewModel->GetComponentTransform().TransformPosition(FVector(L - 2.f, 0.f, 1.f));
}

bool AGLSCharacter::UpdateLadder(float Dt, const FGLSInput& In)
{
	const AGLSGameMode* M = GM();
	const AGLSLevelBuilder* L = M ? M->GetLevelBuilder() : nullptr;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Pos = GetActorLocation();
	const float FeetZ = Pos.Z - Half;
	const FVector View = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector();

	const FGLSLadder* At = nullptr;
	if (L)
	{
		for (const FGLSLadder& Ld : L->Ladders)
		{
			if (FVector::Dist2D(Pos, Ld.Bottom) < Ld.Radius && FeetZ > Ld.Bottom.Z - 30.f && FeetZ < Ld.TopZ + 30.f) { At = &Ld; break; }
		}
	}
	if (!At)
	{
		if (bOnLadder) { bOnLadder = false; Move->SetMovementMode(MOVE_Falling); }
		return false;
	}

	// Start climbing by pushing forward while facing the ladder (the platform side).
	const bool bFacing = FVector::DotProduct(View, At->Exit) > 0.3f;
	if (!bOnLadder)
	{
		if (!(In.Forward > 0.f && bFacing)) return false;
		bOnLadder = true;
		Move->SetMovementMode(MOVE_Flying);
	}

	// Up with W, down with S; Space jumps off backwards.
	if (In.bJump)
	{
		bOnLadder = false;
		Move->SetMovementMode(MOVE_Falling);
		LaunchCharacter(-At->Exit * 250.f + FVector(0, 0, 200.f), true, true);
		return true;
	}
	const float Climb = (bFacing ? In.Forward : -In.Forward) * 240.f;
	// Hold the climber on the ladder line.
	const FVector ToLine = FVector(At->Bottom.X - Pos.X, At->Bottom.Y - Pos.Y, 0.f);
	Move->Velocity = FVector(ToLine.X * 4.f, ToLine.Y * 4.f, Climb);

	if (FeetZ >= At->TopZ + 2.f && Climb > 0.f)
	{
		// Step off onto the platform.
		bOnLadder = false;
		SetActorLocation(FVector(Pos.X, Pos.Y, At->TopZ + Half + 5.f) + At->Exit * 90.f, false, nullptr, ETeleportType::TeleportPhysics);
		Move->Velocity = FVector::ZeroVector;
		Move->SetMovementMode(MOVE_Walking);
	}
	else if (Climb < 0.f && FeetZ <= At->Bottom.Z + 3.f)
	{
		bOnLadder = false;
		Move->SetMovementMode(MOVE_Walking);
	}
	return true;
}
