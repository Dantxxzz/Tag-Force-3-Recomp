/* HLE: sceUtility (dialogos). Maquina de estados minima; o savedata grava/le em ./ms0/PSP/SAVEDATA/<jogo><save>/<arquivo>. */
#include "hle.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <windows.h>
#include <stdlib.h>
#include <io.h>
#include <memory>
#include <array>

struct Dialog { int status = 0; uint32_t params = 0; };
static Dialog g_save, g_msg, g_osk, g_net;

static std::string save_dir(uint32_t p) {
    std::string d = std::string("ms0/PSP/SAVEDATA/") + mem_cstr(p + 0x3c) + mem_cstr(p + 0x4c);
    return d;
}
static void mkdirs(const std::string &path) {
    std::string cur;
    for (size_t i = 0; i < path.size(); i++) { cur += path[i]; if (path[i] == '/') CreateDirectoryA(cur.c_str(), nullptr); }
    CreateDirectoryA(cur.c_str(), nullptr);
}
static const uint32_t FREE_CLUSTERS = 32768;   /* 1 GB livre em clusters de 32 KB */
static void put_str(uint32_t a, const char *s, size_t n) { char *d = (char *)mem_ptr(a); memset(d, 0, n); strncpy(d, s, n - 1); }
static void put_kb(uint32_t a, uint32_t kb) { char b[16]; if (kb >= 1024) snprintf(b, sizeof b, "%u MB", kb / 1024); else snprintf(b, sizeof b, "%u KB", kb); put_str(a, b, 8); }
static long file_size(const std::string &fn) { FILE *f = fopen(fn.c_str(), "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
static void savedata_run(uint32_t p) {
    uint32_t mode = rd32(p + 0x30); int32_t result = 0;
    std::string dir = save_dir(p), file = dir + "/" + mem_cstr(p + 0x64);
    uint32_t buf = rd32(p + 0x74), bufsz = rd32(p + 0x78), datasz = rd32(p + 0x7c);
    switch (mode) {
    case 0: case 2: case 4: {   /* (auto)load */
        FILE *f = fopen(file.c_str(), "rb");
        if (!f) { result = (int32_t)0x80110306; break; }
        size_t n = fread(mem_ptr(buf), 1, bufsz, f); fclose(f); wr32(p + 0x7c, (uint32_t)n);
        { extern void ach_save(const uint8_t *, size_t, bool); ach_save((const uint8_t *)mem_ptr(buf), n, true); }   /* achievements read the stats of the loaded save */
        break; }
    case 1: case 3: case 5: {   /* (auto)save */
        /* grava num .tmp e troca no fim: se o jogo fechar/travar no meio, o save anterior continua inteiro */
        mkdirs(dir); std::string tmp = file + ".tmp"; FILE *f = fopen(tmp.c_str(), "wb");
        if (!f) { result = (int32_t)0x80110307; break; }
        size_t want = datasz ? datasz : bufsz;
        bool ok = fwrite(mem_ptr(buf), 1, want, f) == want;
        ok = fflush(f) == 0 && _commit(_fileno(f)) == 0 && ok;   /* dados no disco ANTES da troca de nome: numa queda de energia o nome novo nao aponta para um arquivo vazio */
        ok = (fclose(f) == 0) && ok;
        if (!ok || !MoveFileExA(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DeleteFileA(tmp.c_str()); result = (int32_t)0x80110307; }
        else { extern void ach_save(const uint8_t *, size_t, bool); ach_save((const uint8_t *)mem_ptr(buf), want, false); }   /* achievements: wins, streaks, cards, DP */
        break; }
    case 7: case 9: case 10: RemoveDirectoryA(dir.c_str()); break;
    case 8: {   /* SIZES: espaco livre do memory stick + tamanho do save atual. Sem isso o jogo le 0 KB livres e nao grava.
                 * (retorna 0 mesmo sem save, como antes: o TF1 ja depende disso) */
        const long used = file_size(file);
        const uint32_t usedkb = (uint32_t)((used + 1023) / 1024), usedcl = (uint32_t)((used + 32767) / 32768);
        if (uint32_t fr = rd32(p + 0x5d0)) {   /* msFree: clusterSize, freeClusters, freeSpaceKB, freeSpaceStr[8] */
            wr32(fr, 32768); wr32(fr + 4, FREE_CLUSTERS); wr32(fr + 8, FREE_CLUSTERS * 32); put_str(fr + 12, "1 GB", 8);
        }
        if (uint32_t md = rd32(p + 0x5d4)) {   /* msData: gameName[13] pad[3] saveName[20], depois usedClusters, usedKB, str[8], used32KB, str[8] */
            wr32(md + 36, usedcl); wr32(md + 40, usedkb); put_kb(md + 44, usedkb); wr32(md + 52, usedcl * 32); put_kb(md + 56, usedcl * 32);
        }
        if (uint32_t ud = rd32(p + 0x5d8)) {   /* utilityData: o que o save novo vai ocupar (dados + PARAM.SFO + icones) */
            const uint32_t need = bufsz ? bufsz : datasz, kb = (need + 1023) / 1024 + 32, cl = (need + 32767) / 32768 + 1;
            wr32(ud, cl); wr32(ud + 4, kb); put_kb(ud + 8, kb); wr32(ud + 16, cl * 32); put_kb(ud + 20, cl * 32);
        }
        break; }
    case 22: {  /* GETSIZE: SceUtilitySavedataSizeInfo (+0x5fc) */
        const uint32_t si = rd32(p + 0x5fc); if (!si) break;
        uint64_t need = 0; const uint32_t ns = rd32(si), nn = rd32(si + 4), se = rd32(si + 8), ne = rd32(si + 12);
        for (uint32_t i = 0; i < ns && i < 99 && se; i++) need += rd32(se + i * 24);   /* entrada: u64 size, name[16] */
        for (uint32_t i = 0; i < nn && i < 99 && ne; i++) need += rd32(ne + i * 24);
        const uint32_t needkb = (uint32_t)((need + 1023) / 1024) + 32;   /* + PARAM.SFO e icones */
        const long have = file_size(file);
        wr32(si + 0x10, 32768); wr32(si + 0x14, FREE_CLUSTERS); wr32(si + 0x18, FREE_CLUSTERS * 32); put_str(si + 0x1c, "1 GB", 8);
        wr32(si + 0x24, needkb); put_kb(si + 0x28, needkb);
        const uint32_t owkb = have > 0 ? (uint32_t)((have + 1023) / 1024) + 32 : 0; wr32(si + 0x30, owkb); put_kb(si + 0x34, owkb);
        fprintf(stderr, "[savedata] getsize: %u seguras + %u normais, precisa %u KB, sobrescreve %u KB\n", ns, nn, needkb, owkb);
        break; }
    default: break;   /* LIST, FILES...: sem dados por enquanto */
    }
    wr32(p + 0x1c, (uint32_t)result);
    extern void display_notify(const char *msg);
    if (mode == 1 || mode == 3 || mode == 5) display_notify(result == 0 ? "Game saved" : "ERROR: the game could not be saved");
    else if ((mode == 2 || mode == 4) && result == 0) display_notify("Save loaded");
    fprintf(stderr, "[savedata] modo %u %s -> %08x\n", mode, mode >= 7 ? dir.c_str() : file.c_str(), (uint32_t)result);
}
static void step(Dialog &d, void (*run)(uint32_t)) {
    if (d.status == 1) d.status = 2;
    else if (d.status == 2) { if (run && d.params) run(d.params); d.status = 3; }
}

HLE(sceUtilitySavedataInitStart) { g_save.params = ARG(0); g_save.status = 1; RET(0); }
HLE(sceUtilitySavedataGetStatus) { RET(g_save.status); if (g_save.status == 1) g_save.status = 2; }
HLE(sceUtilitySavedataUpdate) { step(g_save, savedata_run); RET(0); }
HLE(sceUtilitySavedataShutdownStart) { g_save.status = 0; RET(0); }

HLE(sceUtilityMsgDialogInitStart) { g_msg.params = ARG(0); g_msg.status = 1; RET(0); }
HLE(sceUtilityMsgDialogGetStatus) { RET(g_msg.status); if (g_msg.status == 1) g_msg.status = 2; }
HLE(sceUtilityMsgDialogUpdate) { step(g_msg, nullptr); RET(0); }
HLE(sceUtilityMsgDialogShutdownStart) { g_msg.status = 0; RET(0); }

/* ---- OSK: em vez do teclado virtual do PSP, uma caixa de texto nativa (runtime/ui/text_input.cpp) ----
 * SceUtilityOskParams: base (0x30 bytes, result em +0x1c), +0x30 fieldCount, +0x34 fields.
 * SceUtilityOskData (campo): +0x1c desc, +0x20 intext, +0x24 outtextlength, +0x28 outtext, +0x2c result, +0x30 outtextlimit
 * (textos em UTF-16). result do campo: 0 = inalterado, 1 = cancelado, 2 = alterado.
 * AUTO_TEXT="..." responde sem abrir janela (testes automatizados). */
void text_input_begin(const std::wstring &desc, const std::wstring &initial, int maxlen);
int text_input_poll(std::wstring *out);
static std::wstring rd_u16(uint32_t a, size_t max = 512) {
    std::wstring s; if (!a) return s;
    for (size_t i = 0; i < max; i++) { uint16_t ch = *(uint16_t *)mem_ptr(a + i * 2); if (!ch) break; s += (wchar_t)ch; }
    return s;
}
static uint32_t osk_field() { return rd32(g_osk.params + 0x34); }
static int osk_limit(uint32_t f) {
    int lim = (int)rd32(f + 0x30), len = (int)rd32(f + 0x24) - 1;
    if (lim <= 0 || (len > 0 && len < lim)) lim = len;
    return lim > 0 ? lim : 0;
}
static void osk_finish(bool ok, const std::wstring &txt) {
    uint32_t f = osk_field(), out = rd32(f + 0x28);
    std::wstring in = rd_u16(rd32(f + 0x20)), s = ok ? txt : in;
    int lim = osk_limit(f); if (lim && (int)s.size() > lim) s.resize(lim);
    if (out) { for (size_t i = 0; i < s.size(); i++) *(uint16_t *)mem_ptr(out + i * 2) = (uint16_t)s[i]; *(uint16_t *)mem_ptr(out + s.size() * 2) = 0; }
    wr32(f + 0x2c, !ok ? 1u : (s == in ? 0u : 2u));
    wr32(g_osk.params + 0x1c, ok ? 0u : 1u);
    fprintf(stderr, "[osk] %s: '%ls'\n", ok ? "confirmado" : "cancelado", s.c_str());
    g_osk.status = 3;
}
HLE(sceUtilityOskInitStart) {
    g_osk.params = ARG(0); g_osk.status = 1;
    uint32_t f = osk_field();
    std::wstring desc = rd_u16(rd32(f + 0x1c)), in = rd_u16(rd32(f + 0x20));
    fprintf(stderr, "[osk] campos=%u limite=%d desc='%ls' inicial='%ls'\n", rd32(g_osk.params + 0x30), osk_limit(f), desc.c_str(), in.c_str());
    if (!getenv("AUTO_TEXT")) text_input_begin(desc, in, osk_limit(f));
    RET(0);
}
HLE(sceUtilityOskGetStatus) {
    if (g_osk.status == 2) {
        if (const char *at = getenv("AUTO_TEXT")) {   /* lista "a|b|c": um item por OSK, na ordem */
            static int n = 0; int k = 0; std::wstring w;
            for (const char *q = at; *q; q++) { if (*q == '|') { k++; continue; } if (k == n) w += (wchar_t)(uint8_t)*q; }
            n++; osk_finish(true, w);
        }
        else { std::wstring t; int st = text_input_poll(&t); if (st >= 2) osk_finish(st == 2, t); }
    }
    RET(g_osk.status); if (g_osk.status == 1) g_osk.status = 2;
}
HLE(sceUtilityOskUpdate) { RET(0); }
HLE(sceUtilityOskShutdownStart) { g_osk.status = 0; RET(0); }

HLE(sceUtilityNetconfInitStart) { g_net.params = ARG(0); g_net.status = 1; RET(0); }
HLE(sceUtilityNetconfGetStatus) { RET(g_net.status); if (g_net.status == 1) g_net.status = 2; }
HLE(sceUtilityNetconfUpdate) { step(g_net, nullptr); RET(0); }
HLE(sceUtilityNetconfShutdownStart) { g_net.status = 0; RET(0); }

/* ---- state save / load (savestate.cpp) */
std::shared_ptr<void> utility_state_save(void) { return std::make_shared<std::array<Dialog, 4>>(std::array<Dialog, 4>{g_save, g_msg, g_osk, g_net}); }
void utility_state_load(const std::shared_ptr<void> &p) { const auto &a = *(const std::array<Dialog, 4> *)p.get(); g_save = a[0]; g_msg = a[1]; g_osk = a[2]; g_net = a[3]; }
