#include "GLSWeaponArt.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

float GLSAttachGunParts(AActor* Owner, USkeletalMeshComponent* GunMesh, FName GunId, TFunctionRef<bool(FName)> Has,
	TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
{
	for (UStaticMeshComponent* C : Parts)
	{
		if (C) C->DestroyComponent();
	}
	Parts.Reset();
	float AdsLift = 0.f;
	if (!Owner || !GunMesh) return 0.f;

	GetDefault<UGLSWeaponArt>()->ForEachPart(GunId, Has, [&](const FGLSGunPart& P)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *P.Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!M)
		{
			UE_LOG(LogTemp, Warning, TEXT("GLS gun part failed to load: %s"), *P.Mesh);
			return;
		}
		if (!P.Socket.IsNone() && !GunMesh->DoesSocketExist(P.Socket))
		{
			UE_LOG(LogTemp, Warning, TEXT("GLS gun part %s: socket %s missing on %s"), *P.Mesh, *P.Socket.ToString(),
				*GetNameSafe(GunMesh->GetSkeletalMeshAsset()));
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
		C->SetStaticMesh(M);
		C->SetupAttachment(GunMesh, P.Socket);
		C->SetRelativeLocationAndRotation(P.Offset, P.Rotation);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(GunMesh->CastShadow);
		C->SetOnlyOwnerSee(GunMesh->bOnlyOwnerSee);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		Parts.Add(C);
		AdsLift += P.AdsLift;
	});
	return AdsLift;
}
