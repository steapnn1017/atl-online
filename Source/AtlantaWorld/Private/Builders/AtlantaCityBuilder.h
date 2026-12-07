#pragma once

#include "CoreMinimal.h"
#include "AtlantaCityActor.h"
#include "AtlantaCityLayout.h"
#include "AtlantaDoor.h"
#include "AtlantaLightSwitch.h"
#include "AtlantaSurfaces.h"
#include "Math/RandomStream.h"

class UWorld;

/** One outside wall of a rectangular footprint, used to place facade details. */
struct FAtlantaFacade
{
	/** World XY of the facade's start corner. */
	FVector2D Start = FVector2D::ZeroVector;
	/** Unit vector along the facade from Start (always +X or +Y). */
	FVector2D Along = FVector2D::ZeroVector;
	/** Unit outward normal. */
	FVector2D Out = FVector2D::ZeroVector;
	double Length = 0.0;
	/** The facade lies on the lot boundary, i.e. it faces a sidewalk and a street. */
	bool bFacesStreet = false;
};

/**
 * Turns an FAtlantaCityLayout into geometry on an AAtlantaCityActor and, with authority, into
 * gameplay actors (doors).
 *
 * Deterministic by construction: every random choice comes from a stream seeded by the layout
 * (one stream per block), and the builder never skips a random draw based on whether visuals
 * are enabled; the city actor drops visual-only pieces itself. The same layout therefore gives
 * identical collision on the server and on every client.
 *
 * Implementation is split by topic:
 *   AtlantaCityBuilder.cpp     ground, blocks, outer ring, skyline, boundary, shared helpers
 *   AtlantaStreetBuilder.cpp   sidewalks, markings, signals, street signs, street furniture
 *   AtlantaBuildingBuilder.cpp building archetypes, plazas, park, parking
 *   AtlantaStoreBuilder.cpp    the enterable convenience store, shop windows, door and switch spawning
 *   AtlantaDinerBuilder.cpp    the enterable diner
 */
class FAtlantaCityBuilder
{
public:
	FAtlantaCityBuilder(UWorld& InWorld, AAtlantaCityActor& InCity, const FAtlantaCityLayout& InLayout, bool bInSpawnGameplayActors);

	void Build();

	const FAtlantaMinimapData& GetMinimapData() const { return Minimap; }

private:
	// AtlantaCityBuilder.cpp
	void BuildGround();
	void BuildBlock(const FAtlantaBlockPlan& Block);
	void BuildOuterRing();
	void BuildSkyline();
	void BuildBoundary();
	void BuildRoadClosure(const FVector2D& Center, const FVector2D& Inward);

	// AtlantaStreetBuilder.cpp
	void BuildPlatform(int32 Row, int32 Col, bool bPlayable);
	void BuildMarkings();
	void BuildSegmentMarkings(const FVector2D& From, const FVector2D& To);
	void BuildCrosswalk(const FVector2D& Center, const FVector2D& RoadDirection);
	void BuildTrafficSignals();
	void BuildSignalPole(const FVector2D& Base, const FVector2D& ArmToNS, const FVector2D& ArmToEW);
	/** bNorthSouth: the head controls traffic on the north-south street (its lamps follow that signal group). */
	void BuildSignalHead(const FVector& Mount, const FVector2D& Facing, bool bNorthSouth);
	void BuildStreetNameSigns();
	void BuildStreetNameBlade(const FVector& Center, const FVector2D& Along, const FString& StreetName);
	void BuildStreetFurniture(const FAtlantaBlockPlan& Block, FRandomStream& Rng);
	void BuildStreetLamp(const FVector& Base, const FVector2D& ArmDirection);
	void BuildTree(const FVector& Base, float Scale, FRandomStream& Rng);
	void BuildBench(const FVector& Center, const FVector2D& Facing);
	void BuildBusStop(const FVector& Center, const FVector2D& Out);

