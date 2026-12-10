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
	Seed = 7331;
	Spawns = {FVector2D(150, 150), FVector2D(2450, 150), FVector2D(150, 1850), FVector2D(2450, 1850)};
	ExtractDefs = {{FVector2D(1300, 80), TEXT("North gate")}, {FVector2D(2520, 1000), TEXT("Rail yard")}, {FVector2D(1300, 1920), TEXT("Culvert")}, {FVector2D(80, 1000), TEXT("West road")}};
	Roads = {{0, 640, WW, 80}, {740, 0, 70, WH}, {0, 1330, WW, 70}};

	auto Add = [this](float X, float Y, float W, float H) { FGLSRect R; R.X = X; R.Y = Y; R.W = W; R.H = H; R.Ht = WallH; Solid.Add(R); };
	auto HS = [&](float X, float Y, float W, bool bDoor)
	{
		if (!bDoor) { Add(X, Y, W, WallT); return; }
		const float M = X + W / 2;
		Add(X, Y, M - DoorW / 2 - X, WallT);
		Add(M + DoorW / 2, Y, X + W - M - DoorW / 2, WallT);
	};
	auto VS = [&](float X, float Y, float H, bool bDoor)
	{
		if (!bDoor) { Add(X, Y, WallT, H); return; }
		const float M = Y + H / 2;
		Add(X, Y, WallT, M - DoorW / 2 - Y);
		Add(X, M + DoorW / 2, WallT, Y + H - M - DoorW / 2);
	};

	struct FB { float X, Y, W, H; const TCHAR* Doors; };
	const FB Bld[] = {{260, 240, 420, 300, TEXT("se")}, {900, 180, 360, 260, TEXT("ws")}, {1600, 220, 520, 340, TEXT("sw")},
		{300, 900, 340, 380, TEXT("ne")}, {1000, 800, 560, 420, TEXT("nsew")}, {1850, 900, 380, 300, TEXT("wn")},
		{300, 1500, 400, 300, TEXT("ne")}, {1200, 1450, 380, 330, TEXT("nw")}, {1900, 1450, 420, 340, TEXT("ws")}};
	for (const FB& B : Bld)
	{
		const FString D(B.Doors);
		FGLSRect R; R.X = B.X; R.Y = B.Y; R.W = B.W; R.H = B.H;
		Buildings.Add(R);
		HS(B.X, B.Y, B.W, D.Contains(TEXT("n")));
		HS(B.X, B.Y + B.H - WallT, B.W, D.Contains(TEXT("s")));
		VS(B.X, B.Y, B.H, D.Contains(TEXT("w")));
		VS(B.X + B.W - WallT, B.Y, B.H, D.Contains(TEXT("e")));
	}
	VS(1180, 800, 420, true);
	VS(1780, 220, 340, true);

	TArray<FVector2D> Keep = Spawns;
	for (const FGLSExtractDef& E : ExtractDefs) Keep.Add(E.P);
	auto Overlaps = [](float X, float Y, float W, float H, float M, const TArray<FGLSRect>& L)
	{
		for (const FGLSRect& B : L)
		{
			if (X < B.X + B.W + M && X + W > B.X - M && Y < B.Y + B.H + M && Y + H > B.Y - M) return true;
		}
		return false;
	};

	for (int32 i = 0; i < 600 && Cover.Num() < 46; ++i)
	{
		const bool bBig = Rand() < .3f;
		float W = bBig ? 110 + Rand() * 60 : 34 + Rand() * 40;
		float H = bBig ? 44 + Rand() * 14 : 34 + Rand() * 30;
		if (Rand() < .5f) Swap(W, H);
		const float X = Rand() * WW, Y = Rand() * WH;
		bool bNearKeep = false;
		for (const FVector2D& P : Keep)
		{
			if (FMath::Sqrt(FMath::Square(P.X - X - W / 2) + FMath::Square(P.Y - Y - H / 2)) < 180) { bNearKeep = true; break; }
		}
		if (X > 40 && Y > 40 && X + W < WW - 40 && Y + H < WH - 40 && !Overlaps(X, Y, W, H, 60, Buildings) && !Overlaps(X, Y, W, H, 55, Cover) && !bNearKeep)
		{
			FGLSRect C; C.X = X; C.Y = Y; C.W = W; C.H = H;
			C.Kind = FMath::FloorToInt(Rand() * 4);
			C.Ht = bBig ? 70 + Rand() * 20 : 60 + Rand() * 26;
			Cover.Add(C);
		}
	}
	Solid.Append(Cover);

	for (const FGLSRect& B : Buildings)
	{
		LootSpots.Add({FVector2D(B.X + 34, B.Y + 34), TEXT("cabinet")});
		LootSpots.Add({FVector2D(B.X + B.W - 34, B.Y + B.H - 34), TEXT("cabinet")});
		if (B.W > 380) LootSpots.Add({FVector2D(B.X + B.W - 34, B.Y + 34), TEXT("crate")});
		const float Off = B.X == 1000 ? 60.f : B.X == 1600 ? 80.f : 0.f;
		EnemySpots.Add(FVector2D(B.X + B.W / 2 + Off, B.Y + B.H / 2));
	}
	LootSpots.Add({FVector2D(1640, 510), TEXT("safe")});
	LootSpots.Add({FVector2D(1040, 1180), TEXT("safe")});
	for (const FGLSRect& C : Cover)
	{
		if (LootSpots.Num() > 42) break;
		const float X = C.X - 24, Y = C.Y + C.H / 2;
		if (IsClear(X, Y, 16)) LootSpots.Add({FVector2D(X, Y), TEXT("crate")});
	}
	for (int32 i = 0; i < 300 && EnemySpots.Num() < 40; ++i)
	{
		const float X = Rand() * WW, Y = Rand() * WH;
		if (IsClear(X, Y, 30)) EnemySpots.Add(FVector2D(X, Y));
	}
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
	Box(-200, -200, WW + 400, WH + 400, -20.f, 20.f, FLinearColor(0.022f, 0.026f, 0.018f), true);
	for (const FGLSRect& R : Roads) Box(R.X, R.Y, R.W, R.H, 0.f, 1.f, FLinearColor(0.03f, 0.03f, 0.03f), false);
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
	const FLinearColor CoverCol[4] = {FLinearColor(0.16f, 0.16f, 0.15f), FLinearColor(0.2f, 0.12f, 0.05f),
		FLinearColor(0.07f, 0.12f, 0.15f), FLinearColor(0.17f, 0.15f, 0.09f)};
	const TArray<FString>* CoverLists[4] = {&Art->CoverBarrier, &Art->CoverCrates, &Art->CoverContainer, &Art->CoverSandbag};
	int32 Pick = 0;
	for (const FGLSRect& W : Solid)
	{
		++Pick;
		const bool bCover = W.Ht < WallH;
		UStaticMeshComponent* Col = Box(W.X, W.Y, W.W, W.H, 0.f, W.Ht * S, bCover ? CoverCol[W.Kind % 4] : FLinearColor(0.11f, 0.11f, 0.1f), true);

		if (bCover)
		{
			UStaticMesh* M = PackMesh(*CoverLists[W.Kind % 4], Pick);
			if (M && AddFitted(this, Root, M, FVector((W.X + W.W / 2) * S, (W.Y + W.H / 2) * S, 0.f), FVector(W.W * S, W.H * S, W.Ht * S)))
			{
				Col->SetVisibility(false);
			}
			continue;
		}

		// Walls: split into pieces about WallSegmentLength long.
		if (!Art->Walls.Num() || !PackMesh(Art->Walls, 0)) continue;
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
			bAny |= AddFitted(this, Root, PackMesh(Art->Walls, Pick + i), Center, Size) != nullptr;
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
	Sun->SetWorldRotation(FRotator(-10.f, 35.f, 0.f));
	Sun->SetIntensity(2.5f);
	Sun->SetLightColor(FLinearColor(1.f, 0.72f, 0.5f));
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
	Fog->SetFogDensity(0.035f);
	Fog->SetFogHeightFalloff(0.25f);
	Fog->RegisterComponent();
	AddInstanceComponent(Fog);
}
