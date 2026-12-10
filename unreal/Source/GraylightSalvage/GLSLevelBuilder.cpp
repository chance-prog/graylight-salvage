#include "GLSLevelBuilder.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GLSArtSettings.h"
#include "GLSData.h"

using namespace GLS;

AGLSLevelBuilder::AGLSLevelBuilder()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

float AGLSLevelBuilder::Rand()
{
	Seed += 0x6D2B79F5u;
	uint32 T = (Seed ^ (Seed >> 15)) * (1u | Seed);
	T = (T + ((T ^ (T >> 7)) * (61u | T))) ^ T;
	return static_cast<float>(static_cast<double>(T ^ (T >> 14)) / 4294967296.0);
}

bool AGLSLevelBuilder::IsClear(float X, float Y, float M) const
{
	if (!(X > M && Y > M && X < WW - M && Y < WH - M)) return false;
	for (const FGLSRect& B : Solid)
	{
		if (X > B.X - M && X < B.X + B.W + M && Y > B.Y - M && Y < B.Y + B.H + M) return false;
	}
	return true;
}

void AGLSLevelBuilder::Build()
{
	GenPlan();
	BuildGeometry();
	BuildLighting();
}

void AGLSLevelBuilder::GenPlan()
{
	// "Graylight Airbase": a desert military base, laid out for PvP and looting.
	//  North: runway and apron with parked vehicles, three hangars (best loot, long sightlines).
	//  Middle: cross road, tent city (east), HQ with comms tower (center, elite).
	//  South-west: barracks rows (close quarters). South-east: motor pool and container maze.
	//  HESCO perimeter with a main gate, a west breach and an east road gap. Four extracts.
	Seed = 7331;
	Spawns = {FVector2D(320, 560), FVector2D(4480, 1100), FVector2D(380, 3300), FVector2D(3700, 2560)};
	ExtractDefs = {
		{FVector2D(4560, 230), TEXT("Runway end")},
		{FVector2D(2400, 3440), TEXT("Main gate")},
		{FVector2D(140, 1780), TEXT("West breach")},
		{FVector2D(4660, 2900), TEXT("East road")}};
	Roads = {
		FGLSRect{0, 110, WW, 210},         // runway
		FGLSRect{280, 320, 4240, 480},     // apron
		FGLSRect{2300, 800, 200, 2720},    // main avenue to the gate
		FGLSRect{80, 1700, 4640, 160}};    // cross road

	auto Solid1 = [this](float X, float Y, float W, float H, float Ht, int32 Kind, bool bWall)
	{
		FGLSRect R; R.X = X; R.Y = Y; R.W = W; R.H = H; R.Ht = Ht; R.Kind = Kind; R.bWall = bWall;
		Solid.Add(R);
		if (!bWall) Cover.Add(R);
	};
	// A wall run along X or Y with an optional centered gap of width Gap.
	auto HWall = [&](float X, float Y, float W, float Gap, float Ht, int32 Kind)
	{
		if (Gap <= 0) { Solid1(X, Y, W, WallT, Ht, Kind, true); return; }
		const float M = X + W / 2;
		Solid1(X, Y, M - Gap / 2 - X, WallT, Ht, Kind, true);
		Solid1(M + Gap / 2, Y, X + W - M - Gap / 2, WallT, Ht, Kind, true);
	};
	auto VWall = [&](float X, float Y, float H, float Gap, float Ht, int32 Kind)
	{
		if (Gap <= 0) { Solid1(X, Y, WallT, H, Ht, Kind, true); return; }
		const float M = Y + H / 2;
		Solid1(X, Y, WallT, M - Gap / 2 - Y, Ht, Kind, true);
		Solid1(X, M + Gap / 2, WallT, Y + H - M - Gap / 2, Ht, Kind, true);
	};
	// A building: Doors is any of "nsew"; DoorW is the gap width.
	auto Building = [&](float X, float Y, float W, float H, const TCHAR* Doors, float DoorWidth, float Ht, int32 Kind)
	{
		const FString D(Doors);
		FGLSRect R; R.X = X; R.Y = Y; R.W = W; R.H = H; R.Kind = Kind;
		Buildings.Add(R);
		HWall(X, Y, W, D.Contains(TEXT("n")) ? DoorWidth : 0.f, Ht, Kind);
		HWall(X, Y + H - WallT, W, D.Contains(TEXT("s")) ? DoorWidth : 0.f, Ht, Kind);
		VWall(X, Y, H, D.Contains(TEXT("w")) ? DoorWidth : 0.f, Ht, Kind);
		VWall(X + W - WallT, Y, H, D.Contains(TEXT("e")) ? DoorWidth : 0.f, Ht, Kind);
	};
	auto Cov = [&](float X, float Y, float W, float H, int32 Kind, float Ht) { Solid1(X, Y, W, H, Ht, Kind, false); };
	auto Loot = [this](float X, float Y, const TCHAR* Kind) { LootSpots.Add({FVector2D(X, Y), FName(Kind)}); };
	auto Inside = [this](float X, float Y) { InsideSpots.Add(FVector2D(X, Y)); };
	auto Outside = [this](float X, float Y) { OutsideSpots.Add(FVector2D(X, Y)); };

	// --- Perimeter (HESCO) with gaps at the gates ----------------------------------------------
	const float P = 40.f, PT = 36.f, PH = 90.f;
	Cov(P, P, WW - 2 * P, PT, EGLSCover::Hesco, PH);                          // north (behind the runway)
	Cov(P, WH - P - PT, 2300 - P, PT, EGLSCover::Hesco, PH);                  // south, west of the main gate
	Cov(2500, WH - P - PT, WW - P - 2500, PT, EGLSCover::Hesco, PH);          // south, east of the main gate
	Cov(P, P, PT, 1700 - P, EGLSCover::Hesco, PH);                            // west, north of the breach
	Cov(P, 1860, PT, WH - P - 1860, EGLSCover::Hesco, PH);                    // west, south of the breach
	Cov(WW - P - PT, P, PT, 2800 - P, EGLSCover::Hesco, PH);                  // east, north of the road gap
	Cov(WW - P - PT, 3000, PT, WH - P - 3000, EGLSCover::Hesco, PH);          // east, south of the road gap
	// Watchtowers on the corners.
	for (const FVector2D& T : {FVector2D(120, 400), FVector2D(4620, 400), FVector2D(120, 3420), FVector2D(4620, 3420)})
	{
		Cov(T.X - 35, T.Y - 35, 70, 70, EGLSCover::Tower, 330);
	}

	// --- Apron: parked vehicles in a line (stand-ins for aircraft) and sandbag nests ----------
	for (int32 i = 0; i < 7; ++i)
	{
		const float X = 520 + i * 560;
		if (X > 2200 && X < 2600) continue; // keep the avenue mouth open
		Cov(X, 470 + (i % 2) * 90, 190, 86, EGLSCover::Vehicle, 95);
		Loot(X + 230, 515 + (i % 2) * 90, TEXT("crate"));
	}
	Cov(2180, 640, 90, 36, EGLSCover::Sandbag, 46);
	Cov(2530, 640, 90, 36, EGLSCover::Sandbag, 46);
	Outside(1000, 420); Outside(2400, 560); Outside(3800, 420);

	// --- Hangars: tall walls, wide doors onto the apron, small back doors ---------------------
	const float HangarH = 240.f;
	const FVector2D Hangars[] = {FVector2D(440, 860), FVector2D(1300, 860), FVector2D(2760, 860)};
	for (const FVector2D& H : Hangars)
	{
		const float W = 640, D = 460;
		HWall(H.X, H.Y, W, 260, HangarH, 1);                 // big door to the apron
		HWall(H.X, H.Y + D - WallT, W, 80, HangarH, 1);      // back door
		VWall(H.X, H.Y, D, 0, HangarH, 1);
		VWall(H.X + W - WallT, H.Y, D, 0, HangarH, 1);
		FGLSRect R; R.X = H.X; R.Y = H.Y; R.W = W; R.H = D; R.Kind = 1;
		Buildings.Add(R);
		// Inside: crate stacks for cover and the best loot on the map.
		Cov(H.X + 120, H.Y + 160, 90, 90, EGLSCover::Crates, 80);
		Cov(H.X + W - 210, H.Y + 220, 90, 90, EGLSCover::Crates, 80);
		Loot(H.X + 40, H.Y + D - 45, TEXT("safe"));
		Loot(H.X + W - 40, H.Y + D - 45, TEXT("cabinet"));
		Loot(H.X + 40, H.Y + 50, TEXT("cabinet"));
		Loot(H.X + W / 2 + 60, H.Y + D / 2, TEXT("crate"));
		Inside(H.X + W / 2, H.Y + D / 2 + 60);
	}
	EliteSpots.Add(FVector2D(1300 + 320, 860 + 260));

	// --- Fuel depot east of the hangars --------------------------------------------------------
	for (int32 i = 0; i < 3; ++i) Cov(3560 + i * 300, 960, 200, 90, EGLSCover::Container, 105);
	Cov(3620, 1180, 90, 36, EGLSCover::Barrier, 44);
	Cov(4020, 1180, 90, 36, EGLSCover::Barrier, 44);
	Loot(3520, 1100, TEXT("crate")); Loot(4400, 1100, TEXT("crate"));
	Outside(3900, 1250);

	// --- Tent city (east, between the depot and the cross road) --------------------------------
	for (int32 c = 0; c < 4; ++c)
	{
		for (int32 r = 0; r < 2; ++r)
		{
			const float X = 3300 + c * 340, Y = 1340 + r * 200;
			Cov(X, Y, 200, 120, EGLSCover::Tent, 110);
			Loot(X + 100, Y + 145, TEXT("crate"));
		}
	}
	Outside(3600, 1600); Outside(4300, 1460);

	// --- HQ with courtyard sandbags and a comms tower -----------------------------------------
	Building(1650, 1960, 520, 380, TEXT("ne"), 90, WallH, 0);
	VWall(1650 + 260, 1960, 380, 90, WallH, 0); // two rooms
	Loot(1690, 2300, TEXT("safe"));
	Loot(2130, 2000, TEXT("cabinet"));
	Loot(1690, 2000, TEXT("cabinet"));
	Inside(1780, 2150); Inside(2040, 2150);
	EliteSpots.Add(FVector2D(1780, 2150));
	Cov(2220, 2000, 70, 70, EGLSCover::Tower, 360); // comms mast
	Cov(1700, 1900, 100, 36, EGLSCover::Sandbag, 46);
	Cov(2000, 1900, 100, 36, EGLSCover::Sandbag, 46);
	Outside(1900, 2450);

	// --- Barracks (two columns, three rows; doors on the long sides) --------------------------
	for (int32 c = 0; c < 2; ++c)
	{
		for (int32 r = 0; r < 3; ++r)
		{
			const float X = 240 + c * 640, Y = 2000 + r * 440;
			Building(X, Y, 520, 220, r % 2 ? TEXT("ns") : TEXT("nsw"), 80, WallH, 0);
			Loot(X + 40, Y + 45, TEXT("cabinet"));
			Loot(X + 480, Y + 175, TEXT("cabinet"));
			if ((c + r) % 2 == 0) Inside(X + 260, Y + 110);
		}
	}
	Cov(800, 2270, 36, 120, EGLSCover::Barrier, 44);
	Cov(800, 2710, 36, 120, EGLSCover::Barrier, 44);
	Outside(820, 3200);

	// --- Motor pool: vehicle rows and a garage ------------------------------------------------
	for (int32 r = 0; r < 2; ++r)
	{
		for (int32 c = 0; c < 4; ++c)
		{
			Cov(2700 + c * 240, 2020 + r * 260, 170, 82, EGLSCover::Vehicle, 95);
		}
	}
	Building(3760, 2000, 380, 280, TEXT("ws"), 160, 150, 0);
	Loot(3800, 2045, TEXT("cabinet")); Loot(4100, 2240, TEXT("crate"));
	Loot(2660, 2200, TEXT("crate")); Loot(3300, 2200, TEXT("crate"));
	Inside(3950, 2140);
	Outside(3100, 2160);

	// --- Container yard: a maze for close fights ----------------------------------------------
	const FVector2D Boxes[] = {FVector2D(2700, 2860), FVector2D(3000, 2860), FVector2D(3420, 2860), FVector2D(3840, 2860),
		FVector2D(2850, 3100), FVector2D(3260, 3100), FVector2D(3680, 3100), FVector2D(4100, 3100),
		FVector2D(2700, 3320), FVector2D(3120, 3320), FVector2D(3540, 3320), FVector2D(3960, 3320)};
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(Boxes)); ++i)
	{
		const bool bTurn = i == 3 || i == 6;
		Cov(Boxes[i].X, Boxes[i].Y, bTurn ? 100 : 240, bTurn ? 200 : 100, EGLSCover::Container, 105);
	}
	Loot(3220, 2990, TEXT("crate")); Loot(3640, 3230, TEXT("crate")); Loot(4280, 3250, TEXT("crate"));
	Loot(4360, 2990, TEXT("safe"));
	Outside(3400, 3000); Outside(4300, 3420);

	// --- Main gate checkpoint ------------------------------------------------------------------
	Cov(2160, 3300, 100, 36, EGLSCover::Sandbag, 46);
	Cov(2540, 3300, 100, 36, EGLSCover::Sandbag, 46);
	Cov(2340, 3150, 120, 36, EGLSCover::Barrier, 44);
	Outside(2400, 3000);

	// --- Scattered barriers and crates along the roads (seeded) -------------------------------
	for (int32 i = 0; i < 400 && Cover.Num() < 110; ++i)
	{
		const bool bCrates = Rand() < .4f;
		float W = bCrates ? 50 + Rand() * 40 : 90 + Rand() * 40;
		float H = bCrates ? 50 + Rand() * 40 : 34;
		if (Rand() < .5f) Swap(W, H);
		const float X = 150 + Rand() * (WW - 300), Y = 900 + Rand() * (WH - 1100);
		const float Cx = X + W / 2, Cy = Y + H / 2;
		if (!IsClear(Cx, Cy, FMath::Max(W, H) / 2 + 70)) continue;
		bool bBlocked = false;
		for (const FGLSRect& B : Buildings) if (Cx > B.X - 80 && Cx < B.X + B.W + 80 && Cy > B.Y - 80 && Cy < B.Y + B.H + 80) { bBlocked = true; break; }
		for (const FVector2D& K : Spawns) if (FVector2D::Distance(K, FVector2D(Cx, Cy)) < 200) bBlocked = true;
		for (const FGLSExtractDef& E : ExtractDefs) if (FVector2D::Distance(E.P, FVector2D(Cx, Cy)) < 260) bBlocked = true;
		if (bBlocked) continue;
		Cov(X, Y, W, H, bCrates ? EGLSCover::Crates : EGLSCover::Barrier, bCrates ? 70 + Rand() * 20 : 44);
	}

	EnemySpots = InsideSpots;
	EnemySpots.Append(OutsideSpots);
}

