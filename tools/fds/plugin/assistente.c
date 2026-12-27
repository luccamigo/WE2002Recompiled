/* Pergunta e resposta com os programas de IA que o usuário já tem no computador, com a conta dele.
 *
 * Uma linha à parte abre o programa, espera e lê; o jogo só olha ia_estado(). O programa fica preso a um "job":
 * se o jogo fecha ou o tempo acaba, ele e os filhos somem juntos. A pergunta vai por arquivo na entrada padrão.
 * FDS_IA no ambiente: 0 desliga, 1 só ChatGPT, 2 só Claude (testes). */
#include "assistente.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define ESPERA 90000                    /* por programa, em ms */
#define MAXR 16384
/* sem code_mode_host nenhuma ferramenta roda: a resposta é só texto */
#define DESLIGA L" -c features.apps=false -c features.browser_use=false -c features.browser_use_external=false -c features.computer_use=false -c features.hooks=false -c features.image_generation=false -c features.in_app_browser=false -c features.multi_agent=false -c features.plugins=false -c features.remote_plugin=false -c features.shell_tool=false -c features.unified_exec=false -c features.view_image=false -c features.tool_suggest=false -c features.sleep_tool=false -c features.goals=false -c features.skill_search=false -c features.code_mode_host=false -c features.workspace_dependencies=false"
static volatile LONG estado, vez; static volatile int fonte; static char *resp; static CRITICAL_SECTION cs; static int pronto_;
typedef struct { LONG vez; char txt[1]; } Pedido;

