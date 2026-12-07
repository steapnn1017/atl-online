#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * Every surface the generated city is painted with.
 * Each surface becomes one dynamic material instance of the shared surface material,
 * so the whole city renders with a few dozen materials.
 */
enum class EAtlantaSurface : uint8
{
	Asphalt,
	ParkingAsphalt,
	Sidewalk,
	Curb,
	PlazaPaving,
	LaneWhite,
	LaneYellow,
	GlassBlue,
	GlassGreen,
	GlassBronze,
	GlassDark,
	Spandrel,
	Aluminum,
	CrownGold,
	BrickRed,
	BrickBrown,
	BrickCream,
	Limestone,
	GraniteRose,
	Concrete,
	ConcreteDark,
	Roof,
	WindowDark,
	MetalDark,
	MetalLight,
	TrafficRed,
	TrafficRedOff,
	TrafficAmberOff,
	TrafficGreen,
	TrafficGreenOff,
	SignGreen,
	TreeBark,
	Foliage,
	FoliageDark,
	Grass,
	Soil,
	Water,
	AwningGreen,
	AwningRed,
	AwningNavy,
	StoreFloor,
	StoreWall,
	ShelfWhite,
	CounterWood,
	LightPanel,
	ProductRed,
	ProductYellow,
	ProductBlue,
	ProductGreen,
	ProductWhite,
	BarrierConcrete,
	BarrierOrange,
	SkylineGlass,
	SkylineStone,
	BodyBone,

	// Lamps that change at runtime. Signal heads are grouped by the street direction they control,
	// so one material per group switches every intersection at once.
	TrafficAmber,
	SignalNorthSouthRed,
	SignalNorthSouthAmber,
	SignalNorthSouthGreen,
	SignalEastWestRed,
	SignalEastWestAmber,
	SignalEastWestGreen,
	WindowLit,
	LampHead,
	NeonSign,

	// Diner and light switches.
	TileLight,
	TileDark,
	DinerChrome,
	BoothVinyl,
	SwitchPlate,

	// Traffic.
	CarPaintRed,
	CarPaintBlue,
	CarPaintSilver,
	CarPaintBlack,
	CarPaintWhite,
	CarPaintGreen,
	CarPaintCab,
	CarGlass,
	Tire,
	Headlight,
	Taillight,

	// Pedestrian clothing for the primitive body.
	ClothNavy,
	ClothOlive,
	ClothRust,
	ClothCharcoal,
	ClothDenim,
	ClothCream,

	Count
};

/** How a surface looks. Parameter names match the surface material (see Tools/Setup/create_surface_material.py). */
struct FAtlantaSurfaceLook
{
	FLinearColor Color = FLinearColor(1.f, 0.f, 1.f);
	float Roughness = 0.8f;
	float Metallic = 0.f;
	/** Multiplier on Color added as emission (lit traffic signals, light panels). */
	float Emissive = 0.f;
	bool bCastShadow = true;
	/** Instances further than this (cm) are culled; 0 = never. Used for small clutter. */
	float CullDistance = 0.f;
	/** Colour and extra emission at full night (lamps, lit windows). Unused when NightEmissive is 0. */
	FLinearColor NightColor = FLinearColor::Black;
	float NightEmissive = 0.f;

	bool ReactsToNight() const { return NightEmissive > 0.f; }
};

namespace AtlantaSurfaces
{
	ATLANTAWORLD_API const FAtlantaSurfaceLook& GetLook(EAtlantaSurface Surface);

	/**
	 * The material every surface instance derives from: the project material from
	 * UAtlantaCitySettings::SurfaceMaterial when it exists, otherwise the engine's basic shape
	 * material (which only exposes Color, so roughness/metal/emission are lost).
	 */
	ATLANTAWORLD_API UMaterialInterface* LoadBaseMaterial();

	/** Creates a dynamic instance of BaseMaterial configured for Surface. */
	ATLANTAWORLD_API UMaterialInstanceDynamic* CreateMaterial(UMaterialInterface* BaseMaterial, UObject* Outer, EAtlantaSurface Surface);

	/** Blends a night-reactive surface between its day look and its night look (0 = day, 1 = night). */
	ATLANTAWORLD_API void ApplyNight(UMaterialInstanceDynamic* Material, EAtlantaSurface Surface, float NightAmount);

	/** Shows a lamp lit (OnSurface's look) or dark (OffSurface's look), e.g. one colour of a signal head. */
	ATLANTAWORLD_API void ApplyLamp(UMaterialInstanceDynamic* Material, EAtlantaSurface OnSurface, EAtlantaSurface OffSurface, bool bLit);
}
