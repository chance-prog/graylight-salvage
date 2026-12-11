#include "GLSGameMode.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "GLSCharacter.h"
#include "GLSData.h"
#include "GLSEnemy.h"
#include "GLSExtractZone.h"
#include "GLSGameInstance.h"
#include "GLSHUD.h"
#include "GLSLevelBuilder.h"
#include "GLSLootContainer.h"
#include "GLSPlayerController.h"
#include "GLSSaveGame.h"

using namespace GLS;

template <typename T>
static void ShuffleArray(TArray<T>& A)
{
	for (int32 i = A.Num() - 1; i > 0; --i)
	{
		A.Swap(i, FMath::RandRange(0, i));
	}
}

AGLSGameMode::AGLSGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AGLSCharacter::StaticClass();
	PlayerControllerClass = AGLSPlayerController::StaticClass();
	HUDClass = AGLSHUD::StaticClass();
}

void AGLSGameMode::BeginPlay()
{
	Super::BeginPlay();

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	LevelBuilder = GetWorld()->SpawnActor<AGLSLevelBuilder>(AGLSLevelBuilder::StaticClass(), FTransform::Identity, P);
	LevelBuilder->Build();

	MenuCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, P);
	MenuCam->GetCameraComponent()->SetFieldOfView(80.f);
	MenuCam->GetCameraComponent()->bConstrainAspectRatio = false;

	GoHome();

	FString Shots;
	if (FParse::Value(FCommandLine::Get(), TEXT("GLSShots="), Shots, false))
	{
		Shots.TrimQuotesInline();
		TArray<FString> Views;
		Shots.ParseIntoArray(Views, TEXT(";"));
		for (const FString& V : Views)
		{
			TArray<FString> F;
			V.ParseIntoArray(F, TEXT(","));
			if (F.Num() < 5) continue;
			ShotPos.Add(FVector(FCString::Atof(*F[0]), FCString::Atof(*F[1]), FCString::Atof(*F[2])));
			ShotRot.Add(FRotator(FCString::Atof(*F[4]), FCString::Atof(*F[3]), 0.f));
		}
		bShotMode = ShotPos.Num() > 0;
		UE_LOG(LogTemp, Log, TEXT("GLS screenshot mode: %d views"), ShotPos.Num());
	}
}

float AGLSGameMode::FloorZ(const FVector2D& Plan, float FromZ) const
{
	const FVector Top = ToWorld(Plan.X, Plan.Y, FromZ);
	FHitResult Hit;
	FCollisionQueryParams Q(TEXT("GLSFloor"), false);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Top, Top - FVector(0, 0, FromZ + 300.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q)) return Hit.ImpactPoint.Z;
	return 0.f;
}

void AGLSGameMode::TickShots(float Dt)
{
	ShotT += Dt;
	if (ShotIndex < 0)
	{
		if (ShotT < 2.f) return;
		Deploy();
		ShotIndex = 0;
		ShotT = 0.f;
	}
	AGLSCharacter* Raider = GetRaider();
	if (!Raider) return;
	if (ShotIndex >= ShotPos.Num())
	{
		if (ShotT > 3.f) FGenericPlatformMisc::RequestExit(false);
		return;
	}
	const FVector& P = ShotPos[ShotIndex];
	if (ShotT <= 2.f)
	{
		// Hold the pose every frame until the shot. z >= 1000 is an absolute height (tower decks, overviews);
		// otherwise it's above the floor found by tracing down from just above it (keep it under ~110 indoors).
		const FVector2D Plan(P.X, P.Y);
		const FVector At = ToWorld(Plan.X, Plan.Y, P.Z >= 1000.f ? P.Z : FloorZ(Plan, P.Z + 200.f) + P.Z);
		Raider->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		Raider->GetCharacterMovement()->DisableMovement();
		if (AController* C = Raider->GetController()) C->SetControlRotation(ShotRot[ShotIndex]);
	}
	if (ShotT > 2.f)
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("GLSShot_%02d.png"), ShotIndex), false, false);
		UE_LOG(LogTemp, Log, TEXT("GLS screenshot %d at %s"), ShotIndex, *P.ToString());
		++ShotIndex;
		ShotT = 0.f;
	}
}

UGLSSaveGame* AGLSGameMode::Save() const
{
	UGLSGameInstance* GI = GetGameInstance<UGLSGameInstance>();
	return GI ? GI->GetSave() : nullptr;
}

void AGLSGameMode::Persist()
{
	if (UGLSGameInstance* GI = GetGameInstance<UGLSGameInstance>()) GI->Persist();
}

