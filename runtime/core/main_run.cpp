/* Executavel do runtime: escolhe a ISO (--iso ou janela inicial), carrega o BOOT e roda o jogo. */
#include "dark_ui.h"
#include "hle.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>
#include <string>
#include "util.h"
#include "gameid.h"
#include "texrepl.h"

void display_init(void);
void display_set_iso(const char *utf8);
void display_set_data(const wchar_t *dir);
void mods_init(void);
void texrepl_init(void);
void ffmpeg_preload(void);
void mpeg_prewarm(void);
void plugins_load(void);
void decomp_init(void);
std::string launcher_pick_iso(std::wstring *data);   /* ISO (jogar direto) ou, em *data, a pasta instalada */
typedef void (*InstProgress)(double frac, const wchar_t *msg, void *ctx);
bool iso_install(const wchar_t *iso, const wchar_t *dest, InstProgress cb, void *ctx, std::wstring *err);
bool iso_verify(const wchar_t *iso, const wchar_t *dest, InstProgress cb, void *ctx, std::wstring *err);
static void cli_progress(double f, const wchar_t *m, void *) { static int last = -1; int p = (int)(f * 100); if (p != last) { last = p; fprintf(stderr, "[instalar] %3d%% %ls\n", p, m); } }

/* RecompLauncher Easy Setup (recomplauncher.json, "prepare"): --prepare [--game=<iso>] installs the game files from the player's ISO next to
 * the exe and translates the game's code, with no window, printing "progress <0..1> <text>" lines on stdout as the launcher reads them.
 * Without --game it reuses the installed folder (keeps_copy: a new release only translates again). Exit 0 = ready to play. */
void diag_flush(void);
struct PrepStep { double base, span; };
static void prep_line(double f, const wchar_t *m) { printf("progress %.3f %s\n", f < 0 ? 0 : f > 1 ? 1 : f, to_utf8(m ? m : L"").c_str()); fflush(stdout); }
static void prep_progress(double f, const wchar_t *m, void *ctx) {
    const PrepStep *s = (const PrepStep *)ctx; static int last = -1; const int p = (int)((s->base + f * s->span) * 1000);
    if (p != last) { last = p; prep_line(s->base + f * s->span, m); }
}
static int prepare_for_launcher(const std::wstring &iso) {
    auto fail = [](const wchar_t *m) { printf("%s\n", to_utf8(m).c_str()); fflush(stdout); diag_flush(); return 1; };
    std::string id = iso.empty() ? "" : game_id_iso(iso);
    if (!iso.empty() && id.empty()) return fail(L"This file is not a PSP disc image (.iso). Pick your own Yu-Gi-Oh! GX Tag Force 3 ISO (ULES-01183).");
    if (!iso.empty() && id != "ULES-01183") return fail((L"This disc image is " + to_wide(id) + L", not Yu-Gi-Oh! GX Tag Force 3 (Europe, ULES-01183). Pick that one.").c_str());
    if (iso.empty()) id = "ULES-01183";   /* no copy given: the installed Tag Force 3 folder */
    const std::wstring dest = exe_dir() + game_data_dir_name(id);
    const bool have = GetFileAttributesW((dest + L"\\_disco.tsv").c_str()) != INVALID_FILE_ATTRIBUTES;
    if (!iso.empty() && !have) {
        prep_line(0, L"Copying the game files from your disc image");
        PrepStep s{0.0, 0.3}; std::wstring err;
        if (!iso_install(iso.c_str(), dest.c_str(), prep_progress, &s, &err)) return fail((L"Could not install the game files: " + err).c_str());
    } else if (!have) return fail(L"The game is not installed yet: pick your Tag Force 3 ISO (ULES-01183) on the setup screen.");
    const std::string inst = game_id_dir(dest);
    if (inst.empty()) return fail(L"The installed game folder is incomplete: pick your ISO again on the setup screen.");
    if (code_ready(inst, dest)) { prep_line(1, L"Already built"); diag_flush(); return 0; }
    PrepStep s{0.3, 0.7}; std::wstring err;
    prep_line(0.3, L"Translating the game's code (about 2 minutes, only once)");
    if (!code_prepare(inst, dest, prep_progress, &s, &err)) return fail((L"Could not translate the game's code: " + err).c_str());
    prep_line(1, L"Ready to play"); diag_flush(); return 0;
}


void diag_init(void);
void diag_start_game(void);
void diag_flush(void);

/* Um jogo por pasta de saves: dois processos com o MESMO ms0/ se sobrescreveriam (o ultimo a salvar vence). O mutex dura o processo todo; o
 * "Reiniciar jogo" abre o novo processo antes de o antigo sair, entao ele espera ate 10 s. Testes automaticos (TF_KEEP_CWD / TF_LOG_DIR) usam
 * o ms0 de teste e rodam em paralelo de proposito: ficam de fora. */
