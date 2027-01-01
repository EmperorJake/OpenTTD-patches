/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file autoroad.cpp Autoroad drag and removal tests. */

#include "../stdafx.h"

#include "../3rdparty/catch2/catch.hpp"
#include "../command_func.h"
#include "../company_func.h"
#include "../core/backup_type.hpp"
#include "../landscape.h"
#include "../network/network.h"
#include "../openttd.h"
#include "../road.h"
#include "../road_cmd.h"
#include "../road_map.h"
#include "../settings_type.h"
#include "../tilehighlight_func.h"
#include "../track_func.h"

#include "../safeguards.h"

extern RoadTypeInfo _roadtypes[ROADTYPE_END];

struct AutoroadTest {
	AutoRestoreBackup<bool> headless{_network_dedicated, true};
	AutoRestoreBackup<GameMode> mode{_game_mode, GameMode::Editor};
	AutoRestoreBackup<CompanyID> company{_current_company, OWNER_DEITY};
	AutoRestoreBackup<bool> measurement{_settings_client.gui.measure_tooltip, false};
	AutoRestoreBackup<TileHighlightData> highlight{_thd, TileHighlightData{}};

	AutoroadTest()
	{
		AllocateMap(64, 64);
		ResetRoadTypes();
	}

	~AutoroadTest()
	{
		ResetRoadTypes();
		DeallocateMap();
	}
};

TEST_CASE_METHOD(AutoroadTest, "Autoroad follows the highlighted diagonal and removes the same connections")
{
	const int dx = GENERATE(-1, 1);
	const int dy = GENERATE(-1, 1);
	const bool first_x = GENERATE(false, true);
	const int steps = GENERATE(7, 8);
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const bool flagged = GENERATE(false, true);
	CAPTURE(dx, dy, first_x, steps, static_cast<int>(type), flagged);
	if (flagged) _roadtypes[type].flags.Set(RoadTypeFlag::DiagonalMovement);

	/* Compute the expected path independently of the track direction table. */
	std::vector<TileIndex> tiles{TileXY(32, 32)};
	std::vector<RoadBits> bits(steps + 1);
	for (int i = 0; i < steps; ++i) {
		bool along_x = (i % 2 == 0) == first_x;
		tiles.push_back(tiles.back() + TileDiffXY(along_x ? dx : 0, along_x ? 0 : dy));
		RoadBits edge = along_x ? (dx > 0 ? ROAD_SW : ROAD_NE) : (dy > 0 ? ROAD_SE : ROAD_NW);
		bits[i] |= edge;
		bits[i + 1] |= MirrorRoadBits(edge);
	}

	_thd.selstart = {32 * TILE_SIZE, 32 * TILE_SIZE};
	const int sub_x = first_x == (dx > 0) ? 12 : 4;
	VpSelectTilesWithMethod(TileX(tiles.back()) * TILE_SIZE + sub_x, TileY(tiles.back()) * TILE_SIZE + 8, VPM_SIGNALDIRS);
	REQUIRE((_thd.next_drawstyle & HT_DRAG_MASK) == HT_LINE);
	const Track track = static_cast<Track>(_thd.next_drawstyle & HT_DIR_MASK);
	REQUIRE(TileVirtXY(_thd.selend.x, _thd.selend.y) == tiles.back());

	auto build = [&](DoCommandFlags flags) {
		return Command<Commands::BuildRoadLong>::Do(flags, tiles.back(), tiles.front(), type, track, {}, false, true, false);
	};
	REQUIRE(build({}).Succeeded());
	for (TileIndex tile : tiles) CHECK(!IsNormalRoadTile(tile));
	REQUIRE(build(DoCommandFlag::Execute).Succeeded());
	for (int i = 0; i <= steps; ++i) {
		CAPTURE(i);
		REQUIRE(IsNormalRoadTile(tiles[i]));
		CHECK(GetRoadBits(tiles[i], GetRoadTramType(type)) == bits[i]);
	}

	/* Drag back from the other end. At a junction, only the selected bits should go. */
	const RoadTramType layer = GetRoadTramType(type);
	SetRoadBits(tiles[2], ROAD_ALL, layer);
	_thd.selstart = {static_cast<int>(TileX(tiles.back()) * TILE_SIZE), static_cast<int>(TileY(tiles.back()) * TILE_SIZE)};
	VpSelectTilesWithMethod(32 * TILE_SIZE + sub_x, 32 * TILE_SIZE + 8, VPM_SIGNALDIRS);
	const Track reverse = static_cast<Track>(_thd.next_drawstyle & HT_DIR_MASK);
	REQUIRE(Command<Commands::RemoveRoadLong>::Do(DoCommandFlag::Execute, tiles.front(), tiles.back(), type, reverse, false, true).Succeeded());
	for (TileIndex tile : tiles) {
		if (tile == tiles[2]) {
			REQUIRE(IsNormalRoadTile(tile));
			CHECK(GetRoadBits(tile, layer) == ComplementRoadBits(bits[2]));
		} else {
			CHECK(!IsNormalRoadTile(tile));
		}
	}
}