static int existe(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static int acha(const wchar_t *exe, const wchar_t *var, const wchar_t *resto, wchar_t *o) {
    wchar_t b[MAX_PATH]; DWORD n = GetEnvironmentVariableW(var, b, MAX_PATH);
    if (n && n < MAX_PATH && swprintf(o, MAX_PATH, L"%ls\\%ls", b, resto) > 0 && existe(o)) return 1;
    n = GetEnvironmentVariableW(L"PATH", NULL, 0); if (!n) return 0;
    { wchar_t *p = malloc((n + 1) * sizeof *p); int ok = 0; if (!p) return 0; if (GetEnvironmentVariableW(L"PATH", p, n + 1)) { DWORD k = SearchPathW(p, exe, NULL, MAX_PATH, o, NULL); ok = k && k < MAX_PATH; } free(p); return ok; }     /* só no PATH: nunca na pasta do jogo */
}
static HANDLE arq_(const wchar_t *p, int escreve) { SECURITY_ATTRIBUTES s = { sizeof s, NULL, TRUE }; return CreateFileW(p, escreve ? GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &s, escreve ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); }
static char *le(const wchar_t *p) {
    HANDLE h = arq_(p, 0); char *b; DWORD n = 0; if (h == INVALID_HANDLE_VALUE) return NULL;
    b = malloc(MAXR + 1); if (b) { if (!ReadFile(h, b, MAXR, &n, NULL)) n = 0; b[n] = 0; } CloseHandle(h);
    if (b && n < 20) { free(b); b = NULL; } return b;
}
/* roda e devolve 1 se terminou bem; sai antes se a pergunta foi cancelada */
static int roda(wchar_t *cmd, const wchar_t *pasta, const wchar_t *entra, const wchar_t *sai, LONG v) {
    STARTUPINFOEXW si; PROCESS_INFORMATION pi; JOBOBJECT_EXTENDED_LIMIT_INFORMATION li; HANDLE h[2], job; SIZE_T tam = 0; DWORD cod = 1, t0 = GetTickCount(); int ok;
    memset(&si, 0, sizeof si); memset(&li, 0, sizeof li); si.StartupInfo.cb = sizeof si;
    if (!(job = CreateJobObjectW(NULL, NULL))) return 0;
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    h[0] = arq_(entra, 0); h[1] = arq_(sai, 1);
    InitializeProcThreadAttributeList(NULL, 1, 0, &tam); si.lpAttributeList = malloc(tam);
    ok = h[0] != INVALID_HANDLE_VALUE && h[1] != INVALID_HANDLE_VALUE && si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &tam);
    if (ok) {       /* o filho herda só estes dois arquivos, e nada do jogo */
        UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, h, sizeof h, NULL, NULL);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.StartupInfo.wShowWindow = SW_HIDE; si.StartupInfo.hStdInput = h[0]; si.StartupInfo.hStdOutput = si.StartupInfo.hStdError = h[1];
        ok = CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, NULL, pasta, &si.StartupInfo, &pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    free(si.lpAttributeList); if (h[0] != INVALID_HANDLE_VALUE) CloseHandle(h[0]); if (h[1] != INVALID_HANDLE_VALUE) CloseHandle(h[1]);
    if (ok) {
        if (!AssignProcessToJobObject(job, pi.hProcess)) TerminateProcess(pi.hProcess, 1);
        ResumeThread(pi.hThread);
        while (WaitForSingleObject(pi.hProcess, 150) == WAIT_TIMEOUT) if (vez != v || GetTickCount() - t0 > ESPERA) { TerminateJobObject(job, 1); WaitForSingleObject(pi.hProcess, 2000); break; }
        if (!GetExitCodeProcess(pi.hProcess, &cod)) cod = 1;
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    CloseHandle(job); return ok && !cod;
}
static DWORD WINAPI linha(LPVOID a) {
    static const wchar_t *const nome[4] = { L"pergunta.txt", L"resposta.txt", L"saida.txt", L"vazia" };
    Pedido *p = a; wchar_t raiz[MAX_PATH], arq[4][MAX_PATH], exe[MAX_PATH], cmd[4096], so[8] = L""; char *r = NULL; int qual = 0, quem = 3; DWORD n; HANDLE h;
    if (GetEnvironmentVariableW(L"FDS_IA", so, 8)) quem = _wtoi(so) & 3;
    n = GetTempPathW(MAX_PATH, raiz); if (!n || n > MAX_PATH - 80) goto fim;
    swprintf(raiz + wcslen(raiz), MAX_PATH - wcslen(raiz), L"fds-ia-%lu-%ld", GetCurrentProcessId(), p->vez); if (!CreateDirectoryW(raiz, NULL)) goto fim;
    for (int i = 0; i < 4; i++) swprintf(arq[i], MAX_PATH, L"%ls\\%ls", raiz, nome[i]);
    CreateDirectoryW(arq[3], NULL); h = arq_(arq[0], 1); if (h != INVALID_HANDLE_VALUE) { WriteFile(h, p->txt, (DWORD)strlen(p->txt), &n, NULL); CloseHandle(h); }
    if ((quem & 1) && acha(L"codex.exe", L"LOCALAPPDATA", L"Programs\\OpenAI\\Codex\\bin\\codex.exe", exe)) {
        swprintf(cmd, 4096, L"\"%ls\" exec --ephemeral --ignore-user-config --skip-git-repo-check -s read-only -c model_reasoning_effort=low -c web_search=\"disabled\"" DESLIGA L" -o \"%ls\" -", exe, arq[1]);
        if (roda(cmd, arq[3], arq[0], arq[2], p->vez) && (r = le(arq[1])) != NULL) qual = 1;
    }
    if (!r && vez == p->vez && (quem & 2) && acha(L"claude.exe", L"USERPROFILE", L".local\\bin\\claude.exe", exe)) {
        swprintf(cmd, 4096, L"\"%ls\" -p --restricted --strict-mcp-config --tools \"\" --no-session-persistence --model sonnet --effort low", exe);
        if (roda(cmd, arq[3], arq[0], arq[1], p->vez) && (r = le(arq[1])) != NULL) qual = 2;
    }
    for (int i = 0; i < 3; i++) DeleteFileW(arq[i]);
    RemoveDirectoryW(arq[3]); RemoveDirectoryW(raiz);
fim:
    EnterCriticalSection(&cs);
    if (vez == p->vez) { free(resp); resp = r; r = NULL; fonte = qual; estado = resp ? IA_PRONTA : IA_FALHOU; }
    LeaveCriticalSection(&cs); free(r); free(p); return 0;
}
int ia_pede(const char *t) {
    size_t n = strlen(t); Pedido *p; HANDLE h;
    if (!pronto_) { InitializeCriticalSection(&cs); pronto_ = 1; }
    if (estado == IA_PENSANDO || !(p = malloc(sizeof *p + n))) return 0;
    memcpy(p->txt, t, n + 1); p->vez = InterlockedIncrement(&vez); estado = IA_PENSANDO;
    if (!(h = CreateThread(NULL, 0, linha, p, 0, NULL))) { free(p); estado = IA_FALHOU; return 1; }
    CloseHandle(h); return 1;
}
void ia_cancela(void) { if (!pronto_) return; EnterCriticalSection(&cs); InterlockedIncrement(&vez); free(resp); resp = NULL; estado = IA_LIVRE; LeaveCriticalSection(&cs); }
char *ia_resposta(void) { char *r; if (!pronto_) return NULL; EnterCriticalSection(&cs); r = resp; resp = NULL; if (estado != IA_PENSANDO) estado = IA_LIVRE; LeaveCriticalSection(&cs); return r; }
int ia_estado(void) { return (int)estado; }
int ia_fonte(void) { return fonte; }
int ia_vez(void) { return (int)vez; }
#else       /* ponytail: fora do Windows a comissão responde só pelos números */
static int estado;
int ia_pede(const char *t) { (void)t; estado = IA_FALHOU; return 1; }
int ia_estado(void) { return estado; }
int ia_fonte(void) { return 0; }
int ia_vez(void) { return 0; }
char *ia_resposta(void) { estado = IA_LIVRE; return NULL; }
void ia_cancela(void) { estado = IA_LIVRE; }
#endif
