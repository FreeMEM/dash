#!/usr/bin/env python3
"""Generate docs/BUILTINS.md (Spanish) and docs/BUILTINS.en.md (English) from compiler/amiga_builtins.py.

Usage:
    python3 tools/gen_builtins_doc.py          # write both files
    python3 tools/gen_builtins_doc.py --check  # exit 1 if either file is out of date
"""
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT_ROOT))

import compiler.amiga_builtins as builtins_module  # noqa: E402
from compiler.amiga_builtins import BuiltinFunc  # noqa: E402
from compiler.codegen import unimplemented_builtins  # noqa: E402
from compiler.builtins_es import DESC_ES  # noqa: E402
from compiler import builtins_doc  # noqa: E402

OUTPUTS = {"es": PROJECT_ROOT / "docs" / "BUILTINS.md", "en": PROJECT_ROOT / "docs" / "BUILTINS.en.md"}

# (attribute, Spanish title, English title)
_GROUPS = [
    ("GRAPHICS_BASIC", "Gráficos básicos", "Basic graphics"),
    ("GRAPHICS_ADVANCED", "Gráficos avanzados", "Advanced graphics"),
    ("INPUT_FUNCTIONS", "Entrada (teclado, ratón, joystick)", "Input (keyboard, mouse, joystick)"),
    ("GADTOOLS_FUNCTIONS", "GadTools", "GadTools"),
    ("MENU_FUNCTIONS", "Menús", "Menus"),
    ("ASL_FUNCTIONS", "Requesters ASL", "ASL requesters"),
    ("REACTION_FUNCTIONS", "ReAction", "ReAction"),
    ("SYSTEM_FUNCTIONS", "Sistema y memoria", "System and memory"),
    ("DOS_FUNCTIONS", "Ficheros (DOS)", "Files (DOS)"),
    ("BUFFER_FUNCTIONS", "Buffers", "Buffers"),
    ("TEXT_FUNCTIONS", "Texto", "Text"),          # dashweb D2
    ("NET_FUNCTIONS", "Red (TCP)", "Network (TCP)"),       # dashweb D8
    ("TLS_FUNCTIONS", "TLS (AmiSSL)", "TLS (AmiSSL)"),    # dashweb D11
    ("FONT_FUNCTIONS", "Fuentes y colores", "Fonts and colors"),  # dashweb D9
    ("BLEND_FUNCTIONS", "Transparencia y degradados", "Transparency and gradients"),
    ("RGB_FUNCTIONS", "Imágenes RGB desde un buffer (vídeo)", "RGB images from a buffer (video)"),
    ("TASK_FUNCTIONS", "Tareas, reloj, traducciones y escritorio", "Tasks, clock, translations and desktop"),
    ("IMAGE_FUNCTIONS", "Imágenes (datatypes)", "Images (datatypes)"),  # dashweb D12
    ("ARGS_FUNCTIONS", "Argumentos", "Arguments"),     # dashweb D19
    ("ZLIB_FUNCTIONS", "Compresión (zlib)", "Compression (zlib)"),  # Lorraine D6
    ("HANDLER_FUNCTIONS", "Handlers de DOS (sistemas de archivos)", "DOS handlers (file systems)"),
    ("UTF8_FUNCTIONS", "UTF-8", "UTF-8"),              # Lorraine D5
    ("BUFSEARCH_FUNCTIONS", "Comparar y buscar en un búfer", "Comparing and searching in a buffer"),  # Lorraine D38, D39
    ("DOUBLE_FUNCTIONS", "Double y texto", "Double and text"),   # Lorraine D3
    ("MATH_FUNCTIONS", "Matemáticas de Double", "Double math"),   # Lorraine D4
    ("REGEX_FUNCTIONS", "Expresiones regulares y comodines", "Regular expressions and wildcards"),   # Lorraine D45
    ("SIMINPUT_FUNCTIONS", "Simular teclado y ratón", "Simulated keyboard and mouse"),   # Lorraine D46
    ("CLIP_FUNCTIONS", "Portapapeles", "Clipboard"),   # Lorraine D18
    ("COLLATE_FUNCTIONS", "Ordenar textos según el idioma", "Sorting texts by language"),   # Lorraine D7
    ("SYSPROG_FUNCTIONS", "Sistema y programa", "System and program"),   # Dash 2.0
    ("JSON_FUNCTIONS", "JSON leído en C (para lib/json.dash)", "JSON read in C (for lib/json.dash)"),   # Dash 2.0
    ("DEBUGGER_FUNCTIONS", "Depurador (el programa depurado, con dash --debug)",
     "Debugger (the debugged program, built with dash --debug)"),   # Dash 2.0: Forja
    ("IMGDEC_FUNCTIONS", "Imágenes decodificadas por el programa (sin datatypes)",
     "Pictures decoded by the program (no datatypes)"),
    ("TTF_FUNCTIONS", "Fuentes TrueType, WOFF y WOFF2", "TrueType, WOFF and WOFF2 fonts"),
    ("NETBG_FUNCTIONS", "Red en una tarea aparte", "Network in a task of its own"),
    ("OTHERWIN_FUNCTIONS", "Ventanas de otros programas (pruebas)", "Other programs' windows (tests)"),
    ("WM_FUNCTIONS", "Gestor de ventanas (las de todos los programas)", "Window manager (every program's windows)"),
    ("AUDIO_FUNCTIONS", "Audio", "Audio"),
    ("INTUITION_EXPANDED", "Intuition", "Intuition"),
    ("RTG_FUNCTIONS", "RTG (CyberGraphX / Picasso96)", "RTG (CyberGraphX / Picasso96)"),
    ("MUI_FUNCTIONS", "MUI", "MUI"),
    ("GL_FUNCTIONS", "3D con MiniGL", "3D with MiniGL"),
    ("DASHOS_FUNCTIONS", "DashOS (solo con ./dash --dashos)", "DashOS (only with ./dash --dashos)"),   # A7
]

