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
	// the answer: "station", "song" (strings), "playing", "paused", "favorite" (bools), "volume" (int32), "art" (int64, 0: none)
	kState = 'dkSt',
	// "volume" (int32, 0 to 100); with "done" (bool) the value is also saved
	kVolume = 'dkVl',
};

const int kWidth = 320, kHeight = 116;
const int kArtSize = 100;

// The cover travels as kArtSize x kArtSize raw B_RGB32 pixels in this file: nothing to decode on the other side.
inline bool ArtPath(BPath& path)
{
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return false;
	return path.Append("SuperMusicThingy/desk_art.raw") == B_OK;
}

}   // namespace hsmt_desk
