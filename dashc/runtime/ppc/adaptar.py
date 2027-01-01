#!/usr/bin/env python3
"""El C del runtime de Dash para AmigaOS 4 y MorphOS (docs/PPC_LOOP.md), a partir del que saca gen_lib.py para el 68000:

    python3 adaptar.py dashlib_rt.c salida.c [aos4|mos]

Es el mismo C (las mismas librerías de Amiga); cambia lo que en el 68000 va en ensamblador, toca los chips o llama por
registros: cada función de ppc_rt.c sustituye a la que se llama igual. Si una ya no está, falla: el runtime cambió."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FUNC = re.compile(r"^(?!typedef|struct \w+ \{)[A-Za-z_][\w \*]*?\b(\w+)\([^;{}]*\)\s*\{", re.M)
ATTR = re.compile(r"__attribute__\(\((?:[^()]|\([^()]*\))*\)\)")


MUI_ANCHO = """static Object *_dash_mui_ancho(Object *root) {
    Object *o = _DASH_MUI_NEW(MUIC_Group, MUIA_Group_Spacing, 0, MUIA_Group_Child, (IPTR)root,
        /* (el de 120 y, a su lado, uno que crece: solo, su ancho fijo sería también el máximo de la ventana) */
        MUIA_Group_Child, (IPTR)_DASH_MUI_NEW(MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Spacing, 0, MUIA_VertWeight, 0,
            MUIA_Group_Child, (IPTR)_DASH_MUI_NEW(MUIC_Rectangle, MUIA_FixWidth, 120, MUIA_FixHeight, 0),
            MUIA_Group_Child, (IPTR)_DASH_MUI_NEW(MUIC_Rectangle, MUIA_FixHeight, 0)));
    return o ? o : root;
}

static Object *_dash_mui_dentro(Object *o) {      /* el contenido de la ventana: el primero del grupo de _dash_mui_ancho */
    struct List *l = NULL;
    APTR st;
    if (!o) return NULL;
    GetAttr(MUIA_Group_ChildList, o, (IPTR *)&l);
    if (!l) return o;
    st = l->lh_Head;
    return (o = NextObject(&st)) ? o : NULL;
}