# The groups by theme (Ferrán García, 2026-11-30: to find a function, the related groups together). In the files
# the themes and the groups of each theme go in alphabetical order, and so do the functions of each group.
# (Spanish title, English title, groups)
THEMES = [
    ("Datos y búferes", "Data and buffers",
     ["BUFFER_FUNCTIONS", "BUFSEARCH_FUNCTIONS", "ZLIB_FUNCTIONS", "JSON_FUNCTIONS"]),
    ("Entrada", "Input", ["INPUT_FUNCTIONS", "SIMINPUT_FUNCTIONS"]),
    ("Ficheros", "Files", ["DOS_FUNCTIONS", "HANDLER_FUNCTIONS"]),
    ("Gráficos", "Graphics",
     ["GRAPHICS_BASIC", "GRAPHICS_ADVANCED", "FONT_FUNCTIONS", "TTF_FUNCTIONS", "BLEND_FUNCTIONS", "RTG_FUNCTIONS",
      "GL_FUNCTIONS"]),
    ("Imágenes", "Images", ["IMAGE_FUNCTIONS", "IMGDEC_FUNCTIONS", "RGB_FUNCTIONS"]),
    ("Interfaz", "User interface",
     ["INTUITION_EXPANDED", "GADTOOLS_FUNCTIONS", "MENU_FUNCTIONS", "ASL_FUNCTIONS", "REACTION_FUNCTIONS",
      "MUI_FUNCTIONS", "WM_FUNCTIONS", "OTHERWIN_FUNCTIONS"]),
    ("Números", "Numbers", ["DOUBLE_FUNCTIONS", "MATH_FUNCTIONS"]),
    ("Red", "Network", ["NET_FUNCTIONS", "NETBG_FUNCTIONS", "TLS_FUNCTIONS"]),
    ("Sistema", "System",
     ["SYSTEM_FUNCTIONS", "SYSPROG_FUNCTIONS", "TASK_FUNCTIONS", "ARGS_FUNCTIONS", "DEBUGGER_FUNCTIONS",
      "DASHOS_FUNCTIONS"]),
    ("Sonido", "Sound", ["AUDIO_FUNCTIONS"]),
    ("Texto", "Text", ["TEXT_FUNCTIONS", "UTF8_FUNCTIONS", "REGEX_FUNCTIONS", "COLLATE_FUNCTIONS", "CLIP_FUNCTIONS"]),
]

