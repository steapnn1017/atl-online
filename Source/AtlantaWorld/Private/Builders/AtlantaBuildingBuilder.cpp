#include "Builders/AtlantaCityBuilder.h"

namespace
{
	/** Floor-to-floor heights used to space window bands and spandrels. */
	constexpr double OfficeFloorHeight = 380.0;
	constexpr double BrickFloorHeight = 350.0;

	/** Parking deck: level spacing, slab, ramp lanes along the south edge (see BuildParkingDeck). */
	constexpr double DeckLevelHeight = 300.0;
	constexpr double DeckSlabThickness = 25.0;
	constexpr double DeckLaneWidth = 600.0;
	constexpr double DeckRampStart = 600.0;
	constexpr double DeckRampEnd = 3000.0;

	FBox2D MakeRect(double MinX, double MinY, double MaxX, double MaxY)
	{
		return FBox2D(FVector2D(MinX, MinY), FVector2D(MaxX, MaxY));
	}

	/** FRandomStream only takes floats; keeps call sites free of casts. */
	double RandomBetween(FRandomStream& Stream, double Low, double High)
	{
		return Stream.FRandRange(static_cast<float>(Low), static_cast<float>(High));
	}
}

void FAtlantaCityBuilder::BuildParcel(const FAtlantaParcel& Parcel, const FBox2D& Rect, const TArray<FBox2D>& Occupied, FRandomStream& Rng)
{
	switch (Parcel.Kind)
	{
	case EAtlantaBuildingKind::Plaza:
		BuildPlaza(Rect, Occupied, Rng);
		return;
	case EAtlantaBuildingKind::Park:
		BuildPark(Rect, Rng);
		Minimap.Greens.Add(Rect);
		return;
	case EAtlantaBuildingKind::SurfaceParking:
		BuildSurfaceParking(Rect);
		return;
	case EAtlantaBuildingKind::GlassTower:
		BuildGlassTower(Rect, Parcel.Height, Rng);
		break;
	case EAtlantaBuildingKind::CrownTower:
		BuildCrownTower(Rect, Parcel.Height);
		break;
	case EAtlantaBuildingKind::CylinderTower:
		BuildCylinderTower(Rect, Parcel.Height);
		break;
	case EAtlantaBuildingKind::SteppedTower:
		BuildSteppedTower(Rect, Parcel.Height);
		break;
	case EAtlantaBuildingKind::StoneOffice:
		BuildStoneOffice(Rect, Parcel.Height);
		break;
	case EAtlantaBuildingKind::BrickBuilding:
		BuildBrickBuilding(Rect, Parcel.Height, false, Rng);
		break;
	case EAtlantaBuildingKind::BrickWithWaterTower:
		BuildBrickBuilding(Rect, Parcel.Height, true, Rng);
		break;
	case EAtlantaBuildingKind::ShopRow:
		BuildShopRow(Rect, Parcel.Height, Parcel.SignText, Rng);
		break;
	case EAtlantaBuildingKind::ParkingDeck:
		BuildParkingDeck(Rect);
		break;
	case EAtlantaBuildingKind::CivicDome:
		BuildCivicDome(Rect, Parcel.Height);
		break;
	case EAtlantaBuildingKind::ConvenienceStore:
		BuildConvenienceStore(Rect, Parcel.SignText);
		break;
	case EAtlantaBuildingKind::Diner:
		BuildDiner(Rect, Parcel.SignText);
		break;
	}

	Minimap.Buildings.Add(Rect);
}

void FAtlantaCityBuilder::BuildPlaza(const FBox2D& Rect, const TArray<FBox2D>& Occupied, FRandomStream& Rng)
{
	const double Ground = GroundZ();
	AddFootprintBox(EAtlantaSurface::PlazaPaving, Rect, Ground, Ground + 2.0, EAtlantaCollision::None);

	// Planters with trees, or pairs of benches, on a loose grid kept clear of the lot's buildings.
	constexpr double GridStep = 1300.0;
	constexpr double EdgeMargin = 700.0;
	for (double GridX = Rect.Min.X + EdgeMargin; GridX <= Rect.Max.X - EdgeMargin; GridX += GridStep)
	{
		for (double GridY = Rect.Min.Y + EdgeMargin; GridY <= Rect.Max.Y - EdgeMargin; GridY += GridStep)
		{
			const float Roll = Rng.FRand();
			const float TreeScale = Rng.FRandRange(0.9f, 1.2f);

			const FVector2D Spot(GridX, GridY);
			const FBox2D Footprint(Spot - FVector2D(350.0, 350.0), Spot + FVector2D(350.0, 350.0));
			const bool bBlocked = Occupied.ContainsByPredicate([&Footprint](const FBox2D& Building)
			{
				return Building.Intersect(Footprint);
			});
			if (bBlocked || Roll < 0.3f)
			{
				continue;
			}

			if (Roll < 0.75f)
			{
				City.AddBox(EAtlantaSurface::Concrete, FVector(Spot, Ground + 30.0), FVector(300.0, 300.0, 60.0), EAtlantaCollision::Solid);
				BuildTree(FVector(Spot, Ground + 60.0), TreeScale, Rng);
			}
			else
			{
				BuildBench(FVector(Spot + FVector2D(0.0, 120.0), Ground), FVector2D(0.0, 1.0));
				BuildBench(FVector(Spot - FVector2D(0.0, 120.0), Ground), FVector2D(0.0, -1.0));
			}
		}
	}
}