AGLSCharacter* AGLSGameMode::GetRaider() const
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return PC ? Cast<AGLSCharacter>(PC->GetPawn()) : nullptr;
}

void AGLSGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	BannerT -= Dt;

	if (bShotMode && ShotIndex < 0) { TickShots(Dt); return; }
	if (Phase != EGLSPhase::Raid && MenuCam)
	{
		// Slow fly-over of the zone behind the menus, as in the browser.
		const float T = Clock;
		MenuCam->SetActorLocationAndRotation(
			ToWorld(WW / 2 + WW * .32f * FMath::Sin(T * .05f), WH / 2 + WH * .3f * FMath::Sin(T * .037f), 420.f * S),
			FRotator(-26.f, FMath::RadiansToDegrees(T * .06f), 0.f));
		return;
	}
	if (!IsRaidLive()) return;
	if (bShotMode) { TickShots(Dt); return; }

	TimeLeft -= Dt;
	if (TimeLeft <= 0.f)
	{
		TimeLeft = 0.f;
		EndRaid(TEXT("mia"));
		return;
	}

	AGLSCharacter* Raider = GetRaider();
	if (!Raider) return;

	// Searching reveals one item every 0.45 s; walking away closes the container.
	if (AGLSLootContainer* C = OpenLoot.Get())
	{
		if (FVector::Dist2D(C->GetActorLocation(), Raider->GetActorLocation()) > LootCloseRange * S)
		{
			CloseLoot();
		}
		else if (C->Revealed < C->Items.Num())
		{
			C->SearchT += Dt;
			if (C->SearchT > .45f)
			{
				C->SearchT = 0.f;
				++C->Revealed;
				Touch();
			}
		}
	}

	bool bInside = false;
	for (AGLSExtractZone* E : Extracts)
	{
		if (E && E->Contains(Raider->GetActorLocation())) { bInside = true; break; }
	}
	if (bInside)
	{
		ExtractHoldT += Dt;
		if (ExtractHoldT >= ExtractHold) EndRaid(TEXT("ext"));
	}
	else
	{
		ExtractHoldT = 0.f;
	}
}

// --- Hideout -------------------------------------------------------------------------------------

TArray<FName> AGLSGameMode::LoadoutGuns() const
{
	TArray<FName> Out = {TEXT("pistol")};
	if (UGLSSaveGame* Sv = Save())
	{
		for (FName Id : Sv->Stash)
		{
			const FItemDef* D = Item(Id);
			if (D && D->bGun) Out.AddUnique(Id);
		}
	}
	return Out;
}

TArray<FName> AGLSGameMode::MedsToBring() const
{
	TArray<FName> Out;
	if (UGLSSaveGame* Sv = Save())
	{
		for (FName M : {FName(TEXT("kit")), FName(TEXT("band"))})
		{
			for (FName Id : Sv->Stash)
			{
				if (Id == M && Out.Num() < 3) Out.Add(M);
			}
		}
		for (FName A : {FName(TEXT("light")), FName(TEXT("optic")), FName(TEXT("supp")), FName(TEXT("drum"))})
		{
			if (Sv->Stash.Contains(A)) Out.Add(A);
		}
	}
	return Out;
}

void AGLSGameMode::GoHome()
{
	ClearRaidActors();
	Phase = EGLSPhase::Hideout;
	bPaused = false;
	ResetClicks = 0;
	if (UGLSSaveGame* Sv = Save())
	{
		if (Sv->Equipped != TEXT("pistol") && !Sv->Stash.Contains(Sv->Equipped)) Sv->Equipped = TEXT("pistol");
	}
	Persist();
	Touch();
}

void AGLSGameMode::SellItem(int32 StashIndex)
{
	UGLSSaveGame* Sv = Save();
	if (!Sv || !Sv->Stash.IsValidIndex(StashIndex)) return;
	if (const FItemDef* D = Item(Sv->Stash[StashIndex])) Sv->Credits += D->Value;
	Sv->Stash.RemoveAt(StashIndex);
	GoHome();
}

void AGLSGameMode::SellAllLoot()
{
	UGLSSaveGame* Sv = Save();
	if (!Sv) return;
	Sv->Stash.RemoveAll([Sv](FName Id)
	{
		const FItemDef* D = Item(Id);
		if (D && !D->bGun && !D->Heal && !IsAttachment(Id)) { Sv->Credits += D->Value; return true; }
		return false;
	});
	GoHome();
}