def alpha(text: str) -> str:
    """Key for the alphabetical order: without accents or case"""
    import unicodedata
    return "".join(c for c in unicodedata.normalize("NFD", text.lower()) if unicodedata.category(c) != "Mn")


_TITLES = {attr: (es, en) for attr, es, en in _GROUPS}
_THEMED = [a for _, _, attrs in THEMES for a in attrs]
if sorted(_THEMED) != sorted(_TITLES) or len(set(_THEMED)) != len(_THEMED):
    raise SystemExit("tools/gen_builtins_doc.py: every group of _GROUPS must be in exactly one theme of THEMES")
# the groups in the order of the files (by theme), also for tools/gen_ayuda.py
def themed(lang: str) -> list:
    """The themes in the order of the files in a language: [(title, [(attr, Spanish title, English title)])]"""
    i = 0 if lang == "es" else 1
    return [(th[i], [(a, *_TITLES[a]) for a in sorted(th[2], key=lambda a: alpha(_TITLES[a][i]))])
            for th in sorted(THEMES, key=lambda th: alpha(th[i]))]


GROUPS = [g for _, groups in themed("es") for g in groups]

# The generator's own texts. The descriptions of the builtins: in English in the code (BUILTINS.en.md), in Spanish in
# compiler/builtins_es.py (BUILTINS.md)
TEXTS = {
    "es": {
        "switch": "*[English](BUILTINS.en.md) | Castellano*",
        "title": "# Funciones built-in",
        "generated": "> Generado por `tools/gen_builtins_doc.py` desde `compiler/amiga_builtins.py`. No editar a mano.",
        "missing": ["Las marcadas **sin implementar** están declaradas pero no tienen código C:",
                    "usarlas da el error `Builtin 'x' is declared but not implemented yet`."],
        "header": "| Función | Devuelve | Descripción | Estado |",
        "unimplemented": "**sin implementar**",
        "total": "Total: {total} funciones, {implemented} implementadas, {missing} sin implementar.",
        "example": "**Ejemplo** (`{path}`, que también es un test: se prueba con los demás):",
        "index": "**Las funciones del grupo.** Las que tienen enlace están explicadas más abajo.",
        "more_examples": "**Más ejemplos**, pequeños, de unas funciones (también son tests; la ayuda del Amiga los "
                         "enseña en la ficha de cada función que usan):",
        "returns": "Devuelve",
        "see": "Ver también",
        "toc": "**Índice** de los grupos. En cada función explicada, su nombre lleva a la tabla de su grupo y "
               "el enlace \"índice\", aquí.",
        "toc_anchor": "indice",
        "toc_link": "índice",
        "back": "[Volver al índice](#indice)",
        "count": "{n} funciones",
        "types": {"LONG": "Int", "ULONG": "Int", "BOOL": "Bool", "STRPTR": "String", "double": "Double",
                  "APTR": "Int (dirección)", "DashArrayLong *": "[Int]"},
    },
    "en": {
        "switch": "*English | [Castellano](BUILTINS.md)*",
        "title": "# Built-in functions",
        "generated": "> Generated by `tools/gen_builtins_doc.py` from `compiler/amiga_builtins.py`. Do not edit by hand.",
        "missing": ["The ones marked **not implemented** are declared but have no C code:",
                    "using them gives the error `Builtin 'x' is declared but not implemented yet`."],
        "header": "| Function | Returns | Description | Status |",
        "unimplemented": "**not implemented**",
        "total": "Total: {total} functions, {implemented} implemented, {missing} not implemented.",
        "example": "**Example** (`{path}`, which is also a test: it runs with the others):",
        "index": "**The group's functions.** The ones with a link are explained further down.",
        "more_examples": "**More examples**, small ones, of some functions (they are tests too; the Amiga help "
                         "shows them in the page of each function they use):",
        "returns": "Returns",
        "see": "See also",
        "toc": "**Index** of the groups. In each explained function, its name takes you to its group's table and "
               "the \"index\" link, here.",
        "toc_anchor": "index",
        "toc_link": "index",
        "back": "[Back to the index](#index)",
        "count": "{n} functions",
        "types": {"LONG": "Int", "ULONG": "Int", "BOOL": "Bool", "STRPTR": "String", "double": "Double",
                  "APTR": "Int (address)", "DashArrayLong *": "[Int]"},
    },
}


