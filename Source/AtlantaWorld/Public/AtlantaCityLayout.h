#pragma once

#include "CoreMinimal.h"
#include "Math/Box2D.h"

/**
 * City layout data: the street grid, what stands on every parcel, spawn points.
 *
 * Coordinates (cm, world space): +X is north, +Y is east, Z is up, the ground is Z = 0 and
 * sidewalks/lots are raised by CurbHeight. Block rows count from north to south, columns from
 * west to east. Parcel rectangles are lot-local (the lot is the block minus its sidewalk ring,
 * centered on the block): X north, Y east, from -GetHalfLot() to +GetHalfLot().
 *
 * The layout is plain data so the same description drives the geometry, the minimap and the
 * HUD street names, and so a later phase can load it from data assets instead of code.
 */
enum class EAtlantaBuildingKind : uint8
{
	Plaza,
	Park,
	SurfaceParking,
	GlassTower,
	CrownTower,
	CylinderTower,
	SteppedTower,
	StoneOffice,
	BrickBuilding,
	BrickWithWaterTower,
	ShopRow,
	ParkingDeck,
	CivicDome,
	ConvenienceStore,
	Diner
};

struct FAtlantaParcel
{
	FBox2D Rect = FBox2D(ForceInit);
	EAtlantaBuildingKind Kind = EAtlantaBuildingKind::Plaza;
	/** Roof height above the lot (cm). Ignored by kinds with a fixed shape (plaza, park, parking). */
	float Height = 0.f;
	/** Storefront sign, for kinds that have one. */
	FString SignText;
};

struct FAtlantaBlockPlan
{
	int32 Row = 0;
	int32 Col = 0;
	TArray<FAtlantaParcel> Parcels;
};

struct FAtlantaLocationInfo
{
	FText Street;
	FText District;
};

/** World-space 2D shapes for the HUD minimap, collected while the city is generated. */
struct FAtlantaMinimapData
{
	TArray<FBox2D> Platforms;
	TArray<FBox2D> Buildings;
	TArray<FBox2D> Greens;
	FBox2D PlayableBounds = FBox2D(ForceInit);
};

struct ATLANTAWORLD_API FAtlantaCityLayout
{
	FString DistrictName;
	int32 Seed = 0;
	int32 Rows = 0;
	int32 Cols = 0;
	/** Size of a block including its sidewalk ring (cm). */
	float PlatformSize = 9000.f;
	float SidewalkWidth = 500.f;
	float RoadWidth = 1400.f;
	float CurbHeight = 15.f;
	/** Zebra crossings: gap between the crossing street's curb line and the stripes, and their depth. */
	float CrosswalkSetback = 60.f;
	float CrosswalkDepth = 300.f;
	/** Gap between a crosswalk and the stop line in front of it. */
	float StopLineGap = 50.f;

	/** Street names, west to east (Cols + 1 entries). */
	TArray<FString> NorthSouthStreets;
	/** Street names, north to south (Rows + 1 entries). */
	TArray<FString> EastWestStreets;

	TArray<FAtlantaBlockPlan> Blocks;
	TArray<FTransform> SpawnPoints;

	/** Distance between neighbouring block centers. */
	float GetPitch() const { return PlatformSize + RoadWidth; }
	float GetHalfLot() const { return PlatformSize * 0.5f - SidewalkWidth; }

	/** Distance from an intersection's center to the middle of each of its crosswalks. */
	float GetCrosswalkDistance() const { return RoadWidth * 0.5f + CrosswalkSetback + CrosswalkDepth * 0.5f; }
	/** Distance from an intersection's center to its stop lines, where traffic waits for green. */
	float GetStopLineDistance() const { return RoadWidth * 0.5f + CrosswalkSetback + CrosswalkDepth + StopLineGap; }
	/**
	 * Offset of a lane's center from the street centerline. Every street has two lanes per
	 * direction (Lane 0 next to the centre line, Lane 1 next to the curb); traffic keeps right.
	 */
	float GetLaneOffset(int32 Lane) const { return RoadWidth * (Lane == 0 ? 0.125f : 0.375f); }

	FVector2D GetBlockCenter(int32 Row, int32 Col) const;
	FBox2D GetPlatformRect(int32 Row, int32 Col) const;
	FBox2D GetLotRect(int32 Row, int32 Col) const;

	/** Centerline Y of north-south street Index (0 = westmost). */
	float GetNorthSouthStreetY(int32 Index) const;
	/** Centerline X of east-west street Index (0 = northmost). */
	float GetEastWestStreetX(int32 Index) const;

	/** The area players can reach: every block plus the streets around the outside. */
	FBox2D GetPlayableBounds() const;

	const FAtlantaBlockPlan* FindBlock(int32 Row, int32 Col) const;

	/** Nearest street ("Peachtree St", or "Peachtree St & Ellis St" at a corner) and the district. */
	FAtlantaLocationInfo DescribeLocation(const FVector& WorldLocation) const;

	/** The first playable district: a 4x4 grid of downtown blocks. */
	static FAtlantaCityLayout MakeDowntown();
};