void AGLSGameMode::Buy(FName Id)
{
	UGLSSaveGame* Sv = Save();
	if (!Sv) return;
	for (const FShopEntry& E : Shop())
	{
		if (E.Id == Id && Sv->Credits >= E.Price)
		{
			Sv->Credits -= E.Price;
			Sv->Stash.Add(Id);
			if (Item(Id)->bGun) Sv->Equipped = Id;
			break;
		}
	}
	GoHome();
}

void AGLSGameMode::Equip(FName Id)
{
	if (UGLSSaveGame* Sv = Save()) Sv->Equipped = Id;
	GoHome();
}

void AGLSGameMode::ResetProgress()
{
	if (++ResetClicks < 2) { Touch(); return; } // first click arms it, like the browser
	if (UGLSGameInstance* GI = GetGameInstance<UGLSGameInstance>()) GI->ResetProgress();
	GoHome();
}

void AGLSGameMode::Deploy()
{
	UGLSSaveGame* Sv = Save();
	AGLSCharacter* Raider = GetRaider();
	if (!Sv || !Raider || !LevelBuilder) return;

	const FName Pistol(TEXT("pistol"));
	const FName Eq = (Sv->Equipped != Pistol && Sv->Stash.Contains(Sv->Equipped)) ? Sv->Equipped : Pistol;
	if (Eq != Pistol) Sv->Stash.RemoveSingle(Eq);
	TArray<FName> Meds;
	for (FName M : {FName(TEXT("kit")), FName(TEXT("band"))})
	{
		while (Meds.Num() < 3 && Sv->Stash.Contains(M)) { Sv->Stash.RemoveSingle(M); Meds.Add(M); }
	}
	// Attachments in the stash (light, red dot, suppressor, drum mag) go on your gun.
	for (FName A : {FName(TEXT("light")), FName(TEXT("optic")), FName(TEXT("supp")), FName(TEXT("drum"))})
	{
		if (Sv->Stash.Contains(A)) { Sv->Stash.RemoveSingle(A); Meds.Add(A); }
	}
	Brought = Meds;
	if (Eq != Pistol) Brought.Insert(Eq, 0);
	Persist();

	const FVector2D Sp = LevelBuilder->Spawns[FMath::RandRange(0, LevelBuilder->Spawns.Num() - 1)];

	// Two of the four extracts open, never the ones right next to the spawn.
	TArray<FGLSExtractDef> Ex = LevelBuilder->ExtractDefs.FilterByPredicate([&](const FGLSExtractDef& E) { return FVector2D::Distance(E.P, Sp) > 900.f; });
	ShuffleArray(Ex);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < FMath::Min(2, Ex.Num()); ++i)
	{
		AGLSExtractZone* Z = GetWorld()->SpawnActor<AGLSExtractZone>(AGLSExtractZone::StaticClass(), FTransform(ToWorld(Ex[i].P.X, Ex[i].P.Y)), P);
		Z->Setup(Ex[i].Name, ExtractRadius);
		Extracts.Add(Z);
	}

	for (const FGLSSpot& Spot : LevelBuilder->LootSpots)
	{
		if (FMath::FRand() < (Spot.Kind == TEXT("safe") ? .6f : .75f))
		{
			SpawnContainer(Spot.P, Spot.Kind, Roll(Spot.Kind), false);
		}
	}

	// 10 enemies out in the open, 6 in buildings, 1 elite in the HQ or a hangar, all away from the spawn.
	auto FarFrom = [&](const TArray<FVector2D>& L) { return L.FilterByPredicate([&](const FVector2D& E) { return FVector2D::Distance(E, Sp) > 800.f; }); };
	TArray<FVector2D> Outside = FarFrom(LevelBuilder->OutsideSpots);
	TArray<FVector2D> Inside = FarFrom(LevelBuilder->InsideSpots);
	ShuffleArray(Outside);
	ShuffleArray(Inside);
	auto SpawnEnemy = [&](const FVector2D& At, bool bElite, bool bWalker = false)
	{
		const FVector2D Jit(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f));
		const FVector2D EP(At.X + Jit.X, At.Y + Jit.Y);
		AGLSEnemy* E = GetWorld()->SpawnActor<AGLSEnemy>(AGLSEnemy::StaticClass(), FTransform(ToWorld(EP.X, EP.Y, FloorZ(EP) + 92.f)), P);
		E->Setup(bElite, bWalker);
		Enemies.Add(E);
	};
	// Outside: 6 scavengers and 4 walkers; walkers are slow, melee only, and drawn in by gunfire.
	if (bShotMode) { Outside.Reset(); Inside.Reset(); }
	for (int32 i = 0; i < FMath::Min(10, Outside.Num()); ++i) SpawnEnemy(Outside[i], false, i >= 6);
	for (int32 i = 0; i < FMath::Min(6, Inside.Num()); ++i) SpawnEnemy(Inside[i], false);
	TArray<FVector2D> EliteSpots = FarFrom(LevelBuilder->EliteSpots);
	if (EliteSpots.Num() && !bShotMode) SpawnEnemy(EliteSpots[FMath::RandRange(0, EliteSpots.Num() - 1)], true);

	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(WH / 2 - Sp.Y, WW / 2 - Sp.X));
	Raider->StartRaid(Eq, Meds, ToWorld(Sp.X, Sp.Y, FloorZ(Sp) + 95.f), Yaw);

	TimeLeft = RaidLength;
	ExtractHoldT = 0.f;
	OpenLoot = nullptr;
	bInventoryOpen = false;
	bPaused = false;
	Phase = EGLSPhase::Raid;
	TArray<FString> Names;
	for (AGLSExtractZone* Z : Extracts) Names.Add(Z->ZoneName);
	Banner = FString::Printf(TEXT("Extracts open: %s"), *FString::Join(Names, TEXT(" and ")));
	BannerSub = TEXT("Follow the teal beams. Find loot, then get out before the timer ends");
	BannerT = 5.f;
	Touch();
}

