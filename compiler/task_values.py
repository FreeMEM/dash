"""Tasks of values (docs/TAREAS_DISEÑO.md, T2), before the analysis: what a task gives back has the type its function
returns.

A task whose function takes or gives a text, a list, a dictionary or a struct (a "task of values") is started by
codegen through a bridge that copies its argument and its result between heaps (MSG_RUNTIME). Here, every
task_result(t) of such a task becomes a call to a @native of its own with that type, _dash_tr_<n>(t), so that the
analysis and codegen know it like any other call: s = task_result(t) is a String, l = task_result(t) a [Int]...

t is known when it is a variable (or a parameter) given a task_start(f, ...) of a task of values in the same
function, or declared Task[R] (var t: Task[String], func f(t: Task[Punto])). Task[R] is an Int for everything else:
the annotation becomes Int here, so the code of before (a task kept in an Int) compiles as it did."""
import re
from typing import Dict, List, Optional

from compiler.ast_nodes import (ASTNode, FunctionCall, FunctionDef, FunctionParam, LambdaFunc, NativeFunc, Program,
                                VarAssign, VarDecl, VarRef)

# a value that travels as it is: no message, no bridge (Float: its bits; a Pointer, a Func: their address)
PLAIN = {None, "", "Int", "Bool", "Float", "Fixed", "Pointer", "Func"}
_TASK = re.compile(r"^\s*Task\s*\[\s*(.*?)\s*\]\s*$")


def task_type(type_name: Optional[str]) -> Optional[str]:
    """R of "Task[R]", or None."""
    m = _TASK.match(type_name or "")
    return m.group(1) if m else None


def is_plain(type_name: Optional[str], enums=()) -> bool:
    """A type whose values travel as they are (an Int, an enum...)."""
    return type_name in PLAIN or type_name in enums


def bridged(func: Optional[FunctionDef], enums=()) -> bool:
    """A function of Dash that a task runs through a bridge: its parameter or its result is not plain."""
    if not isinstance(func, FunctionDef):
        return False
    params = [p.param_type if isinstance(p, FunctionParam) else None for p in func.params]
    return any(not is_plain(t, enums) for t in params) or not is_plain(func.return_type, enums)


def forbidden(func: FunctionDef, program: Program) -> Optional[tuple]:
    """What a task of values cannot do (docs/TAREAS_DISEÑO.md, "Qué no puede hacer una tarea"), in func or in what it
    calls: use a global variable (they are the main task's; a const, yes), the interface (windows, their EventLoop)
    or a builtin not checked for tasks (amiga_builtins.TASK_SAFE). (why, where) or None."""
    from compiler.amiga_builtins import TASK_SAFE, is_builtin
    from compiler.ast_nodes import (EventLoop, OnCloseHandler, WindowClose, WindowOpen)
    globals_ = {g.name for g in program.global_vars}
    funcs = {f.name: f for f in program.functions}
    seen = set()
    todo = [func]
    while todo:
        f = todo.pop()
        if f.name in seen:
            continue
        seen.add(f.name)
        local = {p.name for p in f.params if isinstance(p, FunctionParam)}
        for stmt in f.body:
            for node in _walk(stmt):
                if isinstance(node, VarDecl):
                    local.add(node.name)
        for stmt in f.body:
            for node in _walk(stmt):
                where = getattr(node, "location", None)
                if isinstance(node, (VarRef, VarAssign)) and node.name in globals_ and node.name not in local:
                    return f"usar la variable global {node.name} (es de la tarea principal: que le llegue por su argumento)", where
                if isinstance(node, (EventLoop, WindowOpen, WindowClose, OnCloseHandler)):
                    return "usar ventanas ni su EventLoop (solo la tarea principal)", where
                if isinstance(node, FunctionCall) and node.name in funcs:
                    todo.append(funcs[node.name])
                elif (isinstance(node, FunctionCall) and node.name not in local and is_builtin(node.name)
                      and node.name not in TASK_SAFE):
                    return f"usar {node.name} (aún no está revisado para tareas: docs/TAREAS_DISEÑO.md)", where
                if isinstance(node, VarRef) and node.name in funcs and node.name not in local:
                    todo.append(funcs[node.name])     # (a function as a value: it may be called)
    return None


