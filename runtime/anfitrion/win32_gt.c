/* Dash en Windows (Dash 3.0, fase E8): los controles nativos de Win32 del motor "win32" de GadTools
   (amiga/amiga_motor_win32.c). Aparte, como win32.c: windows.h choca con los tipos del Amiga. Aquí solo hay tipos de
   C; los textos llegan en UTF-8.

   Cada gadget es un control hijo del HWND de la ventana de SDL (botón, casilla, combo, edit, trackbar, listbox,
   static), con su etiqueta en un static aparte. Los avisos de los controles (WM_COMMAND, WM_HSCROLL) le llegan al
   HWND padre: se subclasifica (SetWindowSubclass) y se pasan al motor con dash_w32_aviso. Los menús son un HMENU en
   la ventana; el interior de la ventana no cambia de tamaño al ponerlo (la ventana crece). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wctype.h>
#include <wchar.h>

/* las clases (las mismas que amiga_motor_win32.c) */
enum { W_BOTON = 1, W_CASILLA, W_CICLO, W_TEXTO, W_NUMERO, W_DESLIZA, W_LISTA, W_ETIQUETA, W_RADIO, W_INFO, W_ETIQUETA_D, W_PALETA };
/* los avisos */
enum { A_ARRIBA = 1, A_MUEVE, A_MENU };

/* el color del fondo de la ventana (0xRRGGBB): el de las etiquetas */
unsigned long dash_w32_fondo = 0xAAAAAA;

/* la letra de los controles, en píxeles (la pone el motor: 8 de la topaz por la escala de la ventana) */
int dash_w32_px = 12;

/* el motor: (el control de dash_w32_crea, o el HWND padre con A_MENU), tipo de aviso, valor */
void (*dash_w32_aviso)(void *dueno, int tipo, int valor);

static wchar_t *ancho(const char *s)
{
    int n;
    wchar_t *w;
    if (!s) s = "";
    n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    w = malloc(sizeof(wchar_t) * (size_t)(n > 0 ? n : 1));
    if (!w) return NULL;
    if (n <= 0) w[0] = 0;
    else MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

/* un control: su HWND y su dueño (el gadget del motor), en GWLP_USERDATA */
typedef struct {
    HWND h;
    int clase;
    void *dueno;
    int nradios;
    HWND *radios;
    int acabado;                    /* (un edit acabado con Intro o Tab: al perder el foco, ya no avisa) */
    unsigned long *col;             /* W_PALETA: sus colores (0xRRGGBB), cuántos, el elegido y el ancho de la muestra */
    int ncol, sel, indw;
} Ctl;

static HFONT letra_de(int alto)
{
    static HFONT cache[64];
    int px = dash_w32_px;                                    /* (la de Windows: 9 puntos, 12 píxeles a 96 ppp) */
    (void)alto;
    if (px < 9) px = 9;
    if (px > 40) px = 40;
    if (!cache[px]) {
        NONCLIENTMETRICSW m;
        m.cbSize = sizeof m;
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0);
        m.lfMessageFont.lfHeight = -px;
        cache[px] = CreateFontIndirectW(&m.lfMessageFont);
    }
    return cache[px];
}

/* ---------------------------------------------------------------------------------------------------------------
   los avisos de los hijos, en el padre (y Intro en un edit) */
