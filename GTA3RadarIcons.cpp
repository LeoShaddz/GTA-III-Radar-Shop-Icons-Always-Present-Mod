// GTA3RadarIcons.asi - GTA III 1.0
//
// Mostra no radar, o tempo todo (inclusive durante as missoes), os icones de:
//   - Pay'n'Spray (3 lojas: Portland, Staunton Island, Shoreside Vale) - so depois de "Don't Spank Ma Bitch Up" (Luigi)
//   - Loja de bombas do 8-Ball (3 lojas)                                - so depois de "Mike Lips Last Lunch" (Joey)
//   - Ammu-Nation (3 lojas)                                             - so depois de "Pump-Action Pimp" (Luigi)
// No .ini, ShowFromStart = 1 ignora esses requisitos e mostra os tres icones desde o inicio do jogo.
//
// Regra de "grudar na borda" (igual ao jogo original):
//   O jogo desenha todo blip com sprite grudado na borda do radar quando ele esta fora do alcance. Quando o
//   proprio script do jogo tem o blip daquela loja ativo, o jogo ja desenha o icone (grudado na borda) e o mod
//   NAO desenha nada: vale a regra original. Quando o script nao tem o blip (por exemplo, durante uma missao),
//   o mod desenha o icone por conta propria na posicao real da loja: ele aparece no radar enquanto a loja estiver
//   dentro do alcance, e NAO gruda na borda (desgruda) - ele so volta a ficar grudado quando o jogo voltar a pedir.
//
// Como funciona: o mod desvia a unica chamada de CRadar::DrawBlips (0x00508499). ANTES de chamar a funcao original,
// desenha, com as mesmas funcoes do jogo, os icones que o jogo nao esta desenhando; depois chama a original, que
// desenha os blips do jogo POR CIMA. Assim os icones de objetivo de missao nunca ficam escondidos atras dos icones
// das lojas. Nao cria blips, entao nao ocupa nenhuma das 32 vagas do radar e nao interfere nos blips das missoes.
//
// Marcador do jogador (radar_centre): o proprio DrawBlips o desenha logo no inicio (chamada em 0x004A43F4 para
// 0x004A5D10, a unica), entao qualquer blip perto do jogador o cobria. Com PlayerMarkerOnTop = 1 (padrao) o mod
// desvia essa chamada, guarda os argumentos e redesenha o marcador por ultimo, depois de todos os blips.
// Ordem final (de baixo para cima): icones das lojas do mod -> blips do jogo (objetivos etc.) -> marcador do jogador.
//
// Requisitos (main.scm do usuario): ao completar a missao, o script grava 1 numa variavel global e logo depois
// registra a missao como completada (REGISTER_MISSION_PASSED). O mod le essas variaveis (elas vao no save do
// jogo, entao funciona ao carregar saves):
//   "Don't Spank Ma Bitch Up" = Luigi 2 (texto LM2) -> global de offset 0x3E4
//   "Pump-Action Pimp"        = Luigi 4 (texto LM4) -> global de offset 0x3EC
//   "Mike Lips Last Lunch"    = Joey 1  (texto JM1) -> global de offset 0x1B90
//
// Enderecos (gta3.exe 1.0, verificados no executavel e no main.scm do usuario):
//   0x00508499  unico call para CRadar::DrawBlips (0x004A42F0, void cdecl)
//   0x004A50D0  CRadar::TransformRealWorldPointToRadarSpace(float out[2], const float in[2])   (cdecl)
//   0x004A5040  CRadar::TransformRadarPointToScreenSpace(float out[2], const float in[2])      (cdecl)
//   0x004A5EF0  CRadar::DrawRadarSprite(int sprite, float x, float y, int alpha)               (cdecl)
//   0x004A5D10  CRadar::DrawRotatingRadarSprite(CSprite2d* spr, float x, float y, float angle, int alpha)  (cdecl)
//   0x004A43F4  unico call para 0x004A5D10 (desenha o marcador do jogador, CentreSprite = 0x008F6268)
//   0x005A43C0  RwRenderStateSet(int state, int value)                                          (cdecl)
//   0x006ED5E0  CRadar::ms_RadarTrace[32], 0x30 bytes cada: +0x04 tipo, +0x0C posicao 2D (x,y), +0x23 em uso,
//               +0x2A display, +0x2C sprite
//   0x006FAD68 / 0x0095CD89  flags que o proprio DrawBlips confere antes de desenhar
//   0x0074B248  CTheScripts::ScriptSpace (variavel global do script = ScriptSpace + offset)
//   0x008F1B64  offset da variavel global "jogador em missao" (1 = em missao; blips de contato somem)
//   Sprites: 2 = bomba, 18 = spray, 20 = arma (Ammu-Nation)
//
// Compilar (x86, MSVC):  cl /nologo /O2 /MD /LD /W3 GTA3RadarIcons.cpp /Fe:GTA3RadarIcons.asi /link /DLL

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>