void FAtlantaCityBuilder::BuildPark(const FBox2D& Rect, FRandomStream& Rng)
{
	const double Ground = GroundZ();
	const FVector2D Center = Rect.GetCenter();
	constexpr double PathHalfWidth = 200.0;
	constexpr double EdgePath = 300.0;

	AddFootprintBox(EAtlantaSurface::PlazaPaving, Rect, Ground, Ground + 2.0, EAtlantaCollision::None);

	// Four lawns separated by a cross of paths, with a path ring along the edge.
	const FBox2D Inner = Rect.ExpandBy(-EdgePath);
	const FBox2D Lawns[] = {
		MakeRect(Center.X + PathHalfWidth, Center.Y + PathHalfWidth, Inner.Max.X, Inner.Max.Y),
		MakeRect(Center.X + PathHalfWidth, Inner.Min.Y, Inner.Max.X, Center.Y - PathHalfWidth),
		MakeRect(Inner.Min.X, Center.Y + PathHalfWidth, Center.X - PathHalfWidth, Inner.Max.Y),
		MakeRect(Inner.Min.X, Inner.Min.Y, Center.X - PathHalfWidth, Center.Y - PathHalfWidth),
	};
	for (const FBox2D& Lawn : Lawns)
	{
		AddFootprintBox(EAtlantaSurface::Grass, Lawn, Ground, Ground + 4.0, EAtlantaCollision::None);

		for (int32 TreeIndex = 0; TreeIndex < 3; ++TreeIndex)
		{
			const FVector2D Spot(RandomBetween(Rng, Lawn.Min.X + 300.0, Lawn.Max.X - 300.0), RandomBetween(Rng, Lawn.Min.Y + 300.0, Lawn.Max.Y - 300.0));
			const float TreeScale = Rng.FRandRange(1.0f, 1.4f);
			if (FVector2D::Distance(Spot, Center) > 1100.0)
			{
				BuildTree(FVector(Spot, Ground + 4.0), TreeScale, Rng);
			}
		}
	}

	// Fountain: a ring of rim stones around a water basin, with a stone bowl in the middle.
	constexpr int32 RimStones = 16;
	constexpr double RimRadius = 500.0;
	const double RimStoneLength = UE_TWO_PI * RimRadius / RimStones + 10.0;
	for (int32 Index = 0; Index < RimStones; ++Index)
	{
		const double Angle = Index * UE_TWO_PI / RimStones;
		const FVector2D Radial(FMath::Cos(Angle), FMath::Sin(Angle));
		const FQuat Tangent = FRotator(0.f, YawOf(Radial) + 90.f, 0.f).Quaternion();
		City.AddRotatedBox(EAtlantaSurface::Concrete, FVector(Center + Radial * RimRadius, Ground + 30.0),
			FVector(RimStoneLength, 45.0, 60.0), Tangent, EAtlantaCollision::Solid);
	}
	City.AddCylinder(EAtlantaSurface::Water, FVector(Center, Ground), 480.f, 40.f, EAtlantaCollision::Solid);
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, Ground + 40.0), 70.f, 140.f, EAtlantaCollision::Prop);
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, Ground + 180.0), 170.f, 20.f, EAtlantaCollision::None);
	City.AddSphere(EAtlantaSurface::Limestone, FVector(Center, Ground + 225.0), 35.f);

	// Benches facing the paths, and lamps along them.
	for (const double Distance : { 1500.0, 2700.0 })
	{
		for (const double Sign : { 1.0, -1.0 })
		{
			BuildBench(FVector(Center.X + Sign * Distance, Center.Y + PathHalfWidth + 60.0, Ground + 4.0), FVector2D(0.0, -1.0));
			BuildBench(FVector(Center.X + PathHalfWidth + 60.0, Center.Y + Sign * Distance, Ground + 4.0), FVector2D(-1.0, 0.0));
		}
	}
	for (const double Sign : { 1.0, -1.0 })
	{
		BuildStreetLamp(FVector(Center.X - PathHalfWidth - 50.0, Center.Y + Sign * 2100.0, Ground + 4.0), FVector2D(1.0, 0.0));
		BuildStreetLamp(FVector(Center.X + Sign * 2100.0, Center.Y - PathHalfWidth - 50.0, Ground + 4.0), FVector2D(0.0, 1.0));
	}
}

