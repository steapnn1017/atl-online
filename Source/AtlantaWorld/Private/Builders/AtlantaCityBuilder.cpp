#include "Builders/AtlantaCityBuilder.h"

FAtlantaCityBuilder::FAtlantaCityBuilder(UWorld& InWorld, AAtlantaCityActor& InCity, const FAtlantaCityLayout& InLayout, bool bInSpawnGameplayActors)
	: World(InWorld)
	, City(InCity)
	, Layout(InLayout)
	, bSpawnGameplayActors(bInSpawnGameplayActors)
{
	Minimap.PlayableBounds = Layout.GetPlayableBounds();
}

void FAtlantaCityBuilder::Build()
{
	BuildGround();
	for (const FAtlantaBlockPlan& Block : Layout.Blocks)
	{
		BuildBlock(Block);
	}
	BuildMarkings();
	BuildTrafficSignals();
	BuildStreetNameSigns();
	BuildOuterRing();
	BuildSkyline();
	BuildBoundary();
}

void FAtlantaCityBuilder::BuildGround()
{
	// Road surface everywhere; blocks sit on it as raised platforms. 100 m tiles keep each
	// piece's distance field at a usable resolution for Lumen.
	constexpr double TileSize = 10000.0;
	constexpr int32 TilesPerSide = 20;
	constexpr double Thickness = 100.0;
	const double FirstCenter = -(TilesPerSide - 1) * 0.5 * TileSize;

	for (int32 TileX = 0; TileX < TilesPerSide; ++TileX)
	{
		for (int32 TileY = 0; TileY < TilesPerSide; ++TileY)
		{
			const FVector Center(FirstCenter + TileX * TileSize, FirstCenter + TileY * TileSize, -Thickness * 0.5);
			City.AddBox(EAtlantaSurface::Asphalt, Center, FVector(TileSize, TileSize, Thickness));
		}
	}
}

void FAtlantaCityBuilder::BuildBlock(const FAtlantaBlockPlan& Block)
{
	// One stream per block: editing one block never reshuffles the others.
	FRandomStream Rng(Layout.Seed * 31 + Block.Row * 7919 + Block.Col * 104729);

	BuildPlatform(Block.Row, Block.Col, true);
	CurrentLot = Layout.GetLotRect(Block.Row, Block.Col);

	// Open spaces (plazas, parks) keep their props clear of the buildings that share the lot.
	TArray<FBox2D> Occupied;
	for (const FAtlantaParcel& Parcel : Block.Parcels)
	{
		if (Parcel.Kind != EAtlantaBuildingKind::Plaza && Parcel.Kind != EAtlantaBuildingKind::Park)
		{
			Occupied.Add(LotToWorld(Block, Parcel.Rect));
		}
	}

	for (const FAtlantaParcel& Parcel : Block.Parcels)
	{
		BuildParcel(Parcel, LotToWorld(Block, Parcel.Rect), Occupied, Rng);
	}

	BuildStreetFurniture(Block, Rng);
}

void FAtlantaCityBuilder::BuildOuterRing()
{
	// One ring of blocks just outside the playable area so streets do not end in a void.
	// Visual only: plain masses with ribbon windows, taller to the north (towards Midtown).
	FRandomStream Rng(Layout.Seed + 17);
	const EAtlantaSurface Facades[] = {
		EAtlantaSurface::BrickRed, EAtlantaSurface::BrickBrown, EAtlantaSurface::BrickCream,
		EAtlantaSurface::Limestone, EAtlantaSurface::Concrete, EAtlantaSurface::GlassBlue, EAtlantaSurface::GlassGreen };

	for (int32 Row = -1; Row <= Layout.Rows; ++Row)
	{
		for (int32 Col = -1; Col <= Layout.Cols; ++Col)
		{
			const bool bPlayable = Row >= 0 && Row < Layout.Rows && Col >= 0 && Col < Layout.Cols;
			if (bPlayable)
			{
				continue;
			}

			BuildPlatform(Row, Col, false);

			const FBox2D Lot = Layout.GetLotRect(Row, Col);
			const FVector2D LotCenter = Lot.GetCenter();
			const bool bSplitAlongX = Rng.FRand() < 0.5f;
			const double HeightScale = Row < 0 ? 1.8 : 1.0;

			for (int32 Half = 0; Half < 2; ++Half)
			{
				const double Inset = Rng.FRandRange(0.f, 400.f);
				const double MassHeight = Rng.FRandRange(1200.f, 4200.f) * HeightScale;
				const EAtlantaSurface Surface = Facades[Rng.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Facades)) - 1)];

				FBox2D Mass = Lot;
				if (bSplitAlongX)
				{
					if (Half == 0) { Mass.Max.X = LotCenter.X - 100.0; } else { Mass.Min.X = LotCenter.X + 100.0; }
				}
				else
				{
					if (Half == 0) { Mass.Max.Y = LotCenter.Y - 100.0; } else { Mass.Min.Y = LotCenter.Y + 100.0; }
				}
				Mass = Mass.ExpandBy(-Inset);

				const double Top = GroundZ() + MassHeight;
				AddFootprintBox(Surface, Mass, GroundZ(), Top, EAtlantaCollision::None);
				AddWindowBands(Mass, GroundZ() + 350.0, Top - 100.0, 360.0, 150.0, EAtlantaSurface::WindowDark);
				AddFootprintBox(EAtlantaSurface::ConcreteDark, Mass.ExpandBy(20.0), Top, Top + 60.0, EAtlantaCollision::None);
			}
		}
	}
}