TEST_CASE_METHOD(AutoroadTest, "Diagonal autoroad previews match construction across slopes")
{
	const Trackdir first = GENERATE(TRACKDIR_UPPER_E, TRACKDIR_LOWER_E, TRACKDIR_LEFT_S, TRACKDIR_RIGHT_S,
			TRACKDIR_UPPER_W, TRACKDIR_LOWER_W, TRACKDIR_LEFT_N, TRACKDIR_RIGHT_N);
	const RoadType type = GENERATE(ROADTYPE_ROAD, ROADTYPE_TRAM);
	const bool allow = GENERATE(false, true);
	AutoRestoreBackup slopes(_settings_game.construction.build_on_slopes, allow);
	const int steps = GENERATE(7, 8);
	const int position = GENERATE_COPY(0, 3, 4, steps);
	const Slope slope = GENERATE(SLOPE_FLAT, SLOPE_W, SLOPE_S, SLOPE_E, SLOPE_N, SLOPE_NW, SLOPE_SW, SLOPE_SE, SLOPE_NE,
			SLOPE_EW, SLOPE_NS, SLOPE_NWS, SLOPE_WSE, SLOPE_SEN, SLOPE_ENW, SLOPE_STEEP_W, SLOPE_STEEP_S, SLOPE_STEEP_E, SLOPE_STEEP_N);
	CAPTURE(static_cast<int>(first), static_cast<int>(type), allow, steps, position, static_cast<int>(slope));

	std::vector<TileIndex> tiles{TileXY(32, 32)};
	Trackdir dir = first;
	for (int i = 0; i < steps; ++i) {
		tiles.push_back(TileAddByDiagDir(tiles.back(), TrackdirToExitdir(dir)));
		dir = NextTrackdir(dir);
	}

	/* Give steep peaks a one-level apron so adjacent tiles also have valid slopes. */
	const TileIndex tile = tiles[position];
	if (IsSteepSlope(slope)) {
		for (int x = -1; x <= 2; ++x) {
			for (int y = -1; y <= 2; ++y) SetTileHeight(tile + TileDiffXY(x, y), 1);
		}
	}
	SetTileHeight(tile, GetSlopeZInCorner(slope, Corner::N));
	SetTileHeight(tile + TileDiffXY(1, 0), GetSlopeZInCorner(slope, Corner::W));
	SetTileHeight(tile + TileDiffXY(0, 1), GetSlopeZInCorner(slope, Corner::E));
	SetTileHeight(tile + TileDiffXY(1, 1), GetSlopeZInCorner(slope, Corner::S));
	REQUIRE(GetTileSlope(tile) == slope);

	const Track track = TrackdirToTrack(first);
	const auto preview = PreviewRoadDrag(tiles.front(), tiles.back(), type, track, {});
	REQUIRE(preview.size() == tiles.size());
	for (TileIndex t : tiles) REQUIRE(!IsNormalRoadTile(t));
	const auto flags = CommandFlagsToDCFlags(GetCommandFlags<Commands::BuildRoadLong>()).Set(DoCommandFlag::Execute);
	const auto result = Command<Commands::BuildRoadLong>::Do(flags, tiles.back(), tiles.front(), type, track, {}, false, true, false);
	CHECK(result.Succeeded() == std::ranges::any_of(preview, std::identity{}));
	for (size_t i = 0; i < tiles.size(); ++i) {
		CAPTURE(i);
		CHECK(preview[i] == IsNormalRoadTile(tiles[i]));
	}
}

