/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file roadveh.cpp Road vehicle movement tests. */

#include "../stdafx.h"

#include "../3rdparty/catch2/catch.hpp"
#include "../bridge_map.h"
#include "../core/backup_type.hpp"
#include "../network/network.h"
#include "../pathfinder/yapf/yapf.h"
#include "../roadveh.h"
#include "../settings_type.h"
#include "../vehicle_func.h"

#include "../safeguards.h"

extern bool IndividualRoadVehicleController(RoadVehicle *v, const RoadVehicle *prev);
extern RoadTypeInfo _roadtypes[ROADTYPE_END];

struct RoadVehicleTest {
	RoadVehicleTest()
	{
		AllocateMap(64, 64);
		ResetRoadTypes();
	}

	~RoadVehicleTest()
	{
		ResetVehicleHash();
		_vehicle_pool.CleanPool();
		_engine_pool.CleanPool();
		ResetRoadTypes();
		DeallocateMap();
	}
};

TEST_CASE_METHOD(RoadVehicleTest, "Diagonal movement is independent of standard road and tram flags")
{
	AutoRestoreBackup diagonal(_settings_game.vehicle.diagonal_roads, false);
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const RoadTramType layer = GetRoadTramType(type);
	const TileIndex tile = TileXY(32, 32);
	MakeRoadNormal(tile, ROAD_N, ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);

	/* The experimental bit in property 0x10 is available for upstream use. */
	_roadtypes[type].flags = RoadTypeFlags{0x20};
	CHECK_FALSE(HasDiagonalRoadMovement(tile, layer));
	_roadtypes[type].diagonal_movement = true;
	_roadtypes[type].flags = {};
	CHECK(HasDiagonalRoadMovement(tile, layer));
	CHECK_FALSE(HasDiagonalRoadMovement(tile, OtherRoadTramType(layer)));
}