// --- Raid ----------------------------------------------------------------------------------------

AGLSLootContainer* AGLSGameMode::SpawnContainer(const FVector2D& Plan, FName Kind, const TArray<FName>& Items, bool bOpen)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rot(0.f, Kind == TEXT("body") ? 0.f : FMath::FRand() * 34.f, 0.f);
	AGLSLootContainer* C = GetWorld()->SpawnActor<AGLSLootContainer>(AGLSLootContainer::StaticClass(), FTransform(Rot, ToWorld(Plan.X, Plan.Y, FloorZ(Plan))), P);
	C->Setup(Kind, Items, bOpen);
	Containers.Add(C);
	return C;
}

void AGLSGameMode::ClearRaidActors()
{
	for (AGLSEnemy* E : Enemies) if (E) E->Destroy();
	for (AGLSLootContainer* C : Containers) if (C) C->Destroy();
	for (AGLSExtractZone* Z : Extracts) if (Z) Z->Destroy();
	Enemies.Reset();
	Containers.Reset();
	Extracts.Reset();
	OpenLoot = nullptr;
	bInventoryOpen = false;
}

void AGLSGameMode::EndRaid(FName Kind)
{
	if (Phase != EGLSPhase::Raid) return;
	AGLSCharacter* Raider = GetRaider();
	UGLSSaveGame* Sv = Save();

	TArray<FName> Carried;
	if (Raider)
	{
		if (Raider->GunId != TEXT("pistol")) Carried.Add(Raider->GunId);
		Carried.Append(Raider->Bag);
	}
	const int32 Kills = Raider ? Raider->Kills : 0;
	if (Sv)
	{
		Sv->Raids++;
		Sv->Kills += Kills;
		if (Kind == TEXT("ext"))
		{
			Sv->Extracts++;
			Sv->Stash.Append(Carried);
			Sv->BestHaul = FMath::Max(Sv->BestHaul, ValueOf(Carried) - ValueOf(Brought));
		}
	}
	Persist();

	LastEnd = Kind;
	LastCarried = Carried;
	LastNet = Kind == TEXT("ext") ? ValueOf(Carried) - ValueOf(Brought) : ValueOf(Carried);
	LastKills = Kills;
	LastTimeInZone = RaidLength - TimeLeft;

	if (Raider) Raider->StopRaid();
	ClearRaidActors();
	Phase = EGLSPhase::Summary;
	bPaused = false;
	Touch();
}

void AGLSGameMode::SetPaused(bool bPause)
{
	if (Phase != EGLSPhase::Raid) return;
	bPaused = bPause;
	Touch();
}

AGLSLootContainer* AGLSGameMode::FindNearestContainer() const
{
	AGLSCharacter* Raider = GetRaider();
	if (!Raider) return nullptr;
	AGLSLootContainer* Best = nullptr;
	float BestD = InteractRange * S;
	for (AGLSLootContainer* C : Containers)
	{
		if (!C || !C->IsWorthOpening()) continue;
		const float D = FVector::Dist2D(C->GetActorLocation(), Raider->GetActorLocation());
		if (D < BestD) { BestD = D; Best = C; }
	}
	return Best;
}

