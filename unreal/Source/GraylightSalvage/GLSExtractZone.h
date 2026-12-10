#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GLSExtractZone.generated.h"

/** An open exit: a teal disc, a tall beam you can see across the map, and a light. */
UCLASS()
class GRAYLIGHTSALVAGE_API AGLSExtractZone : public AActor
{
	GENERATED_BODY()

public:
	AGLSExtractZone();

	void Setup(const FString& InName, float InRadiusPlan);
	bool Contains(const FVector& WorldLoc) const;

	FString ZoneName;
	float RadiusCm = 0.f;
};
