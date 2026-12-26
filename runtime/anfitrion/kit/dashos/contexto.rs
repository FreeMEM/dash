//! El menú del botón derecho (`mui_set_context_menu`) en el escritorio. kit-c no tiene menús contextuales, pero el kit
//! sí sabe llevar y pintar un menú (`kit::menus`): aquí se abre uno solo, con su título fuera de la vista, para que
//! caiga donde se pulsó. `kit_ventanas.c` le da el ratón y el teclado de su ventana mientras está abierto y enseña lo
//! que pinta encima de ella; el programa da las opciones (`_dash_ctx_*`, en el runtime de MUI de `compiler/codegen.py`).

use alloc::string::String;
use core::cell::UnsafeCell;
use core::ffi::{CStr, c_char};

use kit::lienzo::{Lienzo, Rect};
use kit::menus::{Cosa, Datos, Entrada, FILA, Marca, Menu, Menus, Resultado, Sub, texto_limpio};
use kit::tema::Tema;
use kit::texto::Fuente;
use wayland::menus::{MAX_ATAJO, MAX_COSAS, MAX_SUB, MAX_TITULO};

use crate::Global;

/// Lo que se aparta del borde de la ventana, como los menús del kit.
const MARGEN: i32 = 8;

struct Contexto {
    regular: Fuente,
    medium: Fuente,
    tema: Tema,
    /// El que se está llenando.
    menu: Menu,
    abierto: Option<Menus>,
}

static CONTEXTO: Global<Contexto> = Global(UnsafeCell::new(None));

fn ctx() -> &'static mut Contexto {
    // SAFETY: un solo hilo, el del programa (como el resto de este crate), y ninguna función guarda la referencia.
    unsafe {
        (*CONTEXTO.0.get()).get_or_insert_with(|| Contexto {
            regular: Fuente::regular(),
            medium: Fuente::medium(),
            tema: Tema::CLARO,
            menu: vacio(),
            abierto: None,
        })
    }
}

fn vacio() -> Menu {
    Menu { titulo: String::from("?"), activo: true, cosas: alloc::vec::Vec::new() }
}

/// Un texto del programa: UTF-8 o, si no lo es, Latin-1.
unsafe fn texto(p: *const c_char, max: usize) -> String {
    if p.is_null() {
        return String::new();
    }
    // SAFETY: quien llama da un texto de C.
    let b = unsafe { CStr::from_ptr(p) }.to_bytes();
    match core::str::from_utf8(b) {
        Ok(t) => texto_limpio(t, max),
        Err(_) => texto_limpio(&b.iter().map(|&c| c as char).collect::<String>(), max),
    }
}

/// El título de una cosa, sin el subrayado que marca la tecla de MUI ("_Copiar"), como en los menús de la ventana.
unsafe fn titulo(p: *const c_char) -> String {
    // SAFETY: como `texto`.
    let t = unsafe { texto(p, MAX_TITULO + 1) }.replacen('_', "", 1);
    if t.trim().is_empty() { String::from("?") } else { texto_limpio(&t, MAX_TITULO) }
}

/// Una cosa más, en el menú o (`dentro`) en su último submenú. Lo que pasa de los topes del kit no se ve.
fn poner(dentro: bool, c: Cosa) {
    let m = &mut ctx().menu;
    if dentro {
        if let Some(Cosa::Sub(s)) = m.cosas.iter_mut().rev().find(|c| matches!(c, Cosa::Sub(_)))
            && s.cosas.len() < MAX_SUB
        {
            s.cosas.push(c);
        }
    } else if m.cosas.len() < MAX_COSAS {
        m.cosas.push(c);
    }
}

/// Empieza un menú (el que hubiera abierto se cierra).
#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_empieza() {
    let c = ctx();
    c.menu = vacio();
    c.abierto = None;
}