void FAtlantaCityBuilder::BuildSkyline()
{
	// Distant silhouettes that are never reached: a Midtown cluster to the north and a low ring
	// around the rest of the horizon. No collision and no shadows, so they cost very little.
	FRandomStream Rng(Layout.Seed + 29);
	const FVector2D OuterRingHalf((Layout.Rows + 1) * 0.5 * Layout.GetPitch() + Layout.PlatformSize * 0.5,
		(Layout.Cols + 1) * 0.5 * Layout.GetPitch() + Layout.PlatformSize * 0.5);

	for (int32 Index = 0; Index < 28; ++Index)
	{
		const FVector2D Center(Rng.FRandRange(52000.f, 76000.f), Rng.FRandRange(-26000.f, 26000.f));
		const FVector2D Size(Rng.FRandRange(2200.f, 4400.f), Rng.FRandRange(2200.f, 4400.f));
		const double TowerHeight = Rng.FRandRange(9000.f, 26000.f);
		const EAtlantaSurface Surface = Rng.FRand() < 0.6f ? EAtlantaSurface::SkylineGlass : EAtlantaSurface::SkylineStone;
		const float CrownRoll = Rng.FRand();

		const FBox2D Footprint(Center - Size * 0.5, Center + Size * 0.5);
		AddFootprintBox(Surface, Footprint, 0.0, TowerHeight, EAtlantaCollision::None);
		if (CrownRoll < 0.35f)
		{
			AddFootprintBox(Surface, Footprint.ExpandBy(-Size.GetMin() * 0.2), TowerHeight, TowerHeight * 1.08, EAtlantaCollision::None);
		}
		else if (CrownRoll < 0.55f)
		{
			City.AddCylinder(EAtlantaSurface::SkylineStone, FVector(Center, TowerHeight), 40.f, 2500.f, EAtlantaCollision::None);
		}
	}

	for (int32 Index = 0; Index < 70; ++Index)
	{
		const double Angle = Rng.FRandRange(0.f, static_cast<float>(UE_TWO_PI));
		const double Radius = Rng.FRandRange(36000.f, 60000.f);
		const FVector2D Size(Rng.FRandRange(2000.f, 5000.f), Rng.FRandRange(2000.f, 5000.f));
		const double MassHeight = Rng.FRandRange(1500.f, 7000.f);
		const EAtlantaSurface Surface = Rng.FRand() < 0.5f ? EAtlantaSurface::SkylineGlass : EAtlantaSurface::SkylineStone;

		const FVector2D Center(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius);
		const bool bInsideMidtown = Center.X > 45000.0 && FMath::Abs(Center.Y) < 30000.0;
		// Keep masses off the outer ring of blocks, whose reach grows with the district size.
		const bool bOverOuterRing = FMath::Abs(Center.X) < OuterRingHalf.X + Size.X * 0.5 && FMath::Abs(Center.Y) < OuterRingHalf.Y + Size.Y * 0.5;
		if (!bInsideMidtown && !bOverOuterRing)
		{
			AddFootprintBox(Surface, FBox2D(Center - Size * 0.5, Center + Size * 0.5), 0.0, MassHeight, EAtlantaCollision::None);
		}
	}
}