void FAtlantaCityBuilder::BuildSurfaceParking(const FBox2D& Rect)
{
	const double Ground = GroundZ();
	const double Surface = Ground + 2.0;
	const FVector2D Center = Rect.GetCenter();
	AddFootprintBox(EAtlantaSurface::ParkingAsphalt, Rect, Ground, Surface, EAtlantaCollision::None);

	// Four rows of 2.7 m stalls: along both long edges and back to back in the middle.
	constexpr double StallDepth = 500.0;
	constexpr double StallWidth = 270.0;
	constexpr double EdgeGap = 100.0;
	const double RowStarts[] = {
		Rect.Max.X - EdgeGap - StallDepth,
		Center.X + 50.0,
		Center.X - 50.0 - StallDepth,
		Rect.Min.X + EdgeGap };
	for (const double RowMinX : RowStarts)
	{
		for (double StripeY = Rect.Min.Y + 300.0; StripeY <= Rect.Max.Y - 300.0; StripeY += StallWidth)
		{
			City.AddBox(EAtlantaSurface::LaneWhite, FVector(RowMinX + StallDepth * 0.5, StripeY, Surface + 0.5), FVector(StallDepth, 10.0, 1.0), EAtlantaCollision::None);
		}
	}

	// Wheel stops at the edge end of the outer stalls.
	for (double StallY = Rect.Min.Y + 300.0 + StallWidth * 0.5; StallY <= Rect.Max.Y - 300.0 - StallWidth * 0.5; StallY += StallWidth)
	{
		City.AddBox(EAtlantaSurface::BarrierConcrete, FVector(Rect.Max.X - EdgeGap - 40.0, StallY, Surface + 6.0), FVector(15.0, 180.0, 12.0), EAtlantaCollision::Prop);
		City.AddBox(EAtlantaSurface::BarrierConcrete, FVector(Rect.Min.X + EdgeGap + 40.0, StallY, Surface + 6.0), FVector(15.0, 180.0, 12.0), EAtlantaCollision::Prop);
	}

	// Light poles on the middle divider, twin heads.
	for (int32 Index = -1; Index <= 1; ++Index)
	{
		const FVector2D PoleSpot(Center.X, Center.Y + Index * Rect.GetSize().Y * 0.3);
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(PoleSpot, Surface), 10.f, 900.f, EAtlantaCollision::Prop);
		City.AddBox(EAtlantaSurface::MetalDark, FVector(PoleSpot, Surface + 890.0), FVector(260.0, 8.0, 8.0), EAtlantaCollision::None);
		City.AddBox(EAtlantaSurface::MetalLight, FVector(PoleSpot + FVector2D(120.0, 0.0), Surface + 878.0), FVector(50.0, 30.0, 14.0), EAtlantaCollision::None);
		City.AddBox(EAtlantaSurface::MetalLight, FVector(PoleSpot - FVector2D(120.0, 0.0), Surface + 878.0), FVector(50.0, 30.0, 14.0), EAtlantaCollision::None);
	}

	// Attendant kiosk in the north-east corner.
	const FVector2D KioskSpot(Rect.Max.X - 300.0, Rect.Max.Y - 300.0);
	City.AddBox(EAtlantaSurface::Aluminum, FVector(KioskSpot, Surface + 130.0), FVector(200.0, 200.0, 260.0), EAtlantaCollision::Solid);
	City.AddBox(EAtlantaSurface::GlassDark, FVector(KioskSpot, Surface + 160.0), FVector(204.0, 160.0, 110.0), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::Roof, FVector(KioskSpot, Surface + 270.0), FVector(240.0, 240.0, 20.0), EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildCurtainWall(const FBox2D& Rect, float ZMin, float ZMax)
{
	// Spandrel band at every floor and aluminium mullions every ~3 m on all four sides.
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		for (double SpandrelZ = ZMin + OfficeFloorHeight - 70.0; SpandrelZ + 70.0 < ZMax - 30.0; SpandrelZ += OfficeFloorHeight)
		{
			AddFacadeBox(EAtlantaSurface::Spandrel, Facade, 0.0, Facade.Length, 0.0, 6.0, SpandrelZ, SpandrelZ + 70.0);
		}

		const int32 Mullions = FMath::Max(1, FMath::FloorToInt(Facade.Length / 300.0));
		const double MullionStep = Facade.Length / Mullions;
		for (int32 Index = 1; Index < Mullions; ++Index)
		{
			AddFacadeBox(EAtlantaSurface::Aluminum, Facade, Index * MullionStep - 4.0, 8.0, 0.0, 14.0, ZMin, ZMax);
		}
	}
}

void FAtlantaCityBuilder::BuildGlassTower(const FBox2D& Rect, float Height, FRandomStream& Rng)
{
	const double Ground = GroundZ();
	const double Top = Ground + Height;
	const EAtlantaSurface Glass = Rng.FRand() < 0.5f ? EAtlantaSurface::GlassBlue : EAtlantaSurface::GlassGreen;
	constexpr double PodiumHeight = 900.0;

	// Stone podium with a glazed lobby and a cornice.
	AddFootprintBox(EAtlantaSurface::Limestone, Rect, Ground, Ground + PodiumHeight);
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 150.0, Facade.Length - 300.0, 0.0, 3.0, Ground + 20.0, Ground + 420.0);
		AddFacadeBox(EAtlantaSurface::Concrete, Facade, -30.0, Facade.Length + 60.0, 0.0, 30.0, Ground + PodiumHeight - 40.0, Ground + PodiumHeight);
	}

	// Shaft set back from the podium, with a second setback at 70 % of the height.
	const FBox2D Shaft = Rect.ExpandBy(-300.0);
	const double SetbackZ = Ground + Height * 0.7;
	AddFootprintBox(Glass, Shaft, Ground + PodiumHeight, SetbackZ);
	BuildCurtainWall(Shaft, Ground + PodiumHeight, SetbackZ);
	AddFootprintBox(EAtlantaSurface::Concrete, Shaft, SetbackZ, SetbackZ + 30.0, EAtlantaCollision::None);

	const FBox2D Upper = Shaft.ExpandBy(-250.0);
	AddFootprintBox(Glass, Upper, SetbackZ, Top);
	BuildCurtainWall(Upper, SetbackZ, Top);

	// Roof: mechanical penthouse and a mast.
	AddFootprintBox(EAtlantaSurface::Roof, Upper.ExpandBy(-30.0), Top, Top + 4.0, EAtlantaCollision::None);
	const FBox2D Penthouse = Upper.ExpandBy(-Upper.GetSize().GetMin() * 0.3);
	AddFootprintBox(EAtlantaSurface::ConcreteDark, Penthouse, Top, Top + 600.0, EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::MetalLight, FVector(Penthouse.GetCenter(), Top + 600.0), 30.f, 1500.f, EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildCrownTower(const FBox2D& Rect, float Height)
{
	const double Ground = GroundZ();
	constexpr double BaseHeight = 700.0;
	constexpr int32 CrownTiers = 5;
	constexpr double TierHeight = 500.0;
	const double CrownStart = Ground + Height - CrownTiers * TierHeight - 700.0;

	// Granite base with tall entrances on every side.
	AddFootprintBox(EAtlantaSurface::GraniteRose, Rect, Ground, Ground + BaseHeight);
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		AddFacadeBox(EAtlantaSurface::GlassDark, Facade, Facade.Length * 0.3, Facade.Length * 0.4, 0.0, 3.0, Ground + 20.0, Ground + 520.0);
	}

	// Bronze glass shaft between granite corner piers, banded every four floors.
	const FBox2D Shaft = Rect.ExpandBy(-250.0);
	AddFootprintBox(EAtlantaSurface::GlassBronze, Shaft, Ground + BaseHeight, CrownStart);

	constexpr double PierHalf = 160.0;
	const FVector2D Corners[] = { Shaft.Min, FVector2D(Shaft.Min.X, Shaft.Max.Y), FVector2D(Shaft.Max.X, Shaft.Min.Y), Shaft.Max };
	for (const FVector2D& Corner : Corners)
	{
		AddFootprintBox(EAtlantaSurface::GraniteRose, MakeRect(Corner.X - PierHalf, Corner.Y - PierHalf, Corner.X + PierHalf, Corner.Y + PierHalf),
			Ground + BaseHeight, CrownStart + 200.0, EAtlantaCollision::None);
	}
	for (double BandZ = Ground + BaseHeight + 4.0 * OfficeFloorHeight; BandZ < CrownStart - 100.0; BandZ += 4.0 * OfficeFloorHeight)
	{
		AddFootprintBox(EAtlantaSurface::GraniteRose, Shaft.ExpandBy(8.0), BandZ, BandZ + 60.0, EAtlantaCollision::None);
	}

	// Crown: gold tiers stepping in, then a spire.
	FBox2D Tier = Shaft;
	double TierZ = CrownStart;
	const double TierInset = Shaft.GetSize().GetMin() * 0.08;
	for (int32 TierIndex = 0; TierIndex < CrownTiers; ++TierIndex)
	{
		Tier = Tier.ExpandBy(-TierInset);
		AddFootprintBox(EAtlantaSurface::CrownGold, Tier, TierZ, TierZ + TierHeight, EAtlantaCollision::None);
		TierZ += TierHeight;
	}
	City.AddCylinder(EAtlantaSurface::CrownGold, FVector(Tier.GetCenter(), TierZ), 60.f, 700.f, EAtlantaCollision::None);
	City.AddSphere(EAtlantaSurface::CrownGold, FVector(Tier.GetCenter(), TierZ + 720.0), 50.f);
}