/// Una opción: `marca` 0 ninguna, 1 y 2 casilla sin marcar y marcada, 3 y 4 opción de un grupo sin marcar y marcada.
///
/// # Safety
/// `t` y `tecla` son textos de C o nulos.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn dash_ctx_opcion(dentro: i32, numero: i32, t: *const c_char, tecla: *const c_char, activa: i32, marca: i32) {
    let marca = match marca {
        1 | 2 => Marca::Casilla(marca == 2),
        3 | 4 => Marca::Opcion(marca == 4),
        _ => Marca::Ninguna,
    };
    // (la tecla de MUI, "Q", es Ctrl y esa tecla, como en los menús de la ventana)
    let tecla = unsafe { texto(tecla, MAX_ATAJO) };
    let atajo = match tecla.chars().find(|c| !c.is_whitespace()) {
        Some(c) => texto_limpio(&alloc::format!("Ctrl+{}", c.to_uppercase()), MAX_ATAJO),
        None => String::new(),
    };
    poner(dentro != 0, Cosa::Entrada(Entrada { numero: numero as u32, titulo: unsafe { titulo(t) }, atajo, activa: activa != 0, marca }));
}

#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_separador(dentro: i32) {
    poner(dentro != 0, Cosa::Separador);
}

/// Un submenú: lo que venga con `dentro` es suyo.
///
/// # Safety
/// `t` es un texto de C o nulo.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn dash_ctx_submenu(t: *const c_char, activo: i32) {
    poner(false, Cosa::Sub(Sub { titulo: unsafe { titulo(t) }, activo: activo != 0, cosas: alloc::vec::Vec::new() }));
}

/// Abre lo llenado en (x, y) de una ventana de w × h; si no cabe hacia abajo o a la derecha, se corre lo justo.
#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_abre(w: i32, h: i32, x: i32, y: i32, color: u32, oscuro: i32) -> i32 {
    let c = ctx();
    let mut m = Menus::new(Datos { menus: alloc::vec![core::mem::replace(&mut c.menu, vacio())] });
    // (primero, con todo el alto del mundo: lo que mide y dónde cae bajo su título)
    m.colocar(Rect::new(0, 0, 4096, FILA), Rect::new(0, 0, w, 1 << 20), &mut c.regular, &mut c.medium);
    if !m.abrir(0, false) {
        return 0;
    }
    let Some(caja) = m.caja_abierta() else { return 0 };
    let arriba = y.min(h - MARGEN - caja.h).max(MARGEN);
    m.colocar(Rect::new(x, arriba - caja.y, 4096, FILA), Rect::new(0, 0, w, h), &mut c.regular, &mut c.medium);
    c.tema = Tema::del_sistema(color, oscuro != 0);
    c.abierto = Some(m);
    1
}

#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_abierto() -> i32 {
    ctx().abierto.as_ref().is_some_and(|m| m.abierto()) as i32
}

#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_cierra() {
    ctx().abierto = None;
}

/// Lo que pasó: el número de la opción elegida, -1 si hay que repintar y 0 si nada.
fn resultado(r: Resultado) -> i32 {
    match r {
        Resultado::Elegido(n) => n as i32,
        Resultado::Repintar => -1,
        _ => 0,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_raton(x: i32, y: i32, pulsado: i32) -> i32 {
    ctx().abierto.as_mut().map_or(0, |m| resultado(m.raton(x, y, pulsado != 0)))
}

/// La rueda, `pasos` hacia abajo.
#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_rueda(x: i32, y: i32, pasos: i32) -> i32 {
    ctx().abierto.as_mut().map_or(0, |m| resultado(m.rueda(x, y, pasos)))
}

/// Una tecla de Linux.
#[unsafe(no_mangle)]
pub extern "C" fn dash_ctx_tecla(codigo: i32, pulsada: i32) -> i32 {
    ctx().abierto.as_mut().map_or(0, |m| resultado(m.tecla(codigo as u32, pulsada != 0)))
}

/// Pinta lo abierto en `px`, de w × h (ARGB premultiplicado), transparente donde no hay menú.
///
/// # Safety
/// `px` son w × h píxeles que se pueden escribir.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn dash_ctx_pinta(px: *mut u32, w: i32, h: i32) {
    if px.is_null() || w <= 0 || h <= 0 {
        return;
    }
    // SAFETY: lo dice quien llama.
    let px = unsafe { core::slice::from_raw_parts_mut(px, w as usize * h as usize) };
    px.fill(0);
    let c = ctx();
    if let Some(m) = c.abierto.as_ref() {
        let mut l = Lienzo::new(px, w, h, w as usize);
        m.dibujar_abierto(&mut l, &c.tema, &mut c.regular, &mut c.medium, (0, 0));
    }
}