"""


def funcs(text):
    """{nombre: (principio, fin)} de cada función definida en text (acaba en la llave de la columna 0, o en su línea)"""
    out = {}
    text = ATTR.sub(lambda m: " " * len(m.group(0)), text)      # (no cuentan, y todo sigue en su sitio)
    for m in FUNC.finditer(text):
        line_end = text.index("\n", m.end() - 1)
        first = text[m.end():line_end].rstrip()
        if first.endswith("}") and first.count("}") == first.count("{") + 1:
            end = line_end + 1
        else:
            end = text.index("\n}", m.end() - 1) + 3
        out.setdefault(m.group(1), []).append((m.start(), end))
    return out


def once(text, a, b, n=1):
    if text.count(a) != n:
        sys.exit(f"adaptar.py: el runtime ha cambiado ({text.count(a)} veces, y eran {n}): {a[:90]!r}")
    return text.replace(a, b)


def puertas(text):
    """MorphOS: cada función que llama el sistema, por su puerta (DASH_GATE de dash_ppc.h), y los procesos, de PowerPC"""
    # los ganchos y el despachador de la clase del lienzo
    text, n = re.subn(r"(\.h_Entry = )\((?:ULONG \(\*\)\(\)|void \*)\)(\w+);", r"\1(HOOKFUNC)DASH_GATE(\2);", text)
    if n != 7:
        sys.exit(f"adaptar.py: el runtime ha cambiado ({n} ganchos, y eran 7)")
    # los que se declaran ya con su función
    text, n = re.subn(r"static struct Hook (\w+) = \{\s*\{ ?NULL, NULL ?\},\s*\((?:ULONG \(\*\)\(\)|HOOKFUNC|void \*)\)(\w+),",
                      r"DASH_GATE_STATIC(\1, \2)\nstatic struct Hook \1 = { { NULL, NULL }, DASH_GATE_OF(\1),", text)
    if n != 4:
        sys.exit(f"adaptar.py: el runtime ha cambiado ({n} ganchos declarados con su función, y eran 4)")
    for f in ("_dash_canvas_dispatch", "_dash_pop_disp", "_dash_pop_disp38"):
        text = once(text, f"(APTR){f})", f"DASH_GATE({f}))")
    # las interrupciones y el manejador de input.device
    text, n = re.subn(r"(\.is_Code = )\(void \(\*\)\(\)\)(\w+);",
                      lambda m: f"{m[1]}(void (*)())DASH_GATE_{'INPUT' if m[2] in ('_dash_mc_handler', '_dash_ppc_mouse') else 'INT'}({m[2]});", text)
    if n != 4:
        sys.exit(f"adaptar.py: el runtime ha cambiado ({n} interrupciones, y eran 4)")
    text = once(text, "CreateCxObj(CX_CUSTOM, (LONG)_dash_cx_note, 0)", "CreateCxObj(CX_CUSTOM, (LONG)DASH_GATE_CX(_dash_cx_note), 0)")
    # (el bitmap de una pantalla pequeña es aquí mayor que ella, el del modo que sí hay: se recorta con el tamaño de la pantalla)
    text = once(text, "static void _dash_clip_size(struct BitMap *bm) {\n", "static void _dash_clip_size(struct BitMap *bm) {\n"
                "    if (_dash_screen && bm == _dash_screen->RastPort.BitMap) {\n        _dash_clip_sz.bm = NULL;\n"
                "        _dash_clip_sz.w = _dash_screen->Width;\n        _dash_clip_sz.h = _dash_screen->Height;\n        return;\n    }\n")
    # (una ventana escondida: MorphOS no la marca)
    text = once(text, "if (l->Flags & 0x1000) f |= 256;", "if (_dash_ppc_hidden(s, l)) f |= 256;")
    text = text.replace("CreateNewProcTags(NP_Entry,", "CreateNewProcTags(DASH_NP_PPC, NP_Entry,")
    # (una orden puede ser de cualquiera de los dos procesadores: las dos pilas)
    return re.sub(r"\bNP_StackSize, (\w+)", r"NP_PPCStackSize, \1, NP_StackSize, \1", text)


def adaptar(text, sistema="aos4"):
    # los parámetros de los ganchos: en C, como los pasa el sistema (gancho, objeto, mensaje), el orden en que ya están
    text = re.sub(r'\s__asm\("[ad]\d"\)(?=[,)])', "", text)
    # el ensamblador suelto del 68000
    text = re.sub(r'^__asm__\(\n(?:[^\n]*\n)*?(?:\s*|[^\n]*")\);\n', "", text, flags=re.M)
    text = text.replace('__asm__ volatile ("move.l %%sp,%0"', '__asm__ volatile ("mr %0,1"')
    # un error o program_exit en una tarea: acaba solo ella, antes de la limpieza, que la esperaría (ppc_rt.c)
    text = once(text, "static void _dash_exit(int code) {\n", "void dash_fin_tarea(int code);\nstatic void _dash_exit(int code) {\n"
                "    dash_fin_tarea(code);\n")
    # api.c va dentro (sus funciones también se cambian): lo de malloc, fuera (es el de la libc)
    api = (HERE.parent / "api.c").read_text(encoding="latin-1")
    a, b = api.index("/* malloc y free para el C de dentro"), api.index("/* las librer")
    api = api[:a] + "void (*_dash_weak_dl_malloc_fin)(void) = NULL;\n" + api[b:]
    api = re.sub(r"/\* las librer.*?_dash_weak_lib_utility\)\(LONG\);\n", "", api, flags=re.S)
    api = api.replace('__asm__ volatile ("move.l %%sp,%0"', '__asm__ volatile ("mr %0,1"')
    # --perfil, con el contador de tiempo del procesador (perfil.c)
    a, b = api.index("/* ---- --perfil ("), api.index("/* ---- diccionarios con una clave literal")
    api = api[:a] + (HERE / "perfil.c").read_text(encoding="utf-8") + "\n" + api[b:]
    api = once(api, "struct ExecBase *SysBase;\nstruct DosLibrary *DOSBase;\n", "")
    text = once(text, '#include "api.c"\n', "static void dash_ifaces_init(void);\nstatic void dash_ifaces_end(void);\n"
                "extern struct Library *LayersBase;\nstatic ULONG dl_brk_no, dl_brk_si = SIGBREAKF_CTRL_C;\n"
                "volatile ULONG *dl_brk_sig = &dl_brk_no;\n" + api)
    # el montón de cada tarea: el del programa, o el de la tarea que corre si hay más
    text = once(text, "#if defined(__m68k__) || defined(mc68000) ||",
                "#if defined(_DASH_PPC) || defined(__m68k__) || defined(mc68000) ||")
    text = once(text, "    struct _DashConv *conv; ", "    struct Task *owner;                     /* de qué tarea es (_dash_heap_task) */\n"
                "    jmp_buf *fin;                           /* adonde sale con Ctrl-C (dl_brk) */\n"
                "    struct _DashConv *conv; ")
    text = once(text, "static _DashHeap _dash_hh = { .ts_first = _dash_ts_first0 };\n",
                "static _DashHeap _dash_heap0 = { .ts_first = _dash_ts_first0 };\n"
                "static volatile BOOL _dash_heap_multi = FALSE;      /* hubo un task_start */\n"
                "static _DashHeap *_dash_heap_task(void) {\n"
                "    struct Task *me = FindTask(NULL);\n"
                "    _DashHeap *h = (_DashHeap *)me->tc_UserData;\n"
                "    return h && h->owner == me ? h : &_dash_heap0;\n}\n"
                "#define _dash_hh (*(_dash_heap_multi ? _dash_heap_task() : &_dash_heap0))\n")
    # (el atajo de los temporales que dashc pone en línea mira el montón del programa; con tareas no se sabe de quién es,
    # y con el número más alto se llama siempre)
    text = once(text, "ULONG *dl_tmp_serial_p = &_dash_tmp_serial;\n", "")
    text = once(text, "/* A heap of its own for a task of task_start", "static ULONG _dash_serial_max = 0xFFFFFFFF;\n"
                "ULONG *dl_tmp_serial_p = &_dash_heap0.tmp_serial;\n\n/* A heap of its own for a task of task_start")
    text = re.sub(r"static void __attribute__\(\(used\)\) _dash_heap_(save|load)\(.*\n", "", text)
    a = text.index("    if (_dash_on_ppc()) {            /* no hooks there")
    fin = "    CacheClearU();                   /* (the task's hooks, code just written) */\n    }\n"
    b = text.index(fin, a) + len(fin)
    text = text[:a] + "    _dash_heap_multi = TRUE;\n    dl_tmp_serial_p = &_dash_serial_max;\n" + text[b:]
    # las pilas de los procesos y de las órdenes: las del 68000 se quedan cortas en PowerPC
    text = re.sub(r"NP_StackSize, (8192|16384|32768)\b", lambda m: f"NP_StackSize, {int(m.group(1)) * 4}", text)
    # el depurador: la información, en el fichero (enlaza_ppc.c la pone detrás de lo que se carga), y el programa
    # cargado, por su marca (ppc_rt.c)
    a = text.index("    if (!d || d[0] != 0x3F3)")
    b = text.index("    FreeVec(d);\n    if (!t)", a)
    text = text[:a] + """    if (!d || d[0] != 0x7F454C46) { if (d) FreeVec(d); _dbg_fail("no es un programa de PowerPC"); return FALSE; }
    t = NULL;
    for (at = size / 4 - 4; at > 0; at--)
        if (d[at] == 0x44415348 && !strncmp((char *)&d[at], "DASH-DEBUG 1\\n", 13)) {
            n = size - at * 4;
            if ((t = (char *)_dash_vec_alloc(n + 2, MEMF_ANY))) {
                CopyMem(&d[at], t, n);
                t[n] = 0;                                  /* (acaba en el 0 de detrás, antes de la tabla de secciones) */
            }
            break;
        }
    (void)first; (void)last; (void)type;
