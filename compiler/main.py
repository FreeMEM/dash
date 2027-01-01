"""
Dash Language Transpiler
Transpiles .dash source files to C code for Amiga.

Pipeline: Source → Parse → AST → Analyze → Generate → C Code
"""
import sys
import os
import re
import argparse
from dataclasses import dataclass, field
from lark import Lark
from compiler import asm68k, channels, task_values
from lark.exceptions import UnexpectedInput, UnexpectedCharacters, VisitError
from typing import Optional, Set, List, Dict, Tuple

from compiler.grammar import dash_grammar_minimal
from compiler.transformer import DashASTBuilder
from compiler.analyzer import SemanticAnalyzer, AnalysisResult, C_KEYWORDS, C_KEYWORD_SUFFIX
from compiler.codegen import CodeGenerator
from compiler.latin1 import latin1_literals
from compiler import debuglines
from compiler.ast_nodes import (
    Program, FunctionDef, WindowDef, StructDef, EnumDef, ExternFunc, NativeFunc,
    ConstDecl, GlobalVarDecl
)


@dataclass
class ModuleInfo:
    """Information about a compiled module for multi-file output."""
    name: str  # Module name (e.g., "audio" from "lib/amiga/audio.dash")
    path: str  # Full path to the .dash file
    relative_path: str  # Relative path from project root
    ast: Program  # Parsed AST
    dependencies: List[str] = field(default_factory=list)  # Other modules this depends on