static const DWORD EXE_ENTRY_RVA = 0x1C1E70;

static const DWORD ADDR_DRAWBLIPS_CALL = 0x00508499;
static const DWORD ADDR_DRAWBLIPS      = 0x004A42F0;
static const DWORD ADDR_XFORM_WORLD    = 0x004A50D0;
static const DWORD ADDR_XFORM_SCREEN   = 0x004A5040;
static const DWORD ADDR_DRAWSPRITE     = 0x004A5EF0;
static const DWORD ADDR_CENTRE_CALL    = 0x004A43F4;   // call DrawRotatingRadarSprite (marcador do jogador)
static const DWORD ADDR_ROTSPRITE      = 0x004A5D10;
static const DWORD ADDR_RENDERSTATESET = 0x005A43C0;
static const DWORD ADDR_BLIPS          = 0x006ED5E0;
static const DWORD ADDR_RADAR_FLAG_A   = 0x006FAD68;   // 1 = DrawBlips nao desenha
static const DWORD ADDR_RADAR_FLAG_B   = 0x0095CD89;   // 0 = DrawBlips nao desenha
static const DWORD ADDR_SCRIPTSPACE    = 0x0074B248;
static const DWORD ADDR_ONMISSION_OFF  = 0x008F1B64;   // offset da variavel "em missao" no ScriptSpace

static const int   BLIP_STRIDE         = 0x30;
static const int   BLIP_COUNT          = 32;
static const DWORD VAR_DONT_SPANK      = 0x3E4;        // global do script: 1 = "Don't Spank Ma Bitch Up" completada
static const DWORD VAR_PUMP_ACTION     = 0x3EC;        // global do script: 1 = "Pump-Action Pimp" completada
static const DWORD VAR_MIKE_LIPS       = 0x1B90;       // global do script: 1 = "Mike Lips Last Lunch" completada
static const float MATCH_RADIUS        = 20.0f;        // distancia (m) para considerar que o blip do jogo e da mesma loja

enum { SPR_BOMB = 2, SPR_SPRAY = 18, SPR_WEAPON = 20 };

struct Icon
{
    const char* name;
    float x, y;
    int   sprite;
    DWORD reqVar;        // offset da global do script que vale 1 quando a missao requisito foi completada
    int   mode;          // 0 = ainda nao visto, 1 = o jogo desenha, 2 = o mod desenha (so para o log)
};

