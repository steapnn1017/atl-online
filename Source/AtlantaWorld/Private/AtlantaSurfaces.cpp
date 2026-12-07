#include "AtlantaSurfaces.h"

#include "AtlantaCitySettings.h"
#include "AtlantaWorldLog.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	const TCHAR* EngineFallbackMaterial = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	FAtlantaSurfaceLook MakeLook(const TCHAR* Hex, float InRoughness, float InMetallic = 0.f, float InEmissive = 0.f)
	{
		FAtlantaSurfaceLook Look;
		Look.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
		Look.Roughness = InRoughness;
		Look.Metallic = InMetallic;
		Look.Emissive = InEmissive;
		return Look;
	}

	FAtlantaSurfaceLook NoShadow(FAtlantaSurfaceLook Look, float InCullDistance = 0.f)
	{
		Look.bCastShadow = false;
		Look.CullDistance = InCullDistance;
		return Look;
	}

	/** Adds a night look: the surface blends to NightHex and glows with InNightEmissive after dark. */
	FAtlantaSurfaceLook GlowsAtNight(FAtlantaSurfaceLook Look, const TCHAR* NightHex, float InNightEmissive)
	{
		Look.NightColor = FLinearColor::FromSRGBColor(FColor::FromHex(NightHex));
		Look.NightEmissive = InNightEmissive;
		return Look;
	}

	/** One table for the whole palette: warm late-afternoon downtown, muted, nothing saturated except signals. */
	TArray<FAtlantaSurfaceLook> BuildLookTable()
	{
		TArray<FAtlantaSurfaceLook> Table;
		Table.SetNum(static_cast<int32>(EAtlantaSurface::Count));

		auto Set = [&Table](EAtlantaSurface Surface, const FAtlantaSurfaceLook& Look)
		{
			Table[static_cast<int32>(Surface)] = Look;
		};

		using S = EAtlantaSurface;
		Set(S::Asphalt,         MakeLook(TEXT("2E2F31"), 0.92f));
		Set(S::ParkingAsphalt,  MakeLook(TEXT("3A3B3D"), 0.9f));
		Set(S::Sidewalk,        MakeLook(TEXT("A7A39B"), 0.86f));
		Set(S::Curb,            MakeLook(TEXT("BAB6AE"), 0.8f));
		Set(S::PlazaPaving,     MakeLook(TEXT("C2B8A8"), 0.75f));
		Set(S::LaneWhite,       NoShadow(MakeLook(TEXT("E6E4DE"), 0.7f), 30000.f));
		Set(S::LaneYellow,      NoShadow(MakeLook(TEXT("E0B43C"), 0.7f), 30000.f));
		Set(S::GlassBlue,       MakeLook(TEXT("3D5A73"), 0.12f, 0.6f));
		Set(S::GlassGreen,      MakeLook(TEXT("3E6260"), 0.12f, 0.6f));
		Set(S::GlassBronze,     MakeLook(TEXT("5E4A38"), 0.15f, 0.6f));
		Set(S::GlassDark,       MakeLook(TEXT("23282E"), 0.1f, 0.5f));
		Set(S::Spandrel,        MakeLook(TEXT("2A2D31"), 0.4f, 0.3f));
		Set(S::Aluminum,        MakeLook(TEXT("9CA1A6"), 0.35f, 1.f));
		Set(S::CrownGold,       MakeLook(TEXT("C9A45C"), 0.3f, 1.f));
		Set(S::BrickRed,        MakeLook(TEXT("8A4434"), 0.9f));
		Set(S::BrickBrown,      MakeLook(TEXT("6B4A3A"), 0.9f));
		Set(S::BrickCream,      MakeLook(TEXT("C8B79B"), 0.9f));
		Set(S::Limestone,       MakeLook(TEXT("CFC6B4"), 0.85f));
		Set(S::GraniteRose,     MakeLook(TEXT("9C7468"), 0.5f));
		Set(S::Concrete,        MakeLook(TEXT("9B9890"), 0.9f));
		Set(S::ConcreteDark,    MakeLook(TEXT("6E6C67"), 0.9f));
		Set(S::Roof,            MakeLook(TEXT("4A4A4A"), 0.95f));
		Set(S::WindowDark,      MakeLook(TEXT("1E2227"), 0.15f, 0.4f));
		Set(S::MetalDark,       MakeLook(TEXT("2C2E31"), 0.45f, 0.8f));
		Set(S::MetalLight,      MakeLook(TEXT("B5B8BB"), 0.35f, 0.9f));
		Set(S::TrafficRed,      NoShadow(MakeLook(TEXT("FF2A1F"), 0.3f, 0.f, 8.f)));
		Set(S::TrafficRedOff,   NoShadow(MakeLook(TEXT("3A1412"), 0.3f)));
		Set(S::TrafficAmberOff, NoShadow(MakeLook(TEXT("3A2A10"), 0.3f)));
		Set(S::TrafficGreen,    NoShadow(MakeLook(TEXT("2BFF7A"), 0.3f, 0.f, 8.f)));
		Set(S::TrafficGreenOff, NoShadow(MakeLook(TEXT("0F2A1A"), 0.3f)));
		Set(S::SignGreen,       MakeLook(TEXT("1F5A3A"), 0.6f));
		Set(S::TreeBark,        MakeLook(TEXT("4A3A2C"), 0.95f));
		Set(S::Foliage,         MakeLook(TEXT("4F6B35"), 0.9f));
		Set(S::FoliageDark,     MakeLook(TEXT("3B5229"), 0.9f));
		Set(S::Grass,           NoShadow(MakeLook(TEXT("5E7A3A"), 0.95f)));
		Set(S::Soil,            NoShadow(MakeLook(TEXT("4B3B2D"), 0.95f)));
		Set(S::Water,           NoShadow(MakeLook(TEXT("2F4F5F"), 0.05f, 0.2f)));
		Set(S::AwningGreen,     MakeLook(TEXT("2F5D45"), 0.85f));
		Set(S::AwningRed,       MakeLook(TEXT("8E2F2A"), 0.85f));
		Set(S::AwningNavy,      MakeLook(TEXT("263449"), 0.85f));
		Set(S::StoreFloor,      MakeLook(TEXT("D8D4CB"), 0.4f));
		Set(S::StoreWall,       MakeLook(TEXT("E9E5DC"), 0.85f));
		Set(S::ShelfWhite,      MakeLook(TEXT("EDEBE6"), 0.5f));
		Set(S::CounterWood,     MakeLook(TEXT("8B6A4B"), 0.6f));
		Set(S::LightPanel,      NoShadow(MakeLook(TEXT("FFF6E8"), 0.5f, 0.f, 3.f)));
		Set(S::ProductRed,      NoShadow(MakeLook(TEXT("C23B2E"), 0.6f), 5000.f));
		Set(S::ProductYellow,   NoShadow(MakeLook(TEXT("E2B33C"), 0.6f), 5000.f));
		Set(S::ProductBlue,     NoShadow(MakeLook(TEXT("3B66B0"), 0.6f), 5000.f));
		Set(S::ProductGreen,    NoShadow(MakeLook(TEXT("4E9A4A"), 0.6f), 5000.f));
		Set(S::ProductWhite,    NoShadow(MakeLook(TEXT("EEEEEE"), 0.6f), 5000.f));
		Set(S::BarrierConcrete, MakeLook(TEXT("B3AFA6"), 0.9f));
		Set(S::BarrierOrange,   MakeLook(TEXT("E8742C"), 0.7f));
		Set(S::SkylineGlass,    NoShadow(MakeLook(TEXT("5A6878"), 0.3f, 0.3f)));
		Set(S::SkylineStone,    NoShadow(MakeLook(TEXT("8C8A86"), 0.8f)));
		Set(S::BodyBone,        MakeLook(TEXT("ECE8DF"), 0.6f));

		Set(S::TrafficAmber,    NoShadow(MakeLook(TEXT("FFB01F"), 0.3f, 0.f, 8.f)));
		// Signal groups start dark; the city actor lights them from the signal plan every tick.
		Set(S::SignalNorthSouthRed,   NoShadow(MakeLook(TEXT("3A1412"), 0.3f)));
		Set(S::SignalNorthSouthAmber, NoShadow(MakeLook(TEXT("3A2A10"), 0.3f)));
		Set(S::SignalNorthSouthGreen, NoShadow(MakeLook(TEXT("0F2A1A"), 0.3f)));
		Set(S::SignalEastWestRed,     NoShadow(MakeLook(TEXT("3A1412"), 0.3f)));
		Set(S::SignalEastWestAmber,   NoShadow(MakeLook(TEXT("3A2A10"), 0.3f)));
		Set(S::SignalEastWestGreen,   NoShadow(MakeLook(TEXT("0F2A1A"), 0.3f)));
		Set(S::WindowLit,       GlowsAtNight(MakeLook(TEXT("1E2227"), 0.15f, 0.4f), TEXT("FFC98A"), 0.8f));
		Set(S::LampHead,        NoShadow(GlowsAtNight(MakeLook(TEXT("B5B8BB"), 0.35f, 0.9f), TEXT("FFE2B8"), 12.f)));
		Set(S::NeonSign,        NoShadow(GlowsAtNight(MakeLook(TEXT("6E3444"), 0.4f), TEXT("FF5C8A"), 6.f)));

		Set(S::TileLight,       MakeLook(TEXT("E8E4DA"), 0.3f));
		Set(S::TileDark,        MakeLook(TEXT("2A2B2E"), 0.3f));
		Set(S::DinerChrome,     MakeLook(TEXT("C8CCD0"), 0.2f, 1.f));
		Set(S::BoothVinyl,      MakeLook(TEXT("8E2A2E"), 0.5f));
		Set(S::SwitchPlate,     NoShadow(MakeLook(TEXT("F1EEE7"), 0.5f)));

		Set(S::CarPaintRed,     MakeLook(TEXT("7E1F1C"), 0.3f, 0.2f));
		Set(S::CarPaintBlue,    MakeLook(TEXT("23344F"), 0.3f, 0.2f));
		Set(S::CarPaintSilver,  MakeLook(TEXT("A7AAAE"), 0.3f, 0.7f));
		Set(S::CarPaintBlack,   MakeLook(TEXT("1A1B1D"), 0.25f, 0.2f));
		Set(S::CarPaintWhite,   MakeLook(TEXT("E4E2DC"), 0.3f, 0.1f));
		Set(S::CarPaintGreen,   MakeLook(TEXT("2E4A3C"), 0.3f, 0.2f));
		Set(S::CarPaintCab,     MakeLook(TEXT("D9A82B"), 0.35f, 0.1f));
		Set(S::CarGlass,        MakeLook(TEXT("1A1F25"), 0.05f, 0.3f));
		Set(S::Tire,            MakeLook(TEXT("1C1C1C"), 0.9f));
		Set(S::Headlight,       NoShadow(GlowsAtNight(MakeLook(TEXT("DCDCD6"), 0.2f), TEXT("FFF4DE"), 10.f)));
		Set(S::Taillight,       NoShadow(GlowsAtNight(MakeLook(TEXT("5A1210"), 0.3f), TEXT("FF2A1F"), 6.f)));

		Set(S::ClothNavy,       MakeLook(TEXT("26324A"), 0.85f));
		Set(S::ClothOlive,      MakeLook(TEXT("56603C"), 0.85f));
		Set(S::ClothRust,       MakeLook(TEXT("8A4A32"), 0.85f));
		Set(S::ClothCharcoal,   MakeLook(TEXT("3A3B3E"), 0.85f));
		Set(S::ClothDenim,      MakeLook(TEXT("3F5A7A"), 0.85f));
		Set(S::ClothCream,      MakeLook(TEXT("D8CDB6"), 0.85f));
		return Table;
	}
}

