//! Dash en el escritorio (Dash 3.0, E12a): lo que usa de DashOS el kit de interfaz (`kit-c` de DashOS, sin cambiar
//! nada), dentro del programa. Hace de crate `dashos` (el `usuario` de DashOS): canales, llaves, memoria, relojes y la
//! consola. El compositor de DashOS es aquí `ventanas`: atiende el Wayland de kit-c y enseña cada ventana en una de
//! SDL (`runtime/anfitrion/kit_ventanas.c`), con su ratón y su teclado.
//!
//! Un solo hilo (el del programa), como kit-c. Las llaves son números de esta tabla; pasar una llave por un canal no
//! la cambia de número (es el mismo proceso).

#![no_std]

extern crate alloc;

use alloc::collections::VecDeque;
use alloc::string::String;
use alloc::vec::Vec;
use core::cell::UnsafeCell;

mod contexto;
mod ventanas;

unsafe extern "C" {
    fn dash_kit_linea(p: *const u8, n: usize);
    fn dash_kit_dormir_us(us: u64);
    fn dash_kit_proyectar(va: usize, tam: usize) -> i32;
    fn dash_kit_quitar(va: usize, tam: usize);
    fn dash_kit_ms() -> u64;
    /// Si otro hilo despertó al programa desde la última vez (y lo olvida).
    fn dash_kit_despierto() -> i32;
}

pub const E_PLAZO: i64 = -9;
pub const E_CERRADO: i64 = -4;
pub const E_LIMITE: i64 = -8;
pub const LEER: u64 = 1;
pub const ESCRIBIR: u64 = 2;
pub const TRANSFERIR: u64 = 4;
pub const UNA_VEZ: u64 = 8;

/// La llave del canal "ventanas": el compositor.
pub const LLAVE_VENTANAS: u32 = 1;

#[derive(Clone, Copy)]
enum Cosa {
    Compositor,
    /// Un extremo de un canal: el canal y su lado (0 o 1). Lo que se escribe en uno se lee en el otro.
    Extremo(usize, usize),
    Memoria(usize),
    Reloj,
}

struct Canal {
    entrada: [VecDeque<(Vec<u8>, Vec<u32>)>; 2],
    /// Un temporizador que despierta a quien lee por ese lado, a los tantos µs.
    reloj: [Option<u64>; 2],
}

struct Memoria {
    tam: usize,
    va: usize,
}

struct Sistema {
    llaves: Vec<Option<Cosa>>,
    canales: Vec<Canal>,
    memorias: Vec<Memoria>,
}

struct Global<T>(UnsafeCell<Option<T>>);
unsafe impl<T> Sync for Global<T> {}

static SISTEMA: Global<Sistema> = Global(UnsafeCell::new(None));

fn sis() -> &'static mut Sistema {
    unsafe {
        (*SISTEMA.0.get()).get_or_insert_with(|| Sistema {
            // (la 0 no vale; la 1, el compositor)
            llaves: alloc::vec![None, Some(Cosa::Compositor)],
            canales: Vec::new(),
            memorias: Vec::new(),
        })
    }
}

fn nueva(c: Cosa) -> u32 {
    let s = sis();
    if let Some(i) = s.llaves.iter().skip(2).position(|l| l.is_none()) {
        s.llaves[i + 2] = Some(c);
        return (i + 2) as u32;
    }
    s.llaves.push(Some(c));
    (s.llaves.len() - 1) as u32
}

fn cosa(l: u32) -> Option<Cosa> {
    sis().llaves.get(l as usize).copied().flatten()
}

// ---- canales ----

pub fn canal_crear() -> (u32, u32) {
    let s = sis();
    s.canales.push(Canal { entrada: [VecDeque::new(), VecDeque::new()], reloj: [None, None] });
    let c = s.canales.len() - 1;
    (nueva(Cosa::Extremo(c, 0)), nueva(Cosa::Extremo(c, 1)))
}

pub fn canal_escribir(llave: u32, datos: &[u8], llaves: &[u32]) -> i64 {
    match cosa(llave) {
        Some(Cosa::Compositor) => {
            ventanas::recibir(datos, llaves);
            0
        }
        Some(Cosa::Extremo(c, lado)) => {
            sis().canales[c].entrada[1 - lado].push_back((datos.to_vec(), llaves.to_vec()));
            0
        }
        _ => E_CERRADO,
    }
}

