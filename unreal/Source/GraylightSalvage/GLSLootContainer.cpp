#include "GLSLootContainer.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GLSArtSettings.h"
#include "GLSData.h"

AGLSLootContainer::AGLSLootContainer()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void AGLSLootContainer::Setup(FName InKind, const TArray<FName>& InItems, bool bAlreadyOpen)
{
	Kind = InKind;
	Items = InItems;
	bOpened = bAlreadyOpen;
	Revealed = bAlreadyOpen ? Items.Num() : 0;

	using namespace GLS;
	struct FDim { FName K; float X, Y, Z; FLinearColor C; };
	static const FDim Dims[] = {
		{TEXT("crate"),   26, 26, 26, FLinearColor(0.19f, 0.13f, 0.05f)},
		{TEXT("cabinet"), 30, 20, 44, FLinearColor(0.09f, 0.12f, 0.15f)},
		{TEXT("safe"),    30, 30, 34, FLinearColor(0.025f, 0.03f, 0.035f)},
		{TEXT("pile"),    16, 16, 10, FLinearColor(0.11f, 0.09f, 0.05f)},
	};
	for (const FDim& D : Dims)
	{
		if (D.K != Kind) continue;
		FVector Size(D.X * S, D.Y * S, D.Z * S);
		const bool bSolid = Kind != TEXT("pile");

		// Art-pack version: the cube stays as the collision box, hidden under the pack mesh.
		const UGLSArtSettings* Art = GetDefault<UGLSArtSettings>();
		const FString& Path = Kind == TEXT("crate") ? Art->Crate : Kind == TEXT("cabinet") ? Art->Cabinet : Kind == TEXT("safe") ? Art->Safe : Art->Pile;
		const FString& TopPath = Kind == TEXT("crate") ? Art->CrateTop : Kind == TEXT("safe") ? Art->SafeTop : FString();
		UStaticMesh* BaseMesh = PackMesh(Path);
		if (BaseMesh)
		{
			// Keep the mesh's real proportions. Real size when it's a sensible container size;
			// tiny props (ammo cases, cartridge boxes) are scaled up evenly to the plan's box.
			const FVector Ext = BaseMesh->GetBoundingBox().GetSize().ComponentMax(FVector(1.0));
			if (Ext.GetMax() >= 50.0) Size = Ext;
			else Size = Ext * FMath::Min3(Size.X / Ext.X, Size.Y / Ext.Y, Size.Z / Ext.Z);
		}
		UStaticMeshComponent* Box = AddPart(this, GetRootComponent(), CubeMesh(), FVector(0, 0, Size.Z / 2), Size, D.C, bSolid);
		if (UStaticMeshComponent* Base = AddFitted(this, GetRootComponent(), BaseMesh, FVector::ZeroVector, Size))
		{
			Box->SetVisibility(false);
			if (UStaticMesh* Top = PackMesh(TopPath))
			{
				// Lids are authored in place over their base, so they share its transform.
				UStaticMeshComponent* Lid = NewObject<UStaticMeshComponent>(this);
				Lid->SetMobility(EComponentMobility::Movable);
				Lid->SetStaticMesh(Top);
				Lid->SetupAttachment(GetRootComponent());
				Lid->SetRelativeTransform(Base->GetRelativeTransform());
				Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Lid->RegisterComponent();
				AddInstanceComponent(Lid);
			}
			break;
		}
		if (Kind == TEXT("crate"))
		{
			// Lid band so crates read as crates.
			AddPart(this, GetRootComponent(), CubeMesh(), FVector(0, 0, Size.Z * 0.82f), Size + FVector(1.5f, 1.5f, -Size.Z * 0.85f), FLinearColor(0.08f, 0.06f, 0.02f));
		}
		else if (Kind == TEXT("safe"))
		{
			// Door handle.
			AddPart(this, GetRootComponent(), CubeMesh(), FVector(Size.X / 2 + 1.f, 0, Size.Z * 0.55f), FVector(2.5f, 15.f, 15.f), FLinearColor(0.35f, 0.38f, 0.4f));
		}
	}
	// "body" has no mesh of its own: the fallen scavenger is the visual.
}

FString AGLSLootContainer::DisplayName() const
{
	if (Kind == TEXT("crate")) return TEXT("Supply crate");
	if (Kind == TEXT("cabinet")) return TEXT("Cabinet");
	if (Kind == TEXT("safe")) return TEXT("Safe");
	if (Kind == TEXT("body")) return TEXT("Scavenger");
	return TEXT("Dropped gear");
}
