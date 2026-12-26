//! El compositor de DashOS, en pequeño y dentro del programa: lo que kit-c le pide por Wayland (superficies, memoria
//! compartida, xdg-shell, ratón y teclado). Cada `xdg_toplevel` es una ventana de SDL (`kit_ventanas.c`); su búfer se
//! enseña al hacer commit. Los menús van dentro de la ventana (sin `dashos_menus_v1`), como con un compositor de antes.
//! El tema (`dashos_tema_v1`, su evento `tema`) es el del escritorio: su color de acento y si va en oscuro
//! (`dash_kit_tema`); kit-c saca de ahí todos los colores, como en DashOS con el color del fondo.

use alloc::collections::BTreeMap;
use alloc::string::String;
use alloc::vec::Vec;

use wayland::canal::{TROZO_CONECTAR, TROZO_DATOS, trocear};
use wayland::servidor::{Conexion, ErrorProtocolo, Global, Servicio};
use wayland::tablas::{
    self, wl_buffer, wl_callback, wl_compositor, wl_keyboard, wl_pointer, wl_seat, wl_shm, wl_shm_pool, wl_surface,
    xdg_surface, xdg_toplevel, xdg_wm_base,
};
use wayland::Valor;

use crate::Global as Celda;

unsafe extern "C" {
    fn dash_kit_ventana_abre(id: u32, w: i32, h: i32, titulo: *const u8, n: usize) -> i32;
    fn dash_kit_ventana_titulo(id: u32, titulo: *const u8, n: usize);
    /// Enseña el búfer `px` de la ventana; si `n` > 0, solo cambiaron esos `n` rectángulos (x, y, ancho, alto).
    fn dash_kit_ventana_pinta(id: u32, px: *const u32, w: i32, h: i32, paso: i32, rects: *const i32, n: i32);
    fn dash_kit_ventana_cierra(id: u32);
    /// Una ventana nueva, aún sin enseñar: se llama mientras el programa la abre (`dash_kit_abre_de`).
    fn dash_kit_ventana_nueva(id: u32);
    /// El siguiente evento de las ventanas, esperando como mucho `espera_us`: 0 si no hay. `ev`: tipo, ventana y datos
    /// (`EV_*`), y en `ev[5]` los ms.
    fn dash_kit_evento(espera_us: u64, ev: *mut i32) -> i32;
    /// El tema del escritorio: color de acento (ARGB) y si es oscuro.
    fn dash_kit_tema(color: *mut u32, oscuro: *mut i32);
}

const EV_MUEVE: i32 = 1;
const EV_BOTON: i32 = 2;
const EV_RUEDA: i32 = 3;
const EV_TECLA: i32 = 4;
const EV_CERRAR: i32 = 5;
const EV_FOCO: i32 = 6;
const EV_SALE: i32 = 7;
const EV_TAMANO: i32 = 8;
const EV_TEMA: i32 = 9;

static GLOBALES: [Global; 5] = [
    Global { nombre: 1, interfaz: &tablas::WL_COMPOSITOR, version: 6 },
    Global { nombre: 2, interfaz: &tablas::WL_SHM, version: 1 },
    Global { nombre: 3, interfaz: &tablas::XDG_WM_BASE, version: 6 },
    Global { nombre: 4, interfaz: &tablas::WL_SEAT, version: 7 },
    Global { nombre: 5, interfaz: &tablas::DASHOS_TEMA_V1, version: 2 },
];

/// El tema del escritorio, en el evento `tema` de `dashos_tema_v1` para `id`.
fn mandar_tema(con: &mut Conexion, id: u32, color: u32, oscuro: bool) {
    con.salida.empezar(id, wayland::tablas::dashos_tema_v1::ev::TEMA).uint(color & 0xff_ffff).uint(oscuro as u32).fin();
}

struct Bufer {
    pool: u32,
    desde: i32,
    w: i32,
    h: i32,
    paso: i32,
}

/// Lo más de rectángulos dañados que se guardan de un commit; con más, se enseña todo.
const MAX_DANOS: usize = 16;

#[derive(Default)]
struct Sup {
    pendiente: Option<u32>,
    /// Lo dañado desde el último commit (x, y, ancho, alto); `todo`: la superficie entera (un búfer nuevo, o demasiados
    /// rectángulos).
    danos: Vec<[i32; 4]>,
    todo: bool,
    bufer: Option<u32>,
    xsup: u32,
    top: u32,
    titulo: String,
    configurada: bool,
    abierta: bool,
    avisos: Vec<u32>,
}