	// AtlantaBuildingBuilder.cpp
	void BuildParcel(const FAtlantaParcel& Parcel, const FBox2D& Rect, const TArray<FBox2D>& Occupied, FRandomStream& Rng);
	void BuildPlaza(const FBox2D& Rect, const TArray<FBox2D>& Occupied, FRandomStream& Rng);
	void BuildPark(const FBox2D& Rect, FRandomStream& Rng);
	void BuildSurfaceParking(const FBox2D& Rect);
	void BuildGlassTower(const FBox2D& Rect, float Height, FRandomStream& Rng);
	void BuildCrownTower(const FBox2D& Rect, float Height);
	void BuildCylinderTower(const FBox2D& Rect, float Height);
	void BuildSteppedTower(const FBox2D& Rect, float Height);
	void BuildStoneOffice(const FBox2D& Rect, float Height);
	void BuildBrickBuilding(const FBox2D& Rect, float Height, bool bWaterTower, FRandomStream& Rng);
	void BuildShopRow(const FBox2D& Rect, float Height, const FString& SignText, FRandomStream& Rng);
	void BuildParkingDeck(const FBox2D& Rect);
	void BuildCivicDome(const FBox2D& Rect, float Height);
	void BuildRooftop(const FBox2D& Rect, float RoofZ, FRandomStream& Rng);
	void BuildCurtainWall(const FBox2D& Rect, float ZMin, float ZMax);
	void AddSlabWithOpening(EAtlantaSurface Surface, const FBox2D& Outer, const FBox2D& Opening, float TopZ, float Thickness);
	void AddRampAlongY(const FBox2D& Lane, float ZAtMinY, float ZAtMaxY, float Thickness);

	// AtlantaStoreBuilder.cpp
	void BuildConvenienceStore(const FBox2D& Rect, const FString& SignText);
	void BuildGondola(const FVector2D& Center, float Length, FRandomStream& Rng);
	void SpawnDoor(const FVector& HingeLocation, float Yaw, EAtlantaDoorStyle Style);
	/** Wall switch for a room's ceiling lights. Location on the wall face, Yaw towards the room. */
	void SpawnLightSwitch(const FVector& Location, float Yaw, const TArray<FAtlantaRoomLight>& RoomLights);
	/**
	 * Storefront window in an outside wall: WallSurface below the sill and above the head, glass
	 * between, an aluminium frame with a mullion every ~2.5 m. Opening is the wall's footprint
	 * across the gap; the gap runs along X when bAlongX.
	 */
	void AddShopWindow(const FBox2D& Opening, bool bAlongX, EAtlantaSurface WallSurface, double FloorZ, double SillZ, double HeadZ, double TopZ);

	// AtlantaDinerBuilder.cpp
	void BuildDiner(const FBox2D& Rect, const FString& SignText);

	// Shared helpers (AtlantaCityBuilder.cpp)
	FBox2D LotToWorld(const FAtlantaBlockPlan& Block, const FBox2D& LotRect) const;
	TArray<FAtlantaFacade> GetFacades(const FBox2D& Rect) const;
	/** Box placed against a facade: offsets in cm along it and outwards from it, Z absolute. */
	void AddFacadeBox(EAtlantaSurface Surface, const FAtlantaFacade& Facade, double AlongStart, double AlongLength,
		double OutStart, double OutDepth, double ZMin, double ZMax, EAtlantaCollision Collision = EAtlantaCollision::None);
	void AddFootprintBox(EAtlantaSurface Surface, const FBox2D& Rect, double ZMin, double ZMax, EAtlantaCollision Collision = EAtlantaCollision::Solid);
	/** Horizontal ribbon windows on all four facades, one band per floor. */
	void AddWindowBands(const FBox2D& Rect, double ZMin, double ZMax, double FloorHeight, double BandHeight, EAtlantaSurface Surface);
	double GroundZ() const { return Layout.CurbHeight; }
	/**
	 * WindowLit for about a third of windows (they glow at night), WindowDark for the rest.
	 * Chosen by hashing the window's position, not by a random stream, so adding lit windows
	 * never shifts any other random choice in the city.
	 */
	static EAtlantaSurface WindowSurfaceAt(const FVector& WindowCenter);
	static float YawOf(const FVector2D& Direction);

	UWorld& World;
	AAtlantaCityActor& City;
	const FAtlantaCityLayout& Layout;
	const bool bSpawnGameplayActors;

	FAtlantaMinimapData Minimap;
	/** World rect of the lot being built, to tell which facades face a street. */
	FBox2D CurrentLot = FBox2D(ForceInit);
};
