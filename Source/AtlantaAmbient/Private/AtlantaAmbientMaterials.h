#pragma once

#include "CoreMinimal.h"
#include "AtlantaSurfaces.h"

class UMaterialInterface;

namespace AtlantaAmbientMaterials
{
	/**
	 * The generated city's shared material for Surface, so twenty cars do not create twenty sets of
	 * materials and their headlights follow the city's day/night blend. Falls back to a material
	 * owned by Owner when the city has none (no visuals built yet on this machine).
	 */
	UMaterialInterface* FindSurfaceMaterial(UObject* Owner, EAtlantaSurface Surface);
}
