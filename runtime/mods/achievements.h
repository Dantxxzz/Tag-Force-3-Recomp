/* Recomp Achievements (RecompLauncher): see achievements.cpp. Every function does nothing outside RecompLauncher or in other games. */
#pragma once
#include <stddef.h>
#include <stdint.h>

void ach_init(void);                                        /* main_run, once the game id is known */
void ach_frame(void);                                       /* display_present, once per frame */
void ach_save(const uint8_t *data, size_t n, bool loaded);  /* hle_utility savedata: after a save is written or read */
void ach_disc_file_opened(uint32_t lba);                    /* hle_io: every disc file the game opens (by sector) */
void ach_casual(const char *reason);                        /* cheats: save state, fast-forward, unlock everything */