void FAtlantaCityBuilder::BuildCylinderTower(const FBox2D& Rect, float Height)
{
	const double Ground = GroundZ();
	constexpr double PodiumHeight = 1200.0;

	// Two-storey podium with glazing bands.
	AddFootprintBox(EAtlantaSurface::Concrete, Rect, Ground, Ground + PodiumHeight);
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 100.0, Facade.Length - 200.0, 0.0, 3.0, Ground + 20.0, Ground + 420.0);
		AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 100.0, Facade.Length - 200.0, 0.0, 3.0, Ground + 650.0, Ground + 1050.0);
	}

	// Round shaft with a ring every four floors.
	const FVector2D Center = Rect.GetCenter();
	const float Radius = static_cast<float>(Rect.GetSize().GetMin() * 0.5 - 250.0);
	const double ShaftBottom = Ground + PodiumHeight;
	const double ShaftTop = Ground + Height - 1800.0;
	City.AddCylinder(EAtlantaSurface::GlassDark, FVector(Center, ShaftBottom), Radius, static_cast<float>(ShaftTop - ShaftBottom));
	for (double RingZ = ShaftBottom + 4.0 * OfficeFloorHeight; RingZ < ShaftTop - 1200.0; RingZ += 4.0 * OfficeFloorHeight)
	{
		City.AddCylinder(EAtlantaSurface::Aluminum, FVector(Center, RingZ), Radius + 15.f, 40.f, EAtlantaCollision::None);
	}

	// Restaurant drum near the top, cap and mast.
	City.AddCylinder(EAtlantaSurface::GlassBronze, FVector(Center, ShaftTop - 900.0), Radius + 250.f, 600.f, EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::ConcreteDark, FVector(Center, ShaftTop - 300.0), Radius + 250.f, 60.f, EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::ConcreteDark, FVector(Center, ShaftTop), Radius * 0.6f, 500.f, EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::MetalLight, FVector(Center, ShaftTop + 500.0), 25.f, 1300.f, EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildSteppedTower(const FBox2D& Rect, float Height)
{
	// Five slices along the long side, stepping down by 12 % each from the north/east end.
	const double Ground = GroundZ();
	constexpr int32 Slices = 5;
	const FVector2D Size = Rect.GetSize();
	const bool bSliceAlongX = Size.X >= Size.Y;
	const double SliceLength = (bSliceAlongX ? Size.X : Size.Y) / Slices;

	for (int32 SliceIndex = 0; SliceIndex < Slices; ++SliceIndex)
	{
		FBox2D Slice = Rect;
		if (bSliceAlongX)
		{
			Slice.Min.X = Rect.Min.X + SliceIndex * SliceLength;
			Slice.Max.X = Slice.Min.X + SliceLength;
		}
		else
		{
			Slice.Min.Y = Rect.Min.Y + SliceIndex * SliceLength;
			Slice.Max.Y = Slice.Min.Y + SliceLength;
		}

		const int32 Step = Slices - 1 - SliceIndex;
		const double SliceTop = Ground + Height * (1.0 - 0.12 * Step);
		AddFootprintBox(EAtlantaSurface::Limestone, Slice, Ground, SliceTop);
		AddWindowBands(Slice, Ground + 450.0, SliceTop - 150.0, OfficeFloorHeight, 190.0, EAtlantaSurface::WindowDark);
		AddFootprintBox(EAtlantaSurface::ConcreteDark, Slice.ExpandBy(15.0), SliceTop, SliceTop + 50.0, EAtlantaCollision::None);
	}

	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 200.0, Facade.Length - 400.0, 0.0, 4.0, Ground + 20.0, Ground + 400.0);
	}
}

