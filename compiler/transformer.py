"""
Dash Language Parser/Transformer
Converts Lark parse tree to Dash AST nodes.
"""
import copy
import re
from lark import Transformer, Token, Tree
from typing import List, Any, Optional

from compiler.ast_nodes import (AmigaStructDef, AmigaField, AmigaCast,
    ASTNode, Program, WindowDef, WindowProperty, MainBlock, EventLoop,
    OnCloseHandler, OnKeyHandler, OnGadgetHandler, OnMenuHandler, OnClickHandler, OnRightClickHandler, OnInactiveHandler, OnTimerHandler, OnMessageHandler, WindowOpen, WindowClose, PrintStmt, WaitStmt,
    FloatLiteral, StopStmt, BreakStmt, ContinueStmt, Comment, IfStmt, WhileStmt, ForRangeStmt, ForEachStmt,
    VarDecl, VarAssign, VarRef, FunctionDef, FunctionCall, MethodCall,
    ReturnStmt, BinaryOp, UnaryOp, StringLiteral, NumberLiteral, BoolLiteral, NilLiteral,
    SourceLocation, ArrayLiteral, ArrayAccess, ArrayAssign, ArraySlice,
    PropertyAccess, ImportStmt, ConstDecl, GlobalVarDecl, StructDef, StructField, StructMethod,
    SelfRef, MemberAccess, MemberAssign, EnumDef, EnumValue, FunctionParam, DictLiteral,
    ExternFunc, NativeFunc, LambdaFunc, FunctionRef, InExpr, InRangeExpr
)



def parse_int(text) -> int:
    """Value of an INT token: decimal, 0x/$ hexadecimal or 0b binary.
    Must fit in 32 bits (a LONG; 0x80000000..0xFFFFFFFF keep their bits)."""
    text = str(text)
    if text[:2] in ("0x", "0X"):
        value = int(text[2:], 16)
    elif text.startswith("$"):
        value = int(text[1:], 16)
    elif text[:2] in ("0b", "0B"):
        value = int(text[2:], 2)
    else:
        value = int(text, 10)
    if value > 0xFFFFFFFF:
        raise ValueError(f"number {text} does not fit in 32 bits")
    return value


class _ElifClause:
    """An "elif" branch while its if statement is being built."""
    def __init__(self, condition, body):
        self.condition = condition
        self.body = body

class _NativeCode(str):
    """C code from a native_body, kept apart from the return type string."""


class _NativeBorrow:
    """Marker of @native(borrow)."""


class _ExternLeaf:
    """Marker of @extern("lib", leaf): its C never calls back into Dash."""


class _ExternByval:
    """Marker of @extern("lib", byval)."""


