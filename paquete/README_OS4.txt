DASH @VERSION@ FOR AMIGAOS 4: TEST VERSION
=======================================

This is the first Dash for AmigaOS 4. It has not been tested on a real
computer yet. Back up anything you care about first.

REQUIREMENTS
  AmigaOS 4.1 Final Edition Update 2, with MUI.
  For https (dashgit, Inferencia and any program that uses it), AmiSSL 6.1 or
  later: http://os4depot.net or https://github.com/jens-maus/amissl

INSTALL
  Double-click Instalar. It copies the drawer and adds DASH: to
  S:User-Startup. Reboot, or open a new Shell.

WHAT TO TRY
  1. In a Shell:  dash DASH:examples/hola.dash -o RAM:hola
                  RAM:hola
  2. Open Forja, in DASH:Forja. Write a program, build it (Amiga-K) and
     run it (Amiga-E). Set a breakpoint (F9) and debug it (F5).
  3. The extensions, in Forja's menu: Sprites, Mapas, Escenas, Demos,
     Taller 3D, Git and Inferencia.
  4. The games and programs in DASH:examples.
  5. Sound and joystick: they have had little testing.

WHAT DOES NOT WORK YET
  - Anything that uses the classic Amiga chips: copper, blitter, hardware
    sprites and 68000 assembler.
  - CPU load per task (cpu_start returns false).
  - A bad memory access is caught by the system, not by Dash.
  - File systems written in Dash (--handler).
  - 3D with OpenGL (gl_*) has not been tested.

IF SOMETHING FAILS
  Tell us which computer you have, what you did and what happened, with the
  text of the error window if there is one:
  https://github.com/FreeMEM/dash/issues

LICENCE
  Dash is MIT (LICENSE). The dash command is built with newlib (its notices
  are in COPYING.NEWLIB). The programs you build with it do not contain it.