void FAtlantaCityBuilder::BuildStoneOffice(const FBox2D& Rect, float Height)
{
	const double Ground = GroundZ();
	const double Top = Ground + Height;

	AddFootprintBox(EAtlantaSurface::GraniteRose, Rect.ExpandBy(10.0), Ground, Ground + 120.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Limestone, Rect, Ground, Top);
	AddWindowBands(Rect, Ground + 420.0, Top - 200.0, OfficeFloorHeight, 200.0, EAtlantaSurface::WindowDark);

	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		if (Facade.bFacesStreet)
		{
			AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 100.0, Facade.Length - 200.0, 0.0, 3.0, Ground + 130.0, Ground + 380.0);
		}

		// Stone piers over the window bands turn the ribbons into a classic grid.
		const int32 Bays = FMath::Max(1, FMath::FloorToInt(Facade.Length / 450.0));
		const double BayWidth = Facade.Length / Bays;
		for (int32 PierIndex = 0; PierIndex <= Bays; ++PierIndex)
		{
			AddFacadeBox(EAtlantaSurface::Limestone, Facade, PierIndex * BayWidth - 30.0, 60.0, 0.0, 25.0, Ground + 400.0, Top - 150.0);
		}

		AddFacadeBox(EAtlantaSurface::Limestone, Facade, -60.0, Facade.Length + 120.0, 0.0, 60.0, Top - 120.0, Top - 40.0);
	}

	// Flat roof with two fixed mechanical units.
	AddFootprintBox(EAtlantaSurface::Roof, Rect.ExpandBy(-30.0), Top, Top + 4.0, EAtlantaCollision::None);
	const FVector2D RoofCenter = Rect.GetCenter();
	const FVector2D Quarter = Rect.GetSize() * 0.25;
	City.AddBox(EAtlantaSurface::MetalLight, FVector(RoofCenter + Quarter, Top + 90.0), FVector(320.0, 220.0, 180.0), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::MetalLight, FVector(RoofCenter - Quarter, Top + 70.0), FVector(260.0, 260.0, 140.0), EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildBrickBuilding(const FBox2D& Rect, float Height, bool bWaterTower, FRandomStream& Rng)
{
	const double Ground = GroundZ();
	const double Top = Ground + Height;

	const EAtlantaSurface Bricks[] = { EAtlantaSurface::BrickRed, EAtlantaSurface::BrickBrown, EAtlantaSurface::BrickCream };
	const EAtlantaSurface AwningColors[] = { EAtlantaSurface::AwningGreen, EAtlantaSurface::AwningRed, EAtlantaSurface::AwningNavy };
	const EAtlantaSurface Brick = Bricks[Rng.RandRange(0, 2)];
	const EAtlantaSurface Awning = AwningColors[Rng.RandRange(0, 2)];
	const EAtlantaSurface Trim = Brick == EAtlantaSurface::BrickCream ? EAtlantaSurface::BrickBrown : EAtlantaSurface::Limestone;

	AddFootprintBox(Brick, Rect, Ground, Top);

	constexpr double StorefrontTop = 360.0;
	constexpr double WindowWidth = 120.0;
	constexpr double WindowHeight = 180.0;
	constexpr double WindowPitch = 300.0;

	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		// Upper floors: punched windows, with stone sills on the street sides.
		const int32 Columns = FMath::FloorToInt((Facade.Length - 100.0) / WindowPitch);
		const double FirstWindow = (Facade.Length - (Columns - 1) * WindowPitch) * 0.5;
		for (double FloorZ = Ground + StorefrontTop + 100.0; FloorZ + WindowHeight <= Top - 120.0; FloorZ += BrickFloorHeight)
		{
			for (int32 Column = 0; Column < Columns; ++Column)
			{
				const double WindowCenter = FirstWindow + Column * WindowPitch;
				const FVector WindowWorld(Facade.Start + Facade.Along * WindowCenter, FloorZ);
				AddFacadeBox(WindowSurfaceAt(WindowWorld), Facade, WindowCenter - WindowWidth * 0.5, WindowWidth, 0.0, 3.0, FloorZ, FloorZ + WindowHeight);
				if (Facade.bFacesStreet)
				{
					AddFacadeBox(Trim, Facade, WindowCenter - WindowWidth * 0.5 - 10.0, WindowWidth + 20.0, 0.0, 7.0, FloorZ - 10.0, FloorZ);
				}
			}
		}

		if (Facade.bFacesStreet)
		{
			// Storefront: glass band, stone lintel and one awning per bay.
			AddFacadeBox(EAtlantaSurface::GlassDark, Facade, 60.0, Facade.Length - 120.0, 0.0, 3.0, Ground + 20.0, Ground + 300.0);
			AddFacadeBox(Trim, Facade, 0.0, Facade.Length, 0.0, 10.0, Ground + 300.0, Ground + 340.0);

			const int32 Bays = FMath::Max(1, FMath::FloorToInt(Facade.Length / 600.0));
			const double BayWidth = Facade.Length / Bays;
			for (int32 Bay = 0; Bay < Bays; ++Bay)
			{
				AddFacadeBox(Awning, Facade, Bay * BayWidth + 50.0, BayWidth - 100.0, 0.0, 130.0, Ground + 285.0, Ground + 300.0);
				AddFacadeBox(Awning, Facade, Bay * BayWidth + 50.0, BayWidth - 100.0, 120.0, 10.0, Ground + 255.0, Ground + 300.0);
			}
		}

		AddFacadeBox(Trim, Facade, -40.0, Facade.Length + 80.0, 0.0, 40.0, Top - 70.0, Top - 10.0);
	}

	AddFootprintBox(EAtlantaSurface::Roof, Rect.ExpandBy(-40.0), Top, Top + 4.0, EAtlantaCollision::None);
	BuildRooftop(Rect, Top, Rng);

	if (bWaterTower)
	{
		// Timber tank on a steel stand, the classic downtown rooftop silhouette.
		const FVector2D TowerCenter = Rect.GetCenter() + FVector2D(Rect.GetSize().X * 0.2, -Rect.GetSize().Y * 0.2);
		constexpr double LegHeight = 380.0;
		for (const double LegX : { -150.0, 150.0 })
		{
			for (const double LegY : { -150.0, 150.0 })
			{
				City.AddBox(EAtlantaSurface::MetalDark, FVector(TowerCenter + FVector2D(LegX, LegY), Top + LegHeight * 0.5), FVector(16.0, 16.0, LegHeight), EAtlantaCollision::None);
			}
		}
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(TowerCenter, Top + LegHeight - 10.0), 215.f, 20.f, EAtlantaCollision::None);
		City.AddCylinder(EAtlantaSurface::CounterWood, FVector(TowerCenter, Top + LegHeight + 10.0), 200.f, 380.f, EAtlantaCollision::None);
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(TowerCenter, Top + LegHeight + 390.0), 210.f, 40.f, EAtlantaCollision::None);
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(TowerCenter, Top + LegHeight + 430.0), 140.f, 40.f, EAtlantaCollision::None);
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(TowerCenter, Top + LegHeight + 470.0), 70.f, 40.f, EAtlantaCollision::None);
	}
}

