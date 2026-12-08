#include "Character/AtlantaCharacterAppearance.h"

#include "AtlantaGameSettings.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

bool AtlantaCharacterAppearance::TryApplyMannequin(USkeletalMeshComponent* Mesh)
{
	if (!Mesh)
	{
		return false;
	}

	const UAtlantaGameSettings* Settings = GetDefault<UAtlantaGameSettings>();

	USkeletalMesh* BodyMesh = nullptr;
	for (const FSoftObjectPath& MeshPath : Settings->CharacterMeshes)
	{
		// Quiet: a missing content pack is an expected setup, reported once by the caller.
		BodyMesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (BodyMesh)
		{
			break;
		}
	}

	if (!BodyMesh)
	{
		return false;
	}

	Mesh->SetSkeletalMeshAsset(BodyMesh);
	for (const FSoftClassPath& AnimPath : Settings->CharacterAnimClasses)
	{
		if (UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, *AnimPath.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Mesh->SetAnimInstanceClass(AnimClass);
			break;
		}
	}
	return true;
}