static LRESULT CALLBACK padre_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR dato)
{
    (void)id; (void)dato;
    if (msg == WM_COMMAND && lp) {
        Ctl *c = (Ctl *)GetWindowLongPtrW((HWND)lp, GWLP_USERDATA);
        int n = HIWORD(wp);
        if (c && dash_w32_aviso) {
            if (c->clase == W_BOTON && n == BN_CLICKED) dash_w32_aviso(c->dueno, A_ARRIBA, 0);
            else if (c->clase == W_CASILLA && n == BN_CLICKED)
                dash_w32_aviso(c->dueno, A_ARRIBA, SendMessageW(c->h, BM_GETCHECK, 0, 0) == BST_CHECKED);
            else if (c->clase == W_RADIO && n == BN_CLICKED) {
                int i;
                for (i = 0; i < c->nradios; i++)
                    if (c->radios[i] == (HWND)lp) dash_w32_aviso(c->dueno, A_ARRIBA, i);
            } else if (c->clase == W_CICLO && n == CBN_SELCHANGE)
                dash_w32_aviso(c->dueno, A_ARRIBA, (int)SendMessageW(c->h, CB_GETCURSEL, 0, 0));
            else if (c->clase == W_LISTA && n == LBN_SELCHANGE)
                dash_w32_aviso(c->dueno, A_ARRIBA, (int)SendMessageW(c->h, LB_GETCURSEL, 0, 0));
            else if (c->clase == W_TEXTO && n == EN_SETFOCUS) c->acabado = 0;
            else if (c->clase == W_TEXTO && n == EN_KILLFOCUS && !c->acabado)
                dash_w32_aviso(c->dueno, A_ARRIBA, 0);
        }
        return 0;
    }
    if (msg == WM_COMMAND && !lp && HIWORD(wp) == 0) {          /* un menú: su id es FULLMENUNUM + 1 */
        if (dash_w32_aviso) dash_w32_aviso(h, A_MENU, (int)LOWORD(wp) - 1);
        return 0;
    }
    if (msg == WM_HSCROLL && lp) {
        Ctl *c = (Ctl *)GetWindowLongPtrW((HWND)lp, GWLP_USERDATA);
        if (c && c->clase == W_DESLIZA && dash_w32_aviso) {
            int v = (int)SendMessageW(c->h, TBM_GETPOS, 0, 0);
            dash_w32_aviso(c->dueno, LOWORD(wp) == TB_THUMBTRACK ? A_MUEVE : A_ARRIBA, v);
        }
        return 0;
    }
    if (msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLORBTN) {    /* (las etiquetas, sobre el fondo de la ventana) */
        static HBRUSH fondo;
        Ctl *c = (Ctl *)GetWindowLongPtrW((HWND)lp, GWLP_USERDATA);
        if (c && c->clase == W_INFO) return DefSubclassProc(h, msg, wp, lp);
        if (!fondo) fondo = CreateSolidBrush(RGB(dash_w32_fondo >> 16 & 0xFF, dash_w32_fondo >> 8 & 0xFF, dash_w32_fondo & 0xFF));
        SetBkMode((HDC)wp, TRANSPARENT);
        return (LRESULT)fondo;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static LRESULT CALLBACK edit_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR dato)
{
    (void)id;
    if (msg == WM_CHAR && (wp == '\r' || wp == '\t')) {         /* Intro o Tab: como el Amiga, acaba el campo */
        Ctl *c = (Ctl *)dato;
        c->acabado = 1;
        if (dash_w32_aviso) dash_w32_aviso(c->dueno, A_ARRIBA, wp == '\t' ? 9 : 0);
        SetFocus(GetParent(h));
        return 0;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

/* Ctrl+tecla con el foco en un control (el teclado va a él, no a la ventana): la opción de menú con ese atajo
   ("\tCtrl+X" en su texto, dash_w32_menu_opcion), como TranslateAccelerator; el bucle de mensajes es el de SDL */
static int atajo(HMENU m, wchar_t letra)
{
    int i, n = GetMenuItemCount(m);
    for (i = 0; i < n; i++) {
        wchar_t t[256], *tab;
        MENUITEMINFOW mi;
        memset(&mi, 0, sizeof mi);
        mi.cbSize = sizeof mi;
        mi.fMask = MIIM_SUBMENU | MIIM_ID | MIIM_STATE;
        if (!GetMenuItemInfoW(m, (UINT)i, TRUE, &mi) || (mi.fState & MFS_DISABLED)) continue;
        if (mi.hSubMenu) {
            int id = atajo(mi.hSubMenu, letra);
            if (id) return id;
            continue;
        }
        if (GetMenuStringW(m, (UINT)i, t, 256, MF_BYPOSITION) <= 0) continue;
        tab = wcsstr(t, L"\tCtrl+");
        if (tab && towupper(tab[6]) == letra && !tab[7]) return (int)mi.wID;
    }
    return 0;
}

static HHOOK gancho;

static LRESULT CALLBACK teclas_proc(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && !(lp & 0x80000000) && (GetKeyState(VK_CONTROL) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000)
        && ((wp >= 'A' && wp <= 'Z') || (wp >= '0' && wp <= '9'))) {
        HWND f = GetFocus(), raiz = f ? GetAncestor(f, GA_ROOT) : NULL;
        HMENU m = raiz ? GetMenu(raiz) : NULL;
        if (m && f != raiz && GetPropW(raiz, L"dash_gt")) {       /* (la ventana misma: lo ve SDL, y el motor) */
            int id = atajo(m, (wchar_t)wp);
            if (id) {
                PostMessageW(raiz, WM_COMMAND, MAKEWPARAM(id, 0), 0);
                return 1;
            }
        }
    }
    return CallNextHookEx(gancho, code, wp, lp);
}

/* el padre: hijos que no se pintan encima (WS_CLIPCHILDREN) y sus avisos */
static void padre_prepara(HWND p)
{
    static int iniciado;
    if (!iniciado) {
        INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
        InitCommonControlsEx(&icc);
        gancho = SetWindowsHookExW(WH_KEYBOARD, teclas_proc, NULL, GetCurrentThreadId());
        iniciado = 1;
    }
    if (!GetPropW(p, L"dash_gt")) {                         /* (SDL ya pone WS_CLIPCHILDREN; por si acaso) */
        SetPropW(p, L"dash_gt", (HANDLE)1);
        SetWindowLongPtrW(p, GWL_STYLE, GetWindowLongPtrW(p, GWL_STYLE) | WS_CLIPCHILDREN);
        SetWindowSubclass(p, padre_proc, 1, 0);
    }
}

void *dash_w32_crea(void *padre, int clase, int x, int y, int w, int h, const char *texto, void *dueno)
{
    HWND p = (HWND)padre, c;
    const wchar_t *cls = L"BUTTON";
    DWORD est = WS_CHILD | WS_VISIBLE | WS_TABSTOP, ex = 0;
    wchar_t *t = ancho(texto);
    Ctl *k = calloc(1, sizeof *k);
    if (!p || !k || !t) { free(k); free(t); return NULL; }
    padre_prepara(p);
    if ((clase == W_BOTON || clase == W_TEXTO || clase == W_NUMERO || clase == W_INFO) && h < dash_w32_px * 7 / 4) {
        int m = dash_w32_px * 7 / 4;                         /* (lo que necesita la letra: 21 para 12 píxeles) */
        y -= (m - h) / 2;
        h = m;
    }
    switch (clase) {
    case W_BOTON: est |= BS_PUSHBUTTON; break;
    case W_CASILLA: est |= BS_AUTOCHECKBOX; break;
    case W_CICLO: cls = L"COMBOBOX"; est |= CBS_DROPDOWNLIST | WS_VSCROLL; h += 200; break;
    case W_TEXTO: cls = L"EDIT"; est |= ES_AUTOHSCROLL; ex = WS_EX_CLIENTEDGE; break;
    case W_NUMERO: cls = L"EDIT"; est |= ES_AUTOHSCROLL | ES_NUMBER; ex = WS_EX_CLIENTEDGE; clase = W_TEXTO; break;
    case W_DESLIZA: cls = TRACKBAR_CLASSW; est |= TBS_HORZ | TBS_NOTICKS; break;
    case W_LISTA: cls = L"LISTBOX"; est |= LBS_NOTIFY | WS_VSCROLL | LBS_NOINTEGRALHEIGHT; ex = WS_EX_CLIENTEDGE; break;
    case W_ETIQUETA: cls = L"STATIC"; est = WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE; break;
    case W_ETIQUETA_D: cls = L"STATIC"; est = WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_CENTERIMAGE; clase = W_ETIQUETA; break;
    case W_INFO: cls = L"STATIC"; est = WS_CHILD | WS_VISIBLE | SS_LEFT | SS_SUNKEN | SS_CENTERIMAGE; break;
    default: free(k); free(t); return NULL;
    }
    c = CreateWindowExW(ex, cls, (clase == W_CASILLA || clase == W_CICLO || clase == W_DESLIZA || clase == W_LISTA) ? L"" : t,
                        est, x, y, w, h, p, NULL, GetModuleHandleW(NULL), NULL);
    free(t);
    if (!c) { free(k); return NULL; }
    k->h = c;
    k->clase = clase;
    k->dueno = dueno;
    SetWindowLongPtrW(c, GWLP_USERDATA, (LONG_PTR)k);
    SendMessageW(c, WM_SETFONT, (WPARAM)letra_de(clase == W_CICLO ? h - 200 : clase == W_LISTA ? 18 : h), TRUE);
    if (clase == W_TEXTO) SetWindowSubclass(c, edit_proc, 2, (DWORD_PTR)k);
    return k;
}

/* ---------------------------------------------------------------------------------------------------------------
   PALETTE_KIND: Windows no tiene uno; una ventana propia con la muestra a la izquierda y los colores en rejilla */
static void paleta_rejilla(Ctl *k, RECT *r, int *cols, int *filas)
{
    int w = r->right - r->left, h = r->bottom - r->top, f, mejor = 1, dif = 1 << 30;
    for (f = 1; f <= k->ncol; f++) {                     /* (las celdas, lo más cuadradas que se pueda) */
        int c = (k->ncol + f - 1) / f, d = w / c - h / f;
        if (d < 0) d = -d;
        if (d < dif) { dif = d; mejor = f; }
    }
    *filas = mejor;
    *cols = (k->ncol + mejor - 1) / mejor;
}

static void paleta_zona(Ctl *k, RECT *r)
{
    GetClientRect(k->h, r);
    if (k->indw > 0) r->left += k->indw + dash_w32_px / 2;
}

static LRESULT CALLBACK paleta_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    Ctl *k = (Ctl *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_PAINT && k) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r, z;
        int cols, filas, i;
        HBRUSH fondo = CreateSolidBrush(RGB(dash_w32_fondo >> 16 & 0xFF, dash_w32_fondo >> 8 & 0xFF, dash_w32_fondo & 0xFF));
        HBRUSH borde = GetSysColorBrush(COLOR_3DSHADOW), marca = GetSysColorBrush(COLOR_HIGHLIGHT);
        GetClientRect(h, &r);
        FillRect(dc, &r, fondo);
        DeleteObject(fondo);
        if (k->indw > 0 && k->sel < k->ncol) {           /* la muestra del elegido */
            RECT m = { 0, 0, k->indw, r.bottom };
            unsigned long c = k->col[k->sel];
            HBRUSH b = CreateSolidBrush(RGB(c >> 16 & 0xFF, c >> 8 & 0xFF, c & 0xFF));
            FrameRect(dc, &m, borde);
            InflateRect(&m, -2, -2);
            FillRect(dc, &m, b);
            DeleteObject(b);
        }
        paleta_zona(k, &z);
        paleta_rejilla(k, &z, &cols, &filas);
        for (i = 0; i < k->ncol; i++) {
            int cw = (z.right - z.left) / cols, ch = (z.bottom - z.top) / filas;
            RECT c = { z.left + (i % cols) * cw, z.top + (i / cols) * ch, 0, 0 };
            unsigned long v = k->col[i];
            HBRUSH b = CreateSolidBrush(RGB(v >> 16 & 0xFF, v >> 8 & 0xFF, v & 0xFF));
            c.right = c.left + cw - 2;
            c.bottom = c.top + ch - 2;
            if (i == k->sel) {
                FrameRect(dc, &c, marca);
                InflateRect(&c, -1, -1);
                FrameRect(dc, &c, marca);
                InflateRect(&c, -2, -2);
            } else {
                FrameRect(dc, &c, borde);
                InflateRect(&c, -1, -1);
            }
            FillRect(dc, &c, b);
            DeleteObject(b);
        }
        EndPaint(h, &ps);
        return 0;
    }
    if (msg == WM_LBUTTONUP && k) {
        RECT z;
        int cols, filas, x = (short)LOWORD(lp), y = (short)HIWORD(lp), c, f;
        paleta_zona(k, &z);
        paleta_rejilla(k, &z, &cols, &filas);
        if (x < z.left) return 0;
        c = (x - z.left) / ((z.right - z.left) / cols);
        f = (y - z.top) / ((z.bottom - z.top) / filas);
        if (c >= 0 && c < cols && f >= 0 && f < filas && f * cols + c < k->ncol) {
            k->sel = f * cols + c;
            InvalidateRect(h, NULL, FALSE);
            if (dash_w32_aviso) dash_w32_aviso(k->dueno, A_ARRIBA, k->sel);
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void *dash_w32_paleta(void *padre, int x, int y, int w, int h, int indw, void *dueno)
{
    static int registrada;
    HWND p = (HWND)padre;
    Ctl *k = calloc(1, sizeof *k);
    if (!p || !k) { free(k); return NULL; }
    padre_prepara(p);
    if (!registrada) {
        WNDCLASSW c;
        memset(&c, 0, sizeof c);
        c.lpfnWndProc = paleta_proc;
        c.hInstance = GetModuleHandleW(NULL);
        c.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        c.lpszClassName = L"DashPaleta";
        RegisterClassW(&c);
        registrada = 1;
    }
    k->clase = W_PALETA;
    k->dueno = dueno;
    k->indw = indw;
    k->h = CreateWindowExW(0, L"DashPaleta", L"", WS_CHILD | WS_VISIBLE, x, y, w, h, p, NULL, GetModuleHandleW(NULL), NULL);
    if (!k->h) { free(k); return NULL; }
    SetWindowLongPtrW(k->h, GWLP_USERDATA, (LONG_PTR)k);
    return k;
}

/* sus colores (cambian con la paleta de la pantalla) */
void dash_w32_paleta_colores(void *ctl, const unsigned long *rgb, int n)
{
    Ctl *k = ctl;
    if (!k || k->clase != W_PALETA || n <= 0) return;
    if (k->ncol != n || !k->col) {
        free(k->col);
        if (!(k->col = calloc((size_t)n, sizeof *k->col))) { k->ncol = 0; return; }
        k->ncol = n;
    } else if (!memcmp(k->col, rgb, sizeof *rgb * (size_t)n)) return;
    memcpy(k->col, rgb, sizeof *rgb * (size_t)n);
    InvalidateRect(k->h, NULL, FALSE);
}

/* el ancho de un texto con la letra de los controles */
int dash_w32_mide(const char *texto)
{
    wchar_t *t = ancho(texto);
    HDC dc = GetDC(NULL);
    HGDIOBJ viejo = SelectObject(dc, letra_de(0));
    SIZE z = { 0, 0 };
    if (t) GetTextExtentPoint32W(dc, t, (int)wcslen(t), &z);
    SelectObject(dc, viejo);
    ReleaseDC(NULL, dc);
    free(t);
    return (int)z.cx;
}

/* el color de las ventanas de diálogo de Windows (0xRRGGBB): el fondo con controles nativos */
unsigned long dash_w32_color_sistema(void)
{
    DWORD c = GetSysColor(COLOR_3DFACE);
    return (unsigned long)GetRValue(c) << 16 | (unsigned long)GetGValue(c) << 8 | GetBValue(c);
}

/* MX_KIND: n botones de radio, uno debajo de otro, cada uno de alto h con su texto a la derecha */
void *dash_w32_radios(void *padre, int x, int y, int w, int h, int sep, const char **textos, int n, void *dueno)
{
    HWND p = (HWND)padre;
    Ctl *k = calloc(1, sizeof *k);
    int i;
    if (!p || !k || n <= 0 || !(k->radios = calloc((size_t)n, sizeof(HWND)))) { free(k); return NULL; }
    padre_prepara(p);
    k->clase = W_RADIO;
    k->dueno = dueno;
    k->nradios = n;
    for (i = 0; i < n; i++) {
        wchar_t *t = ancho(textos[i]);
        HWND c = CreateWindowExW(0, L"BUTTON", t ? t : L"", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | (i ? 0 : WS_GROUP),
                                 x, y + i * (h + sep), w, h + 2, p, NULL, GetModuleHandleW(NULL), NULL);
        free(t);
        if (!c) continue;
        SetWindowLongPtrW(c, GWLP_USERDATA, (LONG_PTR)k);
        SendMessageW(c, WM_SETFONT, (WPARAM)letra_de(h), TRUE);
        k->radios[i] = c;
    }
    k->h = k->radios[0];
    return k;
}

void dash_w32_destruye(void *ctl)
{
    Ctl *k = ctl;
    int i;
    if (!k) return;
    if (k->radios) {
        for (i = 0; i < k->nradios; i++)
            if (k->radios[i] && IsWindow(k->radios[i])) DestroyWindow(k->radios[i]);
        free(k->radios);
    } else if (k->h && IsWindow(k->h)) {
        if (k->clase == W_TEXTO) RemoveWindowSubclass(k->h, edit_proc, 2);
        DestroyWindow(k->h);
    }
    free(k->col);
    free(k);
}

void dash_w32_activo(void *ctl, int si)
{
    Ctl *k = ctl;
    int i;
    if (!k) return;
    if (k->radios)
        for (i = 0; i < k->nradios; i++) EnableWindow(k->radios[i], si);
    else EnableWindow(k->h, si);
}

void dash_w32_texto(void *ctl, const char *s)
{
    Ctl *k = ctl;
    wchar_t *t;
    if (!k || !(t = ancho(s))) return;
    if (k->clase == W_TEXTO) {                               /* (sin aviso: el programa lo cambió) */
        wchar_t viejo[1024];
        GetWindowTextW(k->h, viejo, 1024);
        if (wcscmp(viejo, t)) SetWindowTextW(k->h, t);
    } else SetWindowTextW(k->h, t);
    free(t);
}

int dash_w32_lee_texto(void *ctl, char *buf, int n)
{
    Ctl *k = ctl;
    wchar_t w[1024];
    if (!k || n <= 0) return 0;
    GetWindowTextW(k->h, w, 1024);
    return WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, n, NULL, NULL);
}

void dash_w32_valor(void *ctl, int v)
{
    Ctl *k = ctl;
    int i;
    if (!k) return;
    switch (k->clase) {
    case W_CASILLA: SendMessageW(k->h, BM_SETCHECK, v ? BST_CHECKED : BST_UNCHECKED, 0); break;
    case W_CICLO: if ((int)SendMessageW(k->h, CB_GETCURSEL, 0, 0) != v) SendMessageW(k->h, CB_SETCURSEL, (WPARAM)v, 0); break;
    case W_LISTA: SendMessageW(k->h, LB_SETCURSEL, (WPARAM)v, 0); break;
    case W_DESLIZA: SendMessageW(k->h, TBM_SETPOS, TRUE, v); break;
    case W_PALETA: if (k->sel != v) { k->sel = v; InvalidateRect(k->h, NULL, FALSE); } break;
    case W_RADIO:
        for (i = 0; i < k->nradios; i++) SendMessageW(k->radios[i], BM_SETCHECK, i == v ? BST_CHECKED : BST_UNCHECKED, 0);
        break;
    }
}

void dash_w32_rango(void *ctl, int min, int max)
{
    Ctl *k = ctl;
    if (k && k->clase == W_DESLIZA) SendMessageW(k->h, TBM_SETRANGE, TRUE, MAKELPARAM(min, max));
}

/* CYCLE_KIND y LISTVIEW_KIND: sus textos (vacía la lista y la llena) */
void dash_w32_opciones(void *ctl, const char **textos, int n)
{
    Ctl *k = ctl;
    int i;
    if (!k) return;
    SendMessageW(k->h, k->clase == W_CICLO ? CB_RESETCONTENT : LB_RESETCONTENT, 0, 0);
    for (i = 0; i < n; i++) {
        wchar_t *t = ancho(textos[i]);
        SendMessageW(k->h, k->clase == W_CICLO ? CB_ADDSTRING : LB_ADDSTRING, 0, (LPARAM)(t ? t : L""));
        free(t);
    }
}

/* ---------------------------------------------------------------------------------------------------------------
   menús: una barra con sus menús desplegables; cada opción con su id (FULLMENUNUM + 1), marca y estado */
void *dash_w32_menu_barra(void) { return CreateMenu(); }

void *dash_w32_menu_abre(void *barra, const char *texto, int activo)
{
    HMENU m = CreatePopupMenu();
    wchar_t *t = ancho(texto);
    AppendMenuW((HMENU)barra, MF_POPUP | MF_STRING | (activo ? 0 : MF_GRAYED), (UINT_PTR)m, t ? t : L"");
    free(t);
    return m;
}

/* flags: 1 raya, 2 con marca posible, 4 marcada, 8 apagada */
void dash_w32_menu_opcion(void *menu, const char *texto, const char *tecla, int id, int flags)
{
    char tmp[512];
    wchar_t *t;
    if (flags & 1) { AppendMenuW((HMENU)menu, MF_SEPARATOR, 0, NULL); return; }
    if (tecla && *tecla) snprintf(tmp, sizeof tmp, "%s\tCtrl+%s", texto ? texto : "", tecla);
    else snprintf(tmp, sizeof tmp, "%s", texto ? texto : "");
    t = ancho(tmp);
    AppendMenuW((HMENU)menu, MF_STRING | (flags & 4 ? MF_CHECKED : 0) | (flags & 8 ? MF_GRAYED : 0), (UINT_PTR)id, t ? t : L"");
    free(t);
}

void *dash_w32_menu_sub(void *menu, const char *texto, int activo)
{
    HMENU m = CreatePopupMenu();
    wchar_t *t = ancho(texto);
    AppendMenuW((HMENU)menu, MF_POPUP | MF_STRING | (activo ? 0 : MF_GRAYED), (UINT_PTR)m, t ? t : L"");
    free(t);
    return m;
}

/* la barra en la ventana (NULL: la quita); el interior conserva su tamaño */
void dash_w32_menu_pon(void *ventana, void *barra)
{
    HWND h = (HWND)ventana;
    HMENU vieja = GetMenu(h);
    RECT r;
    if (!h) return;
    padre_prepara(h);
    GetClientRect(h, &r);
    SetMenu(h, (HMENU)barra);
    if (vieja && vieja != (HMENU)barra) DestroyMenu(vieja);
    {
        RECT f = r, ahora;
        DWORD est = (DWORD)GetWindowLongPtrW(h, GWL_STYLE), ex = (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE);
        AdjustWindowRectEx(&f, est, barra != NULL, ex);
        GetWindowRect(h, &ahora);
        SetWindowPos(h, NULL, 0, 0, f.right - f.left, f.bottom - f.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        (void)ahora;
    }
    DrawMenuBar(h);
}

void dash_w32_menu_marca(void *ventana, int id, int marcada)
{
    HMENU m = GetMenu((HWND)ventana);
    if (m) CheckMenuItem(m, (UINT)id, MF_BYCOMMAND | (marcada ? MF_CHECKED : MF_UNCHECKED));
}