void FAtlantaCityBuilder::BuildBoundary()
{
	// Invisible walls just outside the playable rectangle, tall enough that no roof jump clears them.
	const FBox2D Bounds = Layout.GetPlayableBounds();
	const FVector2D BoundsCenter = Bounds.GetCenter();
	const FVector2D BoundsSize = Bounds.GetSize();
	constexpr double WallHeight = 20000.0;
	constexpr double WallThickness = 200.0;

	City.AddPawnBlocker(FVector(Bounds.Max.X + WallThickness * 0.5, BoundsCenter.Y, WallHeight * 0.5),
		FVector(WallThickness, BoundsSize.Y + 2.0 * WallThickness, WallHeight));
	City.AddPawnBlocker(FVector(Bounds.Min.X - WallThickness * 0.5, BoundsCenter.Y, WallHeight * 0.5),
		FVector(WallThickness, BoundsSize.Y + 2.0 * WallThickness, WallHeight));
	City.AddPawnBlocker(FVector(BoundsCenter.X, Bounds.Max.Y + WallThickness * 0.5, WallHeight * 0.5),
		FVector(BoundsSize.X + 2.0 * WallThickness, WallThickness, WallHeight));
	City.AddPawnBlocker(FVector(BoundsCenter.X, Bounds.Min.Y - WallThickness * 0.5, WallHeight * 0.5),
		FVector(BoundsSize.X + 2.0 * WallThickness, WallThickness, WallHeight));

	// Every street that leaves the playable area ends in a visible road closure.
	constexpr double Inset = 60.0;
	for (int32 Index = 0; Index <= Layout.Cols; ++Index)
	{
		const double StreetY = Layout.GetNorthSouthStreetY(Index);
		BuildRoadClosure(FVector2D(Bounds.Max.X - Inset, StreetY), FVector2D(-1.0, 0.0));
		BuildRoadClosure(FVector2D(Bounds.Min.X + Inset, StreetY), FVector2D(1.0, 0.0));
	}
	for (int32 Index = 0; Index <= Layout.Rows; ++Index)
	{
		const double StreetX = Layout.GetEastWestStreetX(Index);
		BuildRoadClosure(FVector2D(StreetX, Bounds.Min.Y + Inset), FVector2D(0.0, 1.0));
		BuildRoadClosure(FVector2D(StreetX, Bounds.Max.Y - Inset), FVector2D(0.0, -1.0));
	}
}

void FAtlantaCityBuilder::BuildRoadClosure(const FVector2D& Center, const FVector2D& Inward)
{
	// Jersey barriers across the road and a "ROAD CLOSED" board facing back into the city.
	const FVector2D Across(-Inward.Y, Inward.X);
	const FQuat AcrossRotation = FRotator(0.f, YawOf(Across), 0.f).Quaternion();
	constexpr int32 Segments = 4;
	constexpr double SegmentLength = 300.0;
	constexpr double Gap = 25.0;
	const double TotalLength = Segments * SegmentLength + (Segments - 1) * Gap;

	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const double Offset = -TotalLength * 0.5 + SegmentLength * 0.5 + Index * (SegmentLength + Gap);
		const FVector2D SegmentCenter = Center + Across * Offset;
		City.AddRotatedBox(EAtlantaSurface::BarrierConcrete, FVector(SegmentCenter, 15.0), FVector(SegmentLength, 60.0, 30.0), AcrossRotation, EAtlantaCollision::Prop);
		City.AddRotatedBox(EAtlantaSurface::BarrierConcrete, FVector(SegmentCenter, 55.0), FVector(SegmentLength, 30.0, 50.0), AcrossRotation, EAtlantaCollision::Prop);
		City.AddRotatedBox(EAtlantaSurface::BarrierOrange, FVector(SegmentCenter, 70.0), FVector(SegmentLength * 0.6, 32.0, 10.0), AcrossRotation, EAtlantaCollision::None);
	}

	const FVector2D BoardCenter = Center - Inward * 80.0;
	for (const double LegOffset : { -120.0, 120.0 })
	{
		City.AddBox(EAtlantaSurface::MetalDark, FVector(BoardCenter + Across * LegOffset, 110.0), FVector(8.0, 8.0, 220.0), EAtlantaCollision::None);
	}
	City.AddRotatedBox(EAtlantaSurface::BarrierOrange, FVector(BoardCenter, 185.0), FVector(320.0, 6.0, 80.0), AcrossRotation, EAtlantaCollision::None);
	City.AddSign(TEXT("ROAD CLOSED"), FVector(BoardCenter + Inward * 4.0, 185.0), YawOf(Inward), 40.f, FColor(250, 248, 240));
}

FBox2D FAtlantaCityBuilder::LotToWorld(const FAtlantaBlockPlan& Block, const FBox2D& LotRect) const
{
	const FVector2D BlockCenter = Layout.GetBlockCenter(Block.Row, Block.Col);
	return FBox2D(LotRect.Min + BlockCenter, LotRect.Max + BlockCenter);
}