#[derive(Default)]
struct Estado {
    pools: BTreeMap<u32, u32>,
    bufers: BTreeMap<u32, Bufer>,
    sups: BTreeMap<u32, Sup>,
    /// xdg_surface y xdg_toplevel → su superficie.
    de: BTreeMap<u32, u32>,
    puntero: u32,
    teclado: u32,
    en_raton: u32,
    en_teclado: u32,
    /// Los `dashos_tema_v1` enlazados: a los que avisar si el escritorio cambia de tema.
    temas: Vec<u32>,
}

struct Compositor {
    con: Conexion,
    est: Estado,
    respuesta: u32,
}

static COMPOSITOR: Celda<Compositor> = Celda(core::cell::UnsafeCell::new(None));

fn comp() -> &'static mut Compositor {
    unsafe {
        (*COMPOSITOR.0.get()).get_or_insert_with(|| Compositor { con: Conexion::new(), est: Estado::default(), respuesta: 0 })
    }
}

fn nombre(con: &Conexion, o: u32) -> &'static str {
    con.interfaz(o).map_or("", |i| i.name)
}

impl Estado {
    /// Lo que se ve de la superficie `s`: su ventana, abierta si hace falta, con su búfer (solo lo dañado, si se sabe).
    fn ensenar(&mut self, s: u32) {
        let Some(sup) = self.sups.get_mut(&s) else { return };
        let Some(b) = sup.bufer.and_then(|b| self.bufers.get(&b)) else { return };
        let Some(&mem) = self.pools.get(&b.pool) else { return };
        let Some((va, tam)) = crate::memoria_de(mem) else { return };
        if b.desde < 0 || (b.desde as usize) + (b.paso as usize) * (b.h as usize) > tam || sup.top == 0 {
            return;
        }
        if !sup.abierta {
            sup.abierta = unsafe { dash_kit_ventana_abre(s, b.w, b.h, sup.titulo.as_ptr(), sup.titulo.len()) } != 0;
            sup.todo = true;
        }
        if sup.abierta {
            let danos = core::mem::take(&mut sup.danos);
            let todo = core::mem::take(&mut sup.todo);
            // (un commit sin daños y sin búfer nuevo no cambia lo que se ve)
            if todo || !danos.is_empty() {
                let n = if todo { 0 } else { danos.len() as i32 };
                unsafe { dash_kit_ventana_pinta(s, (va + b.desde as usize) as *const u32, b.w, b.h, b.paso, danos.as_ptr() as *const i32, n) };
            }
        }
    }

    fn cerrar(&mut self, s: u32) {
        if let Some(sup) = self.sups.get_mut(&s)
            && sup.abierta
        {
            sup.abierta = false;
            unsafe { dash_kit_ventana_cierra(s) };
        }
    }
}

impl Servicio for Estado {
    fn peticion(&mut self, con: &mut Conexion, o: u32, orden: u16, a: &[Valor]) -> Result<(), ErrorProtocolo> {
        match (nombre(con, o), orden) {
            ("wl_compositor", wl_compositor::req::CREATE_SURFACE) => {
                self.sups.insert(a[0].uint(), Sup::default());
            }
            ("wl_shm", wl_shm::req::CREATE_POOL) => {
                if let Valor::Fd(l) = a[1] {
                    self.pools.insert(a[0].uint(), l);
                }
            }
            ("wl_shm_pool", wl_shm_pool::req::CREATE_BUFFER) => {
                self.bufers.insert(a[0].uint(), Bufer { pool: o, desde: a[1].int(), w: a[2].int(), h: a[3].int(), paso: a[4].int() });
            }
            ("wl_surface", wl_surface::req::ATTACH) => {
                if let Some(s) = self.sups.get_mut(&o) {
                    s.pendiente = match a[0] {
                        Valor::Object(b) if b != 0 => Some(b),
                        _ => None,
                    };
                }
            }
            // (sin escala ni transformación: los daños de la superficie y los del búfer son lo mismo)
            ("wl_surface", wl_surface::req::DAMAGE | wl_surface::req::DAMAGE_BUFFER) => {
                if let Some(s) = self.sups.get_mut(&o) {
                    if s.danos.len() >= MAX_DANOS {
                        s.todo = true;
                    } else {
                        s.danos.push([a[0].int(), a[1].int(), a[2].int(), a[3].int()]);
                    }
                }
            }
            ("wl_surface", wl_surface::req::FRAME) => {
                if let Some(s) = self.sups.get_mut(&o) {
                    s.avisos.push(a[0].uint());
                }
            }
            ("wl_surface", wl_surface::req::COMMIT) => {
                let Some(s) = self.sups.get_mut(&o) else { return Ok(()) };
                if let Some(b) = s.pendiente.take() {
                    s.bufer = Some(b);
                    s.todo = true;
                }
                if s.top != 0 && !s.configurada {
                    s.configurada = true;
                    let (top, xsup) = (s.top, s.xsup);
                    con.salida.empezar(top, xdg_toplevel::ev::CONFIGURE).int(0).int(0).array(&[]).fin();
                    let serie = con.serie_nueva();
                    con.salida.empezar(xsup, xdg_surface::ev::CONFIGURE).uint(serie).fin();
                }
                let avisos = core::mem::take(&mut self.sups.get_mut(&o).unwrap().avisos);
                self.ensenar(o);
                let ms = unsafe { crate::dash_kit_ms() } as u32;
                for cb in avisos {
                    con.salida.empezar(cb, wl_callback::ev::DONE).uint(ms).fin();
                    con.quitar(cb);
                }
            }
            ("xdg_wm_base", xdg_wm_base::req::GET_XDG_SURFACE) => {
                let (x, s) = (a[0].uint(), a[1].uint());
                if let Some(sup) = self.sups.get_mut(&s) {
                    sup.xsup = x;
                    self.de.insert(x, s);
                }
            }
            ("xdg_surface", xdg_surface::req::GET_TOPLEVEL) => {
                let t = a[0].uint();
                if let Some(&s) = self.de.get(&o) {
                    self.sups.get_mut(&s).unwrap().top = t;
                    self.de.insert(t, s);
                    unsafe { dash_kit_ventana_nueva(s) };
                }
            }
            ("xdg_toplevel", xdg_toplevel::req::SET_TITLE) => {
                if let Some(&s) = self.de.get(&o)
                    && let Some(sup) = self.sups.get_mut(&s)
                {
                    sup.titulo = String::from(a[0].texto());
                    if sup.abierta {
                        unsafe { dash_kit_ventana_titulo(s, sup.titulo.as_ptr(), sup.titulo.len()) };
                    }
                }
            }
            ("wl_seat", wl_seat::req::GET_POINTER) => self.puntero = a[0].uint(),
            ("wl_seat", wl_seat::req::GET_KEYBOARD) => self.teclado = a[0].uint(),
            _ => {}
        }
        Ok(())
    }