class DashCompiler:
    """
    Main compiler class that orchestrates the compilation pipeline.

    Stages:
    1. Parse: Convert source code to Lark parse tree
    2. Transform: Convert parse tree to Dash AST
    3. Load Imports: Recursively load imported modules
    4. Analyze: Semantic analysis and validation
    5. Generate: Convert AST to C code
    """

    _shared_parser = None      # built once per process (the language server makes a compiler per check)

    def __init__(self, verbose: bool = False):
        self.verbose = verbose
        if DashCompiler._shared_parser is None:
            DashCompiler._shared_parser = Lark(
                dash_grammar_minimal,
                parser="lalr",
                propagate_positions=True
            )
        self.parser = DashCompiler._shared_parser
        self._loaded_modules: Set[str] = set()  # Track loaded modules to avoid duplicates
        self._base_dir: str = ""  # Base directory for resolving imports

    def _parse_source(self, source: str, filename: str = "") -> Program:
        """Parse source code into an AST (its nodes know their file, line and column). With
        self.tree_cache (a dict the language server keeps: file -> (text, tree)) a file whose text
        has not changed is not parsed again: the parse is most of the time, the transform does not
        change the tree."""
        if source.startswith("\ufeff"):          # a BOM (Windows editors): not part of the program
            source = source[1:]
        try:
            source = asm68k.extract(source, filename)   # asm ... end blocks (docs/ASM_DISEÑO.md)
        except asm68k.AsmError as e:
            raise CompilationError(f"{filename or '<input>'}:{e.line}:{e.col}: Error: {e.message}",
                                   stage="parse") from None
        cache = getattr(self, "tree_cache", None)
        cached = cache.get(filename) if cache is not None and filename else None
        if cached is not None and cached[0] == source:
            tree = cached[1]
        else:
            try:
                tree = self.parser.parse(source)
            except UnexpectedInput as e:
                raise CompilationError(self._syntax_message(e, source, filename), stage="parse") from None
            if cache is not None and filename:
                cache[filename] = (source, tree)
        transformer = DashASTBuilder(filename)
        try:
            return transformer.transform(tree)
        except VisitError as e:
            # an error found while building the AST (a constant that is not constant, a number too big)
            meta = getattr(e.obj, "meta", None)
            where = (f"{filename or '<input>'}:{meta.line}:{meta.column}: "
                     if meta is not None and not getattr(meta, "empty", True) else "")
            raise CompilationError(f"{where}Error: {e.orig_exc}", stage="parse") from None

    # what the grammar's terminals look like to a person (the rest: their pattern, or their name)
    _TERMINAL_WORDS = {"_NEWLINE": "fin de línea", "$END": "fin del fichero", "ID": "un nombre",
                       "INT": "un número", "NUMBER": "un número", "FLOAT": "un número",
                       "ESCAPED_STRING": "un texto", "TYPE_NAME": "un tipo"}

    def _terminal_word(self, name: str) -> str:
        if name in self._TERMINAL_WORDS:
            return self._TERMINAL_WORDS[name]
        try:
            pattern = self.parser.get_terminal(name).pattern
            if pattern.type == "str":
                return "`" + pattern.value + "`"
        except Exception:
            pass
        return name.lower()

    def _syntax_message(self, e, source: str, filename: str) -> str:
        """A Lark error in one sentence: file:line:column: Error: what came and what was expected."""
        line, column = getattr(e, "line", 0) or 0, getattr(e, "column", 0) or 0
        where = f"{filename or '<input>'}:{line}:{column}"
        token = getattr(e, "token", None)
        if isinstance(e, UnexpectedCharacters):
            char = source[e.pos_in_stream] if 0 <= e.pos_in_stream < len(source) else "?"
            hint = ""
            if char == ";" and re.match(r"\s*Print\b", source[:e.pos_in_stream].rsplit("\n", 1)[-1]):
                hint = " (sin salto de línea: Print x, newline = false)"
            return f"{where}: Error: sintaxis: carácter inesperado {char!r}{hint}"
        # the line before ended without finishing ("c = c + 1x": `x`, and the error came on the next line's
        # `end`): there, after its last token, which is where the mistake is
        history = getattr(e, "token_history", None) or []
        prev = history[-1] if history else None
        after = ""
        if token is not None and prev is not None and getattr(prev, "line", None) and getattr(token, "line", None) \
                and token.line > prev.end_line and getattr(token, "type", "") not in ("$END",):
            where = f"{filename or '<input>'}:{prev.line}:{prev.column}"
            line = prev.line
            token = None
            after = f" después de `{str(prev).strip()}`"
        if token is None and after:
            got = "el fin de la línea"
        elif token is not None and getattr(token, "type", "") == "$END":
            got = "el fin del fichero"
        elif token is not None and getattr(token, "type", "") == "_NEWLINE":
            got = "el fin de la línea"
        elif token is not None:
            got = "`" + str(token).strip() + "`"
        else:
            got = "algo"
        expected = sorted({self._terminal_word(t) for t in (getattr(e, "expected", None) or [])
                           if not t.startswith("__")})
        hint = ""
        if expected and len(expected) <= 6:
            hint = "; se esperaba " + ", ".join(expected[:-1]) + (" o " if len(expected) > 1 else "") + expected[-1]
        elif "`end`" in expected and got == "el fin del fichero":
            hint = "; ¿falta un `end`?"
        dangling = self._dangling_operator(source, line)
        if dangling:
            if hint == "; ¿falta un `end`?":
                hint = ""                         # it is not that: the operator took the end as its operand
            hint += f" (la línea {dangling[0]} acaba en `{dangling[1]}`: la expresión sigue en la siguiente)"
        return f"{where}: Error: sintaxis: no se esperaba {got}{after or ' aquí'}{hint}"

    _OPERATOR_AT_END = re.compile(r"(\+|-|\*|/|%|==|!=|<=|>=|<|>|\band|\bor)\s*$")

    def _dangling_operator(self, source: str, line: int):
        """(n, operator) when the line with code before `line` ends in a binary operator ("y = x +"): the
        expression goes on in the next line, and the error came out there; else None."""
        lines = source.split("\n")
        for n in range(min(line, len(lines) + 1) - 1, 0, -1):
            code = re.sub(r'"(?:[^"\\]|\\.)*"', '""', lines[n - 1]).split("#")[0].rstrip()
            if not code:
                continue
            m = self._OPERATOR_AT_END.search(code)
            return (n, m.group(1)) if m else None
        return None

    def _resolve_import_path(self, import_path: str) -> str:
        """Resolve import path relative to base directory or project root."""
        if os.path.isabs(import_path):
            return import_path

        # Search paths in order of priority:
        # 1. Relative to the current file's directory
        # 2. Relative to the project root (detected by presence of 'dash' script or compiler dir)
        # 3. Relative to current working directory

        search_paths = [self._base_dir]

        # Find project root by looking for dash script or compiler directory
        current = self._base_dir
        for _ in range(10):  # Max depth to search
            parent = os.path.dirname(current)
            if parent == current:
                break
            if os.path.exists(os.path.join(parent, 'dash')) or \
               os.path.exists(os.path.join(parent, 'compiler')):
                search_paths.append(parent)
                break
            current = parent

        # Add cwd as fallback
        cwd = os.getcwd()
        if cwd not in search_paths:
            search_paths.append(cwd)
        # and Dash's own folder (with lib/): import "lib/json.dash" from a program anywhere
        home = os.environ.get("DASH_HOME") or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        if home not in search_paths:
            search_paths.append(home)

        # Try each search path
        for base in search_paths:
            full_path = os.path.normpath(os.path.join(base, import_path))
            if os.path.exists(full_path):
                return full_path

        # Return first attempt for error message
        return os.path.normpath(os.path.join(self._base_dir, import_path))

    def _read_module(self, full_path: str) -> str:
        """Source of an imported module; a .dashui (visual editor) becomes Dash code. The language
        server puts the text of the files open in the editor in self.overlay (path -> text)."""
        overlay = getattr(self, "overlay", None) or {}
        if full_path in overlay:
            source = overlay[full_path]
        else:
            source = read_source(text_of(full_path))
        if full_path.endswith(".dashui"):
            from compiler.dashui import generate, DashUIError
            try:
                source = generate(source, os.path.basename(full_path))
            except DashUIError as e:
                raise CompilationError(str(e), stage="import")
        return source

    def _load_module(self, import_path: str) -> Program:
        """Load and parse a module file."""
        full_path = self._resolve_import_path(import_path)

        # Check for circular imports
        if full_path in self._loaded_modules:
            if self.verbose:
                print(f"  Skipping already loaded module: {import_path}", file=sys.stderr)
            return Program()  # Return empty program for already loaded modules

        self._loaded_modules.add(full_path)

        if self.verbose:
            print(f"  Loading module: {import_path}", file=sys.stderr)

        try:
            source = self._read_module(full_path)
        except FileNotFoundError:
            raise CompilationError(f"Import not found: {import_path}", stage="import")
        except IOError as e:
            raise CompilationError(f"Error reading import {import_path}: {e}", stage="import")

        module_ast = self._parse_source(source, full_path)
        self._resolve_links(module_ast, os.path.dirname(full_path))
        self._rename_private(module_ast, full_path)
        # its own definitions, before its imports are merged in (see _rename_private_clashes)
        self._module_asts = getattr(self, "_module_asts", [])
        self._module_asts.append((module_ast, full_path, self._module_counter))
        return module_ast

    @staticmethod
    def _resolve_links(ast: Program, base_dir: str) -> None:
        """@link paths are relative to the file that has them, and must exist."""
        ast.links = [os.path.normpath(os.path.join(base_dir, os.path.expanduser(p))) for p in ast.links]
        import glob
        for path in ast.links:
            # (on a desktop, a .a or .o of the Amiga may be only in the drawer of the system next to it:
            # lib/linux-x64/libx.a, which tools/anfitrion.py takes)
            if not os.path.isfile(path) and not (os.environ.get("DASH_HOST") and glob.glob(
                    os.path.join(glob.escape(os.path.dirname(path)), "*-*", glob.escape(os.path.basename(path))))):
                raise CompilationError(f"@link: file not found: {path}", stage="import")

    @staticmethod
    def _asm_private(node, names: Dict[str, str]) -> None:
        """An asm block names its module's private functions and constants as they are in the source"""
        if type(node).__name__ == "FunctionCall" and node.name == "__dash_asm" and node.arguments:
            from compiler import asm68k
            block = asm68k.BLOCKS.get(getattr(node.arguments[0], "value", None))
            if block is not None:
                block.private.update(names)

    def _rename_private(self, module_ast, full_path: str):
        """Private functions (_x) belong to their module: two modules may both have a _x
        (dashweb D18). Each module's are renamed (_x -> _x_m<n>_<file>) with their calls inside
        the module; only that module can call them, so nothing else needs the new name."""
        from dataclasses import fields, is_dataclass
        from compiler.ast_nodes import FunctionCall, FunctionRef, VarRef
        self._module_counter = getattr(self, "_module_counter", 0) + 1
        tag = "m%d_%s" % (self._module_counter,
                          "".join(c if c.isalnum() else "_" for c in os.path.splitext(os.path.basename(full_path))[0]))
        names = {f.name: f"{f.name}_{tag}" for f in list(module_ast.functions) + list(module_ast.native_funcs)
                 if f.name.startswith("_")}
        if not names:
            return
        seen = set()

        def walk(node):
            if isinstance(node, list):
                for item in node:
                    walk(item)
                return
            if not is_dataclass(node) or id(node) in seen:
                return
            seen.add(id(node))
            # calls, and the name given as a value (task_start(_f, x), mui_canvas_on_draw(c, _pinta))
            if isinstance(node, (FunctionCall, FunctionRef, VarRef)) and node.name in names:
                node.name = names[node.name]
            self._asm_private(node, names)
            for f in fields(node):
                value = getattr(node, f.name, None)
                if isinstance(value, list) or is_dataclass(value):
                    walk(value)

        walk(module_ast)
        for f in list(module_ast.functions) + list(module_ast.native_funcs):
            if f.name in names:
                f.dash_name = f.name     # for the error when another module calls it
                f.name = names[f.name]

    def _rename_private_clashes(self, main_ast: Program) -> None:
        """Private constants, globals, structs and enums (_x) belong to their module too: when the
        same name is defined in two modules (or a module and the program), each module's is renamed
        (_x -> _x_m<n>_<file>) with everything that names it in the module (D45). Names that clash
        with nothing keep their name, so the C is the same as before."""
        modules = getattr(self, "_module_asts", [])
        if not modules:
            return

        def own_names(ast):
            return [d.name for d in list(ast.constants) + list(ast.global_vars) + list(ast.structs)
                    + list(ast.enums) if d.name.startswith("_")]

        count = {}
        for name in set(own_names(main_ast)):
            count[name] = count.get(name, 0) + 1
        for ast, _, _ in modules:
            for name in set(own_names(ast)):
                count[name] = count.get(name, 0) + 1
        for ast, path, number in modules:
            clashing = [n for n in set(own_names(ast)) if count[n] > 1]
            if clashing:
                tag = "m%d_%s" % (number, "".join(c if c.isalnum() else "_"
                                                  for c in os.path.splitext(os.path.basename(path))[0]))
                self._rename_names(ast, {n: f"{n}_{tag}" for n in clashing})

    @staticmethod
    def _rename_names(ast: Program, names: Dict[str, str], parts=None) -> None:
        """Rename these names everywhere in this module's own definitions: definitions, variables,
        parameters, constructor calls, enum values (_Modo.X) and types ([_Caja], {String: _Caja})."""
        import re
        from dataclasses import fields, is_dataclass
        from compiler.ast_nodes import (VarRef, VarDecl, VarAssign, FunctionCall, FunctionRef, MemberAccess,
                                        MemberAssign, ForRangeStmt, ForEachStmt, ForStmt, FunctionParam,
                                        ConstDecl, GlobalVarDecl, StructDef, EnumDef)
        word = re.compile(r"(?<![A-Za-z0-9_])(" + "|".join(re.escape(n) for n in names) + r")(?![A-Za-z0-9_])")
        name_fields = {VarRef: "name", VarDecl: "name", VarAssign: "name", FunctionCall: "name",
                       FunctionRef: "name", MemberAccess: "object_name", MemberAssign: "object_name",
                       ForRangeStmt: "variable", ForEachStmt: "variable", ForStmt: "variable",
                       FunctionParam: "name", ConstDecl: "name", GlobalVarDecl: "name", StructDef: "name",
                       EnumDef: "name"}
        type_fields = ("var_type", "param_type", "return_type", "field_type")
        seen = set()

        def walk(node):
            if isinstance(node, list):
                for i, item in enumerate(node):
                    if isinstance(item, str):      # untyped parameters: a plain name
                        node[i] = names.get(item, item)
                    else:
                        walk(item)
                return
            if not is_dataclass(node) or id(node) in seen:
                return
            seen.add(id(node))
            DashCompiler._asm_private(node, names)
            attr = name_fields.get(type(node))
            if attr and getattr(node, attr, None) in names:
                if isinstance(node, (ConstDecl, GlobalVarDecl, StructDef, EnumDef)):
                    node.dash_name = getattr(node, attr)   # for the error when another module names it
                setattr(node, attr, names[getattr(node, attr)])
            for t in type_fields:
                value = getattr(node, t, None)
                if isinstance(value, str):
                    setattr(node, t, word.sub(lambda m: names[m.group(1)], value))
            for f in fields(node):
                value = getattr(node, f.name, None)
                if isinstance(value, list) or is_dataclass(value):
                    walk(value)

        walk(parts if parts is not None else [ast.constants, ast.global_vars, ast.structs, ast.enums,
                                              ast.functions, ast.native_funcs, ast.extern_funcs, ast.windows])

    def _rename_c_keywords(self, ast: Program) -> None:
        """A Dash name that is a word of C (asm, int, default, long...) or main is fine in Dash (asm opens a block
        only at the start of a line, alone or with in, out or uses), but not in the C: it is renamed (asm ->
        asm__kw) everywhere, before the analysis. The analyzer's messages say the Dash name (lo encontró Forja:
        una función llamada asm rompía el C)."""
        from dataclasses import is_dataclass, fields
        found = set()

        def walk(node, seen, field_name=""):
            if isinstance(node, list):
                for item in node:
                    if isinstance(item, str):
                        if item in C_KEYWORDS and field_name == "params":     # (a lambda's: plain names)
                            found.add(item)
                    else:
                        walk(item, seen)
                return
            if not is_dataclass(node) or id(node) in seen:
                return
            seen.add(id(node))
            for f in fields(node):
                value = getattr(node, f.name, None)
                if isinstance(value, str) and value in C_KEYWORDS and f.name in (
                        "name", "variable", "object_name", "member", "property"):
                    found.add(value)
                elif isinstance(value, list) or is_dataclass(value):
                    walk(value, seen, f.name)

        parts = [ast.constants, ast.global_vars, ast.structs, ast.enums, ast.functions, ast.native_funcs,
                 ast.windows, ast.main, ast.extra_mains]
        walk(parts, set())
        found -= {f.name for f in ast.extern_funcs}        # (@extern: the library's own name)
        if not found:
            return
        names = {n: n + C_KEYWORD_SUFFIX for n in found}
        self._rename_names(ast, names, parts)
        for f in list(ast.functions) + list(ast.native_funcs):
            if f.name in names:
                f.name = names[f.name]
        # the fields of the structs and the values of the enums, with what names them (c.int, Modo.static)
        from compiler.ast_nodes import StructField, EnumValue, MemberAccess, MemberAssign, PropertyAccess
        attrs = {StructField: "name", EnumValue: "name", MemberAccess: "member", MemberAssign: "member",
                 PropertyAccess: "property"}
        seen = set()

        def walk_members(node):
            if isinstance(node, list):
                for item in node:
                    walk_members(item)
                return
            if not is_dataclass(node) or id(node) in seen:
                return
            seen.add(id(node))
            attr = attrs.get(type(node))
            if attr and getattr(node, attr, None) in names:
                setattr(node, attr, names[getattr(node, attr)])
            for f in fields(node):
                value = getattr(node, f.name, None)
                if isinstance(value, list) or is_dataclass(value):
                    walk_members(value)

        walk_members(parts)

    def _is_private(self, name: str) -> bool:
        """Check if a name is private (starts with underscore)."""
        return name.startswith("_")

    def _merge_modules(self, main_ast: Program) -> Program:
        """Load imports and merge public definitions into the main AST."""
        if not main_ast.imports:
            return main_ast

        if self.verbose:
            print(f"  Processing {len(main_ast.imports)} import(s)...", file=sys.stderr)

        merged_constants: List[ConstDecl] = []
        merged_global_vars: List[GlobalVarDecl] = []
        merged_functions: List[FunctionDef] = []
        merged_windows: List[WindowDef] = []
        merged_structs: List[StructDef] = []
        merged_amiga_structs: list = []
        merged_enums: List[EnumDef] = []
        merged_extern_funcs: List[ExternFunc] = []
        merged_native_funcs: List[NativeFunc] = []
        merged_headers: List[str] = []
        merged_links: List[str] = []
        merged_c_blocks: List[str] = []
        merged_stack = main_ast.stack
        merged_workbench_output = main_ast.workbench_output
        merged_catalog = main_ast.catalog
        merged_version = main_ast.version
        merged_handler = main_ast.handler

        # First, load all imports
        for import_stmt in main_ast.imports:
            module_path = self._resolve_import_path(import_stmt.path)
            module_ast = self._load_module(import_stmt.path)

            # Recursively process nested imports, relative to the module's own directory
            if module_ast.imports:
                saved_base_dir = self._base_dir
                self._base_dir = os.path.dirname(module_path)
                try:
                    module_ast = self._merge_modules(module_ast)
                finally:
                    self._base_dir = saved_base_dir

            # Remember which module each definition comes from: private names
            # (_x) are kept, because the module's own code needs them, but the
            # analyzer only lets that module use them
            for item in (module_ast.constants + module_ast.global_vars + module_ast.functions
                         + module_ast.structs + module_ast.enums + module_ast.extern_funcs
                         + module_ast.native_funcs):
                if getattr(item, "module", None) is None:
                    item.module = module_path
            merged_headers.extend(h for h in module_ast.headers if h not in merged_headers)
            merged_links.extend(p for p in module_ast.links if p not in merged_links)
            merged_c_blocks.extend(module_ast.c_blocks)
            merged_stack = max(merged_stack, module_ast.stack)
            merged_handler = merged_handler or module_ast.handler
            if merged_workbench_output is None:
                merged_workbench_output = module_ast.workbench_output   # the program's own wins
            if merged_catalog is None:
                merged_catalog = module_ast.catalog
            if merged_version is None:
                merged_version = module_ast.version

            # Add public constants (not starting with _)
            merged_constants.extend(module_ast.constants)

            # Add public global variables (not starting with _)
            merged_global_vars.extend(module_ast.global_vars)

            # Add public functions (not starting with _)
            merged_functions.extend(module_ast.functions)

            # Add public windows (not starting with _)
            for window in module_ast.windows:
                if not self._is_private(window.name):
                    merged_windows.append(window)

            # Add public structs
            merged_structs.extend(module_ast.structs)
            # and the @amiga struct of the module (lib/amiga/handler.dash: they were lost by --gcc)
            merged_amiga_structs.extend(s for s in module_ast.amiga_structs
                                        if all(s.name != m.name for m in merged_amiga_structs))

            # Add public enums
            merged_enums.extend(module_ast.enums)

            # Add extern functions
            merged_extern_funcs.extend(module_ast.extern_funcs)

            # Add native functions
            merged_native_funcs.extend(module_ast.native_funcs)

        # Merge with main program's definitions
        # Imported items come first, then main program's items
        all_constants = merged_constants + list(main_ast.constants)
        all_global_vars = merged_global_vars + list(main_ast.global_vars)
        all_functions = merged_functions + list(main_ast.functions)
        all_windows = merged_windows + list(main_ast.windows)
        all_structs = merged_structs + list(main_ast.structs)
        all_enums = merged_enums + list(main_ast.enums)
        all_extern_funcs = merged_extern_funcs + list(main_ast.extern_funcs)
        all_native_funcs = merged_native_funcs + list(main_ast.native_funcs)

        return Program(
            imports=[],  # Imports are processed, no longer needed
            constants=all_constants,
            global_vars=all_global_vars,
            structs=all_structs,
            amiga_structs=merged_amiga_structs + list(main_ast.amiga_structs),
            enums=all_enums,
            windows=all_windows,
            main=main_ast.main,
            extra_mains=main_ast.extra_mains,
            functions=all_functions,
            extern_funcs=all_extern_funcs,
            native_funcs=all_native_funcs,
            headers=merged_headers + [h for h in main_ast.headers if h not in merged_headers],
            links=merged_links + [p for p in main_ast.links if p not in merged_links],
            c_blocks=merged_c_blocks + list(main_ast.c_blocks),
            stack=merged_stack,
            workbench_output=merged_workbench_output,
            catalog=merged_catalog,
            version=merged_version,
            handler=merged_handler
        )

    def compile(self, source: str, filename: str = "<input>") -> tuple[str, AnalysisResult]:
        """
        Compile Dash source code to C.

        Args:
            source: Dash source code
            filename: Source filename for error messages

        Returns:
            Tuple of (C code string, analysis result)

        Raises:
            CompilationError: If compilation fails
        """
        self._c_names = True                             # (the language server analyzes with the Dash names)
        analysis = self.analyze(source, filename)

        # Report warnings
        for warning in analysis.warnings:
            print(warning, file=sys.stderr)

        # Report errors and fail if any
        if analysis.has_errors:
            report_errors(analysis.errors, filename)
            raise CompilationError(
                f"Semantic analysis failed with {len(analysis.errors)} error(s)",
                stage="analyze"
            )

        if self.verbose:
            print(f"  Analysis complete: {len(analysis.symbol_table)} symbols",
                  file=sys.stderr)

        # Stage 4: Code generation
        if self.verbose:
            print("Stage 3: Generating C code...", file=sys.stderr)

        generator = CodeGenerator(analysis)
        generator.main_file = filename
        try:
            c_code = generator.generate()
        except ValueError as e:
            # an error of the generation with its place (file:line:column: ..., as task_start's): like the others
            m = re.match(r"^(.+:\d+:\d+): (?!Error: )(.*)$", str(e), re.S)
            if not m:
                raise
            raise CompilationError(f"{m.group(1)}: Error: {m.group(2)}", stage="generation") from None
        if os.environ.get("DASH_TARGET") != "dashos":   # AmigaOS texts are Latin-1; DashOS's, UTF-8 (as in the source)
            c_code = latin1_literals(c_code)
        self.generator = generator                       # (--cabecera: generator.c_header())

        if self.verbose:
            print(f"  Generated {len(c_code)} characters of C code", file=sys.stderr)

        return c_code, analysis

    def analyze(self, source: str, filename: str = "<input>") -> AnalysisResult:
        """Parse, load the imports and analyze, without generating C: the errors and warnings are in
        the result (with their places), not printed. A syntax or import error raises CompilationError.
        The language server (compiler/lsp.py) uses this, so it never disagrees with the compiler."""
        # Set base directory for import resolution
        if filename != "<input>":
            self._base_dir = os.path.dirname(os.path.abspath(filename))
        else:
            self._base_dir = os.getcwd()

        # Mark main file as loaded to prevent circular imports
        if filename != "<input>":
            self._loaded_modules.add(os.path.abspath(filename))

        # Stage 1 & 2: Parse and transform to AST
        if self.verbose:
            print("Stage 1: Parsing...", file=sys.stderr)

        try:
            ast = self._parse_source(source, filename if filename != "<input>" else "")
        except CompilationError:
            raise
        except Exception as e:
            raise CompilationError(f"Parse error: {e}", stage="parse")

        if not isinstance(ast, Program):
            raise CompilationError(
                f"Parser returned {type(ast).__name__} instead of Program",
                stage="parse"
            )
        self._resolve_links(ast, self._base_dir)

        if self.verbose:
            print(f"  Parsed: {len(ast.windows)} windows, {len(ast.functions)} functions, "
                  f"{len(ast.imports)} imports", file=sys.stderr)

        # Stage 2.5: Load and merge imports
        if ast.imports:
            if self.verbose:
                print("Stage 1.5: Loading imports...", file=sys.stderr)
            main_own = ast
            ast = self._merge_modules(ast)
            self._rename_private_clashes(main_own)
            if self.verbose:
                print(f"  After merge: {len(ast.windows)} windows, {len(ast.functions)} functions",
                      file=sys.stderr)

        if getattr(self, "_c_names", False):
            self._rename_c_keywords(ast)

        # Stage 3: Semantic analysis
        if self.verbose:
            print("Stage 2: Analyzing...", file=sys.stderr)

        channels.rewrite(ast)          # (Channel[T]: what is done with a channel, by its T)
        task_values.rewrite(ast)           # (task_result of a task of values: the type of its function)
        analyzer = SemanticAnalyzer()
        return analyzer.analyze(ast)

    def _collect_modules(self, main_ast: Program, main_path: str) -> Dict[str, ModuleInfo]:
        """
        Collect all modules (main + imports) without merging them.
        Returns a dict of module_path -> ModuleInfo.
        """
        modules: Dict[str, ModuleInfo] = {}

        def get_module_name(path: str) -> str:
            """Extract module name from path (e.g., 'lib/amiga/audio.dash' -> 'audio')."""
            return os.path.splitext(os.path.basename(path))[0]

        def get_relative_path(full_path: str) -> str:
            """Get path relative to project root."""
            try:
                return os.path.relpath(full_path, self._project_root)
            except ValueError:
                return os.path.basename(full_path)

        def collect_recursive(ast: Program, path: str):
            """Recursively collect module and its dependencies."""
            if path in modules:
                return

            # Imports are relative to the importing module's directory
            saved_base_dir = self._base_dir
            self._base_dir = os.path.dirname(path)
            try:
                collect_imports(ast, path)
            finally:
                self._base_dir = saved_base_dir

        def collect_imports(ast: Program, path: str):
            """Register a module and load its imports (with _base_dir set to its directory)."""
            # Get dependencies from imports
            deps = []
            for imp in ast.imports:
                dep_path = self._resolve_import_path(imp.path)
                deps.append(dep_path)

            modules[path] = ModuleInfo(
                name=get_module_name(path),
                path=path,
                relative_path=get_relative_path(path),
                ast=ast,
                dependencies=deps
            )

            # Recursively load dependencies
            for imp in ast.imports:
                dep_path = self._resolve_import_path(imp.path)
                if dep_path not in modules:
                    try:
                        source = self._read_module(dep_path)
                        dep_ast = self._parse_source(source, dep_path)
                        collect_recursive(dep_ast, dep_path)
                    except FileNotFoundError:
                        raise CompilationError(f"Import not found: {imp.path}", stage="import")

        # Start collection from main module
        collect_recursive(main_ast, main_path)
        return modules

    def compile_multifile(self, source: str, filename: str = "<input>") -> Dict[str, str]:
        """
        Compile Dash source code to multiple C files.

        Args:
            source: Dash source code
            filename: Source filename

        Returns:
            Dict mapping output filename to C code content.
            Keys are like: "main.c", "main.h", "audio.c", "audio.h", etc.

        Raises:
            CompilationError: If compilation fails
        """
        from compiler.codegen import CodeGenerator, MultiFileGenerator

        # Set base directory for import resolution
        if filename != "<input>":
            self._base_dir = os.path.dirname(os.path.abspath(filename))
            self._project_root = self._find_project_root(self._base_dir)
        else:
            self._base_dir = os.getcwd()
            self._project_root = self._base_dir

        main_path = os.path.abspath(filename) if filename != "<input>" else "<input>"

        # Stage 1: Parse main file
        if self.verbose:
            print("Stage 1: Parsing...", file=sys.stderr)

        try:
            main_ast = self._parse_source(source, filename if filename != "<input>" else "")
        except CompilationError:
            raise
        except Exception as e:
            raise CompilationError(f"Parse error: {e}", stage="parse")

        # Stage 2: Collect all modules (don't merge)
        if self.verbose:
            print("Stage 2: Collecting modules...", file=sys.stderr)

        modules = self._collect_modules(main_ast, main_path)

        if self.verbose:
            print(f"  Found {len(modules)} module(s)", file=sys.stderr)

        # Stage 3: Create merged AST for semantic analysis
        # We still need full analysis to resolve cross-module references
        merged_ast = self._merge_modules(main_ast)
        self._rename_private_clashes(main_ast)
        self._rename_c_keywords(merged_ast)

        if self.verbose:
            print("Stage 3: Analyzing...", file=sys.stderr)

        channels.rewrite(merged_ast)          # (Channel[T]: what is done with a channel, by its T)
        task_values.rewrite(merged_ast)
        analyzer = SemanticAnalyzer()
        analysis = analyzer.analyze(merged_ast)

        # Report warnings
        for warning in analysis.warnings:
            print(warning, file=sys.stderr)

        if analysis.has_errors:
            report_errors(analysis.errors, filename)
            raise CompilationError(
                f"Semantic analysis failed with {len(analysis.errors)} error(s)",
                stage="analyze"
            )

        # Stage 4: Generate multi-file output
        if self.verbose:
            print("Stage 4: Generating C files...", file=sys.stderr)

        generator = MultiFileGenerator(analysis, modules, main_path)
        output_files = {name: code if os.environ.get("DASH_TARGET") == "dashos" else latin1_literals(code)
                        for name, code in generator.generate().items()}

        if self.verbose:
            print(f"  Generated {len(output_files)} file(s)", file=sys.stderr)

        return output_files

    def _find_project_root(self, start_dir: str) -> str:
        """Find project root by looking for 'dash' script or 'compiler' directory."""
        current = start_dir
        for _ in range(10):
            if os.path.exists(os.path.join(current, 'dash')) or \
               os.path.exists(os.path.join(current, 'compiler')):
                return current
            parent = os.path.dirname(current)
            if parent == current:
                break
            current = parent
        return start_dir


