#include "Builders/AtlantaCityBuilder.h"

namespace
{
	/** Markings sit 1 cm proud of the road so they never z-fight with it. */
	constexpr double MarkingHeight = 1.0;
	constexpr double LineWidth = 12.0;
	/** Zebra crossing: depth along the road and gap to the intersection box. */
	constexpr double CrosswalkDepth = 300.0;
	constexpr double CrosswalkSetback = 60.0;
	constexpr double StopLineWidth = 30.0;
	/** Signal poles stand on the sidewalk this far from the curb. */
	constexpr double SignalPoleInset = 60.0;
	constexpr double SignalArmHeight = 600.0;
	const FColor SignTextColor(245, 245, 240);
}

void FAtlantaCityBuilder::BuildPlatform(int32 Row, int32 Col, bool bPlayable)
{
	const FBox2D Platform = Layout.GetPlatformRect(Row, Col);
	const FVector2D Center = Platform.GetCenter();
	const FVector2D Size = Platform.GetSize();
	const double Curb = Layout.CurbHeight;

	AddFootprintBox(EAtlantaSurface::Sidewalk, Platform, 0.0, Curb, bPlayable ? EAtlantaCollision::Solid : EAtlantaCollision::None);

	// Curb stones: a lighter 25 cm band, 1 cm proud of the slab on the top and road side.
	constexpr double CurbWidth = 25.0;
	const double CurbTop = Curb + 0.5;
	City.AddBox(EAtlantaSurface::Curb, FVector(Platform.Max.X - CurbWidth * 0.5 + 0.5, Center.Y, CurbTop * 0.5),
		FVector(CurbWidth + 1.0, Size.Y + 2.0, CurbTop), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::Curb, FVector(Platform.Min.X + CurbWidth * 0.5 - 0.5, Center.Y, CurbTop * 0.5),
		FVector(CurbWidth + 1.0, Size.Y + 2.0, CurbTop), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::Curb, FVector(Center.X, Platform.Max.Y - CurbWidth * 0.5 + 0.5, CurbTop * 0.5),
		FVector(Size.X + 2.0, CurbWidth + 1.0, CurbTop), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::Curb, FVector(Center.X, Platform.Min.Y + CurbWidth * 0.5 - 0.5, CurbTop * 0.5),
		FVector(Size.X + 2.0, CurbWidth + 1.0, CurbTop), EAtlantaCollision::None);

	if (bPlayable)
	{
		Minimap.Platforms.Add(Platform);
	}
}

void FAtlantaCityBuilder::BuildMarkings()
{
	const double HalfRoad = Layout.RoadWidth * 0.5;

	// Lane markings on every street segment between crossings, one block past the playable
	// edge so roads visibly continue into the outer ring.
	for (int32 StreetIndex = 0; StreetIndex <= Layout.Cols; ++StreetIndex)
	{
		const double StreetY = Layout.GetNorthSouthStreetY(StreetIndex);
		for (int32 Cross = -1; Cross <= Layout.Rows; ++Cross)
		{
			const double NorthEnd = Layout.GetEastWestStreetX(Cross) - HalfRoad;
			const double SouthEnd = Layout.GetEastWestStreetX(Cross + 1) + HalfRoad;
			BuildSegmentMarkings(FVector2D(SouthEnd, StreetY), FVector2D(NorthEnd, StreetY));
		}
	}
	for (int32 StreetIndex = 0; StreetIndex <= Layout.Rows; ++StreetIndex)
	{
		const double StreetX = Layout.GetEastWestStreetX(StreetIndex);
		for (int32 Cross = -1; Cross <= Layout.Cols; ++Cross)
		{
			const double WestEnd = Layout.GetNorthSouthStreetY(Cross) + HalfRoad;
			const double EastEnd = Layout.GetNorthSouthStreetY(Cross + 1) - HalfRoad;
			BuildSegmentMarkings(FVector2D(StreetX, WestEnd), FVector2D(StreetX, EastEnd));
		}
	}

	// Zebra crossings on all four legs of every playable intersection.
	const double CrosswalkOffset = HalfRoad + CrosswalkSetback + CrosswalkDepth * 0.5;
	for (int32 NSIndex = 0; NSIndex <= Layout.Cols; ++NSIndex)
	{
		for (int32 EWIndex = 0; EWIndex <= Layout.Rows; ++EWIndex)
		{
			const FVector2D Intersection(Layout.GetEastWestStreetX(EWIndex), Layout.GetNorthSouthStreetY(NSIndex));
			BuildCrosswalk(Intersection + FVector2D(CrosswalkOffset, 0.0), FVector2D(1.0, 0.0));
			BuildCrosswalk(Intersection - FVector2D(CrosswalkOffset, 0.0), FVector2D(1.0, 0.0));
			BuildCrosswalk(Intersection + FVector2D(0.0, CrosswalkOffset), FVector2D(0.0, 1.0));
			BuildCrosswalk(Intersection - FVector2D(0.0, CrosswalkOffset), FVector2D(0.0, 1.0));
		}
	}
}