static bool acquire_save_lock() {
    if (getenv("TF_KEEP_CWD") || getenv("TF_LOG_DIR")) return true;
    wchar_t cwd[MAX_PATH] = L""; GetCurrentDirectoryW(MAX_PATH, cwd);
    uint32_t h = 2166136261u; for (const wchar_t *p = cwd; *p; p++) { h ^= (uint32_t)towlower(*p); h *= 16777619u; }
    wchar_t name[64]; swprintf(name, 64, L"Local\\TagForceRecomp_%08x", h);
    HANDLE m = CreateMutexW(nullptr, FALSE, name);
    if (!m) return true;   /* sem mutex nao bloqueia o jogo */
    DWORD r = WaitForSingleObject(m, 10000);   /* WAIT_ABANDONED = o processo anterior caiu: assumimos */
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) return true;   /* o handle fica aberto ate o fim do processo */
    tf_msgbox(nullptr, L"The game is already running with this save folder. Close it first (two copies would overwrite each other's saves).", L"Tag Force 3 Recomp", MB_ICONWARNING);
    return false;
}

int main() {
    /* executavel de janela (sem console atras do jogo); se foi aberto de um terminal sem redirecionar a saida, usa o console dele */
    if (!GetStdHandle(STD_ERROR_HANDLE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
        HANDLE h = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) { SetStdHandle(STD_ERROR_HANDLE, h); SetStdHandle(STD_OUTPUT_HANDLE, h); }
    }
    /* saves (ms0/) sempre ao lado do .exe, qualquer que seja a pasta de onde foi aberto. Os testes automaticos usam
     * TF_KEEP_CWD=1 para ficar na pasta atual (ms0/ de teste na raiz do projeto) e nunca tocar no save do jogador. */
    if (!getenv("TF_KEEP_CWD")) { std::wstring d = exe_dir(); if (!d.empty()) SetCurrentDirectoryW(d.c_str()); }
    diag_init();
    std::string iso;
    int argc; wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);   /* argv em UTF-16: caminhos com acento */
    std::wstring data, cli_iso, cli_dest, prep_iso; int cli = 0; bool prep = false;   /* cli: 1 = --install, 2 = --verify (the Portuguese spellings --instalar/--verificar/--dados still work) */
    for (int i = 1; i < argc; i++) {
        if (!wcscmp(argv[i], L"--prepare")) prep = true;   /* RecompLauncher Easy Setup (prepare_for_launcher) */
        else if (!wcsncmp(argv[i], L"--game=", 7)) prep_iso = argv[i] + 7;
        else if (!wcscmp(argv[i], L"--game") && i + 1 < argc) prep_iso = argv[++i];
        else if (!wcscmp(argv[i], L"--iso") && i + 1 < argc) iso = to_utf8(argv[++i]);
        else if ((!wcscmp(argv[i], L"--data") || !wcscmp(argv[i], L"--dados")) && i + 1 < argc) data = argv[++i];
        else if ((!wcscmp(argv[i], L"--install") || !wcscmp(argv[i], L"--verify") || !wcscmp(argv[i], L"--instalar") || !wcscmp(argv[i], L"--verificar")) && i + 1 < argc) { cli = argv[i][2] == L'i' ? 1 : 2; cli_iso = argv[++i]; if (i + 1 < argc && wcsncmp(argv[i + 1], L"--", 2)) cli_dest = argv[++i]; }
    }
    LocalFree(argv);
    if (prep) return prepare_for_launcher(prep_iso);
    if (const wchar_t *cl = wcsstr(GetCommandLineW(), L"--prepare-textures")) { (void)cl;   /* no window: fills the BC7 cache of mods/EnhancedTextures (the launcher does the same after installing) */
        std::wstring err; texrepl_prewarm((exe_dir() + L"mods\\EnhancedTextures\\textures").c_str(), exe_dir().c_str(), 0, cli_progress, nullptr, &err);
        if (!err.empty()) fprintf(stderr, "%ls\n", err.c_str());
        diag_flush(); return err.empty() ? 0 : 1;
    }
    if (const wchar_t *e = _wgetenv(L"TF_DATA")) if (*e && data.empty()) data = e;   /* testes: usa a pasta instalada */
    if (cli) {   /* sem janela: instala/verifica a pasta jogo/ e sai */
        if (cli_dest.empty()) { std::string gid = game_id_iso(cli_iso); cli_dest = exe_dir() + game_data_dir_name(gid.empty() ? game_id_built() : gid); }
        std::wstring err; bool ok = cli == 1 ? iso_install(cli_iso.c_str(), cli_dest.c_str(), cli_progress, nullptr, &err) : iso_verify(cli_iso.c_str(), cli_dest.c_str(), cli_progress, nullptr, &err);
        fprintf(stderr, "[instalar] %s%s%ls\n", ok ? "OK" : "FALHOU", err.empty() ? "" : ": ", err.c_str());
        diag_flush(); return ok ? 0 : 1;
    }
    if (!data.empty() && iso_open_folder(data.c_str())) { fprintf(stderr, "[run] jogo instalado em %ls (sem ISO)\n", data.c_str()); goto started; }
    for (;;) {
        if (iso.empty()) {
            std::wstring chosen; iso = launcher_pick_iso(&chosen);
            if (iso.empty() && chosen.empty()) { diag_flush(); return 0; }   /* usuario saiu */
            if (!chosen.empty()) { if (iso_open_folder(chosen.c_str())) { data = chosen; fprintf(stderr, "[run] jogo instalado em %ls (sem ISO)\n", chosen.c_str()); goto started; } tf_msgbox(nullptr, L"The jogo/ folder is incomplete: install again from the ISO.", L"Tag Force 3 Recomp", MB_ICONERROR); continue; }
        }
        if (iso_open(iso.c_str())) break;
        fprintf(stderr, "nao consegui abrir a ISO: %s\n", iso.c_str());
        tf_msgbox(nullptr, L"Could not open this file as a UMD ISO.", L"Tag Force 3 Recomp", MB_ICONERROR);
        iso.clear();
    }
    fprintf(stderr, "[run] ISO: %s\n", iso.c_str());
