#include "AtlantaGameSettings.h"

#include "GameFramework/HUD.h"

UAtlantaGameSettings::UAtlantaGameSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Atlanta Game");

	HUDClass = TSoftClassPtr<AHUD>(FSoftObjectPath(TEXT("/Script/AtlantaUI.AtlantaHUD")));

	// Third Person content pack, current layout first, then the older one.
	CharacterMeshes.Add(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	CharacterMeshes.Add(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny")));

	CharacterAnimClasses.Add(FSoftClassPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));
	CharacterAnimClasses.Add(FSoftClassPath(TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C")));
}