void FAtlantaCityBuilder::BuildSegmentMarkings(const FVector2D& From, const FVector2D& To)
{
	const FVector2D Delta = To - From;
	const double SegmentLength = Delta.Size();
	const double Trim = CrosswalkSetback + CrosswalkDepth + 100.0;
	if (SegmentLength <= 2.0 * Trim)
	{
		return;
	}

	const FVector2D Direction = Delta / SegmentLength;
	// Right-hand side of travel towards To (X forward, Y right).
	const FVector2D Across(-Direction.Y, Direction.X);
	const bool bAlongX = FMath::Abs(Direction.X) > 0.5;

	auto AddStripe = [this, bAlongX](EAtlantaSurface Surface, const FVector2D& StripeCenter, double LengthAlong, double WidthAcross)
	{
		const FVector StripeSize(bAlongX ? LengthAlong : WidthAcross, bAlongX ? WidthAcross : LengthAlong, MarkingHeight);
		City.AddBox(Surface, FVector(StripeCenter, MarkingHeight * 0.5), StripeSize, EAtlantaCollision::None);
	};

	// Double yellow centre line.
	const double LineLength = SegmentLength - 2.0 * Trim;
	const FVector2D Middle = From + Direction * (SegmentLength * 0.5);
	AddStripe(EAtlantaSurface::LaneYellow, Middle + Across * 12.0, LineLength, LineWidth);
	AddStripe(EAtlantaSurface::LaneYellow, Middle - Across * 12.0, LineLength, LineWidth);

	// Dashed lines between the two lanes of each direction: 3 m dashes every 9 m.
	constexpr double LaneOffset = 350.0;
	constexpr double DashLength = 300.0;
	constexpr double DashPeriod = 900.0;
	for (double Distance = Trim + DashLength * 0.5; Distance <= SegmentLength - Trim - DashLength * 0.5; Distance += DashPeriod)
	{
		const FVector2D DashCenter = From + Direction * Distance;
		AddStripe(EAtlantaSurface::LaneWhite, DashCenter + Across * LaneOffset, DashLength, LineWidth);
		AddStripe(EAtlantaSurface::LaneWhite, DashCenter - Across * LaneOffset, DashLength, LineWidth);
	}

	// Stop lines across the approach lanes at both ends (right-hand traffic).
	const double HalfRoad = Layout.RoadWidth * 0.5;
	const double StopOffset = CrosswalkSetback + CrosswalkDepth + 50.0;
	AddStripe(EAtlantaSurface::LaneWhite, To - Direction * StopOffset + Across * (HalfRoad * 0.5), StopLineWidth, HalfRoad - 40.0);
	AddStripe(EAtlantaSurface::LaneWhite, From + Direction * StopOffset - Across * (HalfRoad * 0.5), StopLineWidth, HalfRoad - 40.0);
}

void FAtlantaCityBuilder::BuildCrosswalk(const FVector2D& Center, const FVector2D& RoadDirection)
{
	const bool bRoadAlongX = FMath::Abs(RoadDirection.X) > 0.5;
	const FVector2D Across(-RoadDirection.Y, RoadDirection.X);
	constexpr int32 Bars = 7;
	constexpr double BarWidth = 60.0;
	constexpr double BarPitch = 200.0;

	for (int32 Index = 0; Index < Bars; ++Index)
	{
		const FVector2D BarCenter = Center + Across * ((Index - (Bars - 1) * 0.5) * BarPitch);
		const FVector BarSize(bRoadAlongX ? CrosswalkDepth : BarWidth, bRoadAlongX ? BarWidth : CrosswalkDepth, MarkingHeight);
		City.AddBox(EAtlantaSurface::LaneWhite, FVector(BarCenter, MarkingHeight * 0.5), BarSize, EAtlantaCollision::None);
	}
}