def _children(node):
    """(container, key, child) of every ASTNode under node (lists too)."""
    for key, value in vars(node).items():
        if isinstance(value, ASTNode):
            yield node, key, value
        elif isinstance(value, list):
            for i, item in enumerate(value):
                if isinstance(item, ASTNode):
                    yield value, i, item


def _walk(node):
    yield node
    for _, _, child in _children(node):
        yield from _walk(child)


def _started(value, funcs: Dict[str, FunctionDef], enums) -> Optional[str]:
    """The R of a task_start(f, ...) of a task of values ("Int" when f gives nothing), or None."""
    if (isinstance(value, FunctionCall) and value.name in ("task_start", "task_start_with") and value.arguments
            and isinstance(value.arguments[0], VarRef)):
        func = funcs.get(value.arguments[0].name)
        if bridged(func, enums):
            return func.return_type or "Int"
    return None


def rewrite(program: Program) -> None:
    funcs = {f.name: f for f in program.functions}
    enums = {e.name for e in program.enums}
    natives: Dict[str, str] = {}               # R -> name of its _dash_tr_

    def plain_annotation(type_name):
        return "Int" if task_type(type_name) is not None else type_name

    def result_call(r: str, arg: ASTNode) -> FunctionCall:
        name = natives.get(r)
        if name is None:
            name = natives[r] = f"_dash_tr_{len(natives)}"
            program.native_funcs.append(NativeFunc(
                name=name, params=[FunctionParam(name="task", param_type="Int")], return_type=r,
                c_code="    return (void *)_dash_task_result_v(task);" if not is_plain(r, enums)
                else "    return (LONG)_dash_task_result_v(task);"))
        return FunctionCall(name=name, arguments=[arg], location=getattr(arg, "location", None))

    def scope(params, body) -> None:
        """One function (or Main, a method, a lambda): its task variables, then its task_result."""
        known: Dict[str, str] = {}
        for p in params:
            if isinstance(p, FunctionParam) and task_type(p.param_type) is not None:
                known[p.name] = task_type(p.param_type)
                p.param_type = "Int"
        for stmt in body if isinstance(body, list) else [body]:
            for node in _walk(stmt):
                if isinstance(node, VarDecl):
                    if task_type(node.var_type) is not None:
                        known[node.name] = task_type(node.var_type)
                        node.var_type = "Int"
                    elif node.var_type is None and _started(node.initial_value, funcs, enums):
                        known[node.name] = _started(node.initial_value, funcs, enums)
                elif isinstance(node, VarAssign) and _started(node.value, funcs, enums):
                    known[node.name] = _started(node.value, funcs, enums)
        if not known:
            return

        def fix(node):
            for container, key, child in list(_children(node)):
                if isinstance(child, (FunctionDef, LambdaFunc)):
                    continue                  # (their own scope)
                fix(child)
                if (isinstance(child, FunctionCall) and child.name == "task_result" and len(child.arguments) == 1
                        and isinstance(child.arguments[0], VarRef) and child.arguments[0].name in known):
                    new = result_call(known[child.arguments[0].name], child.arguments[0])
                    new.is_statement = child.is_statement
                    if isinstance(container, list):
                        container[key] = new
                    else:
                        setattr(container, key, new)

        for stmt in body if isinstance(body, list) else [body]:
            holder = [stmt]
            fix(_Holder(holder))
            if isinstance(body, list):
                body[body.index(stmt)] = holder[0]

    for func in program.functions:
        func.return_type = plain_annotation(func.return_type)
        scope(func.params, func.body)
    for struct in program.structs:
        for f in struct.fields:
            f.field_type = plain_annotation(f.field_type)
        for m in struct.methods:
            m.return_type = plain_annotation(m.return_type)
            scope(m.params, m.body)
    for g in program.global_vars:
        g.var_type = plain_annotation(g.var_type)
    if program.main is not None:
        scope([], program.main.body)
    for node in list(_walk(program)):
        if isinstance(node, LambdaFunc):
            scope(node.params, node.body)


class _Holder(ASTNode):
    """A list of one statement, walked like a node (fix replaces the statement itself if it is a task_result)."""

    def __init__(self, items: List[ASTNode]):
        self.items = items
