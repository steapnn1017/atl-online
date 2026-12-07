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
}
