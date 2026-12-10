#include "GLSGameInstance.h"

#include "GLSData.h"
#include "GLSSaveGame.h"
#include "Kismet/GameplayStatics.h"

const FString UGLSGameInstance::SlotName = TEXT("gls-save");

void UGLSGameInstance::Init()
{
	Super::Init();
	GetSave();
}

UGLSSaveGame* UGLSGameInstance::GetSave()
{
	if (!Save)
	{
		if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			Save = Cast<UGLSSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
		}
		if (!Save)
		{
			ResetProgress();
		}
		// Drop ids from older versions that no longer exist.
		Save->Stash.RemoveAll([](FName Id) { return GLS::Item(Id) == nullptr; });
	}
	return Save;
}

void UGLSGameInstance::Persist()
{
	if (Save)
	{
		UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	}
}

void UGLSGameInstance::ResetProgress()
{
	Save = Cast<UGLSSaveGame>(UGameplayStatics::CreateSaveGameObject(UGLSSaveGame::StaticClass()));
	Save->Stash = {TEXT("band"), TEXT("band")};
	Persist();
}