void AGLSGameMode::Interact()
{
	if (!IsRaidLive()) return;
	if (OpenLoot.IsValid()) { CloseLoot(); return; }
	if (AGLSLootContainer* C = FindNearestContainer())
	{
		C->bOpened = true;
		OpenLoot = C;
		bInventoryOpen = false;
		Touch();
	}
}

void AGLSGameMode::CloseLoot()
{
	OpenLoot = nullptr;
	Touch();
}

void AGLSGameMode::ToggleInventory()
{
	if (!IsRaidLive()) return;
	if (OpenLoot.IsValid()) { CloseLoot(); return; }
	bInventoryOpen = !bInventoryOpen;
	Touch();
}

void AGLSGameMode::TakeItem(int32 Index)
{
	AGLSLootContainer* C = OpenLoot.Get();
	AGLSCharacter* Raider = GetRaider();
	if (!C || !Raider || Index < 0 || Index >= C->Revealed) return;
	const FName Id = C->Items[Index];
	const FItemDef* D = Item(Id);
	if (D && D->Ammo)
	{
		Raider->Reserve += D->Ammo;
	}
	else
	{
		if (Raider->Bag.Num() >= BagSize) { Raider->Message(TEXT("Backpack full")); return; }
		Raider->Bag.Add(Id);
	}
	C->Items.RemoveAt(Index);
	C->Revealed--;
	Touch();
}

void AGLSGameMode::TakeAll()
{
	AGLSLootContainer* C = OpenLoot.Get();
	AGLSCharacter* Raider = GetRaider();
	if (!C || !Raider) return;
	for (int32 i = C->Revealed - 1; i >= 0; --i)
	{
		const FItemDef* D = Item(C->Items[i]);
		if (Raider->Bag.Num() >= BagSize && !(D && D->Ammo)) continue;
		TakeItem(i);
	}
	if (Raider->Bag.Num() >= BagSize) Raider->Message(TEXT("Backpack full"));
}

void AGLSGameMode::DropItem(int32 BagIndex)
{
	AGLSCharacter* Raider = GetRaider();
	if (!Raider || !Raider->Bag.IsValidIndex(BagIndex)) return;
	const FName Id = Raider->Bag[BagIndex];
	Raider->Bag.RemoveAt(BagIndex);

	AGLSLootContainer* Pile = nullptr;
	for (AGLSLootContainer* C : Containers)
	{
		if (C && C->Kind == TEXT("pile") && FVector::Dist2D(C->GetActorLocation(), Raider->GetActorLocation()) < 40.f * S) { Pile = C; break; }
	}
	if (!Pile)
	{
		const FVector Front = Raider->GetActorLocation() + Raider->GetActorForwardVector() * 20.f * S;
		Pile = SpawnContainer(ToPlan(Front), TEXT("pile"), {}, true);
	}
	Pile->Items.Add(Id);
	Pile->Revealed = Pile->Items.Num();
	Touch();
}

void AGLSGameMode::UseItem(int32 BagIndex)
{
	AGLSCharacter* Raider = GetRaider();
	if (!Raider || !Raider->Bag.IsValidIndex(BagIndex)) return;
	Raider->Heal(Raider->Bag[BagIndex]);
	Touch();
}

void AGLSGameMode::OnEnemyKilled(AGLSEnemy* Enemy)
{
	TArray<FName> Drop;
	if (Enemy->bWalker)
	{
		// Walkers carry whatever they died with.
		if (FMath::FRand() < .5f) Drop.Append(Roll(TEXT("crate")));
		if (FMath::FRand() < .2f) Drop.Add(TEXT("band"));
		SpawnContainer(ToPlan(Enemy->GetActorLocation()), TEXT("body"), Drop, false);
		return;
	}
	if (Enemy->GunId != TEXT("pistol")) Drop.Add(Enemy->GunId);
	Drop.Add(TEXT("ammo"));
	if (FMath::FRand() < .55f) Drop.Append(Roll(TEXT("crate")));
	if (Enemy->bElite)
	{
		TArray<FName> Safe = Roll(TEXT("safe"));
		for (int32 i = 0; i < FMath::Min(2, Safe.Num()); ++i) Drop.Add(Safe[i]);
	}
	if (FMath::FRand() < .3f) Drop.Add(TEXT("band"));
	SpawnContainer(ToPlan(Enemy->GetActorLocation()), TEXT("body"), Drop, false);
}

void AGLSGameMode::OnGunshot(const FVector& Where, float Radius)
{
	const FVector2D At = ToPlan(Where);
	for (AGLSEnemy* E : Enemies)
	{
		if (E && FVector2D::Distance(ToPlan(E->GetActorLocation()), At) < Radius) E->Alert(At);
	}
}
