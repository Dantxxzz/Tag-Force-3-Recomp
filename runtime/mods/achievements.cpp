/* Recomp Achievements (RecompLauncher) for Yu-Gi-Oh! GX Tag Force 3 (ULES-01183).
 * Library: third_party/rl_achievements (Recomp Achievements License 1.0, rcheevos and cJSON under MIT). Outside RecompLauncher
 * (no RL_SESSION in the environment) every call returns at once, so the exe behaves exactly as before.
 *
 * This is an "events" list: the runtime fires short event names and RecompLauncher's list (hosted by them, see
 * docs/ACHIEVEMENTS.md and tools/achievements/tf3_events.json) maps each name to an achievement. Sources:
 *   - the save the game writes (and loads): the stats block and the card table, read with the offsets below;
 *   - the movies the game opens: staff roll (story ending), Exodia and Destiny Board finishes. Those two also play when the CPU wins
 *     that way, so they only count when the next save the game writes has one more win than the save before the movie.
 * TF3 save (DATA0, 0x20000 bytes, plain), checked against the game's own screens (List of Duelists, Card Album):
 *   +0x0FDF4 u32 duelist level - 1   +0x0FDF8 u32 duelist EXP (Status screen)
 *   +0x0FDFC u32 current DP          +0x0FE00 u32 DP earned in total (never goes down)
 *   +0x10F10 u32 wins, losses, draws, current win streak, best win streak, current losing streak
 *   +0x10F3C + (No.-1)*8: u16 wins, losses, draws against each duelist (List of Duelists)
 *   +0x11BA8 + card*4 (3627 entries): byte0 flags (4 = in the album), byte1 copies owned, byte2 limit (3/2/1/0) */
#include "achievements.h"
#include "../../third_party/rl_achievements/include/rl_achievements.h"
#include "gameid.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#ifndef TF_APP_VERSION
#define TF_APP_VERSION "0.0.0"
#endif

static bool g_on;
static uint32_t g_wins = ~0u;          /* wins in the last save seen (~0: none yet) */
static const char *g_pending;          /* a special-win movie played: fired at the next save only if it shows one more win */
static uint32_t g_pending_wins;

static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

void ach_init(void) {
    if (game_id_built() != "ULES-01183") return;   /* the list is Tag Force 3's; TF1 has another save layout */
    g_on = true;
    rl_ach_set_info("tag-force-3-recomp", TF_APP_VERSION);   /* RecompLauncher catalog id */
    const int conn = rl_ach_init("", nullptr, nullptr);
    if (getenv("RL_SESSION")) fprintf(stderr, "[ach] RecompLauncher: %s\n", conn ? "conectado (Recomp Achievements)" : "canal nao abriu");
}

void ach_frame(void) { if (g_on) rl_ach_frame(); }

static void fire(const char *name) { rl_ach_event(name); }

static void thresholds(uint32_t v, const char *prefix, const uint32_t *steps, int n) {
    char b[48];
    for (int i = 0; i < n; i++) if (v >= steps[i]) { snprintf(b, sizeof b, "%s_%u", prefix, steps[i]); fire(b); }
}

void ach_save(const uint8_t *d, size_t n, bool loaded) {
    if (!g_on || n < 0x15460) return;
    if (loaded) rl_ach_save_loaded();   /* unlocks right after a load count as Casual (launcher's rule) */
    const uint32_t wins = u32le(d + 0x10F10), best_streak = u32le(d + 0x10F20), dp_total = u32le(d + 0x0FE00);
    if (wins > 100000 || best_streak > wins) return;   /* not a TF3 save as we know it: fire nothing */
    uint32_t cards = 0;
    for (uint32_t i = 0; i < 3627; i++) if (d[0x11BA8 + i * 4 + 1]) cards++;
    static const uint32_t W[] = {1, 10, 50, 100, 250}, S[] = {5, 10, 20}, C[] = {100, 500, 1000, 2000}, D[] = {100000, 500000};
    thresholds(wins, "wins", W, 5);
    thresholds(best_streak, "streak", S, 3);
    thresholds(cards, "cards", C, 4);
    thresholds(dp_total, "dp", D, 2);
    const uint32_t level = u32le(d + 0x0FDF4) + 1;   /* Status screen "Duelist Level" (the save keeps it from 0) */
    static const uint32_t L[] = {10, 20, 30, 40, 50};
    if (level <= 99) thresholds(level, "level", L, 5);
    if (g_pending && !loaded) {   /* the Exodia / Destiny Board movie also plays when the CPU wins that way: count it only if we won */
        if (wins > g_pending_wins) fire(g_pending);
        g_pending = nullptr;
    }
    if (wins != g_wins) { char b[64]; snprintf(b, sizeof b, "%u wins, %u cards", wins, cards); rl_ach_presence(b); }
    g_wins = wins;
}

/* The game opens its movies by disc sector (sce_lbn paths) as often as by name: match the sector of each movie, looked up once. */
int64_t iso_find(const std::string &path, uint32_t *lba, uint32_t *size, bool *isdir);   /* hle.h */
void ach_disc_file_opened(uint32_t lba) {
    if (!g_on) return;
    static const char *const MOVIE[][2] = {{"TF3_staffroll_a", "credits"}, {"TF3_staffroll2_a", "credits_2"},
                                           {"exodia_finish", "exodia_win"}, {"ouijaboard_final", "destiny_board_win"}};
    static uint32_t at[4]; static bool looked;
    if (!looked) {
        looked = true;
        for (int i = 0; i < 4; i++) { uint32_t sz; bool d; if (iso_find(std::string("PSP_GAME/USRDIR/movie/") + MOVIE[i][0] + ".pmf", &at[i], &sz, &d) != 0) at[i] = 0; }
        uint32_t sz; bool d;   /* tests: another movie stands for the staff roll / the Exodia finish */
        if (const char *t = getenv("TF_ACH_TEST_MOVIE")) iso_find(std::string("PSP_GAME/USRDIR/movie/") + t + ".pmf", &at[0], &sz, &d);
        if (const char *t = getenv("TF_ACH_TEST_EXODIA")) iso_find(std::string("PSP_GAME/USRDIR/movie/") + t + ".pmf", &at[2], &sz, &d);
    }
    for (int i = 0; i < 4; i++) if (at[i] && lba == at[i]) {
        fprintf(stderr, "[ach] filme %s -> evento %s\n", MOVIE[i][0], MOVIE[i][1]);
        if (i < 2) fire(MOVIE[i][1]);                                                    /* staff roll: the story is over */
        else if (g_wins != ~0u) { g_pending = MOVIE[i][1]; g_pending_wins = g_wins; }   /* special win: wait for the save after the duel */
    }
}

void ach_casual(const char *reason) { if (g_on) rl_ach_casual(reason); }
