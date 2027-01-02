/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file group_sl.cpp Code handling saving and loading of economy data */

#include "../stdafx.h"
#include "../group.h"
#include "../company_base.h"

#include "saveload.h"

#include "../safeguards.h"

/** Only explicit overrides are stored. Each record contains a group, scheme and two colours. */
static constexpr size_t GROUP_LIVERY_RECORD_SIZE = 5;

static void Save_GLIV()
{
	size_t count = 0;
	for (const Group *g : Group::Iterate()) {
		for (const Livery &l : g->scheme_liveries) {
			if (l.in_use.Any()) ++count;
		}
	}

	SlSetLength(count * GROUP_LIVERY_RECORD_SIZE);
	for (const Group *g : Group::Iterate()) {
		for (LiveryScheme scheme : EnumRange(LiveryScheme::End)) {
			const Livery &l = g->scheme_liveries[scheme];
			if (l.in_use.None()) continue;
			SlWriteUint16(g->index);
			SlWriteByte(to_underlying(scheme));
			SlWriteByte(to_underlying(l.in_use.Test(Livery::Flag::Primary) ? l.colour1 : Colours::Invalid));
			SlWriteByte(to_underlying(l.in_use.Test(Livery::Flag::Secondary) ? l.colour2 : Colours::Invalid));
		}
	}
}

static void Load_GLIV()
{
	const size_t length = SlGetFieldLength();
	if (length % GROUP_LIVERY_RECORD_SIZE != 0) SlErrorCorrupt("Invalid group livery data length");
	for (size_t offset = 0; offset < length; offset += GROUP_LIVERY_RECORD_SIZE) {
		Group *g = Group::GetIfValid(GroupID(SlReadUint16()));
		LiveryScheme scheme = static_cast<LiveryScheme>(SlReadByte());
		Colours primary = static_cast<Colours>(SlReadByte());
		Colours secondary = static_cast<Colours>(SlReadByte());
		if (g == nullptr || !g->SupportsScheme(scheme)) SlErrorCorrupt("Invalid group livery scheme");
		if ((primary >= Colours::End && primary != Colours::Invalid) || (secondary >= Colours::End && secondary != Colours::Invalid)) SlErrorCorrupt("Invalid group livery colour");

		Livery &l = g->scheme_liveries[scheme];
		l.colour1 = primary;
		l.colour2 = secondary;
		l.in_use.Set(Livery::Flag::Primary, primary != Colours::Invalid);
		l.in_use.Set(Livery::Flag::Secondary, secondary != Colours::Invalid);
	}
}

static const ChunkHandler group_chunk_handlers[] = {
	MakeUpstreamChunkHandler<'GRPS', GeneralUpstreamChunkLoadInfo>(),
	{ 'GLIV', Save_GLIV, Load_GLIV, nullptr, nullptr, ChunkType::Riff },
};

extern const ChunkHandlerTable _group_chunk_handlers(group_chunk_handlers);