    fn enlazado(&mut self, con: &mut Conexion, g: &Global, id: u32) {
        match g.nombre {
            2 => {
                for f in [0u32, 1] {
                    con.salida.empezar(id, wl_shm::ev::FORMAT).uint(f).fin();
                }
            }
            4 => con.salida.empezar(id, wl_seat::ev::CAPABILITIES).uint(3).fin(),
            5 => {
                let (mut color, mut oscuro) = (0u32, 0i32);
                unsafe { dash_kit_tema(&mut color, &mut oscuro) };
                mandar_tema(con, id, color, oscuro != 0);
                self.temas.push(id);
            }
            _ => {}
        }
    }

    fn destruido(&mut self, _con: &mut Conexion, o: u32) {
        if let Some(&s) = self.de.get(&o) {
            if self.sups.get(&s).is_some_and(|x| x.top == o) {
                self.cerrar(s);
                self.sups.get_mut(&s).unwrap().top = 0;
            }
            self.de.remove(&o);
        } else if self.sups.contains_key(&o) {
            self.cerrar(o);
            self.sups.remove(&o);
        } else {
            self.pools.remove(&o);
            self.bufers.remove(&o);
            self.temas.retain(|&t| t != o);
        }
        if self.en_raton == o {
            self.en_raton = 0;
        }
        if self.en_teclado == o {
            self.en_teclado = 0;
        }
    }
}

/// Lo que kit-c escribe por la llave "ventanas": la conexión (con el canal por el que contestar) o datos.
pub fn recibir(datos: &[u8], llaves: &[u32]) {
    let c = comp();
    match datos.first() {
        Some(&TROZO_CONECTAR) => {
            c.con = Conexion::new();
            c.est = Estado::default();
            c.respuesta = llaves.first().copied().unwrap_or(0);
        }
        Some(&TROZO_DATOS) => {
            if c.con.juntador.meter(&datos[1..], llaves).is_ok() {
                c.con.atender(&GLOBALES, &mut c.est);
            }
            enviar();
        }
        _ => {}
    }
}

/// Si `llave` es por donde lee kit-c lo del compositor (su extremo del canal de respuesta).
pub fn es_respuesta(llave: u32) -> bool {
    let c = comp();
    if c.respuesta == 0 || llave == 0 {
        return false;
    }
    // (el canal de respuesta es el que mandó al conectar; kit-c lee por el otro extremo)
    matches!((crate::cosa(c.respuesta), crate::cosa(llave)), (Some(crate::Cosa::Extremo(a, x)), Some(crate::Cosa::Extremo(b, y))) if a == b && x != y)
}