/// Lee por la llave, esperando como mucho `plazo_us` (u64::MAX: lo que haga falta).
pub fn canal_leer_plazo(llave: u32, bufer: &mut [u8], llaves: &mut [u32], plazo_us: u64) -> (i64, usize, u64) {
    let Some(Cosa::Extremo(c, lado)) = cosa(llave) else { return (E_CERRADO, 0, 0) };
    let fin = if plazo_us == u64::MAX { u64::MAX } else { unsafe { dash_kit_ms() }.saturating_add(plazo_us / 1000) };
    let mut sin_mirar = plazo_us < 1000;
    loop {
        if let Some((d, ll)) = sis().canales[c].entrada[lado].pop_front() {
            let n = d.len().min(bufer.len());
            bufer[..n].copy_from_slice(&d[..n]);
            let k = ll.len().min(llaves.len());
            llaves[..k].copy_from_slice(&ll[..k]);
            return (n as i64, k, 0);
        }
        if let Some(us) = sis().canales[c].reloj[lado].take() {
            unsafe { dash_kit_dormir_us(us) };
            return (8, 0, 0);
        }
        let ahora = unsafe { dash_kit_ms() };
        if ahora >= fin {
            // (sin plazo, `mui_poll_event`: los eventos de las ventanas se miran una vez, sin esperar; sin esto, un
            // programa que solo sondea no veía ninguno)
            if core::mem::take(&mut sin_mirar) && ventanas::es_respuesta(llave_de(c, lado)) {
                ventanas::bombear(0);
                continue;
            }
            return (E_PLAZO, 0, 0);
        }
        if ventanas::es_respuesta(llave_de(c, lado)) {
            // (lo del compositor: los eventos de las ventanas, esperando como mucho lo que queda; con plazo, se corta si
            // otro hilo despierta al programa: `dash_ui_wait_event_until`. También antes de esperar: el aviso pudo
            // llegar con eventos de las ventanas, que se leyeron primero)
            if fin != u64::MAX && unsafe { dash_kit_despierto() } != 0 {
                return (E_PLAZO, 0, 0);
            }
            ventanas::bombear(if fin == u64::MAX { 100_000 } else { (fin - ahora) * 1000 });
            if fin != u64::MAX && sis().canales[c].entrada[lado].is_empty() && unsafe { dash_kit_despierto() } != 0 {
                return (E_PLAZO, 0, 0);
            }
        } else {
            unsafe { dash_kit_dormir_us(if fin == u64::MAX { 1000 } else { ((fin - ahora) * 1000).min(1000) }) };
        }
    }
}

fn llave_de(c: usize, lado: usize) -> u32 {
    sis().llaves.iter().position(|l| matches!(l, Some(Cosa::Extremo(a, b)) if *a == c && *b == lado)).unwrap_or(0) as u32
}

pub fn canal_leer_marca(llave: u32, bufer: &mut [u8], llaves: &mut [u32]) -> (i64, usize, u64) {
    canal_leer_plazo(llave, bufer, llaves, u64::MAX)
}

pub fn canal_leer(llave: u32, bufer: &mut [u8], llaves: &mut [u32]) -> (i64, usize) {
    let (n, k, _) = canal_leer_plazo(llave, bufer, llaves, u64::MAX);
    (n, k)
}

pub fn temporizador_crear(canal: u32, primero_us: u64, _periodo_us: u64) -> i64 {
    let Some(Cosa::Extremo(c, lado)) = cosa(canal) else { return E_CERRADO };
    sis().canales[c].reloj[1 - lado] = Some(primero_us);
    nueva(Cosa::Reloj) as i64
}

// ---- llaves y memoria ----

pub fn llave_duplicar(llave: u32, _derechos: u64, _marca: u64) -> i64 {
    match cosa(llave) {
        Some(c) => nueva(c) as i64,
        None => E_CERRADO,
    }
}

pub fn cerrar(llave: u32) -> i64 {
    if llave > LLAVE_VENTANAS && let Some(l) = sis().llaves.get_mut(llave as usize) {
        *l = None;
    }
    0
}

pub fn memoria_crear(tamano: usize) -> u32 {
    let s = sis();
    s.memorias.push(Memoria { tam: tamano, va: 0 });
    nueva(Cosa::Memoria(s.memorias.len() - 1))
}