class CompilationError(Exception):
    """Exception raised during compilation."""

    def __init__(self, message: str, stage: str = "unknown"):
        super().__init__(message)
        self.stage = stage


# --texto path=file: the text of path (a module or the program) is read from file (Forja checks so what it has not
# saved yet; the errors still name path)
TEXTOS = []


def _same_file(a: str, b: str) -> bool:
    try:
        return os.path.samefile(a, b)
    except OSError:
        return os.path.abspath(a) == os.path.abspath(b)


def text_of(path: str) -> str:
    """The file to read path's text from (--texto)"""
    for name, source in TEXTOS:
        if _same_file(name, path):
            return source
    return path


def read_source(path: str) -> str:
    """The text of a source file (.dash, .dashui): UTF-8, without its BOM if it has one (Windows editors put
    it); a file that is not UTF-8 is read as Latin-1, the Amiga's (written with an editor on the Amiga)."""
    with open(path, "rb") as f:
        data = f.read()
    try:
        return data.decode("utf-8-sig")
    except UnicodeDecodeError:
        return data.decode("latin-1")


def transpile(source: str, filename: str = "<input>",
              verbose: bool = False) -> str:
    """
    Convenience function to transpile Dash source to C.

    Args:
        source: Dash source code
        filename: Source filename for error messages
        verbose: Print compilation stages

    Returns:
        Generated C code

    Raises:
        CompilationError: If compilation fails
    """
    compiler = DashCompiler(verbose=verbose)
    c_code, _ = compiler.compile(source, filename)
    return c_code


