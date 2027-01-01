/* fanlight - set a static colour/brightness on the Gigabyte IT82950
 * "RGB Fusion 2 USB" controller (USB 048D:8950) via HID feature reports.
 *
 * No background process: it writes the controller registers once and exits.
 * Tested on a GIGABYTE B860M D (board layout: zone 2 = ARGB_V2_1, zone 3 = ARGB_V2_2).
 *
 * Build: run build.bat (MSVC x64) or:
 *   cl /nologo /O1 /Os /GS- /GR- /EHs-c- /Gy /Gw /GF /MD /DUNICODE /D_UNICODE ^
 *      fanlight.c /Fe:fanlight.exe /link /OPT:REF /OPT:ICF hid.lib setupapi.lib
 */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static const wchar_t *TARGET = L"vid_048d&pid_8950&col02";

static HANDLE open_target(void)
{
    GUID g;
    HidD_GetHidGuid(&g);
    HDEVINFO hdev = SetupDiGetClassDevsW(&g, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hdev == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    HANDLE out = INVALID_HANDLE_VALUE;
    for (DWORD i = 0; ; i++) {
        SP_DEVICE_INTERFACE_DATA ifd;
        ifd.cbSize = sizeof(ifd);
        if (!SetupDiEnumDeviceInterfaces(hdev, NULL, &g, i, &ifd)) break;

        DWORD req = 0;
        SetupDiGetDeviceInterfaceDetailW(hdev, &ifd, NULL, 0, &req, NULL);
        if (req == 0) continue;
        SP_DEVICE_INTERFACE_DETAIL_DATA_W *d = (SP_DEVICE_INTERFACE_DETAIL_DATA_W *)malloc(req);
        if (!d) continue;
        d->cbSize = sizeof(*d);
        if (SetupDiGetDeviceInterfaceDetailW(hdev, &ifd, d, req, &req, NULL)) {
            wchar_t low[512];
            DWORD n = (DWORD)wcslen(d->DevicePath);
            if (n < 500) {
                for (DWORD k = 0; k <= n; k++) {
                    wchar_t c = d->DevicePath[k];
                    low[k] = (c >= L'A' && c <= L'Z') ? (wchar_t)(c + 32) : c;
                }
                if (wcsstr(low, TARGET)) {
                    out = CreateFileW(d->DevicePath, GENERIC_READ | GENERIC_WRITE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                      OPEN_EXISTING, 0, NULL);
                    free(d);
                    break;
                }
            }
        }
        free(d);
    }
    SetupDiDestroyDeviceInfoList(hdev);
    return out;
}

static int send_pkt(HANDLE h, BYTE cmd, BYTE arg)
{
    BYTE pkt[64] = {0};
    pkt[0] = 0xCC; pkt[1] = cmd; pkt[2] = arg;
    return HidD_SetFeature(h, pkt, 64) ? 0 : -1;
}

static int set_effect(HANDLE h, int idx, BYTE r, BYTE g, BYTE b, BYTE bright)
{
    BYTE pkt[64] = {0};
    DWORD m = 1u << idx;
    pkt[0] = 0xCC;
    pkt[1] = (BYTE)(idx <= 7 ? 0x20 + idx : 0x90 + (idx - 8));
    pkt[2] = (BYTE)m; pkt[3] = (BYTE)(m >> 8); pkt[4] = (BYTE)(m >> 16); pkt[5] = (BYTE)(m >> 24);
    pkt[11] = 1;           /* static */
    pkt[12] = bright;
    pkt[13] = 0;
    pkt[14] = b; pkt[15] = g; pkt[16] = r;
    return HidD_SetFeature(h, pkt, 64) ? 0 : -1;
}

static int apply(HANDLE h, DWORD mask)
{
    BYTE pkt[64] = {0};
    pkt[0] = 0xCC; pkt[1] = 0x28;
    pkt[2] = (BYTE)mask; pkt[3] = (BYTE)(mask >> 8); pkt[4] = (BYTE)(mask >> 16); pkt[5] = (BYTE)(mask >> 24);
    return HidD_SetFeature(h, pkt, 64) ? 0 : -1;
}

static void log_line(const wchar_t *msg)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    if (n == 0 || n > MAX_PATH - 40) return;
    wcscat_s(dir, MAX_PATH, L"\\FanLight");
    CreateDirectoryW(dir, NULL);
    _snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%ls\\fanlight.log", dir);
    FILE *f = NULL;
    if (_wfopen_s(&f, path, L"a, ccs=UTF-8") == 0 && f) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        fwprintf(f, L"%04d-%02d-%02d %02d:%02d:%02d %ls\n",
                 st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, msg);
        fclose(f);
    }
}

