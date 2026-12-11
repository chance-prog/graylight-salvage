#include "GLSData.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "GLSArtSettings.h"

namespace GLS
{
	const TArray<FItemDef>& Items()
	{
		//                    id                name                         rar  value heal  time ammo  gun
		static const TArray<FItemDef> A = {
			{TEXT("tape"),   TEXT("Duct tape"),        0,   30,  0, 0.f,  0, false},
			{TEXT("wire"),   TEXT("Copper wire"),      0,   45,  0, 0.f,  0, false},
			{TEXT("bolts"),  TEXT("Box of bolts"),     0,   35,  0, 0.f,  0, false},
			{TEXT("batt"),   TEXT("Battery cell"),     1,   95,  0, 0.f,  0, false},
			{TEXT("fuel"),   TEXT("Fuel canister"),    1,  130,  0, 0.f,  0, false},
			{TEXT("filt"),   TEXT("Filter cartridge"), 1,  115,  0, 0.f,  0, false},
			{TEXT("light"),  TEXT("Weapon light"),     1,  180,  0, 0.f,  0, false}, // gun attachments, see IsAttachment
			{TEXT("optic"),  TEXT("Red dot sight"),    2,  300,  0, 0.f,  0, false},
			{TEXT("supp"),   TEXT("Suppressor"),       2,  360,  0, 0.f,  0, false},
			{TEXT("drum"),   TEXT("Drum magazine"),    2,  340,  0, 0.f,  0, false},
			{TEXT("board"),  TEXT("Circuit board"),    2,  210,  0, 0.f,  0, false},
			{TEXT("radio"),  TEXT("Field radio"),      2,  320,  0, 0.f,  0, false},
			{TEXT("scope"),  TEXT("Optical scope"),    2,  380,  0, 0.f,  0, false},
			{TEXT("drive"),  TEXT("Encrypted drive"),  3,  620,  0, 0.f,  0, false},
			{TEXT("watch"),  TEXT("Gold watch"),       3,  700,  0, 0.f,  0, false},
			{TEXT("gpu"),    TEXT("Graphics card"),    3,  950,  0, 0.f,  0, false},
			{TEXT("card"),   TEXT("Lab keycard"),      4, 1600,  0, 0.f,  0, false},
			{TEXT("core"),   TEXT("Reactor core"),     4, 2400,  0, 0.f,  0, false},
			{TEXT("band"),   TEXT("Bandage"),          0,   40, 25, 1.2f, 0, false},
			{TEXT("kit"),    TEXT("Medkit"),           1,  150, 65, 2.4f, 0, false},
			{TEXT("ammo"),   TEXT("Ammo box"),         0,    0,  0, 0.f, 45, false},
			{TEXT("smg"),    TEXT("Vex SMG"),          1,  900,  0, 0.f,  0, true},
			{TEXT("rifle"),  TEXT("Kestrel rifle"),    2, 2000,  0, 0.f,  0, true},
			{TEXT("dmr"),    TEXT("Longreach DMR"),    3, 3200,  0, 0.f,  0, true},
		};
		return A;
	}

	const FItemDef* Item(FName Id)
	{
		for (const FItemDef& D : Items())
		{
			if (D.Id == Id) return &D;
		}
		return nullptr;
	}

	const FGunDef* Gun(FName Id)
	{
		//                   id               name                  dmg  rate  auto   mag spread reload range len kick  zoom
		static const TArray<FGunDef> G = {
			{TEXT("pistol"), TEXT("P9 pistol"),     24.f, 4.5f, false, 12, .035f, 1.2f,  720.f, 12.f, .025f, 60.f},
			{TEXT("smg"),    TEXT("Vex SMG"),       15.f, 12.f, true,  32, .07f,  1.8f,  620.f, 18.f, .012f, 58.f},
			{TEXT("rifle"),  TEXT("Kestrel rifle"), 30.f, 7.5f, true,  30, .035f, 2.2f,  900.f, 26.f, .016f, 50.f},
			{TEXT("dmr"),    TEXT("Longreach DMR"), 85.f, 1.6f, false, 10, .006f, 2.6f, 1400.f, 32.f, .05f,  28.f},
		};
		for (const FGunDef& D : G)
		{
			if (D.Id == Id) return &D;
		}
		return &G[0];
	}

	const TArray<FShopEntry>& Shop()
	{
		static const TArray<FShopEntry> A = {
			{TEXT("band"),  80,   TEXT("Heals 25")},
			{TEXT("kit"),   300,  TEXT("Heals 65")},
			{TEXT("smg"),   1500, TEXT("Fast, sprays at range")},
			{TEXT("rifle"), 3600, TEXT("Accurate full-auto")},
			{TEXT("dmr"),   5200, TEXT("85 damage, zoom scope")},
		};
		return A;
	}

	FLinearColor RarityColor(int32 Rarity)
	{
		static const FColor C[5] = {FColor(0xa9, 0xae, 0xa3), FColor(0x6f, 0xd1, 0x6a), FColor(0x4f, 0xa8, 0xff),
			FColor(0xc0, 0x7b, 0xff), FColor(0xff, 0xc9, 0x40)};
		return FLinearColor::FromSRGBColor(C[FMath::Clamp(Rarity, 0, 4)]);
	}

