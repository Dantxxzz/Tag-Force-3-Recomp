/* HLE: chamadas de sistema que o Yu-Gi-Oh! GX Tag Force 3 (ULES-01183) usa e o Tag Force 1 nao usava.
 * Levantamento: imports do BOOT.BIN + gmodule/rel_*.prx do TF3 comparados com os do TF1 (nomes conferidos pelas tabelas de NID do PPSSPP).
 * Quase tudo aqui e "stub" (responde sucesso sem fazer nada): no PC nao ha disco para trocar, USB nem rede.
 * A excecao e o MJPEG (sceJpeg*): precisa de um decodificador de verdade e ainda NAO esta implementado (ver o fim do arquivo). */
#include "hle.h"
#include <stdio.h>
#include <string.h>

/* ---- UtilsForUser ---- */
HLE(sceKernelIcacheInvalidateRange) { RET(0); }   /* codigo traduzido: nao ha cache de instrucoes para invalidar */

/* ---- UMD (disco): no PC o "disco" esta sempre presente e nunca e trocado ---- */
HLE(sceUmdGetDiscInfo) {   /* (pspUmdInfo*): {size, type}; type 0x10 = disco de jogo */
    uint32_t p = ARG(0); if (p) wr32(p + 4, 0x10);
    RET(0);
}
HLE(sceUmdCheckMedium) { RET(1); }                 /* 1 = ha midia */
HLE(sceUmdRegisterUMDCallBack) { RET(0); }
HLE(sceUmdUnRegisterUMDCallBack) { RET(0); }
HLE(sceUmdReplaceProhibit) { RET(0); }
HLE(sceUmdReplacePermit) { RET(0); }

/* ---- sceImpose / scePower / sceUtility ---- */
HLE(sceImposeSetLanguageMode) { RET(0); }
HLE(sceImposeSetUMDPopup) { RET(0); }
HLE(scePowerRegisterCallback) { RET(0); }          /* nunca ha evento de bateria/suspensao no PC */
HLE(sceUtilityLoadModule) { RET(0); }              /* modulos de sistema ja sao substituidos por HLE */
HLE(sceUtilityUnloadModule) { RET(0); }

/* ---- sceLibFont: fechamento de recursos (a abertura fica em hle_font.cpp) ---- */
HLE(sceFontClose) { RET(0); }
HLE(sceFontDoneLib) { RET(0); }

/* ---- sceSasCore ---- */
HLE(__sceSasGetOutputmode) { RET(0); }             /* 0 = estereo */

/* ---- sceUsb: o modo USB do PSP nao existe no PC ---- */
HLE(sceUsbStart) { RET(0); }
HLE(sceUsbStop) { RET(0); }
HLE(sceUsbActivate) { RET(0); }
HLE(sceUsbDeactivate) { RET(0); }

/* ---- sceNet: o projeto nao suporta rede; so respostas neutras ---- */
HLE(sceNetFreeThreadinfo) { RET(0); }
HLE(sceNetGetMallocStat) {   /* (SceNetMallocStat*): pool, maximum, free */
    uint32_t p = ARG(0); if (p) { wr32(p, 0); wr32(p + 4, 0); wr32(p + 8, 0); }
    RET(0);
}
HLE(sceNetGetDropRate) {     /* (dropRate*, dropDuration*) */
    if (ARG(0)) wr32(ARG(0), 0);
    if (ARG(1)) wr32(ARG(1), 0);
    RET(0);
}

/* ---- sceJpeg (Motion JPEG) ----
 * PENDENTE. Inicializar/criar/apagar respondem sucesso; decodificar devolve erro e avisa no log, para o jogo seguir sem a imagem.
 * Para implementar: decodificar o JPEG em ARG(1) (tamanho ARG(2)) para YCbCr no buffer ARG(3) (tamanho ARG(4)), por exemplo com o
 * FFmpeg que o runtime ja carrega (audio/ffmpeg_dec.cpp), e devolver (largura << 16) | altura, como o PPSSPP faz. */
#define JPEG_ERR_UNSUPPORTED 0x80650020u
static void jpeg_todo(const char *fn) {
    static int n; if (n++ < 20) fprintf(stderr, "[HLE] sceJpeg: %s ainda nao implementado (Tag Force 3); imagem ignorada\n", fn);
}
HLE(sceJpegInitMJpeg) { RET(0); }
HLE(sceJpegFinishMJpeg) { RET(0); }
HLE(sceJpegCreateMJpeg) { RET(0); }
HLE(sceJpegDeleteMJpeg) { RET(0); }
HLE(sceJpegGetOutputInfo) { jpeg_todo("GetOutputInfo"); RET(JPEG_ERR_UNSUPPORTED); }
HLE(sceJpegDecodeMJpegYCbCr) { jpeg_todo("DecodeMJpegYCbCr"); RET(JPEG_ERR_UNSUPPORTED); }