void FAtlantaCityBuilder::BuildTrafficSignals()
{
	// Two poles per intersection on opposite corners (NE and SW). Each carries an arm over the
	// north-south street and one over the east-west street, with far-side signal heads. The lamps
	// are lit by AAtlantaCityActor from the shared signal plan (AtlantaSignals).
	const double CornerOffset = Layout.RoadWidth * 0.5 + SignalPoleInset;
	for (int32 NSIndex = 0; NSIndex <= Layout.Cols; ++NSIndex)
	{
		for (int32 EWIndex = 0; EWIndex <= Layout.Rows; ++EWIndex)
		{
			const FVector2D Intersection(Layout.GetEastWestStreetX(EWIndex), Layout.GetNorthSouthStreetY(NSIndex));
			BuildSignalPole(Intersection + FVector2D(CornerOffset, CornerOffset), FVector2D(0.0, -1.0), FVector2D(-1.0, 0.0));
			BuildSignalPole(Intersection - FVector2D(CornerOffset, CornerOffset), FVector2D(0.0, 1.0), FVector2D(1.0, 0.0));
		}
	}
}

void FAtlantaCityBuilder::BuildSignalPole(const FVector2D& Base, const FVector2D& ArmToNS, const FVector2D& ArmToEW)
{
	const double HalfRoad = Layout.RoadWidth * 0.5;
	City.AddCylinder(EAtlantaSurface::MetalDark, FVector(Base, GroundZ()), 12.f, SignalArmHeight + 60.0 - GroundZ(), EAtlantaCollision::Prop);

	auto AddArm = [this, &Base](const FVector2D& Arm, double ArmLength)
	{
		const bool bArmAlongX = FMath::Abs(Arm.X) > 0.5;
		const FVector2D ArmCenter = Base + Arm * (ArmLength * 0.5);
		City.AddBox(EAtlantaSurface::MetalDark, FVector(ArmCenter, SignalArmHeight),
			FVector(bArmAlongX ? ArmLength : 14.0, bArmAlongX ? 14.0 : ArmLength, 14.0), EAtlantaCollision::None);
	};
	auto MountPoint = [&Base](const FVector2D& Arm, double DistanceFromPole)
	{
		return FVector(Base + Arm * DistanceFromPole, SignalArmHeight);
	};

	// Arm over the near half of the north-south street (its departure lanes); heads face back
	// across the intersection, at the traffic approaching it. Lane centers: 175 and 525 cm from the curb.
	AddArm(ArmToNS, HalfRoad + SignalPoleInset);
	BuildSignalHead(MountPoint(ArmToNS, SignalPoleInset + 175.0), ArmToEW, true);
	BuildSignalHead(MountPoint(ArmToNS, SignalPoleInset + 525.0), ArmToEW, true);

	// Arm across the whole east-west street; heads hang over its far half.
	AddArm(ArmToEW, Layout.RoadWidth + SignalPoleInset);
	BuildSignalHead(MountPoint(ArmToEW, SignalPoleInset + HalfRoad + 175.0), ArmToNS, false);
	BuildSignalHead(MountPoint(ArmToEW, SignalPoleInset + HalfRoad + 525.0), ArmToNS, false);
}

void FAtlantaCityBuilder::BuildSignalHead(const FVector& Mount, const FVector2D& Facing, bool bNorthSouth)
{
	// Housing hangs under the arm; three lamps on the face. Each lamp uses its group's surface,
	// so switching one material lights that colour on every head of the group.
	const FVector Housing = Mount - FVector(0.0, 0.0, 57.0);
	City.AddBox(EAtlantaSurface::MetalDark, Housing, FVector(36.0, 36.0, 100.0), EAtlantaCollision::None);

	using S = EAtlantaSurface;
	const FVector Face = Housing + FVector(Facing * 19.0, 0.0);
	City.AddSphere(bNorthSouth ? S::SignalNorthSouthRed : S::SignalEastWestRed, Face + FVector(0.0, 0.0, 30.0), 11.f);
	City.AddSphere(bNorthSouth ? S::SignalNorthSouthAmber : S::SignalEastWestAmber, Face, 11.f);
	City.AddSphere(bNorthSouth ? S::SignalNorthSouthGreen : S::SignalEastWestGreen, Face - FVector(0.0, 0.0, 30.0), 11.f);
}