TArray<FAtlantaFacade> FAtlantaCityBuilder::GetFacades(const FBox2D& Rect) const
{
	constexpr double EdgeTolerance = 1.0;
	const FVector2D Size = Rect.GetSize();

	TArray<FAtlantaFacade> Facades;
	Facades.SetNum(4);

	FAtlantaFacade& North = Facades[0];
	North.Start = FVector2D(Rect.Max.X, Rect.Min.Y);
	North.Along = FVector2D(0.0, 1.0);
	North.Out = FVector2D(1.0, 0.0);
	North.Length = Size.Y;
	North.bFacesStreet = FMath::Abs(Rect.Max.X - CurrentLot.Max.X) < EdgeTolerance;

	FAtlantaFacade& South = Facades[1];
	South.Start = FVector2D(Rect.Min.X, Rect.Min.Y);
	South.Along = FVector2D(0.0, 1.0);
	South.Out = FVector2D(-1.0, 0.0);
	South.Length = Size.Y;
	South.bFacesStreet = FMath::Abs(Rect.Min.X - CurrentLot.Min.X) < EdgeTolerance;

	FAtlantaFacade& East = Facades[2];
	East.Start = FVector2D(Rect.Min.X, Rect.Max.Y);
	East.Along = FVector2D(1.0, 0.0);
	East.Out = FVector2D(0.0, 1.0);
	East.Length = Size.X;
	East.bFacesStreet = FMath::Abs(Rect.Max.Y - CurrentLot.Max.Y) < EdgeTolerance;

	FAtlantaFacade& West = Facades[3];
	West.Start = FVector2D(Rect.Min.X, Rect.Min.Y);
	West.Along = FVector2D(1.0, 0.0);
	West.Out = FVector2D(0.0, -1.0);
	West.Length = Size.X;
	West.bFacesStreet = FMath::Abs(Rect.Min.Y - CurrentLot.Min.Y) < EdgeTolerance;

	return Facades;
}

void FAtlantaCityBuilder::AddFacadeBox(EAtlantaSurface Surface, const FAtlantaFacade& Facade, double AlongStart, double AlongLength,
	double OutStart, double OutDepth, double ZMin, double ZMax, EAtlantaCollision Collision)
{
	const FVector2D Center2D = Facade.Start + Facade.Along * (AlongStart + AlongLength * 0.5) + Facade.Out * (OutStart + OutDepth * 0.5);
	const bool bAlongY = FMath::Abs(Facade.Along.Y) > 0.5;
	const FVector Size(bAlongY ? OutDepth : AlongLength, bAlongY ? AlongLength : OutDepth, ZMax - ZMin);
	City.AddBox(Surface, FVector(Center2D, (ZMin + ZMax) * 0.5), Size, Collision);
}

void FAtlantaCityBuilder::AddFootprintBox(EAtlantaSurface Surface, const FBox2D& Rect, double ZMin, double ZMax, EAtlantaCollision Collision)
{
	const FVector2D Size = Rect.GetSize();
	City.AddBox(Surface, FVector(Rect.GetCenter(), (ZMin + ZMax) * 0.5), FVector(Size.X, Size.Y, ZMax - ZMin), Collision);
}

void FAtlantaCityBuilder::AddWindowBands(const FBox2D& Rect, double ZMin, double ZMax, double FloorHeight, double BandHeight, EAtlantaSurface Surface)
{
	for (const FAtlantaFacade& Facade : GetFacades(Rect))
	{
		for (double BandZ = ZMin; BandZ + BandHeight <= ZMax; BandZ += FloorHeight)
		{
			// Dark ribbon windows light up floor by floor at night; other surfaces stay as given.
			const FVector BandCenter(Facade.Start + Facade.Along * (Facade.Length * 0.5), BandZ);
			const EAtlantaSurface BandSurface = Surface == EAtlantaSurface::WindowDark ? WindowSurfaceAt(BandCenter) : Surface;
			AddFacadeBox(BandSurface, Facade, 0.0, Facade.Length, 0.0, 3.0, BandZ, BandZ + BandHeight);
		}
	}
}

EAtlantaSurface FAtlantaCityBuilder::WindowSurfaceAt(const FVector& WindowCenter)
{
	const uint32 Hash = HashCombineFast(HashCombineFast(GetTypeHash(FMath::RoundToDouble(WindowCenter.X)),
		GetTypeHash(FMath::RoundToDouble(WindowCenter.Y))), GetTypeHash(FMath::RoundToDouble(WindowCenter.Z)));
	return Hash % 100u < 35u ? EAtlantaSurface::WindowLit : EAtlantaSurface::WindowDark;
}

float FAtlantaCityBuilder::YawOf(const FVector2D& Direction)
{
	return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)));
}