// Coordenadas tiradas do main.scm (centro das garagens Pay'n'Spray e da loja de bombas, e posicao dos itens das Ammu-Nation).
static Icon g_icons[] =
{
    { "Pay'n'Spray Portland",        924.8f,  -361.3f, SPR_SPRAY,  VAR_DONT_SPANK,  0 },
    { "Pay'n'Spray Staunton Island", 381.3f,  -493.5f, SPR_SPRAY,  VAR_DONT_SPANK,  0 },
    { "Pay'n'Spray Shoreside Vale", -1143.8f,   34.9f, SPR_SPRAY,  VAR_DONT_SPANK,  0 },
    { "8-Ball Portland",            1281.3f,  -105.8f, SPR_BOMB,   VAR_MIKE_LIPS,   0 },
    { "8-Ball Staunton Island",      381.3f,  -576.5f, SPR_BOMB,   VAR_MIKE_LIPS,   0 },
    { "8-Ball Shoreside Vale",     -1082.4f,    53.5f, SPR_BOMB,   VAR_MIKE_LIPS,   0 },
    { "Ammu-Nation Portland",       1069.5f,  -400.8f, SPR_WEAPON, VAR_PUMP_ACTION, 0 },
    { "Ammu-Nation Staunton Island", 345.5f,  -713.5f, SPR_WEAPON, VAR_PUMP_ACTION, 0 },
    { "Ammu-Nation Shoreside Vale",-1208.5f,    -6.6f, SPR_WEAPON, VAR_PUMP_ACTION, 0 },
};
static const int ICON_COUNT = (int)(sizeof(g_icons) / sizeof(g_icons[0]));

// ---------------------------------------------------------------- config / log
struct Config
{
    int enabled;
    int showFromStart;
    int playerOnTop;
    int log;
};

static Config  g_cfg;
static HMODULE g_hSelf = NULL;
static char    g_iniPath[MAX_PATH];
static char    g_logPath[MAX_PATH];
static DWORD   g_t0 = 0;

static void Log(const char* fmt, ...)
{
    if (!g_cfg.log || !g_logPath[0])
        return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = 0;
    FILE* f = fopen(g_logPath, "a");
    if (f)
    {
        DWORD t = GetTickCount() - g_t0;
        fprintf(f, "[+%lu.%03lus] %s\n", (unsigned long)(t / 1000), (unsigned long)(t % 1000), buf);
        fclose(f);
    }
}

static int ReadInt(const char* section, const char* key, int def)
{
    char buf[64];
    GetPrivateProfileStringA(section, key, "", buf, sizeof(buf), g_iniPath);
    char* c = strstr(buf, " ;");          // comentario no fim da linha
    if (c) *c = 0;
    if (!buf[0]) return def;
    return (int)strtol(buf, NULL, 0);
}

static void BuildPaths()
{
    char path[MAX_PATH] = { 0 };
    GetModuleFileNameA(g_hSelf, path, MAX_PATH);
    char* dot = strrchr(path, '.');
    if (!dot) dot = path + strlen(path);
    *dot = 0;
    strcpy(g_iniPath, path); strcat(g_iniPath, ".ini");
    strcpy(g_logPath, path); strcat(g_logPath, ".log");

    char tmp[MAX_PATH] = { 0 };
    DWORD n = GetTempPathA(MAX_PATH, tmp);
    if (n > 0 && n < MAX_PATH - 32)
    {
        strcpy(g_logPath, tmp);
        if (g_logPath[strlen(g_logPath) - 1] != '\\') strcat(g_logPath, "\\");
        strcat(g_logPath, "GTA3RadarIcons.log");
    }
}

static void LoadConfig()
{
    g_cfg.enabled       = ReadInt("Settings", "Enabled", 1);
    g_cfg.showFromStart = ReadInt("Settings", "ShowFromStart", 0);
    g_cfg.playerOnTop   = ReadInt("Settings", "PlayerMarkerOnTop", 1);
    g_cfg.log     = ReadInt("Log", "Log", 1);
}