class DashASTBuilder(Transformer):
    """
    Transforms Lark parse tree into Dash AST nodes.

    This is a clean transformer that only builds the AST,
    without any code generation logic.
    """

    _STATEMENT_NODES = (
        VarAssign, ReturnStmt, PrintStmt, WaitStmt, StopStmt, BreakStmt, ContinueStmt, IfStmt, WhileStmt,
        ForRangeStmt, ForEachStmt, ArrayAssign, MemberAssign, WindowOpen, WindowClose,
        EventLoop, Comment,
    )

    def __init__(self, filename: str = ""):
        super().__init__()
        self._filename = filename            # for the locations: errors say file:line:column
        self._imports: List[ImportStmt] = []
        self._constants: List[ConstDecl] = []
        self._global_vars: List[GlobalVarDecl] = []
        self._structs: List[StructDef] = []
        self._amiga_structs: List[AmigaStructDef] = []
        self._enums: List[EnumDef] = []
        self._windows: List[WindowDef] = []
        self._functions: List[FunctionDef] = []
        self._extern_funcs: List[ExternFunc] = []
        self._native_funcs: List[NativeFunc] = []
        self._headers: List[str] = []
        self._links: List[str] = []
        self._c_blocks: List[str] = []
        self._stack = 0
        self._handler = False
        self._workbench_output: Optional[str] = None
        self._catalog: Optional[tuple] = None
        self._version: Optional[str] = None

    # the top-level definitions are kept in these lists (their rules return "")
    _COLLECTED = ("_imports", "_constants", "_global_vars", "_structs", "_amiga_structs", "_enums", "_windows", "_functions",
                  "_extern_funcs", "_native_funcs")

    def _call_userfunc(self, tree, new_children=None):
        """Every node gets the place of its rule in the source (Lark's propagate_positions), unless
        the rule already gave a more exact one; and the file it comes from."""
        before = [len(getattr(self, name)) for name in self._COLLECTED]
        node = super()._call_userfunc(tree, new_children)
        meta = tree.meta
        if isinstance(node, ASTNode):
            self._place(node, meta)
        for name, n in zip(self._COLLECTED, before):
            for item in getattr(self, name)[n:]:
                self._place(item, meta)
        return node

    def _place(self, node, meta):
        location = getattr(node, "location", None)
        if location is None:
            if not getattr(meta, "empty", True):
                node.location = SourceLocation(line=meta.line, column=meta.column, filename=self._filename)
        elif not location.filename:
            location.filename = self._filename

    def _get_location(self, token_or_tree) -> Optional[SourceLocation]:
        """Extract source location from a token or tree."""
        if isinstance(token_or_tree, Token):
            return SourceLocation(
                line=token_or_tree.line,
                column=token_or_tree.column
            )
        elif isinstance(token_or_tree, Tree) and token_or_tree.meta:
            return SourceLocation(
                line=token_or_tree.meta.line,
                column=token_or_tree.meta.column
            )
        return None

    # === Program Structure ===

    def program(self, items) -> Program:
        """Build the program node."""
        mains = [item for item in items if isinstance(item, MainBlock)]
        main_block = mains[0] if mains else None
        return Program(
            extra_mains=mains[1:],
            imports=self._imports,
            constants=self._constants,
            global_vars=self._global_vars,
            structs=self._structs,
            amiga_structs=self._amiga_structs,
            enums=self._enums,
            windows=self._windows,
            main=main_block,
            functions=self._functions,
            extern_funcs=self._extern_funcs,
            native_funcs=self._native_funcs,
            headers=self._headers,
            links=self._links,
            c_blocks=self._c_blocks,
            stack=self._stack,
            workbench_output=self._workbench_output,
            catalog=self._catalog,
            version=self._version,
            handler=self._handler
        )

    def import_stmt(self, items) -> ImportStmt:
        """Build an import statement node."""
        path_token = items[0]
        # Remove quotes from the path
        path = path_token.value[1:-1] if isinstance(path_token, Token) else str(path_token)
        import_node = ImportStmt(path=path, location=self._get_location(path_token))
        self._imports.append(import_node)
        return import_node

    # === Constants ===

    def const_decl(self, items) -> ConstDecl:
        """Build a constant declaration node: a literal, or an integer expression folded now."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        value = self._const_value(items[1], name)
        const_node = ConstDecl(name=name, value=value, location=self._get_location(items[0]))
        self._constants.append(const_node)
        return const_node

    _CONST_OPS = {
        "+": lambda a, b: a + b, "-": lambda a, b: a - b, "*": lambda a, b: a * b,
        "/": lambda a, b: int(a / b) if b else None, "%": lambda a, b: a - int(a / b) * b if b else None,
        "&": lambda a, b: a & b, "|": lambda a, b: a | b, "^": lambda a, b: a ^ b,
        "<<": lambda a, b: a << b if 0 <= b < 32 else None, ">>": lambda a, b: a >> b if 0 <= b < 32 else None,
    }

    def _const_value(self, node, name: str):
        """The value of a const: a literal (also -1.5), an integer expression of numbers and
        constants declared before it, folded to a number (32 bits, as a LONG), or any other expression."""
        if isinstance(node, (NumberLiteral, FloatLiteral, StringLiteral, BoolLiteral)):
            return node
        if (isinstance(node, UnaryOp) and node.operator == "-" and isinstance(node.operand, FloatLiteral)):
            return FloatLiteral(value=-node.operand.value)
        value = self._fold_int(node)
        if value is None:
            # any other expression (a list, a dict, a call...): the analyzer puts it in each place where the
            # const is used, as ./dash does (inline_expr_consts)
            return node
        value &= 0xFFFFFFFF
        return NumberLiteral(value=value - 0x100000000 if value & 0x80000000 else value)

    def _fold_int(self, node):
        if isinstance(node, NumberLiteral):
            return node.value
        if isinstance(node, BoolLiteral):
            return None
        if isinstance(node, VarRef):
            for c in self._constants:
                if c.name == node.name and isinstance(c.value, NumberLiteral):
                    return c.value.value
            return None
        if isinstance(node, UnaryOp) and node.operator in ("-", "~"):
            v = self._fold_int(node.operand)
            return None if v is None else (-v if node.operator == "-" else ~v)
        if isinstance(node, BinaryOp) and node.operator in self._CONST_OPS:
            a, b = self._fold_int(node.left), self._fold_int(node.right)
            if a is None or b is None:
                return None
            return self._CONST_OPS[node.operator](a, b)
        return None

    def const_int(self, items) -> NumberLiteral:
        """Build a number literal for constant."""
        return NumberLiteral(value=parse_int(items[0].value))

    def const_float(self, items) -> FloatLiteral:
        return FloatLiteral(value=float(items[0].value))

    def const_neg_float(self, items) -> FloatLiteral:
        return FloatLiteral(value=-float(items[0].value))

    def float_literal(self, items) -> FloatLiteral:
        return FloatLiteral(value=float(items[0].value))

    def const_neg_int(self, items) -> NumberLiteral:
        """Build a negative number literal for constant."""
        return NumberLiteral(value=-parse_int(items[0].value))

    def const_string(self, items) -> StringLiteral:
        """Build a string literal for constant."""
        return StringLiteral(value=items[0].value)

    def const_true(self, items) -> BoolLiteral:
        """Build a true literal for constant."""
        return BoolLiteral(value=True)

    def const_false(self, items) -> BoolLiteral:
        """Build a false literal for constant."""
        return BoolLiteral(value=False)

    # === Global Variables ===

    def global_var_decl(self, items) -> GlobalVarDecl:
        """Build a global variable declaration node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        var_type = items[1].value if isinstance(items[1], Token) else str(items[1])
        initial_value = items[2] if len(items) > 2 else None
        node = GlobalVarDecl(
            name=name,
            var_type=var_type,
            initial_value=initial_value,
            location=self._get_location(items[0])
        )
        self._global_vars.append(node)
        return node

    # === Struct Definition ===

    def struct_def(self, items) -> str:
        """Build a struct definition node with fields and methods."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        fields = [item for item in items[1:] if isinstance(item, StructField)]
        methods = [item for item in items[1:] if isinstance(item, StructMethod)]
        impls = next((item[1] for item in items[1:] if isinstance(item, tuple) and item[0] == "impls"), [])
        struct = StructDef(
            name=name,
            fields=fields,
            methods=methods,
            location=self._get_location(items[0]),
            interfaces=impls
        )
        self._structs.append(struct)
        return ""  # Return empty string to not include in program items

    def amiga_struct_def(self, items) -> str:
        """@amiga struct (A6): a view of memory with the 68000 layout"""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        fields = [item for item in items[1:] if isinstance(item, AmigaField)]
        self._amiga_structs.append(AmigaStructDef(name=name, fields=fields, location=self._get_location(items[0])))
        return ""

    def amiga_field(self, items) -> AmigaField:
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        ftype = " ".join(str(items[1]).split())
        ftype = re.sub(r"\s*\[\s*(\d+)\s*\]", r"[\1]", ftype)
        return AmigaField(name=name, field_type=ftype, location=self._get_location(items[0]))

    def amiga_cast(self, items) -> AmigaCast:
        """Ptr Node(x)"""
        return AmigaCast(target=items[0].value if isinstance(items[0], Token) else str(items[0]), value=items[1])

    def struct_impls(self, items):
        """struct X: Orden, Filtro (Lorraine D43)"""
        return ("impls", [t.value if isinstance(t, Token) else str(t) for t in items])

    def interface_def(self, items) -> str:
        """An interface: a struct without fields whose methods are only declared (Lorraine D43)."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        methods = [item for item in items[1:] if isinstance(item, StructMethod)]
        self._structs.append(StructDef(name=name, methods=methods, location=self._get_location(items[0]),
                                       is_interface=True))
        return ""

    def interface_method(self, items) -> StructMethod:
        return self.struct_method(items)

    def struct_member(self, items):
        """Pass through struct member (field or method)."""
        return items[0] if items else None

    def struct_field(self, items) -> StructField:
        """Build a struct field node."""
        weak = bool(items) and isinstance(items[0], Token) and items[0].type == "WEAK"
        if weak:
            items = items[1:]
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        field_type = items[1].value if isinstance(items[1], Token) else str(items[1])
        default_value = None
        # Check for default value (items after name and type)
        for item in items[2:]:
            if isinstance(item, (NumberLiteral, StringLiteral, BoolLiteral)):
                default_value = item
                break
            elif not isinstance(item, Token):
                default_value = item
                break
        return StructField(
            name=name,
            field_type=field_type,
            default_value=default_value,
            location=self._get_location(items[0]),
            weak=weak
        )

    def struct_method(self, items) -> StructMethod:
        """Build a struct method node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        params = []
        body = []
        return_type = None

        for item in items[1:]:
            if isinstance(item, list):
                # Could be param_list or body statements
                if item and (isinstance(item[0], FunctionParam) or isinstance(item[0], str)):
                    params = item
                else:
                    body.extend(self._flatten_statements(item))
            elif isinstance(item, str) and item not in ('', None):
                return_type = item
            elif item is not None and not isinstance(item, Token) and item != "":
                body.append(item)

        return StructMethod(
            name=name,
            params=params,
            body=body,
            return_type=return_type,
            location=self._get_location(items[0])
        )

    def self_ref(self, items) -> SelfRef:
        """Build a self reference node."""
        return SelfRef()

    # === Enum Definition ===

    def enum_def(self, items) -> str:
        """Build an enum definition node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        values = [item for item in items[1:] if isinstance(item, EnumValue)]
        enum = EnumDef(
            name=name,
            values=values,
            location=self._get_location(items[0])
        )
        self._enums.append(enum)
        return ""

    def enum_value(self, items) -> EnumValue:
        """Build an enum value node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        value = None
        if len(items) > 1 and isinstance(items[1], Token):
            value = parse_int(items[1].value)
        return EnumValue(name=name, value=value, location=self._get_location(items[0]))

    def enum_value_neg(self, items) -> EnumValue:
        """Enum value with a negative number: A = -1."""
        node = self.enum_value(items)
        node.value = -node.value
        return node

    # === FFI - External Functions ===

    def extern_byval(self, items):
        return _ExternByval()

    def extern_leaf(self, items):
        return _ExternLeaf()

    def extern_func(self, items) -> str:
        """Build an extern function declaration node."""
        byval = any(isinstance(i, _ExternByval) for i in items)
        items = [i for i in items if not isinstance(i, (_ExternByval, _ExternLeaf))]
        library = items[0].value[1:-1] if isinstance(items[0], Token) else str(items[0])
        name = items[1].value if isinstance(items[1], Token) else str(items[1])
        params = []
        return_type = None

        for item in items[2:]:
            if isinstance(item, list):
                params = item
            elif isinstance(item, str) and item not in ('', None):
                return_type = item

        extern = ExternFunc(
            library=library,
            name=name,
            params=params,
            return_type=return_type,
            location=self._get_location(items[0]),
            byval=byval
        )
        self._extern_funcs.append(extern)
        return ""

    # === Native Functions (inline C code) ===

    def native_borrow(self, items):
        return _NativeBorrow()

    def native_func(self, items) -> str:
        """Build a native function with inline C code."""
        borrows = any(isinstance(i, _NativeBorrow) for i in items)
        items = [i for i in items if not isinstance(i, _NativeBorrow)]
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        params = []
        return_type = None
        c_code = ""

        for item in items[1:]:
            if isinstance(item, list):
                params = item
            elif isinstance(item, _NativeCode):
                c_code = str(item)
            elif isinstance(item, str) and item:
                return_type = item

        native = NativeFunc(
            name=name,
            params=params,
            return_type=return_type,
            c_code=c_code,
            location=self._get_location(items[0]),
            borrows=borrows
        )
        self._native_funcs.append(native)
        return ""

    def native_body(self, items) -> str:
        """Extract the C code from triple-quoted string."""
        code = items[0].value if isinstance(items[0], Token) else str(items[0])
        # Remove triple quotes
        if code.startswith('"""') and code.endswith('"""'):
            code = code[3:-3]
        return _NativeCode(code)

    def header_directive(self, items) -> str:
        """Process @header directive - add custom C include/declaration."""
        header = items[0].value if isinstance(items[0], Token) else str(items[0])
        # Remove quotes
        if header.startswith('"') and header.endswith('"'):
            header = header[1:-1].replace('\\"', '"')   # @header "#include \"x.h\""
        self._headers.append(header)
        return ""

    def link_directive(self, items) -> str:
        """@link "file.o": an object or library to link with the program (dashweb D10)."""
        path = items[0].value if isinstance(items[0], Token) else str(items[0])
        self._links.append(path[1:-1] if path.startswith('"') and path.endswith('"') else path)
        return ""

    def c_block(self, items) -> str:
        """@c, the C code in triple quotes, end: C at top level, e.g. callbacks (dashweb D10)."""
        self._c_blocks.append(str(items[0]))
        return ""

    def stack_directive(self, items) -> str:
        """@stack N: the program needs at least N bytes of stack (dashweb D24)."""
        self._stack = max(self._stack, parse_int(items[0].value))
        return ""

    def version_directive(self, items) -> str:
        """@version "Trasfondo 0.7": $VER: for C:Version, with the date it is compiled on, and
        program_version()."""
        self._version = items[0].value
        return ""

    def catalog_directive(self, items) -> str:
        """@catalog "Tachyon.catalog" 1 ("español"): the program's catalog of translations, its version
        (0: any) and the language of its own texts (default: english) (dashweb D71)."""
        self._catalog = (items[0].value, parse_int(items[1].value), items[2].value if len(items) > 2 else None)
        return ""

    def handler_directive(self, items) -> str:
        """@handler: the program is a DOS handler, as with ./dash --handler (docs/HANDLER_LOOP.md)."""
        self._handler = True
        return ""

    def workbench_output_directive(self, items) -> str:
        """@workbench_output "NIL:": the file libnix opens for input and output when the program
        starts from the Workbench, instead of its console window (dashweb D59)."""
        self._workbench_output = items[0].value
        return ""

    def param(self, items) -> FunctionParam:
        """Build a function parameter with optional type."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        param_type = None
        if len(items) > 1:
            param_type = items[1].value if isinstance(items[1], Token) else str(items[1])
        return FunctionParam(name=name, param_type=param_type)

    def return_type(self, items) -> str:
        """Process return type annotation."""
        return items[0].value if isinstance(items[0], Token) else str(items[0])

    def main_block(self, items) -> MainBlock:
        """Build the main block node."""
        body = self._flatten_statements(items)
        return MainBlock(body=body)

    def block_body(self, items) -> List:
        """Process a block body into a list of statements."""
        return self._flatten_statements(items)

    # === Window Definition ===

    def window_def(self, items) -> str:
        """Build a window definition node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        properties = []

        for item in items[1:]:
            if isinstance(item, WindowProperty):
                properties.append(item)
            elif isinstance(item, list):
                properties.extend(p for p in item if isinstance(p, WindowProperty))

        window = WindowDef(
            name=name,
            properties=properties,
            location=self._get_location(items[0])
        )
        self._windows.append(window)
        return ""  # Return empty string to not include in program items

    def window_body(self, items) -> List[WindowProperty]:
        """Process window body properties."""
        return [item for item in items if isinstance(item, WindowProperty)]

    def window_property(self, items) -> WindowProperty:
        """Build a window property node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        value = items[1]
        return WindowProperty(name=name, value=value)

    def property(self, items) -> WindowProperty:
        """Build a property node (legacy grammar support)."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        value = items[1]
        # Convert raw tokens to AST nodes
        if isinstance(value, Token):
            if value.type == 'ESCAPED_STRING':
                value = StringLiteral(value=value.value)
            elif value.type in ('NUMBER', 'INT'):
                value = NumberLiteral(value=parse_int(value.value))
        return WindowProperty(name=name, value=value)

    # === Statements ===

    def instruction(self, items):
        """Handle instruction (legacy grammar)."""
        return items[0] if items else None

    def statement(self, items):
        """Handle statement."""
        return items[0] if items else None

    def simple_stmt(self, items):
        """Handle simple statement."""
        return items[0] if items else None

    def compound_stmt(self, items):
        """Handle compound statement."""
        return items[0] if items else None

    def window_open(self, items) -> WindowOpen:
        """Build a window open node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        return WindowOpen(
            window_name=name,
            location=self._get_location(items[0])
        )

    def window_close(self, items) -> WindowClose:
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        return WindowClose(window_name=name, location=self._get_location(items[0]))

    def print_stmt(self, items) -> PrintStmt:
        """Build a print statement node."""
        message = items[0]
        if not isinstance(message, StringLiteral):
            message = StringLiteral(value=str(message))
        return PrintStmt(message=message)

    def print_cmd(self, items) -> PrintStmt:
        """Build a print command node (legacy grammar). Print x, newline = false: without the newline,
        its only named option (newline = true is the same as nothing)."""
        newline = True
        if len(items) == 3:
            name, flag = items[1], items[2]
            if str(name) != "newline":
                raise ValueError(f'Print: la única opción es newline = false (o true); "{name}" no existe')
            if not isinstance(flag, BoolLiteral):
                raise ValueError("Print: newline = false o newline = true, con true o false tal cual")
            newline = flag.value
        value = items[0]
        if isinstance(value, Token):
            if value.type == 'ESCAPED_STRING':
                message = StringLiteral(value=value.value)
            else:
                # Variable or other token - convert to VarRef
                message = VarRef(name=value.value)
        else:
            # Already an AST node (VarRef, BinaryOp, etc.) - use as-is
            message = value
        return PrintStmt(message=message, newline=newline)

    def wait_stmt(self, items) -> WaitStmt:
        """Build a wait statement node."""
        seconds = items[0]
        if not isinstance(seconds, NumberLiteral):
            seconds = NumberLiteral(value=parse_int(seconds))
        return WaitStmt(seconds=seconds)

    def wait_cmd(self, items) -> WaitStmt:
        """Build a wait command node (legacy grammar)."""
        value = items[0]
        if isinstance(value, Token):
            seconds = NumberLiteral(value=parse_int(value.value))
        else:
            seconds = value
        return WaitStmt(seconds=seconds)

    def stop_stmt(self, items) -> StopStmt:
        """Build a stop statement node."""
        return StopStmt()

    def break_stmt(self, items) -> BreakStmt:
        return BreakStmt(location=self._get_location(items[0]) if items else None)

    def continue_stmt(self, items) -> ContinueStmt:
        return ContinueStmt(location=self._get_location(items[0]) if items else None)

    def stop_cmd(self, items) -> StopStmt:
        """Build a stop command node (legacy grammar)."""
        return StopStmt()

    def return_stmt(self, items) -> ReturnStmt:
        """Build a return statement node."""
        value = items[0] if items else None
        return ReturnStmt(value=value)

    # === Event Loop ===

    def event_loop(self, items) -> EventLoop:
        """Build an event loop node."""
        handlers = [item for item in items if isinstance(item, (OnCloseHandler, OnKeyHandler, OnGadgetHandler,
                                                                OnMenuHandler, OnClickHandler, OnRightClickHandler,
                                                                OnInactiveHandler, OnTimerHandler,
                                                                OnMessageHandler))]
        return EventLoop(handlers=handlers)

    def event_handler(self, items):
        """Handle event handler wrapper."""
        return items[0] if items else None

    def on_gadget(self, items) -> OnGadgetHandler:
        return OnGadgetHandler(body=self._flatten_statements(items))

    def on_menu(self, items) -> OnMenuHandler:
        return OnMenuHandler(body=self._flatten_statements(items))

    def on_close(self, items) -> OnCloseHandler:
        """Build an On Close handler node."""
        body = self._flatten_statements(items)
        return OnCloseHandler(body=body)

    def on_click(self, items) -> OnClickHandler:
        return OnClickHandler(body=self._flatten_statements(items))

    def on_rightclick(self, items) -> OnRightClickHandler:
        return OnRightClickHandler(body=self._flatten_statements(items))

    def on_inactive(self, items) -> OnInactiveHandler:
        return OnInactiveHandler(body=self._flatten_statements(items))

    def on_timer(self, items) -> OnTimerHandler:
        token = items.pop(0)
        interval = parse_int(token.value) if token.type == 'INT' else token.value
        return OnTimerHandler(interval=interval, body=self._flatten_statements(items))

    def on_message(self, items) -> OnMessageHandler:
        channel = items.pop(0)
        return OnMessageHandler(channel=channel, body=self._flatten_statements(items))

    def on_key(self, items) -> OnKeyHandler:
        """Build an On Key handler node."""
        key = None
        if items and isinstance(items[0], Token) and items[0].type in ('ESCAPED_STRING', 'INT'):
            token = items.pop(0)
            key = token.value[1:-1] if token.type == 'ESCAPED_STRING' else parse_int(token.value)
        body = self._flatten_statements(items)
        return OnKeyHandler(key=key, body=body)

    # === Control Flow ===

    def TYPE_NAME(self, token):
        """Type annotations without spaces: "[ Nodo ]" is "[Nodo]"."""
        text = str(token)
        if text.startswith("Ptr") and len(text.split()) == 2:       # Ptr Node (@amiga struct): one space
            return token.update(value=" ".join(text.split()))
        return token.update(value="".join(text.split()))

    def if_stmt(self, items) -> IfStmt:
        """Build an if statement node. "elif c ... " becomes an if inside the else."""
        condition = items[0]
        then_body = []
        else_body = []
        elifs = []

        # Collect then body (everything until elif/else clauses or end)
        for item in items[1:]:
            if isinstance(item, _ElifClause):
                elifs.append(item)
            elif isinstance(item, list):
                # This is the else clause body
                else_body = item
            elif item is not None and not isinstance(item, Token):
                then_body.append(item)

        for clause in reversed(elifs):
            else_body = [IfStmt(condition=clause.condition, then_body=clause.body, else_body=else_body)]
        return IfStmt(
            condition=condition,
            then_body=then_body,
            else_body=else_body
        )

    def elif_clause(self, items) -> "_ElifClause":
        """elif condition + body, folded into nested ifs by if_stmt."""
        return _ElifClause(items[0], self._flatten_statements(items[1:]))

    def else_clause(self, items) -> List:
        """Process else clause - return list of statements."""
        return self._flatten_statements(items)

    def while_stmt(self, items) -> WhileStmt:
        """Build a while statement node."""
        condition = items[0]
        body = []
        for item in items[1:]:
            if item is not None and not isinstance(item, Token):
                body.append(item)
        return WhileStmt(condition=condition, body=body)

    def for_stmt(self, items) -> ForRangeStmt:
        """Build a for statement node (legacy - range only)."""
        var_name = items[0].value if isinstance(items[0], Token) else str(items[0])
        start = items[1]
        end = items[2]
        body = self._flatten_statements(items[3:])
        return ForRangeStmt(variable=var_name, start=start, end=end, body=body)

    def for_range_stmt(self, items) -> ForRangeStmt:
        """Build a for-range statement: for i in (start..end)."""
        var_name = items[0].value if isinstance(items[0], Token) else str(items[0])
        # Filter out RANGE_OP token
        filtered = [i for i in items[1:] if not (isinstance(i, Token) and i.type == 'RANGE_OP')]
        start = filtered[0]
        end = filtered[1]
        rest = filtered[2:]
        step = None
        if rest and isinstance(rest[0], Token) and rest[0].type == 'STEP':
            step = rest[1]
            rest = rest[2:]
        body = self._flatten_statements(rest)
        return ForRangeStmt(variable=var_name, start=start, end=end, body=body, step=step,
                            location=self._get_location(items[0]))

    def for_each_stmt(self, items) -> ForEachStmt:
        """Build a for-each statement: for item in array."""
        var_name = items[0].value if isinstance(items[0], Token) else str(items[0])
        iterable = items[1]
        if isinstance(iterable, Token):
            iterable = VarRef(name=iterable.value)
        body = self._flatten_statements(items[2:])
        return ForEachStmt(variable=var_name, iterable=iterable, body=body)

    def range_expr(self, items):
        """Handle range expression - return start and end."""
        return items  # Will be unpacked by for_stmt

    # === Variables ===

    def var_decl(self, items) -> VarDecl:
        """Build a variable declaration node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        initial_value = items[1] if len(items) > 1 else None
        return VarDecl(name=name, initial_value=initial_value)

    def nil_literal(self, items) -> NilLiteral:
        return NilLiteral()

    def local_var_decl(self, items) -> VarDecl:
        """var name: Type (= value) inside a function or Main."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        var_type = items[1].value if isinstance(items[1], Token) else str(items[1])
        return VarDecl(name=name, var_type=var_type, initial_value=items[2] if len(items) > 2 else None,
                       location=self._get_location(items[0]))

    def var_assign(self, items) -> VarAssign:
        """Build a variable assignment node (also serves as declaration)."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        value = items[1]
        # Convert raw tokens to AST nodes if needed
        if isinstance(value, Token):
            if value.type in ('NUMBER', 'INT'):
                value = NumberLiteral(value=parse_int(value.value))
            elif value.type == 'ESCAPED_STRING':
                value = StringLiteral(value=value.value)
        return VarAssign(name=name, value=value)

    def var_ref(self, items) -> VarRef:
        """Build a variable reference node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        return VarRef(name=name)

    def expr_stmt(self, items):
        """Handle expression statement."""
        return items[0] if items else None

    # === Functions ===

    def function_def(self, items) -> str:
        """Build a function definition node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        params = []
        body = []
        return_type = None

        for item in items[1:]:
            if isinstance(item, list):
                # This is the param_list (list of FunctionParam or strings)
                if item and (isinstance(item[0], FunctionParam) or isinstance(item[0], str)):
                    params = item
                else:
                    # Body given as a list
                    body.extend(self._flatten_statements(item))
            elif isinstance(item, str) and item not in ('', None):
                # Return type
                return_type = item
            elif item is not None and not isinstance(item, Token) and item != "":
                # Individual statement (from minimal grammar)
                body.append(item)

        func = FunctionDef(name=name, params=params, body=body, return_type=return_type)
        self._functions.append(func)
        return ""

    def export_func(self, items) -> str:
        """@export func ...: the function just built, callable by its name from the C of @link."""
        self._functions[-1].exported = True
        return ""

    def param_list(self, items) -> List:
        """Process parameter list - returns FunctionParam or string."""
        result = []
        for item in items:
            if isinstance(item, FunctionParam):
                result.append(item)
            elif isinstance(item, Token):
                result.append(item.value)
            elif isinstance(item, str):
                result.append(item)
        return result

    def function_call(self, items) -> FunctionCall:
        """Build a function call node."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        arguments = items[1] if len(items) > 1 and isinstance(items[1], list) else []
        return FunctionCall(name=name, arguments=arguments)

    def arg_list(self, items) -> List:
        """Process argument list."""
        return list(items)

    def lambda_func(self, items) -> LambdaFunc:
        """Build a lambda/anonymous function node."""
        params = []
        rest = []

        for item in items:
            if isinstance(item, list) and item and isinstance(item[0], (FunctionParam, str)):
                params = item
            elif item is not None and not isinstance(item, Token) and item != "":
                rest.append(item)

        # Arrow form (fn(x) -> expr) yields exactly one expression;
        # block form (fn(x) ... end) yields zero or more statements.
        if len(rest) == 1 and not isinstance(rest[0], self._STATEMENT_NODES):
            return LambdaFunc(params=params, body=rest[0], is_expression=True)
        return LambdaFunc(params=params, body=rest, is_expression=False)

    def func_call_stmt(self, items) -> FunctionCall:
        """Handle function call as statement."""
        call = items[0] if items else None
        if isinstance(call, FunctionCall):
            call.is_statement = True
        return call

    def method_call_stmt(self, items) -> MethodCall:
        """Handle method call as statement (player.move(5, 0), n.hijos.push(x))."""
        names = [t.value if isinstance(t, Token) else str(t) for t in items if not isinstance(t, list)]
        args = next((t for t in items if isinstance(t, list)), [])
        obj = VarRef(name=names[0])
        for member in names[1:-1]:
            obj = (MemberAccess(object_name=obj.name, member=member) if isinstance(obj, VarRef)
                   else PropertyAccess(object=obj, property=member))
        return MethodCall(object=obj, method=names[-1], arguments=args)

    def indexed_method_call_stmt(self, items) -> MethodCall:
        """d["k"].push(x), l[0].a.mover(1): the object is read like any expression (D37)."""
        k = next(i for i, it in enumerate(items) if isinstance(it, list) and not self._is_args(items, i))
        names = [t.value if isinstance(t, Token) else str(t) for t in items[:k]]
        rest = items[k + 1:]
        args = rest[-1] if rest and isinstance(rest[-1], list) else []
        after = [t.value if isinstance(t, Token) else str(t) for t in rest if not isinstance(t, list)]
        obj = VarRef(name=names[0])
        for member in names[1:]:
            obj = (MemberAccess(object_name=obj.name, member=member) if isinstance(obj, VarRef)
                   else PropertyAccess(object=obj, property=member))
        for idx in items[k]:
            obj = ArrayAccess(array=obj, index=idx)
        for member in after[:-1]:
            obj = PropertyAccess(object=obj, property=member)
        return MethodCall(object=obj, method=after[-1], arguments=args)

    def call_method_call_stmt(self, items) -> MethodCall:
        """f(x).hijos.push(y), f(x).mover(1) as a statement: the object is read like any expression."""
        obj = items[0]
        names = [t.value for t in items[1:] if isinstance(t, Token)]
        args = items[-1] if isinstance(items[-1], list) else []
        for member in names[:-1]:
            obj = PropertyAccess(object=obj, property=member)
        return MethodCall(object=obj, method=names[-1], arguments=args)

    @staticmethod
    def _is_args(items, i) -> bool:
        """The argument list of a call is the last item; the index chain comes before it."""
        return i == len(items) - 1 and any(isinstance(it, list) for it in items[:i])

    def self_method_call_stmt(self, items) -> MethodCall:
        """self.metodo(...) or self.lista.push(x) as a statement."""
        names = [t.value if isinstance(t, Token) else str(t) for t in items if not isinstance(t, list)]
        args = next((t for t in items if isinstance(t, list)), [])
        obj = SelfRef()
        for member in names[:-1]:
            obj = PropertyAccess(object=obj, property=member)
        return MethodCall(object=obj, method=names[-1], arguments=args)

    # === Arrays ===

    def dict_literal(self, items) -> "DictLiteral":
        """{"clave": valor, ...}"""
        entries = [e for e in items if isinstance(e, tuple)]
        return DictLiteral(keys=[k for k, _ in entries], values=[v for _, v in entries])

    def dict_entry(self, items):
        return (items[0], items[1])

    def array_literal(self, items) -> ArrayLiteral:
        """Build an array literal node."""
        elements = list(items) if items else []
        return ArrayLiteral(elements=elements)

    def postfix_expr(self, items):
        """Build a postfix expression (handles array[i][j], obj.x.y, method calls, and slices)."""
        if len(items) == 1:
            return items[0]

        # First item is the base atom
        result = items[0]

        # Apply each postfix operation
        for op in items[1:]:
            if isinstance(op, tuple):
                op_type = op[0]
                if op_type == 'index':
                    result = ArrayAccess(array=result, index=op[1])
                elif op_type == 'slice':
                    result = ArraySlice(array=result, start=op[1], end=op[2])
                elif op_type == 'slice_from':
                    result = ArraySlice(array=result, start=op[1], end=None)
                elif op_type == 'slice_to':
                    result = ArraySlice(array=result, start=None, end=op[1])
                elif op_type == 'member':
                    # Convert to MemberAccess - need object_name as string
                    if isinstance(result, VarRef):
                        result = MemberAccess(object_name=result.name, member=op[1])
                    else:
                        # For chained access like arr[0].length, use PropertyAccess
                        result = PropertyAccess(object=result, property=op[1])
                elif op_type == 'method_call':
                    # Method call like player.move(5, 0)
                    result = MethodCall(object=result, method=op[1], arguments=op[2])
                elif op_type == 'call':
                    # Function call on result (e.g., for lambdas or function references)
                    if isinstance(result, VarRef):
                        # Variable being called as function
                        result = FunctionCall(name=result.name, arguments=op[1])
                    else:
                        # For now, treat as method call with empty method
                        result = MethodCall(object=result, method="__call__", arguments=op[1])

        return result

    def index_op(self, items):
        """Handle index operation [expr]."""
        return ('index', items[0])

    def slice_op(self, items):
        """Handle slice operation [start:end]."""
        return ('slice', items[0], items[1])

    def slice_from_op(self, items):
        """Handle slice operation [start:]."""
        return ('slice_from', items[0])

    def slice_to_op(self, items):
        """Handle slice operation [:end]."""
        return ('slice_to', items[0])

    def member_op(self, items):
        """Handle member operation .name."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        return ('member', name)

    def method_call_op(self, items):
        """Handle method call operation .name(args)."""
        name = items[0].value if isinstance(items[0], Token) else str(items[0])
        args = items[1] if len(items) > 1 and isinstance(items[1], list) else []
        return ('method_call', name, args)

    def call_op(self, items):
        """Handle function call operation (args)."""
        args = items[0] if items and isinstance(items[0], list) else []
        return ('call', args)

    def index_chain(self, items):
        """Build list of indices for array access."""
        return list(items)

    def array_assign(self, items):
        """Build an array assignment node (matrix[i][j] = value, h.reglas["k"] = value)."""
        names = [t.value if isinstance(t, Token) else str(t) for t in items[:-2]]
        result = VarRef(name=names[0])
        for member in names[1:]:
            result = (MemberAccess(object_name=result.name, member=member) if isinstance(result, VarRef)
                      else PropertyAccess(object=result, property=member))
        return self._index_assign(result, items[-2], items[-1])

    def self_array_assign(self, items):
        """self.lista[i] = value"""
        names = [t.value if isinstance(t, Token) else str(t) for t in items[:-2]]
        result = SelfRef()
        for member in names:
            result = PropertyAccess(object=result, property=member)
        return self._index_assign(result, items[-2], items[-1])

    @staticmethod
    def _index_assign(target, indices, value):
        # Build nested ArrayAccess for the target; ArrayAssign with the innermost index
        for idx in indices[:-1]:
            target = ArrayAccess(array=target, index=idx)
        return ArrayAssign(array=target, index=indices[-1], value=value)

    def member_assign(self, items) -> MemberAssign:
        """Build a member assignment node (player.x = 10, a.b.c = 10)."""
        names = [i.value if isinstance(i, Token) else str(i) for i in items[:-1]]
        return self._member_assign_chain(VarRef(name=names[0]), names[0], names[1:], items[-1],
                                         self._get_location(items[0]))

    def indexed_member_assign(self, items) -> MemberAssign:
        """l[0].x = 5, a.b[i].c.d = 5: the owner of the last field is read like any expression (D4c)."""
        k = next(i for i, it in enumerate(items) if isinstance(it, list))
        names = [t.value if isinstance(t, Token) else str(t) for t in items[:k]]
        after = [t.value if isinstance(t, Token) else str(t) for t in items[k + 1:-1]]
        target = VarRef(name=names[0])
        for member in names[1:]:
            target = (MemberAccess(object_name=target.name, member=member) if isinstance(target, VarRef)
                      else PropertyAccess(object=target, property=member))
        for idx in items[k]:
            target = ArrayAccess(array=target, index=idx)
        for member in after[:-1]:
            target = PropertyAccess(object=target, property=member)
        return MemberAssign(object_name=names[0], member=after[-1], value=items[-1],
                            location=self._get_location(items[0]), target=target)

    def call_member_assign(self, items) -> MemberAssign:
        """f().x = 5, f(a).b.c = 5: the owner of the last field is the call's result, read like any expression
        (lo pidió Forja). object_name is the function's: there is no variable at the root."""
        call = items[0]
        names = [t.value if isinstance(t, Token) else str(t) for t in items[1:-1]]
        target = call
        for member in names[:-1]:
            target = PropertyAccess(object=target, property=member)
        return MemberAssign(object_name=call.name, member=names[-1], value=items[-1],
                            location=self._get_location(items[1]), target=target)

    def self_member_assign(self, items) -> MemberAssign:
        """Build a self member assignment node (self.x = 10, self.a.b = 10)."""
        names = [i.value if isinstance(i, Token) else str(i) for i in items[:-1]]
        return self._member_assign_chain(SelfRef(), "self", names, items[-1],
                                         self._get_location(items[0]))

    def _member_assign_chain(self, root, root_name, members, value, location) -> MemberAssign:
        """root.m1.m2...mn = value: the owner of mn is built like a read of root.m1...m(n-1)."""
        target = None
        if len(members) > 1:
            target = root
            for name in members[:-1]:
                if isinstance(target, VarRef):
                    target = MemberAccess(object_name=target.name, member=name)
                else:
                    target = PropertyAccess(object=target, property=name)
        return MemberAssign(object_name=root_name, member=members[-1], value=value,
                            location=location, target=target)

    # === Expressions ===

    def or_expr(self, items):
        """Build OR expression."""
        return self._build_binary_chain(items, "or")

    def and_expr(self, items):
        """Build AND expression."""
        return self._build_binary_chain(items, "and")

    def compare_expr(self, items):
        """Build comparison expression: a < b, or a chain a < b <= c that is a < b and b <= c
        (as in Python; lo pidió David Martínez). The middle values are written twice, so they cannot
        call anything: a call would run twice."""
        if len(items) == 1:
            return items[0]
        # items = [left, COMP_OP, right, COMP_OP, right...]
        parts = []
        for i in range(1, len(items), 2):
            op = items[i].value if isinstance(items[i], Token) else str(items[i])
            left = items[i - 1]
            if i > 1:
                if not self._chain_safe(left):
                    raise ValueError("in a chain of comparisons (a < b < c) the middle value cannot call a "
                                     "function: put it in a variable first, or write x in (a..b)")
                left = copy.deepcopy(left)
            parts.append(BinaryOp(left=left, operator=op, right=items[i + 1]))
        result = parts[0]
        for part in parts[1:]:
            result = BinaryOp(left=result, operator="and", right=part)
        return result

    def _chain_safe(self, node) -> bool:
        """Can this value be written twice (a variable, a literal, a field, an element, arithmetic of those)?"""
        if isinstance(node, (VarRef, NumberLiteral, StringLiteral, FloatLiteral, BoolLiteral, NilLiteral,
                             SelfRef, MemberAccess)):
            return True
        if isinstance(node, PropertyAccess):
            return self._chain_safe(node.object)
        if isinstance(node, ArrayAccess):
            return node.default is None and self._chain_safe(node.array) and self._chain_safe(node.index)
        if isinstance(node, UnaryOp):
            return self._chain_safe(node.operand)
        if isinstance(node, BinaryOp):
            return self._chain_safe(node.left) and self._chain_safe(node.right)
        return False

    def in_range(self, items):
        """The (a..b step s) of x in (a..b step s): kept as a tuple for in_expr."""
        parts = [i for i in items if not (isinstance(i, Token) and i.type in ("RANGE_OP", "STEP"))]
        return ("range", parts[0], parts[1], parts[2] if len(parts) > 2 else None)

    def in_expr(self, items):
        """x in (a..b), x in lista, x in texto, x in diccionario (lo pidió David Martínez)."""
        value, target = items[0], items[1]
        location = getattr(value, "location", None)
        if isinstance(target, tuple) and target and target[0] == "range":
            return InRangeExpr(value=value, start=target[1], end=target[2], step=target[3], location=location)
        return InExpr(value=value, container=target, location=location)

    def not_in_expr(self, items):
        """x not in c: not (x in c)."""
        return UnaryOp(operator="not", operand=self.in_expr(items))

    def not_op(self, items) -> UnaryOp:
        """Build NOT expression."""
        return UnaryOp(operator="not", operand=items[0])

    def not_expr(self, items) -> UnaryOp:
        """Build NOT expression (alias)."""
        return UnaryOp(operator="not", operand=items[0])

    def comparison(self, items):
        """Build comparison expression."""
        if len(items) == 1:
            return items[0]
        # Handle chained comparisons
        result = items[0]
        i = 1
        while i < len(items):
            op = items[i]
            right = items[i + 1]
            result = BinaryOp(left=result, operator=op, right=right)
            i += 2
        return result

    def eq(self, items): return "=="
    def neq(self, items): return "!="
    def lt(self, items): return "<"
    def gt(self, items): return ">"
    def lte(self, items): return "<="
    def gte(self, items): return ">="

    def bor_expr(self, items):
        """a | b (bits)."""
        return self._build_binary_chain_with_ops(items)

    def bxor_expr(self, items):
        """a ^ b (bits)."""
        return self._build_binary_chain_with_ops(items)

    def band_expr(self, items):
        """a & b (bits)."""
        return self._build_binary_chain_with_ops(items)

    def shift_expr(self, items):
        """a << b, a >> b."""
        return self._build_binary_chain_with_ops(items)

    def bnot_expr(self, items) -> UnaryOp:
        """~a (bits)."""
        return UnaryOp(operator="~", operand=items[0])

    def add_expr(self, items):
        """Build addition/subtraction expression."""
        if len(items) == 1:
            return items[0]
        return self._build_binary_chain_with_ops(items)

    def mul_expr(self, items):
        """Build multiplication/division expression."""
        if len(items) == 1:
            return items[0]
        return self._build_binary_chain_with_ops(items)

    def neg(self, items) -> UnaryOp:
        """Build negation expression."""
        return UnaryOp(operator="-", operand=items[0])

    def neg_expr(self, items) -> UnaryOp:
        """Build negation expression (alias)."""
        return UnaryOp(operator="-", operand=items[0])

    def _build_binary_chain(self, items, default_op):
        """Build a chain of binary operations with a default operator."""
        if len(items) == 1:
            return items[0]

        result = items[0]
        i = 1
        while i < len(items):
            if isinstance(items[i], str):
                op = items[i]
                right = items[i + 1]
                i += 2
            else:
                op = default_op
                right = items[i]
                i += 1
            result = BinaryOp(left=result, operator=op, right=right)
        return result

    def _build_binary_chain_with_ops(self, items):
        """Build a chain of binary operations where operators are in the items."""
        if len(items) == 1:
            return items[0]

        result = items[0]
        i = 1
        while i < len(items):
            op_token = items[i]
            op = op_token.value if isinstance(op_token, Token) else str(op_token)
            right = items[i + 1]
            result = BinaryOp(left=result, operator=op, right=right)
            i += 2
        return result

    # === Literals ===

    def string_literal(self, items):
        """Build a string literal node, handling interpolation."""
        value = items[0].value if isinstance(items[0], Token) else str(items[0])

        # Check for interpolation: "Hello #{name}!"
        if '#{' in value and '}' in value:
            token = items[0] if isinstance(items[0], Token) else None
            return self._parse_interpolated_string(value, token)

        return StringLiteral(value=value)

    def _parse_interpolated_string(self, value: str, token=None):
        """Parse "a #{expr} b" into "a " + (expr) + " b": each #{...} holds any expression
        (a name, a call, a + 1, v.length...). The chain starts with a string, so "#{n}" and
        "#{a}#{b}" give text, not numbers."""
        content = value[1:-1] if value.startswith('"') and value.endswith('"') else value
        parts = []
        text_start = 0
        i = 0
        while True:
            start = content.find("#{", i)
            if start < 0:
                break
            # the matching }: expressions may hold braces of their own ({...} literals)
            depth, end = 0, start + 2
            while end < len(content):
                if content[end] == "{":
                    depth += 1
                elif content[end] == "}":
                    if depth == 0:
                        break
                    depth -= 1
                end += 1
            if end >= len(content):     # no closing brace: plain text
                break
            expr_text = content[start + 2:end].strip()
            if not expr_text:           # "#{}": plain text
                i = end + 1
                continue
            if start > text_start:
                parts.append(StringLiteral(value=f'"{content[text_start:start]}"'))
            expr = _interpolated_expression(expr_text)
            if token is not None and getattr(token, "line", None):
                # its own parser has no places: the expression's, in the line of the string
                _locate(expr, SourceLocation(line=token.line, column=token.column + 1 + start + 2,
                                             filename=self._filename))
            parts.append(expr)
            text_start = i = end + 1
        if not parts:
            return StringLiteral(value=value)
        if text_start < len(content):
            parts.append(StringLiteral(value=f'"{content[text_start:]}"'))
        if not isinstance(parts[0], StringLiteral):
            parts.insert(0, StringLiteral(value='""'))
        result = parts[0]
        for part in parts[1:]:
            result = BinaryOp(left=result, operator="+", right=part)
        return result

    def number_literal(self, items) -> NumberLiteral:
        """Build a number literal node."""
        value = items[0].value if isinstance(items[0], Token) else str(items[0])
        return NumberLiteral(value=parse_int(value))

    def true_lit(self, items) -> BoolLiteral:
        """Build a true literal node."""
        return BoolLiteral(value=True)

    def false_lit(self, items) -> BoolLiteral:
        """Build a false literal node."""
        return BoolLiteral(value=False)

    def true_literal(self, items) -> BoolLiteral:
        """Build a true literal node (alias)."""
        return BoolLiteral(value=True)

    def false_literal(self, items) -> BoolLiteral:
        """Build a false literal node (alias)."""
        return BoolLiteral(value=False)

    # Value handlers (for window properties)
    def string_value(self, items) -> StringLiteral:
        """Handle string value."""
        value = items[0].value if isinstance(items[0], Token) else str(items[0])
        return StringLiteral(value=value)

    def number_value(self, items) -> NumberLiteral:
        """Handle number value."""
        value = items[0].value if isinstance(items[0], Token) else str(items[0])
        return NumberLiteral(value=parse_int(value))

    def bool_true(self, items) -> BoolLiteral:
        """Handle true value."""
        return BoolLiteral(value=True)

    def bool_false(self, items) -> BoolLiteral:
        """Handle false value."""
        return BoolLiteral(value=False)

    def value(self, items):
        """Handle generic value (legacy grammar)."""
        if isinstance(items[0], Token):
            if items[0].type == 'ESCAPED_STRING':
                return StringLiteral(value=items[0].value)
            elif items[0].type in ('NUMBER', 'INT'):
                return NumberLiteral(value=parse_int(items[0].value))
        return items[0]

    # === Comments ===

    def comment_line(self, items) -> Comment:
        """Build a comment node."""
        text = items[0].value if isinstance(items[0], Token) else str(items[0])
        return Comment(text=text)

    # === Helpers ===

    def _flatten_statements(self, items) -> List:
        """Flatten and filter a list of statements."""
        result = []
        for item in items:
            if item is None or item == "":
                continue
            if isinstance(item, list):
                result.extend(self._flatten_statements(item))
            elif isinstance(item, Token):
                continue  # Skip tokens
            elif isinstance(item, str) and not item.strip():
                continue  # Skip empty strings
            else:
                result.append(item)
        return result


