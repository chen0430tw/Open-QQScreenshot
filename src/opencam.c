// OpenCa.dll — proxy for Camera.dll used by OpenQQScreenshot.exe
//
// QQScreenshot.exe imports 4 functions from Camera.dll. Three are forwarded
// unchanged (see opencam.def). IPCService::Init is replaced:
//   * instead of connecting to QQ over child-ipc-core (Mojo), we install a fake
//     IPC object at IPCService+0x00. Camera.dll only ever calls slot +0x38 on it
//     (SendMessage(name, ...)) to report results such as "onScreenShotComplete".
//   * a one-shot timer on the UI thread calls IPCService::DoCapture(), which is
//     what QQ's "screenShot" IPC command would normally trigger.
//   * when the capture completes or is cancelled we post WM_QUIT to the main
//     thread, exactly like Camera.dll does on IPC_DISCONNECTED.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <share.h>
#include <stdarg.h>

typedef void (*IPCMethod)(void *self);

static HMODULE g_cam;
static void *g_svc;
static DWORD g_mainTid;
static FILE *g_log;

static void logf_(const char *fmt, ...)
{
    if (!g_log) {
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
        while (n && path[n - 1] != L'\\') n--;
        wcscpy_s(path + n, MAX_PATH - n, L"OpenQQScreenshot.log");
        g_log = _wfsopen(path, L"a", _SH_DENYNO);
        if (!g_log) return;
    }
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
}

static FARPROC cam(const char *name)
{
    if (!g_cam) g_cam = LoadLibraryW(L"Camera.dll");
    FARPROC p = g_cam ? GetProcAddress(g_cam, name) : NULL;
    if (!p) logf_("missing Camera.dll export %s", name);
    return p;
}

/* ---- fake IPC object --------------------------------------------------- */

static INT_PTR FakeStub(void *self) { (void)self; return 0; }

// slot 7 (+0x38): SendMessage(this, const char *name, void *data, size_t len, int flags)
static INT_PTR FakeSend(void *self, const char *name, void *data, size_t len, int flags)
{
    (void)self; (void)data; (void)flags;
    logf_("ipc -> %s (len=%zu)", name ? name : "(null)", len);
    if (name && (!strcmp(name, "onScreenShotComplete") || !strcmp(name, "onScreenShotCancel"))) {
        PostThreadMessageW(g_mainTid, WM_QUIT, 0, 0);
    }
    return 0;
}

static void *g_fakeVtbl[32];
static struct { void **vtbl; } g_fakeIpc = { g_fakeVtbl };

/* ---- capture trigger ---------------------------------------------------- */

static VOID CALLBACK StartCapture(HWND h, UINT m, UINT_PTR id, DWORD t)
{
    (void)h; (void)m; (void)t;
    KillTimer(NULL, id);
    IPCMethod doCapture = (IPCMethod)cam("?DoCapture@IPCService@@QEAAXXZ");
    logf_("DoCapture start");
    if (doCapture) doCapture(g_svc);
    logf_("DoCapture returned");
}

// bool IPCService::Init(void)   — exported as ?Init@IPCService@@QEAA_NXZ
__declspec(dllexport) BOOLEAN OC_Init(void *self)
{
    for (int i = 0; i < 32; i++) g_fakeVtbl[i] = (void *)FakeStub;
    g_fakeVtbl[7] = (void *)FakeSend;

    g_svc = self;
    g_mainTid = GetCurrentThreadId();
    *(void **)self = &g_fakeIpc;          // IPCService+0x00 = IPC object

    logf_("OpenQQScreenshot: Init (svc=%p, tid=%lu)", self, g_mainTid);
    SetTimer(NULL, 0, 30, StartCapture);  // fires inside MessageLoopForUI::Run
    return TRUE;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p)
{
    (void)h; (void)p;
    if (r == DLL_PROCESS_DETACH && g_log) { fclose(g_log); g_log = NULL; }
    return TRUE;
}