const FAtlantaSurfaceLook& AtlantaSurfaces::GetLook(EAtlantaSurface Surface)
{
	static const TArray<FAtlantaSurfaceLook> Table = BuildLookTable();

	const int32 Index = static_cast<int32>(Surface);
	check(Table.IsValidIndex(Index));
	return Table[Index];
}

UMaterialInterface* AtlantaSurfaces::LoadBaseMaterial()
{
	const UAtlantaCitySettings* Settings = GetDefault<UAtlantaCitySettings>();
	const FSoftObjectPath ProjectMaterialPath = Settings->SurfaceMaterial.ToSoftObjectPath();

	// LOAD_NoWarn | LOAD_Quiet: the project material is optional until the setup script has run.
	if (ProjectMaterialPath.IsValid())
	{
		if (UMaterialInterface* ProjectMaterial = LoadObject<UMaterialInterface>(nullptr, *ProjectMaterialPath.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return ProjectMaterial;
		}
	}

	static bool bWarned = false;
	if (!bWarned)
	{
		bWarned = true;
		UE_LOG(LogAtlantaWorld, Warning,
			TEXT("Surface material '%s' not found; using the engine basic shape material. Run Tools/Setup/create_surface_material.py in the editor (see BUILD.md)."),
			*ProjectMaterialPath.ToString());
	}

	return LoadObject<UMaterialInterface>(nullptr, EngineFallbackMaterial);
}

UMaterialInstanceDynamic* AtlantaSurfaces::CreateMaterial(UMaterialInterface* BaseMaterial, UObject* Outer, EAtlantaSurface Surface)
{
	if (!BaseMaterial)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(BaseMaterial, Outer);
	const FAtlantaSurfaceLook& Look = GetLook(Surface);
	Instance->SetVectorParameterValue(TEXT("Color"), Look.Color);
	Instance->SetScalarParameterValue(TEXT("Roughness"), Look.Roughness);
	Instance->SetScalarParameterValue(TEXT("Metallic"), Look.Metallic);
	Instance->SetScalarParameterValue(TEXT("Emissive"), Look.Emissive);
	return Instance;
}

void AtlantaSurfaces::ApplyNight(UMaterialInstanceDynamic* Material, EAtlantaSurface Surface, float NightAmount)
{
	const FAtlantaSurfaceLook& Look = GetLook(Surface);
	if (!Material || !Look.ReactsToNight())
	{
		return;
	}

	const float Night = FMath::Clamp(NightAmount, 0.f, 1.f);
	Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(Look.Color, Look.NightColor, Night));
	Material->SetScalarParameterValue(TEXT("Emissive"), Look.Emissive + Look.NightEmissive * Night);
}

void AtlantaSurfaces::ApplyLamp(UMaterialInstanceDynamic* Material, EAtlantaSurface OnSurface, EAtlantaSurface OffSurface, bool bLit)
{
	if (!Material)
	{
		return;
	}

	const FAtlantaSurfaceLook& Look = GetLook(bLit ? OnSurface : OffSurface);
	Material->SetVectorParameterValue(TEXT("Color"), Look.Color);
	Material->SetScalarParameterValue(TEXT("Emissive"), Look.Emissive);
}
