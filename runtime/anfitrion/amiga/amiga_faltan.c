/* Dash 3.0 (docs/DASH3_LOOP.md, fase E4): las funciones del Amiga que el runtime directo con ventanas
   (dashc/runtime/dashos/build.py --gui) nombra en sus plantillas de pantallas propias, copper e interrupciones, y que
   el escritorio aún no imita. Responden como un Amiga que no lo tiene (NULL, nada) y son débiles: si
   amiga_gui.c las hace de verdad, valen las suyas. Solo tipos de C: el enlace no mira los de los parámetros. */
#define DEBIL __attribute__((weak))

DEBIL void AddIntServer(long n, void *i) { (void)n; (void)i; }
DEBIL void RemIntServer(long n, void *i) { (void)n; (void)i; }
DEBIL void *UCopperListInit(void *ucl, long n) { (void)ucl; (void)n; return 0; }
DEBIL void CWait(void *ucl, long v, long h) { (void)ucl; (void)v; (void)h; }
DEBIL void CBump(void *ucl) { (void)ucl; }
DEBIL void CMove(void *ucl, void *reg, long v) { (void)ucl; (void)reg; (void)v; }
DEBIL void FreeCopList(void *cl) { (void)cl; }
DEBIL void ScrollVPort(void *vp) { (void)vp; }
DEBIL long VideoControl(void *cm, void *tags) { (void)cm; (void)tags; return 1; }   /* (1: no se pudo, como sin AGA) */