# lines of a test that are for the runner, not for the reader
RUNNER_LINES = ("# expect", "# emu-", "# ignore-", "# memcheck", "# ppc-", "# mos-")


def example(path: str) -> str:
    """The code of a group's example, without the runner's lines"""
    lines = (PROJECT_ROOT / path).read_text().splitlines()
    return "\n".join(line for line in lines if not line.startswith(RUNNER_LINES)).strip("\n")


def ret_type(b, t: dict, default=None):
    """What a builtin returns, in Dash: a list of texts (list_of="String", like str_split) is [String], not [Int]"""
    if b.return_type == "DashArrayLong *" and b.list_of:
        return f"[{b.list_of}]"
    return t["types"].get(b.return_type, default)


def details(lang: str, group: dict, t: dict, table: str) -> list:
    """The explained functions of a group: a heading with an anchor each, the text and the related ones. The
    heading takes you back to the group's table (its anchor, table) and to the index (Ferrán García, who reads
    this file on the Amiga with the Markdown datatype)"""
    out = []
    for name, b in sorted(group.items(), key=lambda nb: nb[0].lower()):
        doc = builtins_doc.FUNCS.get(name)
        if not doc:
            continue
        ret = ret_type(b, t)
        head = f"#### [`{name}({', '.join(b.params)})`](#{table})" + (f" → `{ret}`" if ret else "")
        head += f" · [{t['toc_link']}](#{t['toc_anchor']})"
        out += [f'<a id="{name}"></a>', "", head, "", doc[lang].strip(), ""]
        if doc.get("see"):
            out += [t["see"] + ": " + ", ".join(f"[`{s}`](#{s})" if s in builtins_doc.FUNCS else f"`{s}`"
                                                for s in doc["see"]) + ".", ""]
    return out


def check_doc():
    """Every name in compiler/builtins_doc.py is a builtin and a group, with both languages"""
    groups = {attr for attr, _, _ in GROUPS}
    for attr, doc in builtins_doc.GROUPS.items():
        if attr not in groups:
            raise SystemExit(f"compiler/builtins_doc: {attr} is not a group of GROUPS")
        if not (doc.get("es") and doc.get("en")):
            raise SystemExit(f"compiler/builtins_doc: the group {attr} needs es and en")
        examples = doc.get("example") or []
        for path in ([examples] if isinstance(examples, str) else examples) + doc.get("function_examples", []):
            if not (PROJECT_ROOT / path).exists():
                raise SystemExit(f"compiler/builtins_doc: {path} does not exist")
    for name, doc in builtins_doc.FUNCS.items():
        if name not in builtins_module.ALL_BUILTINS:
            raise SystemExit(f"compiler/builtins_doc: {name} is not a builtin")
        if not (doc.get("es") and doc.get("en")):
            raise SystemExit(f"compiler/builtins_doc: {name} needs es and en")
        for s in doc.get("see", []):
            if s not in builtins_module.ALL_BUILTINS:
                raise SystemExit(f"compiler/builtins_doc: {name} sees {s}, which is not a builtin")