void FAtlantaCityBuilder::BuildStreetNameSigns()
{
	// Name blades on the signal poles. The blade naming a north-south street runs parallel to it,
	// so it reads from the cross street; both faces carry the name.
	const double CornerOffset = Layout.RoadWidth * 0.5 + SignalPoleInset;
	for (int32 NSIndex = 0; NSIndex <= Layout.Cols; ++NSIndex)
	{
		for (int32 EWIndex = 0; EWIndex <= Layout.Rows; ++EWIndex)
		{
			if (!Layout.NorthSouthStreets.IsValidIndex(NSIndex) || !Layout.EastWestStreets.IsValidIndex(EWIndex))
			{
				continue;
			}

			const FVector2D Intersection(Layout.GetEastWestStreetX(EWIndex), Layout.GetNorthSouthStreetY(NSIndex));
			for (const double Corner : { 1.0, -1.0 })
			{
				const FVector2D Pole = Intersection + FVector2D(CornerOffset, CornerOffset) * Corner;
				BuildStreetNameBlade(FVector(Pole + FVector2D(-Corner * 80.0, 0.0), 420.0), FVector2D(1.0, 0.0), Layout.NorthSouthStreets[NSIndex]);
				BuildStreetNameBlade(FVector(Pole + FVector2D(0.0, -Corner * 80.0), 450.0), FVector2D(0.0, 1.0), Layout.EastWestStreets[EWIndex]);
			}
		}
	}
}

void FAtlantaCityBuilder::BuildStreetNameBlade(const FVector& Center, const FVector2D& Along, const FString& StreetName)
{
	constexpr double BladeLength = 150.0;
	constexpr double BladeHeight = 24.0;
	constexpr double BladeThickness = 3.0;
	const bool bAlongX = FMath::Abs(Along.X) > 0.5;

	City.AddBox(EAtlantaSurface::SignGreen, Center,
		FVector(bAlongX ? BladeLength : BladeThickness, bAlongX ? BladeThickness : BladeLength, BladeHeight), EAtlantaCollision::None);

	const FVector2D Normal(-Along.Y, Along.X);
	City.AddSign(StreetName, Center + FVector(Normal * 2.0, 0.0), YawOf(Normal), 15.f, SignTextColor);
	City.AddSign(StreetName, Center - FVector(Normal * 2.0, 0.0), YawOf(-Normal), 15.f, SignTextColor);
}

void FAtlantaCityBuilder::BuildStreetFurniture(const FAtlantaBlockPlan& Block, FRandomStream& Rng)
{
	const FBox2D Platform = Layout.GetPlatformRect(Block.Row, Block.Col);
	const FVector2D Size = Platform.GetSize();
	const double Ground = GroundZ();
	constexpr double CurbSetback = 90.0;
	constexpr double CornerClearance = 900.0;
	constexpr double Spacing = 1300.0;

	const bool bHasPark = Block.Parcels.ContainsByPredicate([](const FAtlantaParcel& Parcel)
	{
		return Parcel.Kind == EAtlantaBuildingKind::Park;
	});

	// Furniture line of each sidewalk side: start, direction along it, direction to the street.
	struct FSidewalkLine
	{
		FVector2D Start;
		FVector2D Along;
		FVector2D Out;
		double Length;
	};
	const FSidewalkLine Lines[] = {
		{ FVector2D(Platform.Max.X - CurbSetback, Platform.Min.Y), FVector2D(0.0, 1.0), FVector2D(1.0, 0.0), Size.Y },
		{ FVector2D(Platform.Min.X + CurbSetback, Platform.Min.Y), FVector2D(0.0, 1.0), FVector2D(-1.0, 0.0), Size.Y },
		{ FVector2D(Platform.Min.X, Platform.Max.Y - CurbSetback), FVector2D(1.0, 0.0), FVector2D(0.0, 1.0), Size.X },
		{ FVector2D(Platform.Min.X, Platform.Min.Y + CurbSetback), FVector2D(1.0, 0.0), FVector2D(0.0, -1.0), Size.X },
	};
	constexpr int32 WestLine = 3;
	constexpr int32 BusStopSlot = 3;

	for (int32 LineIndex = 0; LineIndex < static_cast<int32>(UE_ARRAY_COUNT(Lines)); ++LineIndex)
	{
		const FSidewalkLine& Line = Lines[LineIndex];
		int32 Slot = 0;
		for (double Distance = CornerClearance; Distance <= Line.Length - CornerClearance; Distance += Spacing, ++Slot)
		{
			// Draw every random value first so the sequence never depends on what gets built.
			const float TreeScale = Rng.FRandRange(0.85f, 1.15f);
			const bool bTrashCan = Rng.FRand() < 0.25f;
			const bool bHydrant = Rng.FRand() < 0.12f;

			const FVector2D Spot = Line.Start + Line.Along * Distance;

			if (bHasPark && LineIndex == WestLine && Slot == BusStopSlot)
			{
				BuildBusStop(FVector(Spot - Line.Out * 120.0, Ground), Line.Out);
				continue;
			}

			if (Slot % 2 == 0)
			{
				BuildTree(FVector(Spot, Ground), TreeScale, Rng);
			}
			else
			{
				BuildStreetLamp(FVector(Spot, Ground), Line.Out);
			}

			if (bTrashCan)
			{
				City.AddCylinder(EAtlantaSurface::MetalDark, FVector(Spot + Line.Along * 160.0, Ground), 28.f, 95.f, EAtlantaCollision::Prop);
			}
			if (bHydrant)
			{
				const FVector2D HydrantSpot = Spot - Line.Along * 170.0;
				City.AddCylinder(EAtlantaSurface::AwningRed, FVector(HydrantSpot, Ground), 11.f, 60.f, EAtlantaCollision::Prop);
				City.AddSphere(EAtlantaSurface::AwningRed, FVector(HydrantSpot, Ground + 62.0), 12.f);
			}
		}
	}
}