int wmain(int argc, wchar_t **argv)
{
    const wchar_t *color = L"FFFFFF";
    int bright = 32;
    const wchar_t *zones = L"2,3";
    int off = 0, info = 0, do_log = 0;

    for (int i = 1; i < argc; i++) {
        if (!wcscmp(argv[i], L"-color") && i + 1 < argc) color = argv[++i];
        else if (!wcscmp(argv[i], L"-bright") && i + 1 < argc) bright = _wtoi(argv[++i]);
        else if (!wcscmp(argv[i], L"-zones") && i + 1 < argc) zones = argv[++i];
        else if (!wcscmp(argv[i], L"-off")) off = 1;
        else if (!wcscmp(argv[i], L"-info")) info = 1;
        else if (!wcscmp(argv[i], L"-log")) do_log = 1;
    }

    HANDLE h = open_target();
    if (h == INVALID_HANDLE_VALUE) {
        if (do_log) log_line(L"FAIL open device");
        fwprintf(stderr, L"error: device not found\n");
        return 2;
    }

    if (info) {
        BYTE pkt[64] = {0};
        if (send_pkt(h, 0x60, 0) == 0 && HidD_GetFeature(h, pkt, 64)) {
            pkt[39] = 0;
            wprintf(L"product=\"%hs\" fw=%d.%d.%d.%d\n", (char *)pkt + 12, pkt[4], pkt[5], pkt[6], pkt[7]);
            wprintf(L"support_flags=0x%02X (bit0 persistence=%d, bit1 lamparray=%d)\n",
                    pkt[11], pkt[11] & 1, (pkt[11] >> 1) & 1);
        }
        CloseHandle(h);
        return 0;
    }

    unsigned r = 255, g = 255, b = 255;
    if (off) {
        r = g = b = 0;
    } else {
        wchar_t hx[8];
        int n = 0;
        for (const wchar_t *p = color; *p && *p != L'#' && n < 6; p++) hx[n++] = *p;
        hx[n] = 0;
        if (n != 6) { fwprintf(stderr, L"error: bad -color\n"); CloseHandle(h); return 2; }
        unsigned v = (unsigned)wcstoul(hx, NULL, 16);
        r = (v >> 16) & 0xFF; g = (v >> 8) & 0xFF; b = v & 0xFF;
    }
    BYTE br = off ? 0 : (BYTE)bright;

    int idxs[12], nz = 0;
    const wchar_t *p = zones;
    while (*p && nz < 12) {
        wchar_t *end = NULL;
        long z = wcstol(p, &end, 10);
        if (end == p) break;
        if (z >= 0 && z <= 10) idxs[nz++] = (int)z;
        p = (*end == L',') ? end + 1 : end;
    }
    if (nz == 0) { fwprintf(stderr, L"error: no zones\n"); CloseHandle(h); return 2; }

    if (send_pkt(h, 0x32, 0) != 0) { CloseHandle(h); return 1; }
    Sleep(50);
    DWORD mask = 0;
    for (int i = 0; i < nz; i++) {
        if (set_effect(h, idxs[i], (BYTE)r, (BYTE)g, (BYTE)b, br) != 0) { CloseHandle(h); return 1; }
        mask |= 1u << idxs[i];
    }
    if (apply(h, mask) != 0) { CloseHandle(h); return 1; }
    CloseHandle(h);

    if (do_log) {
        wchar_t msg[160];
        _snwprintf_s(msg, 160, _TRUNCATE, L"OK color=%02X%02X%02X bright=%u zones=%ls", r, g, b, br, zones);
        log_line(msg);
    }
    wprintf(L"OK color=%02X%02X%02X bright=%u zones=%ls\n", r, g, b, br, zones);
    return 0;
}
