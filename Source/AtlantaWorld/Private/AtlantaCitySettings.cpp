#include "AtlantaCitySettings.h"

#include "Materials/MaterialInterface.h"

UAtlantaCitySettings::UAtlantaCitySettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Atlanta City");

	GeneratedCityMaps.Add(TEXT("/Engine/Maps/Entry"));
	SurfaceMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Atlanta/Materials/M_AtlantaSurface.M_AtlantaSurface")));
	SunRotation = FRotator(-32.f, 128.f, 0.f);
}
