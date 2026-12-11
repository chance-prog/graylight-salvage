#include "GLSExtractZone.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GLSData.h"

AGLSExtractZone::AGLSExtractZone()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

void AGLSExtractZone::Setup(const FString& InName, float InRadiusPlan)
{
	using namespace GLS;
	ZoneName = InName;
	RadiusCm = InRadiusPlan * S;
	const FLinearColor Teal = FLinearColor::FromSRGBColor(FColor(0x4d, 0xe0, 0xc2));

	AddPart(this, GetRootComponent(), CylinderMesh(), FVector(0, 0, 1.5f), FVector(RadiusCm * 2, RadiusCm * 2, 3.f), Teal * 0.25f);
	AddPart(this, GetRootComponent(), CylinderMesh(), FVector(0, 0, 2.f), FVector(RadiusCm * 2 - 40.f, RadiusCm * 2 - 40.f, 3.2f), FLinearColor(0.01f, 0.03f, 0.025f));
	AddPart(this, GetRootComponent(), CylinderMesh(), FVector(0, 0, 1500.f), FVector(28.f, 28.f, 3000.f), Teal);

	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetMobility(EComponentMobility::Movable);
	L->SetupAttachment(GetRootComponent());
	L->SetRelativeLocation(FVector(0, 0, 80.f));
	L->SetLightColor(Teal);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(400.f);
	L->SetAttenuationRadius(RadiusCm * 4.f);
	L->RegisterComponent();
	AddInstanceComponent(L);
}

bool AGLSExtractZone::Contains(const FVector& WorldLoc) const
{
	return FVector::Dist2D(WorldLoc, GetActorLocation()) < RadiusCm;
}
