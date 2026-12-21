// What SuperMusicThingy and its desktop replicant (vitruvian/desk_replicant.cpp) share.
#pragma once

#include <FindDirectory.h>
#include <Path.h>
#include <SupportDefs.h>

#define HSMT_APP_SIGNATURE  "application/x-vnd.HaikuSuperMusicThingy"
#define HSMT_DESK_SIGNATURE "application/x-vnd.SuperMusicDeskReplicant"
#define HSMT_DESK_CLASS     "SMTDeskPlayer"

namespace hsmt_desk {

enum {
	// the replicant asks, with "art" (int64): the cover it already has
	kAsk = 'dkAs',
	// the answer: "station", "song" (strings), "playing", "paused", "favorite" (bools), "volume" (int32), "art" (int64, 0: none);
	// with no cover and a station playing also "bars": kBarCount bytes (0 to 255), the spectrum, for the replicant to draw,
	// and "colors": kBarCount red, green, blue byte triples, the colors of the bars (taken from the wallpaper)
	kState = 'dkSt',
	// "volume" (int32, 0 to 100); with "done" (bool) the value is also saved
	kVolume = 'dkVl',
};

const int kWidth = 320, kHeight = 116;
const int kArtSize = 100;
const int kBarCount = 25;	// 3 pixels and a gap each across the cover's square

// The cover travels as kArtSize x kArtSize raw B_RGB32 pixels in this file: nothing to decode on the other side.
inline bool ArtPath(BPath& path)
{
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return false;
	return path.Append("SuperMusicThingy/desk_art.raw") == B_OK;
}

}   // namespace hsmt_desk