fn enviar() {
    let c = comp();
    let e = c.con.sacar();
    if e.bytes.is_empty() {
        return;
    }
    if let Ok(trozos) = trocear(&e) {
        for t in trozos {
            crate::canal_escribir(c.respuesta, &t.bytes, &t.llaves);
        }
    }
}

/// Los eventos de las ventanas (esperando como mucho `espera_us` al primero), como eventos de Wayland para kit-c.
pub fn bombear(espera_us: u64) {
    let mut ev = [0i32; 8];
    let mut espera = espera_us;
    while unsafe { dash_kit_evento(espera, ev.as_mut_ptr()) } != 0 {
        espera = 0;
        atender(&ev);
    }
    enviar();
}

fn atender(ev: &[i32; 8]) {
    let c = comp();
    let (con, est) = (&mut c.con, &mut c.est);
    let s = ev[1] as u32;
    let ms = ev[5] as u32;
    if ev[0] == EV_TEMA {
        for &t in &est.temas {
            mandar_tema(con, t, ev[2] as u32, ev[3] != 0);
        }
        return;
    }
    let Some(sup) = est.sups.get(&s) else { return };
    let top = sup.top;
    let xsup = sup.xsup;
    match ev[0] {
        EV_MUEVE => {
            let (x, y) = (ev[2], ev[3]);
            if est.puntero == 0 {
                return;
            }
            if est.en_raton != s {
                if est.en_raton != 0 {
                    let serie = con.serie_nueva();
                    con.salida.empezar(est.puntero, wl_pointer::ev::LEAVE).uint(serie).uint(est.en_raton).fin();
                }
                est.en_raton = s;
                let serie = con.serie_nueva();
                con.salida.empezar(est.puntero, wl_pointer::ev::ENTER).uint(serie).uint(s).fixed(x).fixed(y).fin();
            } else {
                con.salida.empezar(est.puntero, wl_pointer::ev::MOTION).uint(ms).fixed(x).fixed(y).fin();
            }
            con.salida.empezar(est.puntero, wl_pointer::ev::FRAME).fin();
        }
        EV_SALE if est.puntero != 0 && est.en_raton == s => {
            let serie = con.serie_nueva();
            con.salida.empezar(est.puntero, wl_pointer::ev::LEAVE).uint(serie).uint(s).fin();
            est.en_raton = 0;
        }
        EV_BOTON if est.puntero != 0 => {
            let codigo = match ev[2] {
                3 => 0x111,
                2 => 0x112,
                _ => 0x110,
            };
            let serie = con.serie_nueva();
            con.salida.empezar(est.puntero, wl_pointer::ev::BUTTON).uint(serie).uint(ms).uint(codigo).uint(ev[3] as u32).fin();
            con.salida.empezar(est.puntero, wl_pointer::ev::FRAME).fin();
        }
        EV_RUEDA if est.puntero != 0 => {
            // (SDL: hacia arriba, positivo; Wayland: hacia abajo, unos 10 píxeles por paso)
            con.salida.empezar(est.puntero, wl_pointer::ev::AXIS).uint(ms).uint(0).fixed(-ev[2] * 10).fin();
            con.salida.empezar(est.puntero, wl_pointer::ev::FRAME).fin();
        }
        EV_FOCO if est.teclado != 0 => {
            let serie = con.serie_nueva();
            if ev[2] != 0 {
                est.en_teclado = s;
                con.salida.empezar(est.teclado, wl_keyboard::ev::ENTER).uint(serie).uint(s).array(&[]).fin();
            } else if est.en_teclado == s {
                est.en_teclado = 0;
                con.salida.empezar(est.teclado, wl_keyboard::ev::LEAVE).uint(serie).uint(s).fin();
            }
        }
        EV_TECLA if est.teclado != 0 => {
            if est.en_teclado != s {
                est.en_teclado = s;
                let serie = con.serie_nueva();
                con.salida.empezar(est.teclado, wl_keyboard::ev::ENTER).uint(serie).uint(s).array(&[]).fin();
            }
            let serie = con.serie_nueva();
            con.salida.empezar(est.teclado, wl_keyboard::ev::KEY).uint(serie).uint(ms).uint(ev[2] as u32).uint(ev[3] as u32).fin();
        }
        EV_CERRAR if top != 0 => {
            con.salida.empezar(top, xdg_toplevel::ev::CLOSE).fin();
        }
        EV_TAMANO if top != 0 => {
            con.salida.empezar(top, xdg_toplevel::ev::CONFIGURE).int(ev[2]).int(ev[3]).array(&[]).fin();
            let serie = con.serie_nueva();
            con.salida.empezar(xsup, xdg_surface::ev::CONFIGURE).uint(serie).fin();
        }
        _ => {}
    }
    let _ = wl_buffer::req::DESTROY;
}