// ---------------------------------------------------------------- acesso seguro
static bool SafeRead32(DWORD addr, DWORD* out)
{
    __try { *out = *(volatile DWORD*)addr; return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---------------------------------------------------------------- desenho
typedef void (__cdecl* DrawBlips_t)(void);
typedef void (__cdecl* Xform_t)(float* out, const float* in);
typedef void (__cdecl* DrawRadarSprite_t)(int sprite, float x, float y, int alpha);
typedef void (__cdecl* RenderStateSet_t)(int state, int value);

typedef void (__cdecl* DrawRotSprite_t)(void* spr, float x, float y, float angle, int alpha);

static DrawBlips_t g_origDrawBlips = NULL;
static DrawRotSprite_t g_origRotSprite = NULL;
static bool        g_centreHooked = false;
static bool        g_centreValid = false;      // o DrawBlips pediu o marcador neste quadro
static void*       g_centreSpr = NULL;
static float       g_centreX = 0, g_centreY = 0, g_centreAngle = 0;
static int         g_centreAlpha = 255;
static bool        g_dead = false;
static bool        g_loggedFirst = false;

static inline BYTE* BlipPtr(int idx) { return (BYTE*)(ADDR_BLIPS + idx * BLIP_STRIDE); }

// O proprio jogo esta desenhando um blip desta loja? (blip de coordenada/contato ativo, com o mesmo sprite, perto da
// loja e visivel no radar). Blips de contato (tipo 5) o jogo esconde durante missoes, entao nao contam nesse caso.
static bool GameDrawsIcon(const Icon& ic, bool onMission)
{
    for (int i = 0; i < BLIP_COUNT; i++)
    {
        BYTE* b = BlipPtr(i);
        if (b[0x23] == 0)
            continue;
        DWORD type = *(DWORD*)(b + 0x04);
        if (type != 4 && type != 5)
            continue;
        if (type == 5 && onMission)
            continue;
        if (*(WORD*)(b + 0x2C) != (WORD)ic.sprite)
            continue;
        WORD display = *(WORD*)(b + 0x2A);
        if (display != 2 && display != 3)
            continue;
        float dx = *(float*)(b + 0x0C) - ic.x;
        float dy = *(float*)(b + 0x10) - ic.y;
        if (dx * dx + dy * dy <= MATCH_RADIUS * MATCH_RADIUS)
            return true;
    }
    return false;
}

static void DrawExtraIcons()
{
    // as mesmas condicoes que o CRadar::DrawBlips confere logo no inicio
    if (*(volatile BYTE*)ADDR_RADAR_FLAG_A == 1 || *(volatile BYTE*)ADDR_RADAR_FLAG_B == 0)
        return;

    DWORD off = 0, v = 0;
    bool onMission = SafeRead32(ADDR_ONMISSION_OFF, &off) && off != 0 &&
                     SafeRead32(ADDR_SCRIPTSPACE + off, &v) && v == 1;

    if (!g_loggedFirst)
    {
        g_loggedFirst = true;
        DWORD a = 0, b = 0, c = 0;
        SafeRead32(ADDR_SCRIPTSPACE + VAR_DONT_SPANK, &a);
        SafeRead32(ADDR_SCRIPTSPACE + VAR_MIKE_LIPS, &b);
        SafeRead32(ADDR_SCRIPTSPACE + VAR_PUMP_ACTION, &c);
        Log("primeiro desenho do radar; Don't Spank = %lu, Mike Lips = %lu, Pump-Action Pimp = %lu, em missao = %d.",
            (unsigned long)a, (unsigned long)b, (unsigned long)c, onMission ? 1 : 0);
    }

    bool statesSet = false;

    for (int i = 0; i < ICON_COUNT; i++)
    {
        Icon& ic = g_icons[i];
        if (!g_cfg.showFromStart)
        {
            DWORD done = 0;
            if (!(SafeRead32(ADDR_SCRIPTSPACE + ic.reqVar, &done) && done == 1))
                continue;                       // missao requisito ainda nao completada neste save
        }

        if (GameDrawsIcon(ic, onMission))
        {
            // o jogo pede o icone: ele desenha (e gruda na borda quando esta longe) - vale a regra original
            if (ic.mode != 1)
            {
                ic.mode = 1;
                Log("%s: o jogo esta desenhando o icone (regra original, grudado na borda).", ic.name);
            }
            continue;
        }

        if (ic.mode != 2)
        {
            ic.mode = 2;
            Log("%s: o jogo nao esta desenhando; o mod mostra o icone (sem grudar na borda).", ic.name);
        }

        float in[2] = { ic.x, ic.y };
        float p[2];
        ((Xform_t)ADDR_XFORM_WORLD)(p, in);

        // fora do alcance do radar e sem o jogo pedir para grudar: nao desenha
        if (p[0] * p[0] + p[1] * p[1] > 1.0f)
            continue;

        float scr[2];
        ((Xform_t)ADDR_XFORM_SCREEN)(scr, p);

        if (!statesSet)
        {
            statesSet = true;
            RenderStateSet_t rs = (RenderStateSet_t)ADDR_RENDERSTATESET;   // os mesmos do inicio do DrawBlips
            rs(8, 0); rs(6, 0); rs(12, 1); rs(10, 5); rs(11, 6); rs(14, 0);
        }
        ((DrawRadarSprite_t)ADDR_DRAWSPRITE)(ic.sprite, scr[0], scr[1], 255);
    }
}

// Substitui o call que desenha o marcador do jogador: em vez de desenhar na hora, guarda os argumentos.
// (O DrawBlips limpa a pilha depois do call, entao e so voltar; o marcador e desenhado por hkDrawBlips no fim.)
static void __cdecl hkCentreSprite(void* spr, float x, float y, float angle, int alpha)
{
    g_centreSpr = spr; g_centreX = x; g_centreY = y; g_centreAngle = angle; g_centreAlpha = alpha;
    g_centreValid = true;
}

static void __cdecl hkDrawBlips(void)
{
    // Os icones das lojas sao desenhados ANTES dos blips do jogo, ficando por baixo deles: assim o icone de
    // objetivo de missao (e qualquer outro blip do jogo) aparece por cima, e nao escondido atras do icone da loja.
    if (!g_dead)
    {
        __try { DrawExtraIcons(); }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            g_dead = true;
            Log("ERRO: excecao ao desenhar os icones; o mod foi desativado nesta sessao.");
        }
    }

    g_centreValid = false;
    g_origDrawBlips();

    // marcador do jogador (radar_centre) por cima de todos os blips
    if (g_centreHooked && g_centreValid && g_origRotSprite)
    {
        g_centreValid = false;
        __try
        {
            RenderStateSet_t rs = (RenderStateSet_t)ADDR_RENDERSTATESET;   // os mesmos do inicio do DrawBlips
            rs(8, 0); rs(6, 0); rs(12, 1); rs(10, 5); rs(11, 6); rs(14, 0);
            g_origRotSprite(g_centreSpr, g_centreX, g_centreY, g_centreAngle, g_centreAlpha);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            g_dead = true;
            Log("ERRO: excecao ao desenhar o marcador do jogador; o mod foi desativado nesta sessao.");
        }
    }
}

// desvia o call que desenha o marcador do jogador dentro do DrawBlips (so se ainda for o call original)
static void InstallCentreHook()
{
    BYTE* site = (BYTE*)ADDR_CENTRE_CALL;
    DWORD old = 0;
    if (site[0] != 0xE8)
    {
        Log("marcador do jogador: 0x%08X nao e um 'call' (byte 0x%02X); fica na ordem original.", (unsigned)ADDR_CENTRE_CALL, site[0]);
        return;
    }
    DWORD target = ADDR_CENTRE_CALL + 5 + *(int*)(site + 1);
    if (target != ADDR_ROTSPRITE)
    {
        Log("marcador do jogador: o call vai para 0x%08X (outro mod?); fica na ordem original.", (unsigned)target);
        return;
    }
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old))
    {
        Log("ERRO: VirtualProtect falhou em 0x%08X (erro %lu)", (unsigned)ADDR_CENTRE_CALL, (unsigned long)GetLastError());
        return;
    }
    g_origRotSprite = (DrawRotSprite_t)target;
    *(int*)(site + 1) = (int)((DWORD)&hkCentreSprite - (ADDR_CENTRE_CALL + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    g_centreHooked = true;
    Log("marcador do jogador desviado em 0x%08X: sera desenhado por cima dos blips.", (unsigned)ADDR_CENTRE_CALL);
}

// troca o destino do "call CRadar::DrawBlips" (encadeia com outro mod que ja tenha desviado essa chamada)
static bool InstallHook()
{
    BYTE* site = (BYTE*)ADDR_DRAWBLIPS_CALL;
    DWORD old = 0;
    if (!VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old))
    {
        Log("ERRO: VirtualProtect falhou em 0x%08X (erro %lu)", (unsigned)ADDR_DRAWBLIPS_CALL, (unsigned long)GetLastError());
        return false;
    }
    if (site[0] != 0xE8)
    {
        Log("ERRO: 0x%08X nao e um 'call' (byte 0x%02X). Mod NAO ativado.", (unsigned)ADDR_DRAWBLIPS_CALL, site[0]);
        VirtualProtect(site, 5, old, &old);
        return false;
    }
    DWORD target = ADDR_DRAWBLIPS_CALL + 5 + *(int*)(site + 1);
    g_origDrawBlips = (DrawBlips_t)target;
    *(int*)(site + 1) = (int)((DWORD)&hkDrawBlips - (ADDR_DRAWBLIPS_CALL + 5));
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    Log("hook instalado em 0x%08X (destino original 0x%08X%s).", (unsigned)ADDR_DRAWBLIPS_CALL, (unsigned)target,
        target == ADDR_DRAWBLIPS ? ", CRadar::DrawBlips" : ", ja desviado por outro mod");

    if (g_cfg.playerOnTop)
        InstallCentreHook();
    return true;
}