TEST_CASE_METHOD(RoadVehicleTest, "Road pathfinding charges curve penalties only on conventional corners")
{
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const RoadTramType layer = GENERATE(RoadTramType::Road, RoadTramType::Tram);
	const bool force_diagonals = GENERATE(false, true);
	AutoRestoreBackup diagonal(_settings_game.vehicle.diagonal_roads, force_diagonals);
	AutoRestoreBackup penalty(_settings_game.pf.yapf.road_curve_penalty, 50u);

	/* Both corners are in the same pathfinder segment. Only the first has a diagonal layer. */
	const TileIndex start = TileXY(32, 32);
	const TileIndex first = TileAddByDiagDir(start, DiagDirection::NE);
	const TileIndex second = TileAddByDiagDir(first, DiagDirection::SE);
	const TileIndex depot = TileAddByDiagDir(second, DiagDirection::NE);
	MakeRoadNormal(start, ROAD_X, ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	MakeRoadNormal(first, ROAD_SW | ROAD_SE, ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	MakeRoadNormal(second, ROAD_NW | ROAD_NE, ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	MakeRoadDepot(depot, CompanyID{0}, DepotID{0}, DiagDirection::SW, type);
	const RoadType special = AllocateRoadType(RoadTypeLabel{"DIAG"}, layer);
	REQUIRE(special != INVALID_ROADTYPE);
	_roadtypes[special].diagonal_movement = true;
	SetRoadType(first, layer, special);

	REQUIRE(RoadVehicle::CanAllocateItem());
	RoadVehicle *v = RoadVehicle::Create();
	v->SetFrontEngine();
	v->owner = CompanyID{0};
	v->tile = start;
	v->state = TRACKDIR_X_NE;
	v->roadtype = type;
	v->compatible_roadtypes.Set(type);
	if (layer == GetRoadTramType(type)) v->compatible_roadtypes.Set(special);

	const FindDepotData result = YapfRoadVehicleFindNearestDepot(v, 0);
	REQUIRE(result.tile == depot);
	const uint curves = force_diagonals ? 0 : (layer == GetRoadTramType(type) ? 1 : 2);
	CHECK(result.best_length == 2 * YAPF_TILE_CORNER_LENGTH + YAPF_TILE_LENGTH + curves * _settings_game.pf.yapf.road_curve_penalty);
}

TEST_CASE_METHOD(RoadVehicleTest, "Only conventional corners limit articulated road vehicle speed")
{
	AutoRestoreBackup acceleration(_settings_game.vehicle.roadveh_acceleration_model, AccelerationModel::Realistic);
	AutoRestoreBackup curves(_settings_game.vehicle.slow_road_vehicles_in_curves, true);
	AutoRestoreBackup diagonal(_settings_game.vehicle.diagonal_roads, false);

	REQUIRE(RoadVehicle::CanAllocateItem(2));
	RoadVehicle *front = RoadVehicle::Create();
	RoadVehicle *rear = RoadVehicle::Create();
	front->SetFrontEngine();
	rear->SetArticulatedPart();
	front->SetNext(rear);
	front->vcache.cached_max_speed = 200;
	front->gcache.cached_max_track_speed = 160;
	front->current_order.SetMaxSpeed(100);
	front->state = TRACKDIR_X_NE;
	front->direction = Direction::NE;
	rear->state = TRACKDIR_UPPER_E;
	rear->direction = Direction::E;
	rear->frame = 3;

	/* The rear part can still be on a corner after the front has left it. */
	SetBit(front->rvflags, RVF_DIAGONAL_MOVEMENT);
	CHECK(front->GetCurrentMaxSpeed() == 120);
	ClrBit(front->rvflags, RVF_DIAGONAL_MOVEMENT);
	SetBit(rear->rvflags, RVF_DIAGONAL_MOVEMENT);
	CHECK(front->GetCurrentMaxSpeed() == 160);
	front->current_order.SetMaxSpeed(50);
	CHECK(front->GetCurrentMaxSpeed() == 100);

	front->current_order.SetMaxSpeed(100);
	ClrBit(rear->rvflags, RVF_DIAGONAL_MOVEMENT);
	rear->state = TRACKDIR_X_NE;
	rear->frame = 0;
	CHECK(front->GetCurrentMaxSpeed() == 160);
	rear->state = TRACKDIR_UPPER_E;
	rear->frame = 3;
	_settings_game.vehicle.diagonal_roads = true;
	CHECK(front->GetCurrentMaxSpeed() == 160);
	front->state = TRACKDIR_RVREV_NE;
	CHECK(front->GetCurrentMaxSpeed() == 80);
}

/** Start the front one step before the tile edge and the rear one vehicle length behind. */
static RoadVehicle *StartArticulatedVehicle(RoadType type, TileIndex start, TileIndex end, DiagDirection entry, uint length, RoadType special = INVALID_ROADTYPE)
{
	const auto side = _settings_game.vehicle.road_side;
	REQUIRE(Engine::CanAllocateItem());
	Engine *engine = Engine::Create(VehicleType::Road, 0);
	engine->VehInfo<RoadVehicleInfo>().roadtype = type;
	REQUIRE(RoadVehicle::CanAllocateItem(2));
	RoadVehicle *front = RoadVehicle::Create();
	RoadVehicle *rear = RoadVehicle::Create();
	front->SetFrontEngine();
	front->dest_tile = end;
	front->cur_speed = 160;
	rear->SetArticulatedPart();
	front->SetNext(rear);
	for (RoadVehicle *v : {front, rear}) {
		v->engine_type = engine->index;
		v->cargo_type = CargoType{0};
		v->roadtype = type;
		v->compatible_roadtypes.Set(type);
		if (special != INVALID_ROADTYPE) v->compatible_roadtypes.Set(special);
		v->gcache.cached_veh_length = length;
		v->tile = start;
		v->state = DiagDirToDiagTrackdir(entry);
		v->direction = DiagDirToDir(entry);
		v->frame = TILE_SIZE - 1 - (v == front ? 0 : length);
		const bool opposite_lane = entry == DiagDirection::SW || entry == DiagDirection::NW;
		const int lane = opposite_lane == (side == RoadVehicleDrivingSide::Right) ? 5 : 9;
		const int pos = entry == DiagDirection::NE || entry == DiagDirection::NW ? TILE_SIZE - 1 - v->frame : v->frame;
		v->x_pos = TileX(start) * TILE_SIZE + (DiagDirToAxis(entry) == Axis::X ? pos : lane);
		v->y_pos = TileY(start) * TILE_SIZE + (DiagDirToAxis(entry) == Axis::Y ? pos : lane);
	}
	return front;
}

TEST_CASE_METHOD(RoadVehicleTest, "Articulated road vehicles follow corners with and without diagonal roads")
{
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const auto side = GENERATE(RoadVehicleDrivingSide::Left, RoadVehicleDrivingSide::Right);
	const Trackdir turn = GENERATE(TRACKDIR_UPPER_E, TRACKDIR_LOWER_E, TRACKDIR_LEFT_S, TRACKDIR_RIGHT_S,
			TRACKDIR_UPPER_W, TRACKDIR_LOWER_W, TRACKDIR_LEFT_N, TRACKDIR_RIGHT_N);
	const auto next = GENERATE(DiagDirDiff::Same, DiagDirDiff::Left90, DiagDirDiff::Right90, DiagDirDiff::Reverse);
	const uint length = GENERATE(range(1u, VEHICLE_LENGTH + 1));
	const bool force_diagonals = GENERATE(true, false);
	const bool flagged = GENERATE(true, false);
	CAPTURE(static_cast<int>(type), side, static_cast<int>(turn), next, length, force_diagonals, flagged);
	AutoRestoreBackup headless(_network_dedicated, true);
	AutoRestoreBackup acceleration(_settings_game.vehicle.roadveh_acceleration_model, AccelerationModel::Original);
	AutoRestoreBackup diagonal(_settings_game.vehicle.diagonal_roads, force_diagonals);
	AutoRestoreBackup driving_side(_settings_game.vehicle.road_side, side);

	const DiagDirection entry = ReverseDiagDir(TrackdirToExitdir(ReverseTrackdir(turn)));
	const DiagDirection exit = TrackdirToExitdir(turn);
	const TileIndex corner = TileXY(32, 32);
	const TileIndex start = TileAddByDiagDir(corner, ReverseDiagDir(entry));
	const TileIndex end = TileAddByDiagDir(corner, exit);
	auto make_road = [](TileIndex tile, RoadBits bits) {
		MakeRoadNormal(tile, bits, ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	};
	make_road(start, AxisToRoadBits(DiagDirToAxis(entry)));
	make_road(corner, DiagDirToRoadBits(ReverseDiagDir(entry)) | DiagDirToRoadBits(exit));
	/* Only the corner has a flagged type. Put it on the other layer to test that
	 * roads and tramways on the same tile can select different paths. */
	const RoadTramType layer = flagged ? GetRoadTramType(type) : OtherRoadTramType(GetRoadTramType(type));
	const RoadType special = AllocateRoadType(RoadTypeLabel{"DIAG"}, layer);
	REQUIRE(special != INVALID_ROADTYPE);
	_roadtypes[special].diagonal_movement = true;
	SetRoadType(corner, layer, special);
	const DiagDirection onward = ChangeDiagDir(exit, next);
	/* At a dead end, road vehicles reverse on the corner. Trams use a single-bit loop beyond it. */
	const bool reverse_on_corner = next == DiagDirDiff::Reverse && type == ROADTYPE_ROAD;
	if (!reverse_on_corner) {
		make_road(end, DiagDirToRoadBits(ReverseDiagDir(exit)) | DiagDirToRoadBits(onward));
		if (next != DiagDirDiff::Reverse) make_road(TileAddByDiagDir(end, onward), AxisToRoadBits(DiagDirToAxis(onward)));
	}

	RoadVehicle *front = StartArticulatedVehicle(type, start, end, entry, length, flagged ? special : INVALID_ROADTYPE);
	RoadVehicle *rear = front->Next();

	/* Each part should retrace the preceding part's movement exactly, including turn delays. */
	auto position = [](const RoadVehicle *v) {
		return std::tuple{v->tile.base(), int(v->state), int(v->frame), v->x_pos, v->y_pos, v->direction};
	};
	std::array<decltype(position(front)), VEHICLE_LENGTH> history;
	const TileIndex target = reverse_on_corner ? start : end;
	for (uint step = 0; step < 3 * TILE_SIZE; ++step) {
		CAPTURE(step);
		const int old_x = front->x_pos;
		const int old_y = front->y_pos;
		REQUIRE(IndividualRoadVehicleController(front, nullptr));
		if (next == DiagDirDiff::Same && front->tile == end && front->frame == 0) {
			/* Original acceleration applies its curve penalty on direction changes. */
			REQUIRE((front->cur_speed == 160) == (flagged || force_diagonals));
		}
		if (step == 0) {
			REQUIRE(front->state == turn);
			REQUIRE(HasBit(front->rvflags, RVF_DIAGONAL_MOVEMENT) == (flagged || force_diagonals));
			/* A compatible road can be converted between the two parts. */
			if (flagged && next == DiagDirDiff::Same) SetRoadType(corner, layer, type);
		} else if (front->tile == corner && front->state == turn && front->frame == 1) {
			/* The first step inside a diagonal corner moves along both map axes. */
			const bool moved_both = front->x_pos != old_x && front->y_pos != old_y;
			REQUIRE(moved_both == (flagged || force_diagonals));
		}
		REQUIRE(IndividualRoadVehicleController(rear, front));
		if (step >= length) {
			REQUIRE(position(rear) == history[step % length]);
			if (rear->tile == target) break;
		}
		history[step % length] = position(front);
	}
	REQUIRE(rear->tile == target);
	REQUIRE(HasBit(rear->rvflags, RVF_DIAGONAL_MOVEMENT) == force_diagonals);
}

TEST_CASE_METHOD(RoadVehicleTest, "Road vehicles cross custom bridgeheads in both directions")
{
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const auto side = GENERATE(RoadVehicleDrivingSide::Left, RoadVehicleDrivingSide::Right);
	const Trackdir turn = GENERATE(TRACKDIR_UPPER_E, TRACKDIR_LOWER_E, TRACKDIR_LEFT_S, TRACKDIR_RIGHT_S,
			TRACKDIR_UPPER_W, TRACKDIR_LOWER_W, TRACKDIR_LEFT_N, TRACKDIR_RIGHT_N);
	const bool reverse = GENERATE(false, true);
	const bool adjacent = GENERATE(false, true);
	const bool flagged = GENERATE(true, false);
	const bool force_diagonals = GENERATE(false, true);
	CAPTURE(static_cast<int>(type), side, static_cast<int>(turn), reverse, adjacent, flagged, force_diagonals);
	AutoRestoreBackup headless(_network_dedicated, true);
	AutoRestoreBackup diagonal(_settings_game.vehicle.diagonal_roads, force_diagonals);
	AutoRestoreBackup driving_side(_settings_game.vehicle.road_side, side);
	if (flagged) _roadtypes[type].diagonal_movement = true;

	/* A side road turns onto the bridge at the custom head. The far ramp is straight. */
	const DiagDirection back = TrackdirToExitdir(ReverseTrackdir(turn));
	const DiagDirection span = TrackdirToExitdir(turn);
	const TileIndex head = TileXY(32, 32);
	const TileIndex middle = TileAddByDiagDir(head, span);
	const TileIndex far = adjacent ? middle : TileAddByDiagDir(middle, span);
	const TileIndex approach = TileAddByDiagDir(head, back);
	const TileIndex beyond = TileAddByDiagDir(far, span);
	for (TileIndex tile : {approach, beyond}) {
		for (TileIndex corner : TileArea(tile, 2, 2)) SetTileHeight(corner, 1);
	}
	auto make_ramp = [](TileIndex tile, DiagDirection dir) {
		const TileArea inner(TileAddByDiagDir(tile, dir), 2, 2);
		for (TileIndex corner : TileArea(tile, 2, 2)) SetTileHeight(corner, inner.Contains(corner) ? 0 : 1);
		MakeRoadBridgeRamp(tile, OWNER_NONE, OWNER_NONE, OWNER_NONE, 0, dir, ROADTYPE_ROAD, ROADTYPE_TRAM);
	};
	MakeRoadNormal(approach, AxisToRoadBits(DiagDirToAxis(back)), ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	MakeRoadNormal(beyond, AxisToRoadBits(DiagDirToAxis(span)), ROADTYPE_ROAD, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	make_ramp(head, span);
	SetCustomBridgeHeadRoadBits(head, GetRoadTramType(type), DiagDirToRoadBits(back) | DiagDirToRoadBits(span));
	if (!adjacent) SetBridgeMiddle(middle, DiagDirToAxis(span));
	make_ramp(far, ReverseDiagDir(span));

	const TileIndex target = reverse ? approach : beyond;
	const DiagDirection travel = reverse ? ReverseDiagDir(span) : span;
	RoadVehicle *front = StartArticulatedVehicle(type, reverse ? beyond : approach, target, reverse ? travel : ReverseDiagDir(back), VEHICLE_LENGTH);
	RoadVehicle *rear = front->Next();
	front->z_pos = rear->z_pos = TILE_HEIGHT;
	for (uint step = 0; step < 5 * TILE_SIZE && rear->tile != target; ++step) {
		CAPTURE(step);
		for (RoadVehicle *v : {front, rear}) {
			REQUIRE(IndividualRoadVehicleController(v, v->Previous()));
			if (v->state == RVSB_WORMHOLE) {
				REQUIRE(v->direction == DiagDirToDir(travel));
				if (!adjacent && TileVirtXY(v->x_pos, v->y_pos) == middle) {
					const bool opposite_lane = travel == DiagDirection::SW || travel == DiagDirection::NW;
					const uint lane = opposite_lane == (side == RoadVehicleDrivingSide::Right) ? 5 : 9;
					CHECK(((DiagDirToAxis(travel) == Axis::X ? v->y_pos : v->x_pos) & TILE_UNIT_MASK) == lane);
				}
			} else {
				REQUIRE_FALSE(IsReversingRoadTrackdir(static_cast<Trackdir>(v->state)));
			}
		}
	}
	REQUIRE(front->tile == target);
	REQUIRE(rear->tile == target);
}