started:
    {   /* the game version is whatever was installed; its code is translated on first run (prepare.cpp) */
        if (data.empty()) data = exe_dir() + game_data_dir_name(game_id_iso(to_wide(iso)));
        std::string id = game_id_dir(data);
        if (id.empty() || !iso_open_folder(data.c_str())) { tf_msgbox(nullptr, L"The game is not installed yet. Start the program without arguments and pick your ISO.", L"Tag Force 3 Recomp", MB_ICONERROR); diag_flush(); return 1; }
        game_id_set_built(id);
        if (disc_text_code_mismatch(id, data)) {
            const char *a = getenv("TF_CONFIRM_AUTO");   /* automatic tests: 1 = start anyway, 0 = quit, no window */
            const bool go = a ? atoi(a) != 0 : tf_msgbox(nullptr, L"This copy of the game has translated text, but its game code is the original one or is still encrypted (EBOOT.BIN). "
                L"The text does not match the code, and the game will probably crash on the language screen.\n\n"
                L"To fix it, install your original European ISO (ULES-01183), or a translation that comes with an unencrypted EBOOT.BIN. "
                L"See docs/FAN_TRANSLATIONS.md.\n\nStart anyway?", L"Tag Force 3 Recomp", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
            if (!go) { diag_flush(); return 0; }
        }
        if (!code_ready(id, data)) { std::wstring err; if (!code_prepare(id, data, [](double, const wchar_t *m, void *) { fprintf(stderr, "[prepare] %ls\n", m); }, nullptr, &err)) { tf_msgbox(nullptr, err.c_str(), L"Tag Force 3 Recomp", MB_ICONERROR); diag_flush(); return 1; } }
    }
    if (!acquire_save_lock()) { diag_flush(); return 1; }
    diag_start_game();
    { extern void ach_init(void); ach_init(); }   /* Recomp Achievements (TF3 only; nothing outside RecompLauncher) */
    if (!jit_init()) { tf_msgbox(nullptr, L"Could not compile the translated game code (see the log in the logs folder). Delete the gen folder and start again; if it keeps failing, please report it.", L"Tag Force 3 Recomp", MB_ICONERROR); diag_flush(); return 1; }
    ffmpeg_preload(); host_create(); k_init(); mods_init(); mpeg_prewarm(); texrepl_init(); plugins_load(); decomp_init(); display_init(); display_set_iso(iso.c_str()); if (!data.empty()) display_set_data(data.c_str());
    bool ok; module_load("SYSDIR/BOOT.BIN", &ok);
    const GenModule *boot = nullptr;
    { unsigned nm; const GenModule *gm = gen_modules(&nm); for (unsigned i = 0; i < nm; i++) if (!strcmp(gm[i].name, "BOOT")) boot = &gm[i]; }
    if (!ok || !boot) { fprintf(stderr, "[run] SYSDIR/BOOT.BIN nao carregou\n"); tf_msgbox(nullptr, L"SYSDIR/BOOT.BIN not found: is this ISO of Yu-Gi-Oh! GX Tag Force?", L"Tag Force 3 Recomp", MB_ICONERROR); diag_flush(); return 1; }
    k_start_root(boot->entry, boot->gp, 0, 0);
    int rc = k_run();
    fprintf(stderr, "[run] todas as threads terminaram (rc=%d)\n", rc);
    diag_flush();
    return rc;
}