TEST_CASE_METHOD(AutoroadTest, "Diagonal autoroad previews account for endpoint connections and shared foundations")
{
	AutoRestoreBackup slopes(_settings_game.construction.build_on_slopes, true);
	const TileIndex start = TileXY(32, 32);
	const TileIndex end = TileXY(35, 35);
	auto preview = [&]() { return PreviewRoadDrag(start, end, ROADTYPE_ROAD, TRACK_LEFT, {}); };

	SECTION("A half road can run uphill where the full bend would fail")
	{
		SetTileHeight(start + TileDiffXY(0, 1), 1);
		REQUIRE(preview().front());
		MakeRoadNormal(start + TileDiffXY(0, -1), ROAD_SE, ROADTYPE_ROAD, INVALID_ROADTYPE, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	}
	SECTION("An uphill tramway prevents a level road foundation")
	{
		SetTileHeight(start, 1);
		SetTileHeight(start + TileDiffXY(1, 0), 1);
		REQUIRE(preview().front());
		MakeRoadNormal(start, ROAD_Y, INVALID_ROADTYPE, ROADTYPE_TRAM, TownID::Invalid(), OWNER_NONE, OWNER_NONE);
	}

	const auto result = preview();
	CHECK(!result.front());
	CHECK(result.back());
	REQUIRE(Command<Commands::BuildRoadLong>::Do(DoCommandFlag::Execute, end, start, ROADTYPE_ROAD, TRACK_LEFT, {}, false, true, false).Succeeded());
	CHECK_FALSE((IsNormalRoadTile(start) && HasTileRoadType(start, RoadTramType::Road)));
	CHECK(IsNormalRoadTile(end));
}

TEST_CASE_METHOD(AutoroadTest, "Autoroad preserves single-tile half roads and axis-aligned drags")
{
	const Track track = GENERATE(TRACK_X, TRACK_Y);
	const TileIndex start = TileXY(32, 32);
	const TileIndex end = start + (track == TRACK_X ? TileDiffXY(3, 0) : TileDiffXY(0, 3));
	const RoadBits outward = track == TRACK_X ? ROAD_SW : ROAD_SE;
	const RoadBits inward = MirrorRoadBits(outward);

	REQUIRE(Command<Commands::BuildRoadLong>::Do(DoCommandFlag::Execute, start, start, ROADTYPE_ROAD, track, {}, false, false, false).Succeeded());
	CHECK(GetRoadBits(start, RoadTramType::Road) == inward);
	REQUIRE(Command<Commands::BuildRoadLong>::Do(DoCommandFlag::Execute, start, end, ROADTYPE_ROAD, track, {}, true, false, false).Succeeded());
	CHECK(GetRoadBits(start, RoadTramType::Road) == (inward | outward));
	CHECK(GetRoadBits(end, RoadTramType::Road) == inward);
	REQUIRE(Command<Commands::RemoveRoadLong>::Do(DoCommandFlag::Execute, start, end, ROADTYPE_ROAD, track, false, true).Succeeded());
	CHECK(GetRoadBits(start, RoadTramType::Road) == inward);
	CHECK(!IsNormalRoadTile(end));
}

TEST_CASE_METHOD(AutoroadTest, "Autoroad rejects mismatched endpoints and one-way corners")
{
	const TileIndex start = TileXY(32, 32);
	const TileIndex end = TileXY(35, 35);
	CHECK(Command<Commands::BuildRoadLong>::Do({}, end, start, ROADTYPE_ROAD, TRACK_X, {}, false, false, false).Failed());
	CHECK(Command<Commands::RemoveRoadLong>::Do({}, end, start, ROADTYPE_ROAD, TRACK_UPPER, false, false).Failed());
	CHECK(Command<Commands::BuildRoadLong>::Do({}, end, start, ROADTYPE_ROAD, TRACK_LEFT, DisallowedRoadDirection::Northbound, false, false, false).Failed());
}