void AGLSLevelBuilder::BuildGeometry()
{
	USceneComponent* Root = GetRootComponent();
	UStaticMesh* Cube = CubeMesh();
	const UGLSArtSettings* Art = GetDefault<UGLSArtSettings>();
	auto Box = [&](float X, float Y, float W, float H, float Z, float Ht, const FLinearColor& Col, bool bCollide)
	{
		return AddPart(this, Root, Cube, FVector((X + W / 2) * S, (Y + H / 2) * S, Z + Ht / 2), FVector(W * S, H * S, Ht), Col, bCollide);
	};

	// Ground, roads, building floors.
	// Desert ground; the runway and roads are pale concrete.
	Box(-200, -200, WW + 400, WH + 400, -20.f, 20.f, FLinearColor(0.2f, 0.14f, 0.08f), true);
	for (const FGLSRect& R : Roads) Box(R.X, R.Y, R.W, R.H, 0.f, 1.f, FLinearColor(0.16f, 0.15f, 0.13f), false);
	// Runway centerline dashes.
	for (float X = 100.f; X < WW - 100.f; X += 260.f) Box(X, 211.f, 130.f, 8.f, 0.f, 1.5f, FLinearColor(0.7f, 0.65f, 0.5f), false);
	UStaticMesh* FloorMesh = PackMesh(Art->BuildingFloor);
	for (const FGLSRect& B : Buildings)
	{
		if (!FloorMesh)
		{
			Box(B.X, B.Y, B.W, B.H, 0.f, 2.f, FLinearColor(0.045f, 0.043f, 0.035f), false);
			continue;
		}
		// Tile the floor so textures keep their scale.
		const float WCm = B.W * S, HCm = B.H * S;
		const int32 NX = FMath::Max(1, FMath::RoundToInt(WCm / Art->FloorTileSize));
		const int32 NY = FMath::Max(1, FMath::RoundToInt(HCm / Art->FloorTileSize));
		for (int32 i = 0; i < NX; ++i)
		{
			for (int32 j = 0; j < NY; ++j)
			{
				const FVector Center(B.X * S + (i + .5f) * WCm / NX, B.Y * S + (j + .5f) * HCm / NY, 0.5f);
				AddFitted(this, Root, FloorMesh, Center, FVector(WCm / NX, HCm / NY, 4.f));
			}
		}
	}

	// Walls and cover. The plan boxes always provide collision (so gameplay matches the browser);
	// when the art pack is installed they are hidden and pack meshes are stretched over them.
	const FLinearColor CoverCol[EGLSCover::Count] = {FLinearColor(0.16f, 0.16f, 0.15f), FLinearColor(0.2f, 0.12f, 0.05f),
		FLinearColor(0.07f, 0.12f, 0.15f), FLinearColor(0.17f, 0.15f, 0.09f), FLinearColor(0.08f, 0.09f, 0.05f),
		FLinearColor(0.2f, 0.17f, 0.1f), FLinearColor(0.1f, 0.1f, 0.1f), FLinearColor(0.22f, 0.18f, 0.11f)};
	const TArray<FString>* CoverLists[EGLSCover::Count] = {&Art->CoverBarrier, &Art->CoverCrates, &Art->CoverContainer, &Art->CoverSandbag,
		&Art->CoverVehicle, &Art->CoverTent, &Art->CoverTower, &Art->CoverHesco};
	int32 Pick = 0;
	for (const FGLSRect& W : Solid)
	{
		++Pick;
		const bool bCover = !W.bWall;
		const int32 CK = FMath::Clamp(W.Kind, 0, EGLSCover::Count - 1);
		UStaticMeshComponent* Col = Box(W.X, W.Y, W.W, W.H, 0.f, W.Ht * S, bCover ? CoverCol[CK] : FLinearColor(0.11f, 0.11f, 0.1f), true);

		if (bCover)
		{
			UStaticMesh* M = PackMesh(*CoverLists[CK], Pick);
			if (!M) continue;
			// Long runs (HESCO lines, barrier rows) are tiled with copies at roughly the mesh's own length.
			const FVector Ext = M->GetBoundingBox().GetSize();
			const float Natural = FMath::Max3(Ext.X, Ext.Y, 50.0);
			const bool bAlongX = W.W >= W.H;
			const float LenCm = (bAlongX ? W.W : W.H) * S;
			const float ThickCm = (bAlongX ? W.H : W.W) * S;
			const int32 N = FMath::Clamp(FMath::RoundToInt(LenCm / Natural), 1, 200);
			bool bAny = false;
			for (int32 i = 0; i < N; ++i)
			{
				const float Along = (i + .5f) * LenCm / N;
				const FVector Center = bAlongX
					? FVector(W.X * S + Along, (W.Y + W.H / 2) * S, 0.f)
					: FVector((W.X + W.W / 2) * S, W.Y * S + Along, 0.f);
				const FVector Size = bAlongX ? FVector(LenCm / N, ThickCm, W.Ht * S) : FVector(ThickCm, LenCm / N, W.Ht * S);
				bAny |= AddFitted(this, Root, N > 1 ? PackMesh(*CoverLists[CK], Pick + i) : M, Center, Size) != nullptr;
			}
			if (bAny) Col->SetVisibility(false);
			continue;
		}

		// Walls: split into pieces about WallSegmentLength long. Hangars use their own wall pieces.
		const TArray<FString>& WallList = (W.Kind == 1 && Art->HangarWalls.Num()) ? Art->HangarWalls : Art->Walls;
		if (!WallList.Num() || !PackMesh(WallList, 0)) continue;
		const bool bAlongX = W.W >= W.H;
		const float LenCm = (bAlongX ? W.W : W.H) * S;
		const float ThickCm = (bAlongX ? W.H : W.W) * S;
		const int32 N = FMath::Max(1, FMath::RoundToInt(LenCm / Art->WallSegmentLength));
		bool bAny = false;
		for (int32 i = 0; i < N; ++i)
		{
			const float Along = (i + .5f) * LenCm / N;
			const FVector Center = bAlongX
				? FVector(W.X * S + Along, (W.Y + W.H / 2) * S, 0.f)
				: FVector((W.X + W.W / 2) * S, W.Y * S + Along, 0.f);
			const FVector Size = bAlongX ? FVector(LenCm / N, ThickCm, W.Ht * S) : FVector(ThickCm, LenCm / N, W.Ht * S);
			bAny |= AddFitted(this, Root, PackMesh(WallList, Pick + i), Center, Size) != nullptr;
		}
		if (bAny) Col->SetVisibility(false);
	}

	// Set dressing in open ground: purely visual, placed only where the plan is clear.
	if (Art->Dressing.Num())
	{
		FRandomStream R(4242);
		int32 Placed = 0;
		for (int32 i = 0; i < 400 && Placed < 40; ++i)
		{
			const float X = R.FRandRange(60.f, WW - 60.f), Y = R.FRandRange(60.f, WH - 60.f);
			if (!IsClear(X, Y, 45.f)) continue;
			bool bInBuilding = false;
			for (const FGLSRect& B : Buildings) if (X > B.X && X < B.X + B.W && Y > B.Y && Y < B.Y + B.H) { bInBuilding = true; break; }
			if (bInBuilding) continue;
			if (UStaticMesh* M = PackMesh(Art->Dressing, R.RandRange(0, 1000)))
			{
				// Dressing keeps its authored size.
				const FVector Ext = M->GetBoundingBox().GetSize();
				if (AddFitted(this, Root, M, ToWorld(X, Y), Ext, R.FRandRange(0.f, 360.f))) ++Placed;
			}
		}
	}

	// Map boundary.
	const float T = 30.f, Ht = 400.f;
	Box(-T, -T, WW + 2 * T, T, 0.f, Ht, FLinearColor(0.05f, 0.05f, 0.05f), true);
	Box(-T, WH, WW + 2 * T, T, 0.f, Ht, FLinearColor(0.05f, 0.05f, 0.05f), true);
	Box(-T, 0, T, WH, 0.f, Ht, FLinearColor(0.05f, 0.05f, 0.05f), true);
	Box(WW, 0, T, WH, 0.f, Ht, FLinearColor(0.05f, 0.05f, 0.05f), true);
}

void AGLSLevelBuilder::BuildLighting()
{
	USceneComponent* Root = GetRootComponent();

	// Low dusk sun.
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	// Late-afternoon desert sun.
	Sun->SetWorldRotation(FRotator(-32.f, 35.f, 0.f));
	Sun->SetIntensity(8.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.86f, 0.7f));
	Sun->SetAtmosphereSunLight(true);
	Sun->RegisterComponent();
	AddInstanceComponent(Sun);

	USkyAtmosphereComponent* Sky = NewObject<USkyAtmosphereComponent>(this);
	Sky->SetupAttachment(Root);
	Sky->RegisterComponent();
	AddInstanceComponent(Sky);

	USkyLightComponent* SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetupAttachment(Root);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(0.6f);
	SkyLight->RegisterComponent();
	AddInstanceComponent(SkyLight);
	SkyLight->RecaptureSky();

	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.012f);
	Fog->SetFogHeightFalloff(0.25f);
	Fog->RegisterComponent();
	AddInstanceComponent(Fog);
}
