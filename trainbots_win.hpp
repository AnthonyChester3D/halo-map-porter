// Halo Map Porter - "Train bots": Halo 1 Unlimited's dedicated server trains a converted map's bots (its PC build run
// as `--train-map <map folder> --stock <folder>`: servers of bots playing the map on this machine, the links they walk
// written to the map folder's bots.txt). One map after another, with its progress as the server reports it.
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <vector>

namespace trainbots {

// A window training each of `maps` (the Xbox maps' .map files, in their folders under Copy to Xbox maps) in turn.
void open(HWND owner, const std::vector<std::wstring> &maps);

}   // namespace trainbots