void FAtlantaCityBuilder::BuildStreetLamp(const FVector& Base, const FVector2D& ArmDirection)
{
	constexpr double PoleHeight = 850.0;
	constexpr double ArmLength = 170.0;
	const bool bArmAlongX = FMath::Abs(ArmDirection.X) > 0.5;
	const FVector2D Base2D(Base);

	City.AddCylinder(EAtlantaSurface::MetalDark, Base, 16.f, 40.f, EAtlantaCollision::Prop);
	City.AddCylinder(EAtlantaSurface::MetalDark, Base, 9.f, PoleHeight, EAtlantaCollision::Prop);

	const FVector2D ArmCenter = Base2D + ArmDirection * (ArmLength * 0.5);
	City.AddBox(EAtlantaSurface::MetalDark, FVector(ArmCenter, Base.Z + PoleHeight - 10.0),
		FVector(bArmAlongX ? ArmLength : 8.0, bArmAlongX ? 8.0 : ArmLength, 8.0), EAtlantaCollision::None);

	const FVector2D HeadCenter = Base2D + ArmDirection * ArmLength;
	City.AddBox(EAtlantaSurface::MetalDark, FVector(HeadCenter, Base.Z + PoleHeight - 18.0),
		FVector(bArmAlongX ? 62.0 : 30.0, bArmAlongX ? 30.0 : 62.0, 8.0), EAtlantaCollision::None);
	City.AddBox(EAtlantaSurface::LampHead, FVector(HeadCenter, Base.Z + PoleHeight - 25.0),
		FVector(bArmAlongX ? 56.0 : 24.0, bArmAlongX ? 24.0 : 56.0, 6.0), EAtlantaCollision::None);
	City.AddStreetLight(FVector(HeadCenter, Base.Z + PoleHeight - 35.0), 6000.f, FLinearColor(1.f, 0.86f, 0.68f), 1800.f);
}

void FAtlantaCityBuilder::BuildTree(const FVector& Base, float Scale, FRandomStream& Rng)
{
	const double TrunkHeight = 260.0 * Scale;

	City.AddBox(EAtlantaSurface::Soil, Base + FVector(0.0, 0.0, 0.5), FVector(150.0, 150.0, 1.0), EAtlantaCollision::None);
	City.AddCylinder(EAtlantaSurface::TreeBark, Base, 14.f * Scale, TrunkHeight, EAtlantaCollision::Prop);

	// Canopy: three overlapping lobes around the trunk top.
	constexpr int32 Lobes = 3;
	for (int32 Index = 0; Index < Lobes; ++Index)
	{
		const double Angle = Index * UE_TWO_PI / Lobes + Rng.FRandRange(-0.4f, 0.4f);
		const double Offset = Rng.FRandRange(40.f, 90.f) * Scale;
		const double LobeRadius = Rng.FRandRange(110.f, 160.f) * Scale;
		const double Lift = Rng.FRandRange(60.f, 140.f) * Scale;

		const FVector LobeCenter = Base + FVector(FMath::Cos(Angle) * Offset, FMath::Sin(Angle) * Offset, TrunkHeight + Lift);
		City.AddSphere(Index == 1 ? EAtlantaSurface::FoliageDark : EAtlantaSurface::Foliage, LobeCenter, static_cast<float>(LobeRadius));
	}
}