static void Init()
{
    g_t0 = GetTickCount();
    BuildPaths();
    LoadConfig();

    BYTE* base = (BYTE*)GetModuleHandleA(NULL);
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);

    if (g_cfg.log)
    {
        FILE* f = fopen(g_logPath, "w");
        if (f) fclose(f);
        SYSTEMTIME st;
        GetLocalTime(&st);
        Log("=== GTA3RadarIcons.asi iniciado em %04d-%02d-%02d %02d:%02d:%02d ===", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        Log("exe: EntryPointRVA=0x%X %s", (unsigned)nt->OptionalHeader.AddressOfEntryPoint,
            nt->OptionalHeader.AddressOfEntryPoint == EXE_ENTRY_RVA ? "(gta3.exe 1.0 confere)" : "(ATENCAO: nao parece o gta3.exe 1.0)");
        Log("log: %s", g_logPath);
        Log("ini: %s (%s)", g_iniPath, GetFileAttributesA(g_iniPath) == INVALID_FILE_ATTRIBUTES ? "NAO ENCONTRADO - usando valores padrao" : "ok");
        Log("[Settings] Enabled=%d ShowFromStart=%d PlayerMarkerOnTop=%d", g_cfg.enabled, g_cfg.showFromStart, g_cfg.playerOnTop);
    }

    if (nt->OptionalHeader.AddressOfEntryPoint != EXE_ENTRY_RVA)
    {
        Log("Executavel diferente do gta3.exe 1.0: o mod NAO foi ativado.");
        return;
    }
    if (!g_cfg.enabled)
    {
        Log("Enabled=0: mod desligado.");
        return;
    }
    if (InstallHook())
        Log("inicializacao concluida.");
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_hSelf = hModule;
        DisableThreadLibraryCalls(hModule);
        Init();
    }
    return TRUE;
}
