#include "AtlantaAmbientMaterials.h"

#include "AtlantaCityActor.h"
#include "AtlantaCitySubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

UMaterialInterface* AtlantaAmbientMaterials::FindSurfaceMaterial(UObject* Owner, EAtlantaSurface Surface)
{
	if (const UAtlantaCitySubsystem* CitySubsystem = UAtlantaCitySubsystem::Get(Owner))
	{
		if (AAtlantaCityActor* CityActor = CitySubsystem->GetCityActor())
		{
			if (UMaterialInstanceDynamic* Shared = CityActor->FindOrCreateSurfaceMaterial(Surface))
			{
				return Shared;
			}
		}
	}
	return AtlantaSurfaces::CreateMaterial(AtlantaSurfaces::LoadBaseMaterial(), Owner, Surface);
}