def render(lang: str) -> str:
    t = TEXTS[lang]
    missing = unimplemented_builtins()
    lines = [t["switch"], "", t["title"], "", t["generated"], "", *t["missing"], ""]
    total = implemented = 0
    sections = []
    toc = []
    for theme, groups in themed(lang):
        theme_anchor = ("tema_" if lang == "es" else "theme_") + alpha(theme).replace(" ", "_")
        toc.append(f"- **[{theme}](#{theme_anchor})**")
        sections += [f'<a id="{theme_anchor}"></a>', "", f"## {theme}", ""]
        for attr, title_es, title_en in groups:
            group = getattr(builtins_module, attr)
            rows = []
            for name, b in sorted(group.items(), key=lambda nb: nb[0].lower()):
                assert isinstance(b, BuiltinFunc)
                total += 1
                status = t["unimplemented"] if name in missing else ""
                implemented += name not in missing
                params = ", ".join(b.params)
                if lang == "es":
                    if name not in DESC_ES:
                        raise SystemExit(f"tools/gen_builtins_doc.py: {name} has no Spanish description in "
                                         "compiler/builtins_es.py")
                    desc = DESC_ES[name].replace("|", "\\|")
                else:
                    desc = b.description.replace("|", "\\|")
                call = f"`{name}({params})`"
                if name in builtins_doc.FUNCS:
                    call = f"[{call}](#{name})"
                ret = ret_type(b, t, b.return_type) if b.return_type != "void" else "—"
                rows.append(f"| {call} | {ret} | {desc} | {status} |")
            title = title_es if lang == "es" else title_en
            toc.append(f"  - [{title}](#{attr.lower()}) ({t['count'].format(n=len(group))})")
            sections += [f'<a id="{attr.lower()}"></a>', "", f"### {title}", ""]   # an anchor without accents
            gdoc = builtins_doc.GROUPS.get(attr)
            if gdoc:
                sections += [gdoc[lang].strip(), ""]
                examples = gdoc.get("example") or []
                for path in [examples] if isinstance(examples, str) else examples:
                    sections += [t["example"].format(path=path), "", "```dash", example(path), "```", ""]
                more = gdoc.get("function_examples") or []
                if more:
                    sections += [t["more_examples"] + " " + ", ".join(f"`{p}`" for p in more) + ".", ""]
                if examples:
                    sections += [t["index"], ""]
            table = f"{attr.lower()}_table"
            sections += [f'<a id="{table}"></a>', "", t["header"], "|---|---|---|---|", *rows, ""]
            sections += details(lang, group, t, table)
            sections += [t["back"], ""]
    # every builtin must be in a group: a new group missing from GROUPS would be left out silently
    listed = {name for attr, _, _ in GROUPS for name in getattr(builtins_module, attr)}
    left_out = sorted(set(builtins_module.ALL_BUILTINS) - listed)
    if left_out:
        raise SystemExit(f"tools/gen_builtins_doc.py: builtins in no group of GROUPS: {', '.join(left_out)}")
    lines.append(t["total"].format(total=total, implemented=implemented, missing=total - implemented))
    lines.append("")
    lines += [f'<a id="{t["toc_anchor"]}"></a>', "", t["toc"], "", *toc, ""]
    return "\n".join(lines + sections)


def main():
    check_doc()
    stale = []
    for lang, output in OUTPUTS.items():
        text = render(lang)
        if "--check" in sys.argv:
            if (output.read_text() if output.exists() else "") != text:
                stale.append(str(output.relative_to(PROJECT_ROOT)))
            continue
        output.write_text(text)
        print(f"Wrote {output.relative_to(PROJECT_ROOT)}")
    if stale:
        print(f"{' and '.join(stale)} out of date: run python3 tools/gen_builtins_doc.py")
        sys.exit(1)


if __name__ == "__main__":
    main()