	TArray<FName> Roll(FName Table)
	{
		struct FTable { int32 Min; int32 Max; float W[5]; TArray<FName> Extra; };
		static const FTable Crate = {1, 3, {55.f, 30.f, 11.f, 3.5f, .5f}, {TEXT("ammo"), TEXT("band")}};
		static const FTable Cabinet = {1, 4, {35.f, 35.f, 20.f, 8.f, 2.f}, {TEXT("ammo"), TEXT("kit"), TEXT("band")}};
		static const FTable Safe = {2, 4, {0.f, 20.f, 40.f, 28.f, 12.f}, {}};
		const FTable& T = Table == TEXT("safe") ? Safe : Table == TEXT("cabinet") ? Cabinet : Crate;

		TArray<FName> Out;
		const int32 N = FMath::RandRange(T.Min, T.Max);
		for (int32 i = 0; i < N; ++i)
		{
			if (T.Extra.Num() && FMath::FRand() < .25f)
			{
				Out.Add(T.Extra[FMath::RandRange(0, T.Extra.Num() - 1)]);
				continue;
			}
			float Total = 0.f;
			for (float W : T.W) Total += W;
			float X = FMath::FRand() * Total;
			int32 R = 0;
			while (R < 4 && X > T.W[R]) { X -= T.W[R]; ++R; }

			TArray<FName> Pool;
			for (const FItemDef& D : Items())
			{
				if (D.Rarity == R && !D.Heal && !D.Ammo && !D.bGun) Pool.Add(D.Id);
			}
			if (Pool.Num()) Out.Add(Pool[FMath::RandRange(0, Pool.Num() - 1)]);
		}
		return Out;
	}

	bool IsAttachment(FName Id)
	{
		return Id == TEXT("light") || Id == TEXT("optic") || Id == TEXT("supp") || Id == TEXT("drum");
	}

	int32 ValueOf(const TArray<FName>& Ids)
	{
		int32 V = 0;
		for (FName Id : Ids)
		{
			if (const FItemDef* D = Item(Id)) V += D->Value;
		}
		return V;
	}

	FString Fmt(int32 Credits)
	{
		return FText::AsNumber(Credits).ToString();
	}

	FString FmtTime(float Seconds)
	{
		const int32 T = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), T / 60, T % 60);
	}

	UStaticMesh* CubeMesh() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")); }
	UStaticMesh* SphereMesh() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")); }
	UStaticMesh* CylinderMesh() { return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")); }

	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& RelLoc,
		const FVector& SizeCm, const FLinearColor& Color, bool bCollide, const FRotator& RelRot)
	{
		static UMaterialInterface* Base = nullptr;
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			if (Base) Base->AddToRoot();
		}

		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
		C->SetRelativeLocationAndRotation(RelLoc, RelRot);
		C->SetRelativeScale3D(SizeCm / 100.f);
		if (bCollide)
		{
			C->SetCollisionProfileName(TEXT("BlockAll"));
		}
		else
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		C->SetCanEverAffectNavigation(false);
		if (Base)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, C);
			M->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, M);
		}
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		return C;
	}

	UStaticMesh* PackMesh(const FString& Path)
	{
		if (Path.IsEmpty() || !GetDefault<UGLSArtSettings>()->bUseArtPack) return nullptr;
		return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UStaticMesh* PackMesh(const TArray<FString>& Paths, int32 Pick)
	{
		if (!Paths.Num()) return nullptr;
		return PackMesh(Paths[FMath::Abs(Pick) % Paths.Num()]);
	}

	UStaticMeshComponent* AddFitted(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& BottomCenter,
		const FVector& SizeCm, float YawDeg)
	{
		if (!Mesh) return nullptr;
		const FBox B = Mesh->GetBoundingBox();
		FVector Ext = B.GetSize();
		Ext.X = FMath::Max(Ext.X, 1.0);
		Ext.Y = FMath::Max(Ext.Y, 1.0);
		Ext.Z = FMath::Max(Ext.Z, 1.0);

		// Line the mesh's long side up with the box's long side.
		const bool bBoxLongX = SizeCm.X >= SizeCm.Y;
		const bool bMeshLongX = Ext.X >= Ext.Y;
		float Yaw = YawDeg;
		FVector Scale;
		if (bBoxLongX != bMeshLongX)
		{
			Yaw += 90.f;
			Scale = FVector(SizeCm.Y / Ext.X, SizeCm.X / Ext.Y, SizeCm.Z / Ext.Z);
		}
		else
		{
			Scale = FVector(SizeCm.X / Ext.X, SizeCm.Y / Ext.Y, SizeCm.Z / Ext.Z);
		}

		// Put the scaled bounds' floor center on BottomCenter.
		const FRotator Rot(0.f, Yaw, 0.f);
		const FVector Pivot(B.GetCenter().X, B.GetCenter().Y, B.Min.Z);
		const FVector Loc = BottomCenter - Rot.RotateVector(Pivot * Scale);

		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		return C;
	}
}