void FAtlantaCityBuilder::BuildShopRow(const FBox2D& Rect, float Height, const FString& SignText, FRandomStream& Rng)
{
	BuildBrickBuilding(Rect, Height, false, Rng);
	if (SignText.IsEmpty())
	{
		return;
	}

	// Sign band between the storefront lintel and the first-floor windows.
	const double Ground = GroundZ();
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		if (!Facade.bFacesStreet)
		{
			continue;
		}
		AddFacadeBox(EAtlantaSurface::AwningNavy, Facade, 80.0, Facade.Length - 160.0, 0.0, 12.0, Ground + 345.0, Ground + 425.0);
		const FVector2D SignCenter = Facade.Start + Facade.Along * (Facade.Length * 0.5) + Facade.Out * 14.0;
		City.AddSign(SignText, FVector(SignCenter, Ground + 385.0), YawOf(Facade.Out), 46.f, FColor(245, 240, 228));
	}
}

void FAtlantaCityBuilder::BuildRooftop(const FBox2D& Rect, float RoofZ, FRandomStream& Rng)
{
	// Up to three HVAC units. Every random value is drawn even when a unit is skipped.
	const FVector2D Size = Rect.GetSize();
	for (int32 Unit = 0; Unit < 3; ++Unit)
	{
		const float PlaceRoll = Rng.FRand();
		const float SpotU = Rng.FRandRange(0.2f, 0.8f);
		const float SpotV = Rng.FRandRange(0.2f, 0.8f);
		const float UnitWidth = Rng.FRandRange(180.f, 420.f);
		const float UnitDepth = Rng.FRandRange(180.f, 320.f);
		const float UnitHeight = Rng.FRandRange(120.f, 220.f);
		if (Unit > 0 && PlaceRoll < 0.25f)
		{
			continue;
		}

		const FVector2D Spot(Rect.Min.X + Size.X * SpotU, Rect.Min.Y + Size.Y * SpotV);
		City.AddBox(EAtlantaSurface::MetalLight, FVector(Spot, RoofZ + UnitHeight * 0.5), FVector(UnitWidth, UnitDepth, UnitHeight), EAtlantaCollision::None);
		City.AddCylinder(EAtlantaSurface::MetalDark, FVector(Spot, RoofZ + UnitHeight), FMath::Min(UnitWidth, UnitDepth) * 0.3f, 20.f, EAtlantaCollision::None);
	}
}

void FAtlantaCityBuilder::AddSlabWithOpening(EAtlantaSurface Surface, const FBox2D& Outer, const FBox2D& Opening, float TopZ, float Thickness)
{
	// Up to four boxes around a rectangular hole: south and north strips at full width,
	// then the pieces west and east of the hole.
	const double BottomZ = TopZ - Thickness;
	if (Opening.Min.X > Outer.Min.X)
	{
		AddFootprintBox(Surface, MakeRect(Outer.Min.X, Outer.Min.Y, Opening.Min.X, Outer.Max.Y), BottomZ, TopZ);
	}
	if (Opening.Max.X < Outer.Max.X)
	{
		AddFootprintBox(Surface, MakeRect(Opening.Max.X, Outer.Min.Y, Outer.Max.X, Outer.Max.Y), BottomZ, TopZ);
	}
	if (Opening.Min.Y > Outer.Min.Y)
	{
		AddFootprintBox(Surface, MakeRect(Opening.Min.X, Outer.Min.Y, Opening.Max.X, Opening.Min.Y), BottomZ, TopZ);
	}
	if (Opening.Max.Y < Outer.Max.Y)
	{
		AddFootprintBox(Surface, MakeRect(Opening.Min.X, Opening.Max.Y, Opening.Max.X, Outer.Max.Y), BottomZ, TopZ);
	}
}