pub fn memoria_proyectar(llave: u32, direccion: usize, _escribir: bool) -> i64 {
    let Some(Cosa::Memoria(m)) = cosa(llave) else { return E_CERRADO };
    let tam = sis().memorias[m].tam;
    if unsafe { dash_kit_proyectar(direccion, tam) } != 0 {
        return -1;
    }
    sis().memorias[m].va = direccion;
    0
}

pub fn memoria_quitar(direccion: usize) -> i64 {
    for m in sis().memorias.iter_mut() {
        if m.va == direccion && m.va != 0 {
            unsafe { dash_kit_quitar(m.va, m.tam) };
            m.va = 0;
        }
    }
    0
}

pub fn memoria_tamano(llave: u32) -> i64 {
    match cosa(llave) {
        Some(Cosa::Memoria(m)) => sis().memorias[m].tam as i64,
        _ => -2,
    }
}

/// La memoria de una llave (para el compositor): dirección y tamaño, si está proyectada.
pub(crate) fn memoria_de(llave: u32) -> Option<(usize, usize)> {
    match cosa(llave) {
        Some(Cosa::Memoria(m)) => {
            let m = &sis().memorias[m];
            (m.va != 0).then_some((m.va, m.tam))
        }
        _ => None,
    }
}

/// Los µs desde que empezó el programa (con la resolución de `dash_kit_ms`).
pub fn ahora_us() -> u64 {
    unsafe { dash_kit_ms() }.saturating_mul(1000)
}

pub fn dormir_us(us: u64) {
    unsafe { dash_kit_dormir_us(us) }
}

/// Las llamadas al núcleo que usa kit-c directamente. Solo la 1 (bytes al registro del sistema, como mucho 256): aquí,
/// a los errores (stderr), como `println!`. Las demás no existen en el escritorio y dan error (-1).
pub fn llamada(n: u64, a: [u64; 5]) -> (u64, u64) {
    if n == 1 {
        let largo = (a[1] as usize).min(256);
        unsafe { dash_kit_linea(a[0] as *const u8, largo) }
        return (largo as u64, 0);
    }
    (-1i64 as u64, 0)
}

/// Los hilos de DashOS (los usa el sonido de kit-c, `kit-c/src/sonido.rs`). Aquí no hay servicio de sonido (`llaves`
/// no tiene "sonido" ni "sesiones"), así que kit-c no llega a crear su hilo: `crear` dice que no y `unir` no tiene a
/// quién esperar. El cerrojo sí cierra (un solo hilo: no espera nunca).
pub mod hilos {
    use core::sync::atomic::{AtomicU32, Ordering};

    pub fn crear(_f: fn(u64) -> u64, _arg: u64, _pila: &mut [u8], _tls: u64) -> i64 {
        -1
    }

    pub fn unir(_hilo: u64) -> (i64, u64) {
        (-1, 0)
    }

    pub struct Cerrojo {
        estado: AtomicU32,
    }

    impl Cerrojo {
        pub const fn nuevo() -> Self {
            Self { estado: AtomicU32::new(0) }
        }

        pub fn tomar(&self) {
            while self.estado.compare_exchange(0, 1, Ordering::Acquire, Ordering::Relaxed).is_err() {
                core::hint::spin_loop();
            }
        }

        pub fn soltar(&self) {
            self.estado.store(0, Ordering::Release);
        }
    }
}

/// Los protocolos de los servicios de DashOS que nombra kit-c (los mismos números que `usuario/src/protocolo`).
pub mod protocolo {
    pub mod sesiones {
        /// Pedir a `sesiones` la llave de un servicio.
        pub const SERVICIO: u32 = 6;
    }
}

/// La tabla de llaves del programa: aquí solo "ventanas".
pub mod llaves {
    pub fn buscar(nombre: &str) -> Option<u32> {
        (nombre == "ventanas").then_some(super::LLAVE_VENTANAS)
    }
}

// ---- la consola: por los errores (stderr), para no mezclarse con la salida del programa ----

#[doc(hidden)]
pub fn __linea(a: core::fmt::Arguments) {
    let mut s = String::new();
    let _ = core::fmt::write(&mut s, a);
    s.push('\n');
    unsafe { dash_kit_linea(s.as_ptr(), s.len()) }
}

#[macro_export]
macro_rules! println {
    ($($arg:tt)*) => {{
        $crate::__linea(format_args!($($arg)*));
    }};
}