void FAtlantaCityBuilder::BuildBench(const FVector& Center, const FVector2D& Facing)
{
	// Facing: the direction a seated person looks.
	const FVector2D Across(-Facing.Y, Facing.X);
	const bool bAlongX = FMath::Abs(Across.X) > 0.5;
	const FVector2D Center2D(Center);

	auto BenchBox = [&](EAtlantaSurface Surface, double Side, double Forward, double Up, double Length, double Depth, double BoxHeight, EAtlantaCollision Collision)
	{
		const FVector2D BoxCenter = Center2D + Across * Side + Facing * Forward;
		City.AddBox(Surface, FVector(BoxCenter, Center.Z + Up), FVector(bAlongX ? Length : Depth, bAlongX ? Depth : Length, BoxHeight), Collision);
	};

	BenchBox(EAtlantaSurface::CounterWood, 0.0, 0.0, 45.0, 180.0, 45.0, 6.0, EAtlantaCollision::Prop);
	BenchBox(EAtlantaSurface::CounterWood, 0.0, -22.0, 75.0, 180.0, 5.0, 40.0, EAtlantaCollision::None);
	BenchBox(EAtlantaSurface::MetalDark, -75.0, 0.0, 21.0, 6.0, 45.0, 42.0, EAtlantaCollision::None);
	BenchBox(EAtlantaSurface::MetalDark, 75.0, 0.0, 21.0, 6.0, 45.0, 42.0, EAtlantaCollision::None);
}

void FAtlantaCityBuilder::BuildBusStop(const FVector& Center, const FVector2D& Out)
{
	// Shelter open towards the street: roof, glass back and sides, bench, route sign at the curb.
	const FVector2D Along(-Out.Y, Out.X);
	const bool bAlongX = FMath::Abs(Along.X) > 0.5;
	const FVector2D Center2D(Center);

	auto ShelterBox = [&](EAtlantaSurface Surface, double AlongOffset, double OutOffset, double ZMin, double ZMax,
		double AlongSize, double OutSize, EAtlantaCollision Collision)
	{
		const FVector2D BoxCenter = Center2D + Along * AlongOffset + Out * OutOffset;
		City.AddBox(Surface, FVector(BoxCenter, Center.Z + (ZMin + ZMax) * 0.5),
			FVector(bAlongX ? AlongSize : OutSize, bAlongX ? OutSize : AlongSize, ZMax - ZMin), Collision);
	};

	ShelterBox(EAtlantaSurface::Aluminum, 0.0, 0.0, 255.0, 265.0, 420.0, 170.0, EAtlantaCollision::None);
	ShelterBox(EAtlantaSurface::GlassDark, 0.0, -70.0, 10.0, 240.0, 400.0, 4.0, EAtlantaCollision::Prop);
	ShelterBox(EAtlantaSurface::GlassDark, -200.0, -10.0, 10.0, 240.0, 4.0, 120.0, EAtlantaCollision::Prop);
	ShelterBox(EAtlantaSurface::GlassDark, 200.0, -10.0, 10.0, 240.0, 4.0, 120.0, EAtlantaCollision::Prop);
	for (const double PostAlong : { -205.0, 205.0 })
	{
		for (const double PostOut : { -75.0, 75.0 })
		{
			ShelterBox(EAtlantaSurface::Aluminum, PostAlong, PostOut, 0.0, 255.0, 8.0, 8.0, EAtlantaCollision::Prop);
		}
	}
	ShelterBox(EAtlantaSurface::CounterWood, 0.0, -45.0, 42.0, 48.0, 300.0, 40.0, EAtlantaCollision::Prop);

	// Route sign on its own pole next to the shelter, readable along the sidewalk.
	ShelterBox(EAtlantaSurface::MetalDark, 260.0, 60.0, 0.0, 300.0, 6.0, 6.0, EAtlantaCollision::Prop);
	ShelterBox(EAtlantaSurface::AwningNavy, 260.0, 60.0, 235.0, 295.0, 3.0, 50.0, EAtlantaCollision::None);
	const FVector SignCenter(Center2D + Along * 260.0 + Out * 60.0, Center.Z + 265.0);
	City.AddSign(TEXT("BUS"), SignCenter + FVector(Along * 2.0, 0.0), YawOf(Along), 22.f, SignTextColor);
	City.AddSign(TEXT("BUS"), SignCenter - FVector(Along * 2.0, 0.0), YawOf(-Along), 22.f, SignTextColor);
}
