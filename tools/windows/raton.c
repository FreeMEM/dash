/* raton.exe: el ratón y el teclado de Windows para probar ventanas (Dash 3.0, E8), desde la sesión de escritorio
   (tools/anfitrion.py, DASH_WINDOWS_DESKTOP). Órdenes, una tras otra:
     v TITULO   desde aquí, X e Y cuentan desde el interior de esa ventana (la espera hasta 5 s)
     m X Y      lleva el puntero a X, Y (píxeles de la pantalla, o de la ventana de v)
     c          clic izquierdo;  d  clic derecho;  p  pulsa el izquierdo y lo deja así;  s  lo suelta
     t TEXTO    teclea TEXTO
     k TECLA    una tecla virtual (número, p. ej. 13 = Intro; 17+83 = Ctrl+S, 18+115 = Alt+F4)
     w MS       espera MS milisegundos
   Ejemplo: raton.exe w 500 m 150 166 c w 300 t hola k 13 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

static void boton(DWORD abajo, DWORD arriba)
{
    INPUT in[2];
    memset(in, 0, sizeof in);
    in[0].type = in[1].type = INPUT_MOUSE;
    in[0].mi.dwFlags = abajo;
    in[1].mi.dwFlags = arriba;
    SendInput(1, &in[0], sizeof(INPUT));
    Sleep(60);
    SendInput(1, &in[1], sizeof(INPUT));
}

static void tecla_uni(wchar_t c)
{
    INPUT in[2];
    memset(in, 0, sizeof in);
    in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wScan = in[1].ki.wScan = c;
    in[0].ki.dwFlags = KEYEVENTF_UNICODE;
    in[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

int main(int argc, char **argv)
{
    int i;
    POINT o = { 0, 0 };
    SetProcessDPIAware();
    for (i = 1; i < argc; i++) {
        const char *op = argv[i];
        if (!strcmp(op, "v") && i + 1 < argc) {
            wchar_t t[256];
            HWND h = NULL;
            int k;
            MultiByteToWideChar(CP_UTF8, 0, argv[++i], -1, t, 256);
            for (k = 0; k < 50 && !(h = FindWindowW(NULL, t)); k++) Sleep(100);
            if (!h) return 2;
            SetForegroundWindow(h);
            o.x = o.y = 0;
            ClientToScreen(h, &o);
        } else if (!strcmp(op, "m") && i + 2 < argc) {
            SetCursorPos(o.x + atoi(argv[i + 1]), o.y + atoi(argv[i + 2]));
            i += 2;
            Sleep(80);
        }
        else if (!strcmp(op, "c")) boton(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
        else if (!strcmp(op, "d")) boton(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
        else if (!strcmp(op, "p")) boton(MOUSEEVENTF_LEFTDOWN, 0);
        else if (!strcmp(op, "s")) boton(0, MOUSEEVENTF_LEFTUP);
        else if (!strcmp(op, "w") && i + 1 < argc) Sleep((DWORD)atoi(argv[++i]));
        else if (!strcmp(op, "k") && i + 1 < argc) {     /* (k 17+83: Ctrl+S; se sueltan al revés) */
            INPUT in[8];
            int n = 0, k;
            char *p = argv[++i];
            memset(in, 0, sizeof in);
            while (*p && n < 4) {
                in[n].type = INPUT_KEYBOARD;
                in[n++].ki.wVk = (WORD)strtol(p, &p, 10);
                if (*p == '+') p++;
            }
            for (k = 0; k < n; k++) {
                in[2 * n - 1 - k] = in[k];
                in[2 * n - 1 - k].ki.dwFlags = KEYEVENTF_KEYUP;
            }
            SendInput(2 * n, in, sizeof(INPUT));
        } else if (!strcmp(op, "t") && i + 1 < argc) {
            wchar_t w[512];
            int n = MultiByteToWideChar(CP_UTF8, 0, argv[++i], -1, w, 512), k;
            for (k = 0; k + 1 < n; k++) { tecla_uni(w[k]); Sleep(20); }
        }
    }
    return 0;
}
