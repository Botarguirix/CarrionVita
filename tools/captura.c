/* Captura solo la ventana de un proceso (PrintWindow) a BMP. Uso: captura.exe PID salida.bmp */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static DWORD g_pid; static HWND g_hwnd;
static BOOL CALLBACK cb(HWND h, LPARAM l) {
    DWORD p; GetWindowThreadProcessId(h, &p);
    if (p == g_pid && IsWindowVisible(h) && GetWindow(h, GW_OWNER) == NULL) { g_hwnd = h; return FALSE; }
    return TRUE;
}
int main(int argc, char **argv) {
    if (argc < 3) return 1;
    SetProcessDPIAware();
    g_pid = atoi(argv[1]); EnumWindows(cb, 0);
    if (!g_hwnd) { fprintf(stderr, "sin ventana\n"); return 2; }
    RECT r; GetClientRect(g_hwnd, &r);
    int w = r.right, h = r.bottom;
    HDC wdc = GetDC(g_hwnd), mdc = CreateCompatibleDC(wdc);
    HBITMAP bm = CreateCompatibleBitmap(wdc, w, h); SelectObject(mdc, bm);
    if (!PrintWindow(g_hwnd, mdc, PW_CLIENTONLY | 2)) BitBlt(mdc, 0, 0, w, h, wdc, 0, 0, SRCCOPY);
    BITMAPINFOHEADER bi = { sizeof bi, w, -h, 1, 24, BI_RGB };
    int stride = (w * 3 + 3) & ~3; unsigned char *px = malloc(stride * h);
    GetDIBits(mdc, bm, 0, h, px, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    FILE *f = fopen(argv[2], "wb");
    BITMAPFILEHEADER fh = { 0x4D42, sizeof fh + sizeof bi + stride * h, 0, 0, sizeof fh + sizeof bi };
    fwrite(&fh, sizeof fh, 1, f); fwrite(&bi, sizeof bi, 1, f); fwrite(px, stride * h, 1, f); fclose(f);
    printf("%dx%d\n", w, h);
    return 0;
}