# Alias for backward compatibility
DashCodeGenerator = DashASTBuilder


_expression_parser = None


def _locate(node, location):
    """This place for the node and everything under it that has none."""
    from dataclasses import fields, is_dataclass
    if isinstance(node, list):
        for item in node:
            _locate(item, location)
        return
    if not is_dataclass(node) or isinstance(node, SourceLocation):
        return
    if hasattr(node, "location") and getattr(node, "location", None) is None:
        node.location = location
    for f in fields(node):
        value = getattr(node, f.name, None)
        if isinstance(value, list) or (is_dataclass(value) and not isinstance(value, type)):
            _locate(value, location)


def _interpolated_expression(text: str):
    """The AST of the expression inside a #{...}: a plain name directly, anything else
    through the grammar's expression rule (its parser is built the first time)."""
    global _expression_parser
    import re
    if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", text):
        return VarRef(name=text)
    if _expression_parser is None:
        from lark import Lark
        from compiler.grammar import dash_grammar_minimal
        _expression_parser = Lark(dash_grammar_minimal, parser="lalr", start="expression")
    try:
        tree = _expression_parser.parse(text.replace('\\"', '"'))
    except Exception as e:
        raise ValueError(f"bad expression in #{{{text}}}: {str(e).splitlines()[0]}")
    return DashASTBuilder().transform(tree)
