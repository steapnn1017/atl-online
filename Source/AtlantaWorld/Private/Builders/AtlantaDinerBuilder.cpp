#include "Builders/AtlantaCityBuilder.h"

#include "AtlantaWorldLog.h"

/*
 * The enterable diner (MAGNOLIA DINER in the default layout).
 *
 * Drawn for a 20 x 14 m parcel whose north (+X) and east (+Y) sides face streets:
 *   - entrance: a glass door in the north wall, big windows on both street sides
 *   - dining room: a long counter with stools, a back bar, four booths along the east windows,
 *     a checkered floor
 *   - kitchen along the south wall behind a partition with a pass-through and a metal door
 * Interior positions are offsets in cm from the parcel's south-west corner: U runs north (+X),
 * V runs east (+Y). The dining room and the kitchen each have their own light switch.
 */

void FAtlantaCityBuilder::BuildDiner(const FBox2D& Rect, const FString& SignText)
{
	FRandomStream DinerRng(Layout.Seed + 211);

	constexpr double PlanLength = 2000.0;
	constexpr double PlanWidth = 1400.0;
	if (!Rect.GetSize().Equals(FVector2D(PlanLength, PlanWidth), 1.0))
	{
		UE_LOG(LogAtlantaWorld, Warning, TEXT("Diner parcel is %s cm but the interior is drawn for %.0f x %.0f cm; building a closed shop instead."),
			*Rect.GetSize().ToString(), PlanLength, PlanWidth);
		BuildShopRow(Rect, 420.f, SignText, DinerRng);
		return;
	}

	const FVector2D Origin = Rect.Min;
	const auto Area = [&Origin](double UMin, double VMin, double UMax, double VMax)
	{
		return FBox2D(Origin + FVector2D(UMin, VMin), Origin + FVector2D(UMax, VMax));
	};
	const auto Spot = [&Origin](double PointU, double PointV)
	{
		return Origin + FVector2D(PointU, PointV);
	};

	using S = EAtlantaSurface;
	const double FloorZ = GroundZ();
	const double CeilingZ = FloorZ + 380.0;
	const double RoofZ = FloorZ + 410.0;
	constexpr double WallDepth = 25.0;
	const double FrontU = PlanLength - WallDepth;
	const double EastV = PlanWidth - WallDepth;
	constexpr double PartitionU = 600.0;
	const S Wall = S::BrickRed;

	const auto AddDinerWindow = [this, Wall, FloorZ, CeilingZ](const FBox2D& Opening, bool bAlongX)
	{
		AddShopWindow(Opening, bAlongX, Wall, FloorZ, FloorZ + 80.0, FloorZ + 300.0, CeilingZ);
	};

	// Shell: solid south and west walls, roof slab, ceiling paint.
	AddFootprintBox(Wall, Area(0.0, 0.0, WallDepth, PlanWidth), FloorZ, CeilingZ);
	AddFootprintBox(Wall, Area(WallDepth, 0.0, FrontU, WallDepth), FloorZ, CeilingZ);
	AddFootprintBox(S::Roof, Rect, CeilingZ, RoofZ);
	AddFootprintBox(S::StoreWall, Area(WallDepth, WallDepth, FrontU, EastV), CeilingZ - 1.0, CeilingZ, EAtlantaCollision::None);

	// North wall, the street front: piers, two windows and the entrance with its frame.
	const double NorthPiers[][2] = { { 0.0, 100.0 }, { 590.0, 600.0 }, { 700.0, 750.0 }, { 1310.0, PlanWidth } };
	for (const auto& Pier : NorthPiers)
	{
		AddFootprintBox(Wall, Area(FrontU, Pier[0], PlanLength, Pier[1]), FloorZ, CeilingZ);
	}
	AddDinerWindow(Area(FrontU, 100.0, PlanLength, 590.0), false);
	AddDinerWindow(Area(FrontU, 750.0, PlanLength, 1310.0), false);
	AddFootprintBox(Wall, Area(FrontU, 600.0, PlanLength, 700.0), FloorZ + 230.0, CeilingZ);
	AddFootprintBox(S::Aluminum, Area(FrontU - 1.0, 600.0, PlanLength + 1.0, 605.0), FloorZ, FloorZ + 230.0, EAtlantaCollision::None);
	AddFootprintBox(S::Aluminum, Area(FrontU - 1.0, 695.0, PlanLength + 1.0, 700.0), FloorZ, FloorZ + 230.0, EAtlantaCollision::None);
	AddFootprintBox(S::Aluminum, Area(FrontU - 1.0, 600.0, PlanLength + 1.0, 700.0), FloorZ + 215.0, FloorZ + 230.0, EAtlantaCollision::None);
	// Hinge on the west jamb, yaw 0: the panel spans +Y and its front faces the street.
	SpawnDoor(FVector(Spot(PlanLength - WallDepth * 0.5, 600.0), FloorZ), 0.f, EAtlantaDoorStyle::Glass);

	// East wall: solid along the kitchen, one long window over the booths.
	AddFootprintBox(Wall, Area(0.0, EastV, 650.0, PlanWidth), FloorZ, CeilingZ);
	AddFootprintBox(Wall, Area(1925.0, EastV, FrontU, PlanWidth), FloorZ, CeilingZ);
	AddDinerWindow(Area(650.0, EastV, 1925.0, PlanWidth), true);

	// Floors: plain tile in the kitchen, a black and white checkerboard in the dining room.
	AddFootprintBox(S::TileLight, Area(WallDepth, WallDepth, FrontU, EastV), FloorZ, FloorZ + 1.0, EAtlantaCollision::None);
	constexpr double TileSize = 50.0;
	for (double TileU = PartitionU + WallDepth; TileU + TileSize <= FrontU + 1.0; TileU += TileSize)
	{
		for (double TileV = WallDepth; TileV + TileSize <= EastV + 1.0; TileV += TileSize)
		{
			const int32 Column = FMath::RoundToInt((TileU - PartitionU - WallDepth) / TileSize);
			const int32 Row = FMath::RoundToInt((TileV - WallDepth) / TileSize);
			if ((Column + Row) % 2 == 0)
			{
				AddFootprintBox(S::TileDark, Area(TileU, TileV, TileU + TileSize, TileV + TileSize), FloorZ + 1.0, FloorZ + 1.4, EAtlantaCollision::None);
			}
		}
	}

	// Kitchen partition: a pass-through above the shelf and a doorway with a metal door.
	const double PartitionEnd = PartitionU + WallDepth;
	AddFootprintBox(S::StoreWall, Area(PartitionU, WallDepth, PartitionEnd, 300.0), FloorZ, CeilingZ);
	AddFootprintBox(S::StoreWall, Area(PartitionU, 300.0, PartitionEnd, 700.0), FloorZ, FloorZ + 100.0);
	AddFootprintBox(S::StoreWall, Area(PartitionU, 300.0, PartitionEnd, 700.0), FloorZ + 200.0, CeilingZ);
	AddFootprintBox(S::StoreWall, Area(PartitionU, 700.0, PartitionEnd, 1100.0), FloorZ, CeilingZ);
	AddFootprintBox(S::StoreWall, Area(PartitionU, 1100.0, PartitionEnd, 1200.0), FloorZ + 225.0, CeilingZ);
	AddFootprintBox(S::StoreWall, Area(PartitionU, 1200.0, PartitionEnd, EastV), FloorZ, CeilingZ);
	AddFootprintBox(S::DinerChrome, Area(PartitionU - 10.0, 300.0, PartitionEnd + 10.0, 700.0), FloorZ + 100.0, FloorZ + 104.0, EAtlantaCollision::Prop);
	AddFootprintBox(S::MetalDark, Area(PartitionU - 1.0, 1100.0, PartitionEnd + 1.0, 1105.0), FloorZ, FloorZ + 225.0, EAtlantaCollision::None);
	AddFootprintBox(S::MetalDark, Area(PartitionU - 1.0, 1195.0, PartitionEnd + 1.0, 1200.0), FloorZ, FloorZ + 225.0, EAtlantaCollision::None);
	// Hinge on the west jamb, yaw 0: the panel spans +Y, its front faces the dining room.
	SpawnDoor(FVector(Spot(PartitionU + WallDepth * 0.5, 1100.0), FloorZ), 0.f, EAtlantaDoorStyle::Metal);
	City.AddSign(TEXT("KITCHEN"), FVector(Spot(PartitionEnd + 1.0, 1150.0), FloorZ + 250.0), 0.f, 14.f, FColor(45, 45, 48));

	// Kitchen: line counter with a griddle and hood, a prep table, a fridge, a dish rack.
	AddFootprintBox(S::MetalLight, Area(100.0, WallDepth, 560.0, 95.0), FloorZ, FloorZ + 90.0);
	AddFootprintBox(S::MetalDark, Area(150.0, 30.0, 350.0, 90.0), FloorZ + 90.0, FloorZ + 95.0, EAtlantaCollision::None);
	AddFootprintBox(S::MetalLight, Area(120.0, WallDepth, 380.0, 110.0), FloorZ + 200.0, FloorZ + 260.0, EAtlantaCollision::None);
	AddFootprintBox(S::MetalLight, Area(250.0, 500.0, 450.0, 900.0), FloorZ, FloorZ + 90.0);
	AddFootprintBox(S::MetalLight, Area(WallDepth, 1100.0, 95.0, 1350.0), FloorZ, FloorZ + 200.0);
	AddFootprintBox(S::MetalLight, Area(WallDepth, 700.0, 60.0, 1000.0), FloorZ, FloorZ + 180.0, EAtlantaCollision::Prop);

	// Counter with a pie case, and the back bar with coffee machines and shelves of mugs.
	AddFootprintBox(S::DinerChrome, Area(760.0, 380.0, 1650.0, 450.0), FloorZ, FloorZ + 100.0);
	AddFootprintBox(S::ShelfWhite, Area(750.0, 370.0, 1660.0, 460.0), FloorZ + 100.0, FloorZ + 105.0, EAtlantaCollision::Prop);
	AddFootprintBox(S::GlassDark, Area(1450.0, 385.0, 1600.0, 445.0), FloorZ + 105.0, FloorZ + 140.0, EAtlantaCollision::None);
	AddFootprintBox(S::CounterWood, Area(760.0, WallDepth, 1650.0, 85.0), FloorZ, FloorZ + 100.0);
	AddFootprintBox(S::ShelfWhite, Area(760.0, WallDepth, 1650.0, 90.0), FloorZ + 100.0, FloorZ + 104.0, EAtlantaCollision::None);
	for (const double MachineU : { 900.0, 1150.0 })
	{
		AddFootprintBox(S::MetalDark, Area(MachineU, 30.0, MachineU + 100.0, 80.0), FloorZ + 104.0, FloorZ + 154.0, EAtlantaCollision::None);
	}
	for (const double ShelfZ : { 160.0, 200.0 })
	{
		AddFootprintBox(S::ShelfWhite, Area(760.0, WallDepth, 1650.0, 55.0), FloorZ + ShelfZ - 3.0, FloorZ + ShelfZ, EAtlantaCollision::None);
		for (double MugU = 775.0; MugU < 1640.0; MugU += 22.0)
		{
			const bool bMug = DinerRng.FRand() < 0.8f;
			if (bMug)
			{
				City.AddCylinder(S::ProductWhite, FVector(Spot(MugU, 40.0), FloorZ + ShelfZ), 4.5f, 10.f, EAtlantaCollision::None);
			}
		}
	}

	// Stools along the customer side of the counter.
	for (double StoolU = 800.0; StoolU <= 1600.0; StoolU += 100.0)
	{
		const FVector StoolBase(Spot(StoolU, 510.0), FloorZ);
		City.AddCylinder(S::DinerChrome, StoolBase, 18.f, 3.f, EAtlantaCollision::None);
		City.AddCylinder(S::DinerChrome, StoolBase, 5.f, 62.f, EAtlantaCollision::Prop);
		City.AddCylinder(S::BoothVinyl, StoolBase + FVector(0.0, 0.0, 62.0), 20.f, 10.f, EAtlantaCollision::Prop);
	}

	// Four booths along the east windows: bench, table, bench.
	for (const double BoothU : { 700.0, 1000.0, 1300.0, 1600.0 })
	{
		AddFootprintBox(S::BoothVinyl, Area(BoothU + 5.0, 1110.0, BoothU + 60.0, EastV), FloorZ, FloorZ + 45.0, EAtlantaCollision::Prop);
		AddFootprintBox(S::BoothVinyl, Area(BoothU + 5.0, 1110.0, BoothU + 22.0, EastV), FloorZ + 45.0, FloorZ + 110.0, EAtlantaCollision::Prop);
		AddFootprintBox(S::CounterWood, Area(BoothU + 110.0, 1150.0, BoothU + 190.0, EastV), FloorZ + 72.0, FloorZ + 76.0, EAtlantaCollision::Prop);
		City.AddCylinder(S::DinerChrome, FVector(Spot(BoothU + 150.0, 1260.0), FloorZ), 5.f, 72.f, EAtlantaCollision::Prop);
		AddFootprintBox(S::BoothVinyl, Area(BoothU + 240.0, 1110.0, BoothU + 295.0, EastV), FloorZ, FloorZ + 45.0, EAtlantaCollision::Prop);
		AddFootprintBox(S::BoothVinyl, Area(BoothU + 278.0, 1110.0, BoothU + 295.0, EastV), FloorZ + 45.0, FloorZ + 110.0, EAtlantaCollision::Prop);
	}

	// Lights: the dining room switch beside the entrance, the kitchen switch inside its door.
	const auto MakeRoomLights = [&Spot, CeilingZ](std::initializer_list<FVector2D> Spots, const FVector2D& PanelSize, float Lumens)
	{
		TArray<FAtlantaRoomLight> RoomLights;
		for (const FVector2D& LightSpot : Spots)
		{
			FAtlantaRoomLight& RoomLight = RoomLights.AddDefaulted_GetRef();
			RoomLight.Location = FVector(Spot(LightSpot.X, LightSpot.Y), CeilingZ - 2.0);
			RoomLight.PanelSize = PanelSize;
			RoomLight.Lumens = Lumens;
			RoomLight.AttenuationRadius = 700.f;
		}
		return RoomLights;
	};
	SpawnLightSwitch(FVector(Spot(FrontU - 1.0, 725.0), FloorZ + 120.0), 180.f,
		MakeRoomLights({ FVector2D(900.0, 415.0), FVector2D(1200.0, 415.0), FVector2D(1500.0, 415.0),
			FVector2D(850.0, 1240.0), FVector2D(1150.0, 1240.0), FVector2D(1450.0, 1240.0), FVector2D(1750.0, 1240.0),
			FVector2D(1300.0, 800.0), FVector2D(1800.0, 800.0) }, FVector2D(90.0, 90.0), 2200.f));
	SpawnLightSwitch(FVector(Spot(PartitionU - 1.0, 1260.0), FloorZ + 120.0), 180.f,
		MakeRoomLights({ FVector2D(300.0, 400.0), FVector2D(300.0, 1000.0) }, FVector2D(120.0, 60.0), 2500.f));

	// Exterior: chrome band under the roofline, an entrance canopy with a lamp, sign boards on
	// the parapet with neon tubes that glow after dark.
	AddFootprintBox(S::DinerChrome, Area(PlanLength, 0.0, PlanLength + 8.0, PlanWidth + 8.0), FloorZ + 320.0, FloorZ + 335.0, EAtlantaCollision::None);
	AddFootprintBox(S::DinerChrome, Area(0.0, PlanWidth, PlanLength, PlanWidth + 8.0), FloorZ + 320.0, FloorZ + 335.0, EAtlantaCollision::None);
	AddFootprintBox(S::Aluminum, Area(PlanLength, 560.0, PlanLength + 120.0, 740.0), FloorZ + 290.0, FloorZ + 300.0, EAtlantaCollision::None);
	City.AddLight(FVector(Spot(PlanLength + 60.0, 650.0), FloorZ + 280.0), 1200.f, FLinearColor(1.f, 0.9f, 0.78f), 500.f);

	if (!SignText.IsEmpty())
	{
		const double BoardBottom = RoofZ;
		const double BoardTop = RoofZ + 90.0;
		const FColor SignColor(250, 246, 238);

		AddFootprintBox(S::AwningRed, Area(PlanLength, 150.0, PlanLength + 12.0, 1250.0), BoardBottom, BoardTop, EAtlantaCollision::None);
		AddFootprintBox(S::NeonSign, Area(PlanLength + 12.0, 150.0, PlanLength + 16.0, 1250.0), BoardTop - 6.0, BoardTop - 2.0, EAtlantaCollision::None);
		AddFootprintBox(S::NeonSign, Area(PlanLength + 12.0, 150.0, PlanLength + 16.0, 1250.0), BoardBottom + 2.0, BoardBottom + 6.0, EAtlantaCollision::None);
		City.AddSign(SignText, FVector(Spot(PlanLength + 17.0, 700.0), (BoardBottom + BoardTop) * 0.5), 0.f, 55.f, SignColor);

		AddFootprintBox(S::AwningRed, Area(150.0, PlanWidth, 1850.0, PlanWidth + 12.0), BoardBottom, BoardTop, EAtlantaCollision::None);
		AddFootprintBox(S::NeonSign, Area(150.0, PlanWidth + 12.0, 1850.0, PlanWidth + 16.0), BoardTop - 6.0, BoardTop - 2.0, EAtlantaCollision::None);
		AddFootprintBox(S::NeonSign, Area(150.0, PlanWidth + 12.0, 1850.0, PlanWidth + 16.0), BoardBottom + 2.0, BoardBottom + 6.0, EAtlantaCollision::None);
		City.AddSign(SignText, FVector(Spot(1000.0, PlanWidth + 17.0), (BoardBottom + BoardTop) * 0.5), 90.f, 55.f, SignColor);
	}

	const double CopingTop = RoofZ + 30.0;
	AddFootprintBox(S::ConcreteDark, Area(-5.0, -5.0, PlanLength + 5.0, 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(S::ConcreteDark, Area(-5.0, PlanWidth - 30.0, PlanLength + 5.0, PlanWidth + 5.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(S::ConcreteDark, Area(-5.0, 30.0, 30.0, PlanWidth - 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	AddFootprintBox(S::ConcreteDark, Area(PlanLength - 30.0, 30.0, PlanLength + 5.0, PlanWidth - 30.0), RoofZ, CopingTop, EAtlantaCollision::None);
	BuildRooftop(Area(300.0, 250.0, 1700.0, 1150.0), static_cast<float>(RoofZ), DinerRng);
}
