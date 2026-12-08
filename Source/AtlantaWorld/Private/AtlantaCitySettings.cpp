#include "AtlantaCitySettings.h"

#include "Materials/MaterialInterface.h"

UAtlantaCitySettings::UAtlantaCitySettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Atlanta City");

	GeneratedCityMaps.Add(TEXT("/Engine/Maps/Entry"));
	SurfaceMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Atlanta/Materials/M_AtlantaSurface.M_AtlantaSurface")));
	StartTimeOfDay = 17.5f;
	DayLengthMinutes = 48.f;

	FAtlantaCriminalContractDefinition StarterContract;
	StarterContract.ContractId = TEXT("eastside_delivery_01");
	StarterContract.ContrabandItemId = TEXT("sealed_crate");
	StarterContract.DisplayName = FText::FromString(TEXT("Eastside sealed case"));
	CriminalContracts.Add(StarterContract);
}