void FAtlantaCityBuilder::AddRampAlongY(const FBox2D& Lane, float ZAtMinY, float ZAtMaxY, float Thickness)
{
	// A tilted box whose top surface runs from (Lane.Min.Y, ZAtMinY) to (Lane.Max.Y, ZAtMaxY).
	// Rotating about +X by a positive angle lifts +Y, so the sign of the rise gives the direction.
	const FVector2D LaneSize = Lane.GetSize();
	const double Rise = ZAtMaxY - ZAtMinY;
	const double SlopeLength = FMath::Sqrt(LaneSize.Y * LaneSize.Y + Rise * Rise);
	const FQuat Tilt(FVector::XAxisVector, FMath::Atan2(Rise, LaneSize.Y));

	// The box center sits half a thickness below the middle of the top surface, along the ramp normal.
	const FVector TopMiddle(Lane.GetCenter(), (ZAtMinY + ZAtMaxY) * 0.5);
	const FVector Normal = Tilt.RotateVector(FVector::UpVector);
	City.AddRotatedBox(EAtlantaSurface::Concrete, TopMiddle - Normal * (Thickness * 0.5), FVector(LaneSize.X, SlopeLength, Thickness), Tilt, EAtlantaCollision::Solid);
}

void FAtlantaCityBuilder::BuildParkingDeck(const FBox2D& Rect)
{
	// Three elevated levels plus the roof. Ramps share two lanes along the south edge:
	//   A0: lane A, ground -> L1 (rising east)     B1: lane B, L1 -> L2 (rising west)
	//   A2: lane A, L2 -> roof (rising east)
	// Each slab has a hole where the ramp below arrives, guarded by low walls; the roof is
	// reachable on foot and is the fall-damage test spot.
	const double Ground = GroundZ();
	const double X0 = Rect.Min.X;
	const double X1 = Rect.Max.X;
	const double Y0 = Rect.Min.Y;
	const double Y1 = Rect.Max.Y;
	const FBox2D LaneA = MakeRect(X0, Y0 + DeckRampStart, X0 + DeckLaneWidth, Y0 + DeckRampEnd);
	const FBox2D LaneB = MakeRect(X0 + DeckLaneWidth, Y0 + DeckRampStart, X0 + 2.0 * DeckLaneWidth, Y0 + DeckRampEnd);
	const double L1 = Ground + DeckLevelHeight;
	const double L2 = Ground + 2.0 * DeckLevelHeight;
	const double L3 = Ground + 3.0 * DeckLevelHeight;
	constexpr double CurbWallHeight = 100.0;
	constexpr double CurbWallThickness = 20.0;

	AddFootprintBox(EAtlantaSurface::ParkingAsphalt, Rect, Ground, Ground + 1.0, EAtlantaCollision::None);

	AddRampAlongY(LaneA, Ground, L1, DeckSlabThickness);
	AddSlabWithOpening(EAtlantaSurface::Concrete, Rect, LaneA, L1, DeckSlabThickness);
	AddRampAlongY(LaneB, L2, L1, DeckSlabThickness);
	AddSlabWithOpening(EAtlantaSurface::Concrete, Rect, LaneB, L2, DeckSlabThickness);
	AddRampAlongY(LaneA, L2, L3, DeckSlabThickness);
	AddSlabWithOpening(EAtlantaSurface::Concrete, Rect, LaneA, L3, DeckSlabThickness);

	auto CurbWall = [this](const FBox2D& WallRect, double FloorZ)
	{
		AddFootprintBox(EAtlantaSurface::ConcreteDark, WallRect, FloorZ, FloorZ + CurbWallHeight, EAtlantaCollision::Solid);
	};

	// Walls around each opening, except on the side where the ramp meets the slab.
	const double RampStartY = Y0 + DeckRampStart;
	const double RampEndY = Y0 + DeckRampEnd;
	const double LaneSplitX = X0 + DeckLaneWidth;
	const double LaneEndX = X0 + 2.0 * DeckLaneWidth;
	for (const double LevelZ : { L1, L3 })
	{
		CurbWall(MakeRect(LaneSplitX, RampStartY, LaneSplitX + CurbWallThickness, RampEndY), LevelZ);
		CurbWall(MakeRect(X0, RampStartY - CurbWallThickness, LaneSplitX, RampStartY), LevelZ);
	}
	CurbWall(MakeRect(LaneSplitX - CurbWallThickness, RampStartY, LaneSplitX, RampEndY), L2);
	CurbWall(MakeRect(LaneEndX, RampStartY, LaneEndX + CurbWallThickness, RampEndY), L2);
	CurbWall(MakeRect(LaneSplitX, RampEndY, LaneEndX, RampEndY + CurbWallThickness), L2);

	// Perimeter parapets on every elevated level.
	constexpr double ParapetThickness = 25.0;
	for (const double LevelZ : { L1, L2, L3 })
	{
		CurbWall(MakeRect(X0, Y0, X0 + ParapetThickness, Y1), LevelZ);
		CurbWall(MakeRect(X1 - ParapetThickness, Y0, X1, Y1), LevelZ);
		CurbWall(MakeRect(X0, Y0, X1, Y0 + ParapetThickness), LevelZ);
		CurbWall(MakeRect(X0, Y1 - ParapetThickness, X1, Y1), LevelZ);
	}

	// Columns on a 9 m grid outside the ramp lanes, ground to roof.
	for (double ColumnX = LaneEndX + 30.0; ColumnX <= X1 - 300.0; ColumnX += 900.0)
	{
		for (double ColumnY = Y0 + 450.0; ColumnY <= Y1 - 300.0; ColumnY += 900.0)
		{
			City.AddBox(EAtlantaSurface::ConcreteDark, FVector(ColumnX, ColumnY, (Ground + L3 - DeckSlabThickness) * 0.5),
				FVector(50.0, 50.0, L3 - DeckSlabThickness - Ground), EAtlantaCollision::Solid);
		}
	}

	// Stall stripes on every level: one row along the north parapet, one beside the ramp lanes.
	for (const double FloorZ : { Ground + 1.0, L1, L2, L3 })
	{
		for (double StripeY = Y0 + 200.0; StripeY <= Y1 - 200.0; StripeY += 260.0)
		{
			City.AddBox(EAtlantaSurface::LaneWhite, FVector(X1 - ParapetThickness - 270.0, StripeY, FloorZ + 0.5), FVector(500.0, 10.0, 1.0), EAtlantaCollision::None);
			City.AddBox(EAtlantaSurface::LaneWhite, FVector(LaneEndX + 350.0, StripeY, FloorZ + 0.5), FVector(500.0, 10.0, 1.0), EAtlantaCollision::None);
		}
	}

	// Signs on the street faces, on the first parapet.
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		if (Facade.bFacesStreet)
		{
			const FVector2D SignCenter = Facade.Start + Facade.Along * (Facade.Length * 0.5) + Facade.Out * 2.0;
			City.AddSign(TEXT("PUBLIC PARKING"), FVector(SignCenter, L1 + 50.0), YawOf(Facade.Out), 50.f, FColor(240, 240, 235));
		}
	}
}

