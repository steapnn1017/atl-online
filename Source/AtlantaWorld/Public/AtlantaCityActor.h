#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AtlantaSurfaces.h"
#include "AtlantaWorldClock.h"
#include "AtlantaCityActor.generated.h"

class UMaterialInstanceDynamic;
class USpotLightComponent;
class UStaticMesh;

/** How a generated piece collides. */
enum class EAtlantaCollision : uint8
{
	/** Visual only. Skipped entirely on dedicated servers. */
	None,
	/** Blocks everything, including the camera boom (ground, walls, slabs). */
	Solid,
	/** Blocks pawns and traces but not the camera boom, so thin props do not make the camera jump. */
	Prop
};

/**
 * Holds the generated city geometry.
 *
 * Every primitive is an instance in an instanced static mesh component, one component per
 * (shape, surface, collision) combination, so the district renders with a few hundred draw
 * calls and Lumen, Nanite fallback and shadows see ordinary static meshes.
 *
 * The actor is not replicated: every machine generates the same city from the same layout and
 * seed. It gets a fixed name and its components get deterministic, net-addressable names, so
 * character movement can still reference them as movement bases across the network.
 *
 * Where visuals are built it also keeps the city's lighting in step with the world clock: it
 * switches the signal lamp materials through the signal plan and blends lamps and lit windows
 * between day and night.
 */
UCLASS(NotPlaceable, Transient)
class ATLANTAWORLD_API AAtlantaCityActor : public AActor
{
	GENERATED_BODY()

public:
	AAtlantaCityActor();

	virtual void Tick(float DeltaSeconds) override;

	/** Dedicated servers build only what collides: no visual-only pieces, signs or lights. */
	void SetVisualsEnabled(bool bEnabled) { bVisualsEnabled = bEnabled; }
	bool AreVisualsEnabled() const { return bVisualsEnabled; }

	/** Axis-aligned box; Center and Size in world cm. */
	void AddBox(EAtlantaSurface Surface, const FVector& Center, const FVector& Size, EAtlantaCollision Collision = EAtlantaCollision::Solid);
	void AddRotatedBox(EAtlantaSurface Surface, const FVector& Center, const FVector& Size, const FQuat& Rotation, EAtlantaCollision Collision = EAtlantaCollision::Solid);
	/** Vertical cylinder standing on BaseCenter. */
	void AddCylinder(EAtlantaSurface Surface, const FVector& BaseCenter, float Radius, float Height, EAtlantaCollision Collision = EAtlantaCollision::Solid);
	void AddSphere(EAtlantaSurface Surface, const FVector& Center, float Radius, EAtlantaCollision Collision = EAtlantaCollision::None);

	/** World-space text, centered on Location, readable from the direction Yaw points to (0 = north). */
	void AddSign(const FString& Text, const FVector& Location, float Yaw, float WorldSize, const FColor& Color);
	void AddLight(const FVector& Location, float Lumens, const FLinearColor& Color, float AttenuationRadius);
	/** Downward spot light under a street lamp head. Dark by day, fades in at dusk. */
	void AddStreetLight(const FVector& Location, float Lumens, const FLinearColor& Color, float AttenuationRadius);
	/** Invisible wall that only stops pawns (keeps players inside the playable area). */
	void AddPawnBlocker(const FVector& Center, const FVector& Size);

	/** Creates the instanced components for everything added so far. Call once, after building. */
	void FinishBuild();

	int32 GetInstanceCount() const { return TotalInstances; }

	/**
	 * The city's material for Surface, created on first use. Other actors (traffic, pedestrians)
	 * share these instead of making their own, and night-reactive ones (headlights) follow the
	 * day/night cycle with the rest of the city. Null where visuals are disabled.
	 */
	UMaterialInstanceDynamic* FindOrCreateSurfaceMaterial(EAtlantaSurface Surface);

private:
	void AddInstance(uint32 Key, const FTransform& InstanceTransform);
	bool ShouldSkip(EAtlantaCollision Collision) const { return !bVisualsEnabled && Collision == EAtlantaCollision::None; }
	UMaterialInstanceDynamic* GetSurfaceMaterial(EAtlantaSurface Surface) const;
	void ApplyNightAmount(float NightAmount);
	void ApplySignalPhase(EAtlantaSignalPhase Phase);

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	/** One material per surface, indexed by EAtlantaSurface; null for surfaces the city does not use. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SurfaceMaterials;

	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> StreetLights;

	/** Full-night brightness of each street light, parallel to StreetLights. */
	TArray<float> StreetLightLumens;

	/** Last applied values, so materials and lights are only touched when something changes. */
	float AppliedNightAmount = -1.f;
	int32 AppliedSignalPhase = -1;

	/** Instances waiting for FinishBuild, keyed by shape | surface << 8 | collision << 16. */
	TMap<uint32, TArray<FTransform>> PendingInstances;

	bool bVisualsEnabled = true;
	int32 TotalInstances = 0;
	int32 SignCount = 0;
	int32 LightCount = 0;
	int32 BlockerCount = 0;
};
