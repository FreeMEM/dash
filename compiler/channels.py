"""Channels (docs/TAREAS_DISEÑO.md, T3), before the analysis: Channel[T] is an Int for everything else (as Task[R]),
and what is done with a channel becomes a call to a @native of its own, with the types of T, so that the analysis and
codegen know it like any other call:

    channel(T), channel(T, n)  ->  _dash_ch_new_<k>(n)                    (k: how a T travels, _DASH_MSG_*)
    c.send(v)                  ->  _dash_ch_send_<i>(c, v) -> Bool        (v: a T)
    c.receive()                ->  _dash_ch_recv_<i>(c, 1) -> T
    c.try_receive()            ->  _dash_ch_recv_<i>(c, 0) -> T
    c.pending(), c.close(), c.closed(), c.signal()  ->  _dash_ch_pending(c)...
    for m in c ... end         ->  while _dash_ch_next(c)  m = _dash_ch_got_<i>(c) ... end

T is known for a channel that is a variable or a parameter declared Channel[T] or given a channel(T) (or another
channel), a field of a struct declared Channel[T] (s.c, with s of a known struct: a parameter, a variable given
S(...), self), or what a function declared -> Channel[T] gives."""
import re
from typing import Dict, Optional

from compiler.ast_nodes import (ArrayLiteral, ASTNode, DictLiteral, ForEachStmt, FunctionCall, FunctionDef,
                                FunctionParam, LambdaFunc, MemberAccess, MethodCall, NativeFunc, OnMessageHandler,
                                Program,
                                PropertyAccess, SelfRef, VarAssign, VarDecl, VarRef, WhileStmt)
from compiler.task_values import _children, _walk, is_plain

_CHANNEL = re.compile(r"^\s*Channel\s*\[\s*(.*?)\s*\]\s*$")
METHODS = {"send": 1, "receive": 0, "try_receive": 0, "pending": 0, "close": 0, "closed": 0, "signal": 0}


def channel_type(type_name: Optional[str]) -> Optional[str]:
    """T of "Channel[T]", or None."""
    m = _CHANNEL.match(type_name or "")
    return m.group(1) if m else None


def type_of_expr(node: ASTNode) -> Optional[str]:
    """The type written as the argument of channel(T): Pedido, String, [Int], {String: Punto}."""
    if isinstance(node, VarRef):
        return node.name
    if isinstance(node, ArrayLiteral) and len(node.elements) == 1:
        inner = type_of_expr(node.elements[0])
        return f"[{inner}]" if inner else None
    if isinstance(node, DictLiteral) and len(node.keys) == 1:
        k, v = type_of_expr(node.keys[0]), type_of_expr(node.values[0])
        return f"{{{k}: {v}}}" if k and v else None
    return None