void FAtlantaCityBuilder::BuildCivicDome(const FBox2D& Rect, float Height)
{
	const double Ground = GroundZ();
	const double PodiumTop = Ground + Height * 0.35;
	const FVector2D Center = Rect.GetCenter();

	// Podium: granite base course, limestone body, window bands, cornice.
	AddFootprintBox(EAtlantaSurface::GraniteRose, Rect.ExpandBy(20.0), Ground, Ground + 100.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Limestone, Rect, Ground, PodiumTop);
	AddWindowBands(Rect, Ground + 250.0, PodiumTop - 150.0, 300.0, 160.0, EAtlantaSurface::WindowDark);
	AddFootprintBox(EAtlantaSurface::Limestone, Rect.ExpandBy(50.0), PodiumTop - 60.0, PodiumTop, EAtlantaCollision::None);

	// Portico on the west side: steps, six columns, entablature with an inscription, stepped pediment.
	const double Front = Rect.Min.Y;
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 1200.0, Front - 450.0, Center.X + 1200.0, Front), Ground, Ground + 20.0);
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 1150.0, Front - 300.0, Center.X + 1150.0, Front), Ground, Ground + 40.0);
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 1100.0, Front - 150.0, Center.X + 1100.0, Front), Ground, Ground + 60.0);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center.X - 1000.0 + Index * 400.0, Front - 330.0, Ground + 20.0),
			45.f, static_cast<float>(PodiumTop - 120.0 - (Ground + 20.0)), EAtlantaCollision::Prop);
	}
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 1150.0, Front - 420.0, Center.X + 1150.0, Front), PodiumTop - 120.0, PodiumTop + 30.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 900.0, Front - 400.0, Center.X + 900.0, Front), PodiumTop + 30.0, PodiumTop + 130.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::Limestone, MakeRect(Center.X - 450.0, Front - 380.0, Center.X + 450.0, Front), PodiumTop + 130.0, PodiumTop + 200.0, EAtlantaCollision::None);
	AddFootprintBox(EAtlantaSurface::GlassDark, MakeRect(Center.X - 200.0, Front - 3.0, Center.X + 200.0, Front), Ground + 60.0, Ground + 400.0, EAtlantaCollision::None);
	City.AddSign(TEXT("HALL OF RECORDS"), FVector(Center.X, Front - 423.0, PodiumTop - 45.0), YawOf(FVector2D(0.0, -1.0)), 55.f, FColor(70, 62, 52));

	// Drum ringed with pilasters, gold dome (its lower half hides inside the drum), lantern.
	const float DrumRadius = static_cast<float>(Rect.GetSize().GetMin() * 0.5 * 0.55);
	const double DrumHeight = Height * 0.25;
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, PodiumTop), DrumRadius + 60.f, 80.f, EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, PodiumTop), DrumRadius, static_cast<float>(DrumHeight), EAtlantaCollision::None);
	constexpr int32 Pilasters = 16;
	for (int32 Index = 0; Index < Pilasters; ++Index)
	{
		const double Angle = Index * UE_TWO_PI / Pilasters;
		const FVector2D Spot = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (DrumRadius + 20.0);
		City.AddCylinder(EAtlantaSurface::Limestone, FVector(Spot, PodiumTop + 80.0), 28.f, static_cast<float>(DrumHeight - 80.0), EAtlantaCollision::None);
	}
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, PodiumTop + DrumHeight - 40.0), DrumRadius + 50.f, 60.f, EAtlantaCollision::None);

	const double DomeBase = PodiumTop + DrumHeight;
	City.AddSphere(EAtlantaSurface::CrownGold, FVector(Center, DomeBase), DrumRadius);
	City.AddCylinder(EAtlantaSurface::Limestone, FVector(Center, DomeBase + DrumRadius - 60.0), 110.f, 320.f, EAtlantaCollision::None);
	City.AddSphere(EAtlantaSurface::CrownGold, FVector(Center, DomeBase + DrumRadius + 300.0), 70.f);
}
