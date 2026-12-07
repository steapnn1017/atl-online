#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "AtlantaGameSettings.generated.h"

class AHUD;

/** Project Settings > Game > Atlanta Game. Stored in Config/DefaultGame.ini. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Atlanta Game"))
class ATLANTAGAME_API UAtlantaGameSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UAtlantaGameSettings();

	/**
	 * HUD given to every player. Referenced by path because it lives in the AtlantaUI module,
	 * which depends on this module and not the other way round.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "UI")
	TSoftClassPtr<AHUD> HUDClass;

	/**
	 * Skeletal meshes for the player character, tried in order; the first one that loads is used.
	 * The defaults are the mannequins of the Third Person content pack (see BUILD.md). With none
	 * available the character shows a simple primitive body instead.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Character", meta = (AllowedClasses = "/Script/Engine.SkeletalMesh"))
	TArray<FSoftObjectPath> CharacterMeshes;

	/** Animation blueprints for that mesh, tried in order (generated classes, ending in _C). */
	UPROPERTY(Config, EditAnywhere, Category = "Character", meta = (MetaClass = "/Script/Engine.AnimInstance"))
	TArray<FSoftClassPath> CharacterAnimClasses;
};
