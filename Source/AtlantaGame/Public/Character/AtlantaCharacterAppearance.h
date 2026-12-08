#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

/** Body setup shared by every human in the game: the player character and ambient pedestrians. */
namespace AtlantaCharacterAppearance
{
	/**
	 * Puts the first installed mannequin from UAtlantaGameSettings::CharacterMeshes on Mesh, with
	 * the first animation class from CharacterAnimClasses that loads. Returns false, and leaves
	 * Mesh untouched, when none of the configured meshes is installed (see BUILD.md); callers then
	 * keep their primitive stand-in body.
	 */
	ATLANTAGAME_API bool TryApplyMannequin(USkeletalMeshComponent* Mesh);
}