MAX_ERRORS = 20   # as ./dash: after that many, the rest are usually consequences of the first ones


def report_errors(errors, main_file):
    """The analysis errors on stderr, ordered by place (the program's file first, then its modules), each once
    and at most MAX_ERRORS of them, as ./dash --check gives them"""
    def key(item):
        n, e = item
        loc = e.location
        if loc is None:
            return (2, "", 0, 0, n)
        mod = 0 if os.path.abspath(loc.filename or main_file) == os.path.abspath(main_file) else 1
        return (mod, loc.filename or "", loc.line, loc.column, n)
    seen = []
    for _, error in sorted(enumerate(errors), key=key):
        text = str(error)
        if text in seen:
            continue
        seen.append(text)
        print(text, file=sys.stderr)
        if len(seen) == MAX_ERRORS:
            print(f"dash: Error: demasiados errores ({MAX_ERRORS}): no se miran más", file=sys.stderr)
            break


def main():
    """Main entry point for the transpiler CLI."""
    parser = argparse.ArgumentParser(
        description="Dash Language Transpiler - Compiles .dash to C for Amiga"
    )
    parser.add_argument("input_file", help="Input Dash source file (.dash)")
    parser.add_argument("-o", "--output", default="output.c",
                        help="Output C file (.c) or directory for multifile mode")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="Show compilation stages")
    parser.add_argument("--multifile", action="store_true",
                        help="Generate multiple C files (one per module)")
    parser.add_argument("--cabecera", metavar="FILE.h",
                        help="Also write the program's structs, constants and @export prototypes for the C of @link")
    parser.add_argument("--check", action="store_true",
                        help="Only check: the errors, without writing the C (Forja marks them on saving); a module "
                             "without Main is fine")
    parser.add_argument("--texto", "--text", action="append", default=[], metavar="PATH=FILE",
                        help="The text of PATH (a module or the program) is read from FILE: what is not saved yet")
    args = parser.parse_args()
    for t in args.texto:
        name, eq, source = t.rpartition("=")
        if not eq or not name or not source:
            print("Error: --texto path=file: the text of path is read from file", file=sys.stderr)
            sys.exit(1)
        TEXTOS.append((name, source))

    input_filename = args.input_file
    output_path = args.output

    # Read source file
    try:
        source_code = read_source(text_of(input_filename))
    except FileNotFoundError:
        print(f"Error: File '{input_filename}' not found", file=sys.stderr)
        sys.exit(1)
    except IOError as e:
        print(f"Error reading '{input_filename}': {e}", file=sys.stderr)
        sys.exit(1)

    # Compile
    try:
        compiler = DashCompiler(verbose=args.verbose)

        if args.multifile:
            # Multi-file mode: generate separate .c/.h files
            output_files = compiler.compile_multifile(source_code, filename=input_filename)

            # Determine output directory
            if output_path.endswith('.c'):
                output_dir = os.path.dirname(output_path) or '.'
            else:
                output_dir = output_path

            os.makedirs(output_dir, exist_ok=True)

            # Write all generated files
            for filename, content in output_files.items():
                filepath = os.path.join(output_dir, filename)
                if "/*@dash-" in content:     # ./dash --debug: #line to the .dash (compiler/debuglines.py)
                    content = debuglines.apply(content, os.path.abspath(filepath))
                with open(filepath, "w") as f:
                    f.write(content)
                if args.verbose:
                    print(f"  Wrote: {filepath}", file=sys.stderr)

            print(f"Transpiled! Generated {len(output_files)} file(s) in '{output_dir}'")
        else:
            # Single-file mode (default)
            c_output, _ = compiler.compile(source_code, filename=input_filename)
            if args.check:
                return
            if args.cabecera:
                with open(args.cabecera, "w") as f:
                    f.write(compiler.generator.c_header())
            if "/*@dash-" in c_output:        # ./dash --debug: #line to the .dash (compiler/debuglines.py)
                c_output = debuglines.apply(c_output, os.path.abspath(output_path))

            # Write output
            with open(output_path, "w") as f:
                f.write(c_output)

            print(f"Transpiled! C code generated in '{output_path}'")

    except CompilationError as e:
        message = str(e)
        if re.match(r"^.+:\d+:\d+: (Error|Warning): ", message):
            # a message with its place goes on a line of its own (file:line:column: as gcc)
            print(message, file=sys.stderr)
            print(f"Compilation failed at {e.stage} stage", file=sys.stderr)
        else:
            print(f"Compilation failed at {e.stage} stage: {message}", file=sys.stderr)
        sys.exit(1)
    except IOError as e:
        print(f"Error writing output: {e}", file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        import traceback
        print(f"Unexpected error: {e}", file=sys.stderr)
        if args.verbose:
            traceback.print_exc(file=sys.stderr)
        sys.exit(1)


def run_deep(fn):
    """fn() en un hilo con 256 MB de pila y un tope de recursión de 200000 (lo pidió Forja). Los pasos del
    compilador recorren el árbol de forma recursiva, y una expresión larga es un árbol hondo: las 562 líneas de
    "texto" + "texto" de un fichero de Forja pasaban del tope de Python (1000). La memoria de la pila se reserva
    pero solo se usa la que hace falta. La salida de sys.exit pasa al proceso."""
    import threading
    box = {}

    def body():
        try:
            fn()
        except SystemExit as e:
            box["exit"] = e.code
        except BaseException as e:   # (lo de main que no sea un error de compilación)
            box["error"] = e

    # (en Windows, Python solo acepta menos de 256 MB)
    old = threading.stack_size((256 if os.name != "nt" else 255) * 1024 * 1024)
    sys.setrecursionlimit(200000)
    try:
        t = threading.Thread(target=body)
        t.start()
    finally:
        threading.stack_size(old)
    t.join()
    if "error" in box:
        raise box["error"]
    if "exit" in box:
        sys.exit(box["exit"])


if __name__ == "__main__":
    run_deep(main)