""" + text[b:]
    text = once(text, "    ULONG quit;                          /* _dash_quit", "    ULONG stub, mark;                    /* H y M: el trozo de las paradas y la marca */\n"
                "    ULONG quit;                          /* _dash_quit")
    text = once(text, "        } else if (k == 'Q') {", "        } else if (k == 'H') {\n            _dbg.stub = _dbg_num(&p);\n"
                "        } else if (k == 'M') {\n            _dbg.mark = _dbg_num(&p);\n        } else if (k == 'Q') {")
    text = once(text, "    if (!_dbg.quit) {", "    if (!_dbg.stub || !_dbg.nlines) {")
    a = text.index("    _dbg.code = (ULONG)BADDR(_dbg.seg) + 4;")
    b = text.index("    _dbg.path = (char *)_dash_vec_alloc", a)
    text = (text[:a] + "    if (!_dash_ppc_dbg_mark()) { _dbg_free(FALSE); _dbg_fail(\"el programa cargado no lleva la marca de --debug\"); return FALSE; }\n"
            "    _dash_ppc_dbg_unlock();\n" + text[b:])
    text = once(text, "_dbg.regs ? _dbg.regs[13] : 0;", "_dbg.regs ? _dbg.regs[31] : 0;")
    text = once(text, "    fp = _dbg.regs[13];", "    fp = _dbg.regs[31];")
    text = once(text, "        fp = ((ULONG *)fp)[0];\n        if ((at", "        fp = ((ULONG *)fp)[-1];\n        if ((at")
    # las bases de timer.device e input.device, con su interfaz
    for base, which in (("TimerBase", "timer"), ("InputBase", "input")):
        text = re.sub(r"(?<![\w*])%s = ([^;=]+);" % base,
                      lambda m: f'{base} = (APTR)dash_device_base((APTR)({m.group(1)}), "{which}");', text)
    # (en OS4 cada base es de struct Library)
    if sistema == "aos4":
        text = text.replace("struct LocaleBase *LocaleBase;", "struct Library *LocaleBase;")
        text = text.replace("LocaleBase = (struct LocaleBase *)", "LocaleBase = (struct Library *)")
        text = once(text, "#include <dash_amissl.h>\n", "#define DASH_AMISSL_V41X AMISSL_V41x\n")
        # cada proceso abre su bsdsocket.library, y cada una tiene su interfaz: la de la SocketBase que se ve ahí
        text = text.replace("#include <proto/bsdsocket.h>\n", "#include <proto/bsdsocket.h>\n#undef ISocket\n"
                            "#define ISocket dash_isocket(SocketBase)\n")
        # AmiSSL: su interfaz y la de los sockets. Solo la 6 (la API del SDK con el que se compila el runtime)
        text = text.replace("AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase, AmiSSL_GetAmiSSLExtBase, (ULONG)&AmiSSLExtBase,",
                            "AmiSSL_GetAmiSSLBase, (ULONG)&AmiSSLBase, AmiSSL_GetIAmiSSL, (ULONG)&IAmiSSL, "
                            "AmiSSL_ISocket, (ULONG)ISocket,")
        text = once(text, "for (v = AMISSL_CURRENT_VERSION; v >= AMISSL_V303 && !_dash_tls_open; v--)", "for (v = 0; v; )")
        text = once(text, '"no se puede abrir AmiSSL (hace falta AmiSSL 5.1 o posterior, o la 6)"',
                    '"no se puede abrir AmiSSL (hace falta AmiSSL 6.1 o posterior)"')
        # ¿es un texto de Dash? mira delante de él, y si empieza donde empieza una página, la de antes puede no estar
        text = once(text, "    if ((_DashUP)p & 1) return FALSE;\n    /* (a literal's",
                    "    if ((_DashUP)p & 1) return FALSE;\n"
                    "    if (!((_DashUP)p & 4092) && !dash_legible((APTR)h)) return FALSE;\n    /* (a literal's")
        # la hora de un suceso y el doble clic de Prefs: struct TimeVal (la de timer.device, struct timeval)
        for viejo, nuevo in (("secs", "Seconds"), ("micro", "Microseconds")):
            text = re.sub(r"\b(ie_TimeStamp|DoubleClick)\.tv_%s\b" % viejo, r"\1." + nuevo, text)
        text = text.replace("static struct Library *_dash_p96 = NULL;",
                            "#include <proto/Picasso96API.h>\nstatic struct Library *_dash_p96 = NULL;")
        # Intuition de OS4 no abre una ventana más baja que su barra de título (22 puntos de serie) y sus bordes
        text = once(text, "    if (h < 20) h = 20;\n    win = OpenWindowTags(NULL,",
                    "    if (h < ((flags & 10) ? 20 : 48)) h = (flags & 10) ? 20 : 48;\n    if (!(flags & 10) && w < 80) w = 80;\n"
                    "    win = OpenWindowTags(NULL,")
        text = once(text, "        WA_MinWidth, 40, WA_MinHeight, 20,\n        WA_MaxWidth, (ULONG)~0, WA_MaxHeight, (ULONG)~0,\n"
                    "        WA_Activate, !(flags & 32),",
                    "        WA_MinWidth, (flags & 10) ? 40 : 80, WA_MinHeight, (flags & 10) ? 20 : 48,\n"
                    "        WA_MaxWidth, (ULONG)~0, WA_MaxHeight, (ULONG)~0,\n        WA_Activate, !(flags & 32),")
        # una ventana MUI de menos de unos 60 puntos de ancho (un botón corto) deja OS4 atascado al dibujar su barra: la
        # raíz de cada una va dentro de un grupo con un mínimo
        text = once(text, "MUIA_Window_RootObject, (IPTR)root,", "MUIA_Window_RootObject, (IPTR)_dash_mui_ancho(root),", 2)
        text = once(text, "GetAttr(MUIA_Window_RootObject, o, (IPTR *)&o);",
                    "{ GetAttr(MUIA_Window_RootObject, o, (IPTR *)&o); o = _dash_mui_dentro(o); }")
        text = once(text, "static APTR _dash_mui_window_begin(STRPTR title, LONG id) {", MUI_ANCHO +
                    "static APTR _dash_mui_window_begin(STRPTR title, LONG id) {")
        # los botones de opción de ReAction: con su lista de nodos (RADIOBUTTON_Labels), la ventana no acaba de abrirse;
        # con el array de textos que añadió AmigaOS 4, sí
        text = once(text, "RADIOBUTTON_Labels, (ULONG)&_ra_node_lists[id],", "RADIOBUTTON_LabelArray, (ULONG)_dash_ppc_opciones(id),")
        text = once(text, "static LONG ra_add_radio(LONG id, STRPTR options) {",
                    "static STRPTR *_dash_ppc_opciones(LONG id) {\n"
                    "    static STRPTR t[RA_MAX_GADGETS][33];\n    struct Node *n;\n    LONG i = 0;\n"
                    "    for (n = _ra_node_lists[id].lh_Head; n->ln_Succ && i < 32; n = n->ln_Succ)\n"
                    "        GetRadioButtonNodeAttrs(n, RBNA_Label, (ULONG)&t[id][i++], TAG_DONE);\n"
                    "    t[id][i] = NULL;\n    return t[id];\n}\n\nstatic LONG ra_add_radio(LONG id, STRPTR options) {")
    if sistema == "mos":
        # la OpenSSL del sistema, por sus enlaces de "sharedext": preguntan por la base a _fetch_OpenSSL4Base (mos_rt.c)
        text = once(text, "struct Library *AmiSSLMasterBase = NULL, *AmiSSLBase = NULL, *AmiSSLExtBase = NULL;",
                    "struct Library *AmiSSLMasterBase = NULL, *OpenSSL4Base = NULL;\n"
                    "struct Library *_fetch_OpenSSL4Base(void) { return OpenSSL4Base; }\n"
                    "#define CloseAmiSSL() (CloseLibrary(OpenSSL4Base), OpenSSL4Base = NULL)")
        # las bases, del tipo que dicen sus cabeceras
        text = text.replace("struct LocaleBase *LocaleBase", "struct Library *LocaleBase")
        text = text.replace("LocaleBase = (struct LocaleBase *)", "LocaleBase = (struct Library *)")
        text = text.replace("struct Device *TimerBase", "struct Library *TimerBase")
        # la salida de errores de una orden: la etiqueta de CreateNewProc, que SystemTags solo deja pasar sin filtro
        text = text.replace("SYS_Error, r->out,", "NP_Error, r->out, NP_CloseError, FALSE, SYS_FilterTags, FALSE,")
        text = text.replace("RBNA_Label,", "RBNA_Labels,")
    # la memoria: aquí no hay chip y AvailMem da la misma cuenta por chip que por fast. Se reparte: 2 MB de chip, como en
    # un Amiga que no la tiene escasa, y el resto fast; la suma, la de verdad
    for n, chip, flags in (("chip_free", 1, "0"), ("chip_total", 1, "MEMF_TOTAL"), ("fast_free", 0, "0"), ("fast_total", 0, "MEMF_TOTAL")):
        q = "MEMF_CHIP" if chip else "MEMF_FAST"
        text = once(text, f"LONG db_mem_{n}(void) {{ return (LONG)((LONG)AvailMem({q}{'' if flags == '0' else ' | ' + flags})); }}",
                    f"LONG db_mem_{n}(void) {{ return _dash_ppc_mem({chip}, {flags}); }}")
    text = once(text, "LONG db_mem_fast_largest(void) { return (LONG)((LONG)AvailMem(MEMF_FAST | MEMF_LARGEST)); }",
                "LONG db_mem_fast_largest(void) { LONG n = _dash_ppc_mem(0, 0), m = AvailMem(MEMF_ANY | MEMF_LARGEST); "
                "return m < 0 || m > n ? n : m; }")
    # la pantalla de los juegos (ppc_rt.c): wait_vblank la enseña, y un bitmap "como la pantalla" es como donde dibuja
    text = once(text, "LONG db_wait_vblank(void) { WaitTOF(); return 0; }", "LONG db_wait_vblank(void) { return _dash_ppc_wait_vblank(); }")
    text = once(text, "        friend = scr->RastPort.BitMap;\n        depth = GetBitMapAttr(friend, BMA_DEPTH);",
                "        friend = scr == _dash_screen && _dash_scr_bm[0] ? _dash_scr_bm[0] : scr->RastPort.BitMap;\n"
                "        depth = GetBitMapAttr(friend, BMA_DEPTH);")
    text = once(text, "i < (1L << _dash_screen->RastPort.BitMap->Depth); i++)",
                "i < (_dash_screen->RastPort.BitMap->Depth > 8 ? 256 : 1L << _dash_screen->RastPort.BitMap->Depth); i++)")
    text = once(text, "    InitRastPort(&b->rp);\n    b->rp.BitMap = b->bm;\n",
                "    InitRastPort(&b->rp);\n    b->rp.BitMap = b->bm;\n    if (_dash_ppc_font) SetFont(&b->rp, _dash_ppc_font);\n")
    text = once(text, "    if (!b || b->w < _dash_scr_w || !_dash_bm_chip(b->bm)) return FALSE;\n", "    if (!b || b->w < _dash_scr_w) return FALSE;\n")
    text = once(text, "    if (!b || !_dash_bm_chip(b->bm)) return FALSE;\n", "    if (!b) return FALSE;\n")
    for a in ("static void (*_dash_screen_closing)(struct Screen *) = NULL;\n", "static void (*_dash_screen_sprites_off)(void) = NULL;\n"):
        text = once(text, a, "")                   # (en dash_ppc.h: aquí hacen falta antes)
    # las funciones de ppc_rt.c
    mine = (HERE / "ppc_rt.c").read_text(encoding="utf-8")
    parte, fin = mine.split("/* ---- al final ---- */\n")
    if sistema == "mos":                         # (las de mos_rt.c, en vez de las suyas o además)
        suyas = (HERE / "mos_rt.c").read_text(encoding="utf-8")
        for n, [(a, b)] in funcs(suyas).items():
            en = funcs(parte).get(n)
            parte = parte[:en[0][0]] + suyas[a:b] + parte[en[0][1]:] if en else parte + "\n" + suyas[a:b]
    nuevas = funcs(parte)
    viejas = funcs(text)
    cambios = []
    ayudas = ""                                  # las _dash_ppc_* son nuevas: van delante de la que las usa
    for n, [(a, b)] in nuevas.items():
        if n.startswith("_dash_ppc_"):
            ayudas += parte[a:b] + "\n"
            continue
        if n not in viejas:
            sys.exit(f"adaptar.py: {n} ya no está en el runtime")
        if len(viejas[n]) != 1:
            sys.exit(f"adaptar.py: {n} está {len(viejas[n])} veces en el runtime")
        a0, b0 = viejas[n][0]
        cambios.append((a0, b0, ayudas + parte[a:b]))
        ayudas = ""
    for a0, b0, c in sorted(cambios, reverse=True):
        text = text[:a0] + c + text[b0:]
    if sistema == "mos":
        text = puertas(text)
    return '#include "dash_ppc.h"\n' + text + "\n" + fin


if __name__ == "__main__":
    t = Path(sys.argv[1]).read_text(encoding="latin-1")
    r = adaptar(t, sys.argv[3] if len(sys.argv) > 3 else "aos4")
    Path(sys.argv[2]).write_bytes(r.encode("latin-1", "replace"))