def rewrite(program: Program) -> None:
    enums = {e.name for e in program.enums}
    structs = {s.name: {f.name: f.field_type for f in s.fields} for s in program.structs}
    funcs = {f.name: f for f in program.functions}
    rets = {f.name: f.return_type for f in program.functions}
    natives: Dict[tuple, str] = {}

    def kind(t: str) -> str:
        if t == "Double":
            raise ValueError("channel: un Double todavía no viaja solo por un canal; dentro de un struct, sí")
        if is_plain(t, enums):
            return "_DASH_MSG_VAL"
        return "_DASH_MSG_STR" if t == "String" else "_DASH_MSG_OBJ"

    def native(key: tuple, params, ret, code) -> str:
        name = natives.get(key)
        if name is None:
            name = natives[key] = f"_dash_ch_{key[0]}_{len(natives)}"
            program.native_funcs.append(NativeFunc(
                name=name, params=[FunctionParam(name=n, param_type=t) for n, t in params], return_type=ret,
                c_code=code, borrows=True))           # (send copies v: it keeps nothing)
        return name

    def call(name, args, like) -> FunctionCall:
        new = FunctionCall(name=name, arguments=args, location=getattr(like, "location", None))
        new.is_statement = getattr(like, "is_statement", False)
        return new

    def to_p(t: str, v: str) -> str:
        """v, a T, as a _DashP"""
        if t == "Float":
            return f"({{ union {{ float f; LONG l; }} u; u.f = {v}; (_DashP)u.l; }})"
        return f"(_DashP)({v})"

    def from_p(t: str, v: str) -> str:
        """v, a _DashP, as a T (the return of a @native: a pointer or a LONG)"""
        if t == "Float":
            return f"({{ union {{ float f; LONG l; }} u; u.l = (LONG){v}; u.f; }})"
        return f"(void *){v}" if not is_plain(t, enums) else f"(LONG){v}"

    def method(t: str, m: str, c: ASTNode, args, like) -> FunctionCall:
        if m == "send":
            name = native(("send", t), [("c", "Int"), ("v", t)], "Bool",
                          f"    return _dash_chan_send(c, {to_p(t, 'v')});")
            return call(name, [c] + args, like)
        if m in ("receive", "try_receive"):
            name = native(("recv", t), [("c", "Int"), ("wait", "Int")], t,
                          f"    return {from_p(t, '_dash_chan_receive(c, wait)')};")
            return call(name, [c, _int(1 if m == "receive" else 0, like)], like)
        ret = {"pending": "Int", "closed": "Bool", "signal": "Int", "close": None}[m]
        name = native((m, ""), [("c", "Int")], ret,
                      f"    {'return ' if ret else ''}_dash_chan_{m}(c);")
        return call(name, [c], like)

    def scope(params, body, owner: Optional[str]) -> None:
        chans: Dict[str, str] = {}
        kinds: Dict[str, str] = {}                 # variable -> its struct

        def struct_of(e) -> Optional[str]:
            if isinstance(e, SelfRef):
                return owner
            if isinstance(e, VarRef):
                return kinds.get(e.name)
            if isinstance(e, FunctionCall):
                if e.name in structs:
                    return e.name
                r = rets.get(e.name)
                return r if r in structs else None
            if isinstance(e, MemberAccess):
                s = owner if e.object_name == "self" else kinds.get(e.object_name)
                t = structs.get(s, {}).get(e.member)
                return t if t in structs else None
            if isinstance(e, PropertyAccess):
                t = structs.get(struct_of(e.object), {}).get(e.property)
                return t if t in structs else None
            return None

        def chan_of(e) -> Optional[str]:
            if isinstance(e, FunctionCall) and e.name == "channel" and e.arguments:
                return type_of_expr(e.arguments[0])
            if isinstance(e, FunctionCall):
                return channel_type(rets.get(e.name))
            if isinstance(e, VarRef):
                return chans.get(e.name)
            if isinstance(e, MemberAccess):
                s = owner if e.object_name == "self" else kinds.get(e.object_name)
                return channel_type(structs.get(s, {}).get(e.member))
            if isinstance(e, PropertyAccess):
                return channel_type(structs.get(struct_of(e.object), {}).get(e.property))
            return None

        for p in params:
            if isinstance(p, FunctionParam):
                if channel_type(p.param_type) is not None:
                    chans[p.name] = channel_type(p.param_type)
                    p.param_type = "Int"
                elif p.param_type in structs:
                    kinds[p.name] = p.param_type
        for stmt in body:
            for node in _walk(stmt):
                if isinstance(node, VarDecl):
                    if channel_type(node.var_type) is not None:
                        chans[node.name] = channel_type(node.var_type)
                        node.var_type = "Int"
                    elif node.var_type in structs:
                        kinds[node.name] = node.var_type
                    elif node.var_type is None and node.initial_value is not None:
                        if chan_of(node.initial_value):
                            chans[node.name] = chan_of(node.initial_value)
                        elif struct_of(node.initial_value):
                            kinds[node.name] = struct_of(node.initial_value)
                elif isinstance(node, VarAssign):
                    if chan_of(node.value):
                        chans[node.name] = chan_of(node.value)
                    elif struct_of(node.value):
                        kinds[node.name] = struct_of(node.value)

        def fix(node):
            for container, key, child in list(_children(node)):
                if isinstance(child, (FunctionDef, LambdaFunc)):
                    continue                       # (their own scope)
                fix(child)
                new = None
                if isinstance(child, FunctionCall) and child.name == "channel":
                    t = type_of_expr(child.arguments[0]) if child.arguments else None
                    if t is None or len(child.arguments) > 2:
                        raise ValueError(f"{child.location}: channel(T) o channel(T, n): T es un tipo "
                                         "(Int, String, Punto, [Int]...)")
                    k = kind(t)
                    name = native(("new", k), [("cap", "Int")], "Int", f"    return _dash_chan_new({k}, cap);")
                    new = call(name, child.arguments[1:] or [_int(0, child)], child)
                elif isinstance(child, MethodCall) and child.method in METHODS and chan_of(child.object):
                    if len(child.arguments) != METHODS[child.method]:
                        raise ValueError(f"{child.location}: {child.method}() de un canal lleva "
                                         f"{METHODS[child.method]} argumento(s)")
                    new = method(chan_of(child.object), child.method, child.object, child.arguments, child)
                elif isinstance(child, OnMessageHandler) and chan_of(child.channel):
                    # On Message c: what the EventLoop waits for, and whether there is something
                    t = chan_of(child.channel)
                    child.signal = method(t, "signal", child.channel, [], child)
                    child.pending = method(t, "pending", child.channel, [], child)
                elif isinstance(child, ForEachStmt) and chan_of(child.iterable):
                    t = chan_of(child.iterable)
                    nxt = native(("next", ""), [("c", "Int")], "Bool", "    return _dash_chan_next(c);")
                    got = native(("got", t), [("c", "Int")], t, f"    return {from_p(t, '_dash_chan_got(c)')};")
                    first = VarAssign(name=child.variable, value=call(got, [child.iterable], child),
                                      location=child.location)
                    new = WhileStmt(condition=call(nxt, [child.iterable], child), body=[first] + child.body,
                                    location=child.location)
                if new is not None:
                    if isinstance(container, list):
                        container[key] = new
                    else:
                        setattr(container, key, new)

        holder = _Holder(body)
        fix(holder)

    for func in program.functions:
        scope(func.params, func.body, None)
        if channel_type(func.return_type) is not None:
            func.return_type = "Int"
    for struct in program.structs:
        for m in struct.methods:
            scope(m.params, m.body, struct.name)
            if channel_type(m.return_type) is not None:
                m.return_type = "Int"
        for f in struct.fields:
            if channel_type(f.field_type) is not None:
                f.field_type = "Int"
    for g in program.global_vars:
        if channel_type(g.var_type) is not None:
            g.var_type = "Int"
    if program.main is not None:
        scope([], program.main.body, None)
    for node in list(_walk(program)):
        if isinstance(node, LambdaFunc):
            scope(node.params, node.body if isinstance(node.body, list) else [node.body], None)


def _int(n: int, like) -> ASTNode:
    from compiler.ast_nodes import NumberLiteral
    return NumberLiteral(value=n, location=getattr(like, "location", None))


class _Holder(ASTNode):
    def __init__(self, items):
        self.items = items
