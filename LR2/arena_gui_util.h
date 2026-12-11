#pragma once

#include "arena_types.h"

#include <cstddef>

struct game;

// Native bridge helpers (misc + max EX helpers; no client/hooks).
namespace openlr2::arena_gui {

[[nodiscard]] int ExScore(const openlr2::ArenaPeerScore& s);
[[nodiscard]] int BpScore(const openlr2::ArenaPeerScore& s);
[[nodiscard]] int JudgedNotes(const openlr2::ArenaPeerScore& s);
[[nodiscard]] float ExRatePercent(const openlr2::ArenaPeerScore& s);

/** Chart note count from game / peers; 0 if unknown. */
[[nodiscard]] int ChartTotalNotes(game* g, const openlr2::ArenaRoomState& state);
/** maxScore ≡ notes*2 (theoretical EX). */
[[nodiscard]] int ChartMaxEx(game* g, const openlr2::ArenaRoomState& state);

[[nodiscard]] const char* OptionLabel(unsigned option);
[[nodiscard]] const char* GaugeLabel(unsigned gauge);

/** Arena username (arena.ini). Empty if unset. */
void LoadLanUsername(char* out, size_t outCap);
/** Persist username after successful Connect. */
void SaveLanConnectCredentials(const char* username);

/** muteGameInputs in LR2files/Config/arena.ini (default true). */
bool LoadMuteGameInputs();
void SaveMuteGameInputs(bool mute);

/** automaticGraph in arena.ini (default true). */
bool LoadAutomaticGraph();
void SaveAutomaticGraph(bool enabled);

/** random_flip in arena.ini (default false). */
bool LoadRandomFlip();
void SaveRandomFlip(bool enabled);

/** menuCollapsed in arena.ini (default false): Menu window collapsed to its title strip. */
bool LoadMenuCollapsed();
void SaveMenuCollapsed(bool collapsed);

/** item_sound_volume 0–100 (default 100). */
int LoadItemSfxVolume();
void SaveItemSfxVolume(int percent);

void LoadItemSfxPathsIntoManiac();
void SaveItemSfxPath(const char* id, const char* path);
void ClearItemSfxPaths();

/** playerListW (px) in arena.ini: resized Lobby player-list width. 0 = unset (use skin DST width). */
int LoadPlayerListWidth();
void SavePlayerListWidth(int widthPx);

/** Window origin `key=x,y` in arena.ini (menuPos / graphPos / hudPos). */
void LoadWindowPos(const char* key, int& x, int& y, int defX, int defY);
void SaveWindowPos(const char* key, int x, int y);

} // namespace openlr2::arena_gui
