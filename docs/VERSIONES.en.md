# Dash versions

*English | [Castellano](VERSIONES.md)*

What carries a number is the compiler: the language, its builtins, the runtime that goes inside every program and
the tools (`tools/`). A program already compiled does not depend on the version: it is an Amiga executable and
keeps working the same. The version tells which Dash a program needs to compile and what has changed.

`./dash --version` says which one you have. Each version is a `vX.Y.Z` tag of the repository with its page in
[Releases](https://github.com/FreeMEM/dash/releases) (the `vscode-X.Y.Z` tags belong to the VS Code extension,
which goes apart).

## What each number means

`X.Y.Z`, as in [Semantic Versioning](https://semver.org/):

- **Z (fixes):** bugs fixed, faster or smaller programs, documentation. Nothing to change in a program.
- **Y (new things):** new builtins, syntax or options. Every program that compiled still compiles and does the
  same; one that uses the new things needs this version or a later one.
- **X (breaking changes):** something no longer compiles or does something else (a builtin that changes its name or
  its arguments, a new reserved word). The release notes say what to change in each case.

Not counted as breaking: fixing a bug even if some program relied on it, different error messages, the generated
C (it may change in any version), whatever the documentation marks as experimental, and `@native` code that uses
internal functions of the runtime (`_dash_*`).

## How to update

With the repository cloned: `git pull` (or `git checkout v1.2.0` for a given version). Otherwise, the zip of the
version in Releases. The VS Code extension tells you once a day if there is a version newer than the one of the
compiler it uses (setting `dash.updates.check`; the request goes to `api.github.com`).

## Notes of each version

### 3.2.2 (2026-12-27)

A fix for programs that use numbers with decimals, on every system. It is worth compiling them again. Programs compiled
with `--gcc` did not have the bug.

- **Fixed:** giving an integer to a `Float` parameter of a function could produce a nonsense number: with
  `func medio(f: Float) -> Float` and `return f / 2`, `medio(5)` gave 542113792 instead of 2.5. It happened in
  short functions with a fixed integer in the call; `medio(5.0)` was right.
- **Fixed:** `dialog_file_at` with an empty name leaves the field empty, as the help said. It used to show the last file
  you had picked.
- The Amiga package comes with Forja 0.9.2. "Save as" suggests the name of the file you have open, so it is no longer
  easy to save over another one. "New project → MUI application" creates the project again, and a damaged project no
  longer makes it ignore your clicks.

### 3.2.1 (2026-12-23)

Security fixes for programs that open fonts, images or answers that come from the internet. It is worth compiling them
again with this version. Every program that compiled still compiles and does the same.

- **Fixed (security):** `font_from_ttf` and `font_ttf_icon` no longer read or write outside their memory with a TTF,
  OTF, WOFF or WOFF2 font that is cut or made with bad intent. A font that is no good gives 0.
- **Fixed (security):** `image_decode` gives 0 for an image that claims a size that does not fit in memory. Before, on
  the Amiga and on Windows, it could write outside.
- **Fixed (security):** `lib/red/http.dash` gives the error "cut body" if a server sends a chunk with a false size.
  Before, the program could crash.
- **Fixed:** if memory runs out while a large answer arrives, `lib/red` gives the error "out of memory" and the program
  goes on. Before, it crashed.
- **New:** `red_max_bytes`, in `lib/red/red.dash`: the most a connection keeps unread, in bytes. 512 MB by default; a
  program can lower it.

### 3.2.0 (2026-12-21)

Two new builtins, the memory of programs comes from fast RAM and security fixes in `lib/red`. Every program that
compiled still compiles and does the same.

- **New:** `tls_trust_host(fingerprint, host)` accepts a certificate only for that server. The same certificate with
  another name is checked as always. `tls_trust` still accepts it for any server.
- **New:** `mem_fast_largest()` gives the largest free block of fast RAM, in bytes (0 without fast).
- **Changed:** with fast RAM, what a program asks for comes from fast. From chip only if a reserve is left free
  afterwards (a quarter of the chip, 2 MB at most). If it does not fit, nil. Before, once fast ran out it went on
  using chip and the whole Amiga could freeze without memory for the screen and sound. Without fast, everything
  comes from chip as before.
- **Fixed (security):** `lib/red/http.dash` no longer sends `Authorization`, `Proxy-Authorization` or `Cookie` from
  the extra headers to the site a server redirects to if it is another one, another port or goes from https to
  http.
- **Fixed (security):** `lib/red/cookies.dash` does not accept a cookie for a public suffix (`co.uk`,
  `github.io`...) nor with `Domain` on an IP.
- **Fixed:** using a private struct or enum of another module as a type is an error, also without a name clash
  (reported by Aurora Rogers, of Perch Scan).
- **Fixed:** with `./dash --gcc`, `mem_chip_free() - x` and the like give a signed number, as with `./dash`.
- **Fixed:** `./dash --linux` and `--dashos` with `-o` and no file after it say how to use them, instead of a Python
  error.
- **Fixed on Linux and Windows:** programs with MUI windows compile again with `--gcc` with the current DashOS kit.

### 3.1.0 (2026-12-10)

A new form of `Print` and two fixes. Every program that compiled still compiles and does the same.

- **New:** `Print x, newline = false` writes without a line break. What comes next goes on the same line. It is the
  only option of `Print` and it has a name, as in Python. `newline = true` is the same as leaving it out (requested
  by Ferrán García).
- **New:** `Print` has its own section in the manual: the line break, interpolation, the output buffer and
  `console_write` (requested by Ferrán García).
- **New in the Amiga package:** the documents of `docs/` go in `DASH:Docs`, each with an icon to open it with
  MultiView (requested by Ferrán García).
- **Fixed:** the index of the Amiga help (`Dash.guide`) no longer has odd entries. "print" leads to its section,
  words without a section lead to their chapter, and repeated titles say where they belong (reported by Ferrán
  García).
- **Fixed:** `On Gadget` in an `EventLoop` receives the `gt_*` gadgets. Before, a `gt_button` in an `EventLoop` did
  nothing, on the Amiga and on the PC. `gadget_id()` gives its number.
- **Fixed on Linux:** a program with windows ends with `kill` or Ctrl-C as if its window were closed, with its
  cleanup. Before it kept running and only ended with `kill -9`.

### 3.0.1 (2026-12-10)

Fixes, mostly for Windows. No program needs changing.

- **Fixed:** `console_write` and `Print` mixed together come out in order. Before, on the Amiga, the text of
  `console_write` could come out before that of an earlier `Print` (reported by Ferrán García).
- **Fixed on Windows:** the program has 8 MB of stack, as on Linux. With 1 MB, a deep recursion ran out of stack on
  Windows and not on Linux.
- **Fixed on Windows:** some large `.exe` files did not start (in Wine, or on Windows with random addresses). One
  relocation of the `.exe` came out wrong because the direct compiler did not give them in order.
- **Fixed on Windows:** `PROGDIR:` and `LOCALE:` are the program's folder. Before they were the current folder,
  and a program started from a shortcut did not find its icons, catalogs or fonts.
- **Fixed on Windows:** a program with windows (MUI, GadTools, graphics or OpenGL) no longer opens a black console
  window as well. The others are still console programs.
- **Fixed:** `--linux` and `--windows` compile programs with MUI again from the repository with the latest DashOS.
  The 3.0.0 packages did not have this bug.
- **New for whoever studies an `.exe` or a Linux executable:** `DASH_LDFLAGS` adds options when linking and
  `DASH_GUARDAR_O` keeps a copy of the program's `.o`.
- **Still pending on DashOS:** a console program started from the DashOS Shell still writes to the serial output
  and not to the Shell window. The 3.0.0 notes said it was fixed here; it moves to a later version.

### 3.0.0 (2026-12-08)

The same Dash program now also compiles for **Linux** (x86-64 and ARM64), **Windows** (x86-64) and **DashOS**,
both ways (direct and `--gcc`). The idea came from SantiDarkG, who wanted to take his Amiga 3D to the PC. What
already compiled for the Amiga stays the same: the number goes up to 3 because what Dash is changes, not because
programs need touching.

- **New:** `dash --linux`, `dash --linux --arm64`, `dash --windows` and `dash --dashos` (`--x64`). Windows,
  graphics, own screens, GadTools, MUI (with the DashOS kit), Paula sound, MiniGL (`gl_*`) on OpenGL, network and
  HTTPS (OpenSSL) work there without changing the program. What there is and what not: section 29 of the manual.
- **New:** packages for each system the compiler runs on: `dash-3.0.0-linux-x64.tar.gz`,
  `dash-3.0.0-linux-arm64.tar.gz`, `dash-3.0.0-windows-x64.zip` (with Python and llvm-mingw inside) and the usual
  Amiga one. They install without building anything and without administrator rights (README, "Installation").
- **New:** `dash --preparar windows` and `dash --preparar linux-arm64` download what those targets need the first
  time, with their SHA-256 checked.
- **New:** `@extern("lib")` and `@link "c/x.c"` on the desktop: C functions from the system's libraries or your own,
  with callbacks and structs by value.
- **New:** Linux executables carry SDL3 and OpenSSL inside and start with glibc 2.34 or newer (Ubuntu 22.04, Debian
  12, Raspberry Pi OS).
- **New:** Dash tasks with their own memory and channels, on the Amiga and on the desktop, both ways.
  `task_start(f, value)` gives a `Task[R]` and `task_result` a copy of the result; texts, lists, dictionaries and
  structs travel. Channels between tasks: `Channel[T]`, `channel(T, n)`, `send`, `receive`, `try_receive`,
  `for m in c` and `On Message` in the `EventLoop`, and `cpu_cores()`. The compiler checks what a task cannot do
  (globals, windows, builtins not reviewed for tasks). Manual, "Dash tasks with their own memory, and channels", and
  `docs/TAREAS_DISEÑO.md`.
- **New on the Amiga:** screens with hardware scrolling (`scroll_screen_open`, `scroll_map`, `scroll_camera`..., also
  256 colours on AGA), BOBs and lines with the blitter programmed by Dash, `console_read_line()` (asked by Ferrán
  García), `mouse_dx`, `mouse_dy` and `mouse_hide`, and in the 3D engine in
  `lib/` smooth light, shadows, water and transparency with MiniGL.
- **Faster on the Amiga:** allocator with medium classes up to 2 KB and a faster `mem_trim`; `regex_find`,
  `color_pen` and lists, faster. TLS on a 68020/030 with own curves (X25519, P-256, P-384) and sessions shared
  between programs.
- **Fixed:** the direct x86-64 compiler on Windows lost the high part of addresses and constants (a Windows `long`
  is 32 bits); a builtin with too few arguments gives an error by the direct path too; a method on a text or a number
  gives an error when analysing; in the 68k direct path, `a = b` in the same register took another variable's codes
  as good; a Float by a decimal literal inside a Double calculation gives the same both ways; `gfx_rgb` no longer
  touches a colour the screen does not have.
- **Known limitation on DashOS:** a console program started from the DashOS Shell writes to the serial output and
  not into the Shell window, which shows code 20 at the end even though the program ends well: Dash does not yet
  speak the Shell's start protocol. Fixed in 3.0.1. Programs with windows, from the launcher, work well.
- **Left for 3.1:** PowerPC (MorphOS and AmigaOS 4), macOS, ReAction and native controls (GTK, Qt, Win32) on the
  desktop, the compiler running inside DashOS.

### 2.21.0 (2026-11-25)

- **New:** accept a TLS certificate that cannot be verified (self-signed, from an unknown issuer, expired...) after
  warning the user, as browsers do. `tls_last_cert(host)` gives its details to show (server, who it is for, who
  issued it, dates, SHA-256 fingerprint and reason), `tls_last_fingerprint(host)` its fingerprint, and
  `tls_trust(fingerprint)` accepts it from then on, also through `net_bg_open_tls`; `tls_untrust` and
  `tls_trust_clear` take it back. Other certificates are still checked, and a resumed session does not get past the
  list. The user asked for it, for Tachyon, Trasfondo, Hangar and the other programs made with Dash.
- **dashgit** (in the Amiga package): when an https server's certificate cannot be verified, it shows its details and
  asks whether to accept it; `dashgit certificados` lists and forgets them, and `--aceptar-cert FINGERPRINT` accepts
  it without asking, for scripts. Asked for by the user.

### 2.20.0 (2026-11-24)

New builtins for MUI, MiniGL, graphics and DOS handlers, a 3D engine in `lib/` and two fixes. Everything that
compiled still compiles the same, except a program that put a number where a list goes (see below).

- **New:** `mui_list_stripes(list, true)` shows a list's rows in alternate colours, the ones set in the MUI prefs
  (MUI 5). Requested for the Hangar client.
- **New:** `mui_app_iconify(on)`, `mui_app_iconified()` and `mui_app_icon(path)`: iconify an MUI application from
  the program, for instance with an Amiga-I menu, and choose the icon it leaves on the Workbench. Requested by
  PerspexSphinx for Tachyon.
- **New:** DOS handlers written in Dash: `./dash --handler` (or `@handler`) and `lib/amiga/handler.dash`, with 19
  builtins for packets, volumes and device blocks. Example `examples/handler_ram.dash` and section 28 of the
  manual.
- **New:** batched MiniGL, `gl_draw_arrays`, `gl_draw_elements` and `gl_mult_matrix`, and `buffer_set_float` /
  `buffer_get_float`. For Titan Force.
- **New:** `buffer_tex_span`, one line of a textured triangle (software 3D engine), and `gfx_pens_draw_rgb`, a pen
  image with a 0xRRGGBB colour table for 16 to 32-bit screens. For Titan Force.
- **New:** `lib/motor3d.dash`, Titan Force's software 3D engine for other games: skinned models, camera, lighting,
  textures, dithering, and filling with MiniGL (`m3d_abrir_gl`, `m3d_con_gl`) for those with a 3D card.
- **Fix:** workaround for the Emu68 1.1.0-beta.1 JIT bug with 32-bit multiplications (Tachyon hung on a PiStorm).
  Reported by David Martínez and BordanBordan. Emu68 1.1.0-beta.2 fixes it too.
- **Fix:** with `--gcc`, writing to a `[[Float]]` (`l[i][j] = 1.5`) gave an error; the direct path already worked.
- **Change:** a number no longer becomes a list or the other way round. `--gcc` accepted it with a C warning and
  read garbage; now both paths give a clear error. A program that did it was wrong and needs fixing.
- VS Code extension 0.6.0, separately: a double click on an object in the `.dashui` editor goes to its event's code,
  as in Forja's designer. Requested by Jose.

### 2.19.0 (2026-11-21)

One new builtin for networking. Everything that compiled still compiles the same.

- **New:** `net_bg_peer(c)` tells the IPv4 address a `net_bg_open` connection really reached, once connected, after
  the name lookup. It lets a browser, for one, check that an internet name does not suddenly point at the home
  network (DNS rebinding). Requested by Rodrigo Sáez's security review of Tachyon.
- For Nix (and systems like SteamOS): `flake.nix` with the compiler, the Amiga gcc toolchain, VS Code and FS-UAE;
  maintained by the community (by nihirash).

### 2.18.2 (2026-11-21)

A fix for programs opened from a project icon. Everything that compiled still compiles the same.

- **Fix:** from Workbench, `tooltype()` now looks first at the project icon the program was opened with (a document,
  or a WBStartup icon that points to the program as its Default Tool) and then at the program's own icon. Before,
  it only looked at the program's icon, so tooltypes set on the project icon did nothing. This is what Workbench
  does with other programs (reported by Ferrán García).

### 2.18.1 (2026-11-18)

A fix for those who use DOpus as the desktop. Everything that compiled still compiles the same.

- **Fix:** with DOpus as the desktop (its backdrop window keeps what gets covered), a program that draws on the
  desktop with `desktop_canvas`, like Trasfondo's panel, stayed on screen after going away. Now the area is redrawn
  with DOpus's background; whatever DOpus had there comes back when it redraws (reported by Ferrán García and pcotter72).

### 2.18.0 (2026-11-18)

One new builtin and fixes, most of them from what came up building Fragua and Tachyon. Everything that compiled
still compiles the same.

- **New:** `wm_screen_front()` tells whether the Workbench screen is the one in front. With another in front
  (DOpus's, for one), the pointer still moves on the Workbench screen; Trasfondo's dock uses it so it does not pop
  up (reported by Ernesto Laura de la Fuente).
- **Fix:** freeing an object of a struct without fields (methods only) hung the Amiga, on both paths.
- **Fix:** with `--fpu`, converting a number with decimals to a 64-bit or unsigned integer from C (`@link`) rounded
  instead of truncating: 1709164800000.0 gave 2^32 too much. It came from the compiler's libgcc; Dash brings its
  own, on both paths.
- **Fix:** with `./dash --gcc`, `x.close()` of a struct inside an `if` and a field starting with `open` (`opened`)
  are no longer taken for windows; and a constant named like something in the runtime (`const W = 320`) no longer
  breaks the build.
- **Fix:** with `./dash`, `step` works as a parameter name; a struct from another file can fulfil an interface with
  methods starting with `_`; and the error of a struct that does not fulfil its interface shows its own file.
- **Fix:** the direct compiler for DashOS (AArch64) builds again.

### 2.17.1 (2026-11-17)

Fixes that came up while recording the Forja 0.8 video on CoffinOS. Everything that compiled still compiles the
same.

- **Fix:** on CoffinOS, Esc closed Forja (and any MUI window with a canvas that takes keys) because a commodity turns
  Esc into closing the active window. Now that close right after an Esc is not done; the close button still closes.
- **Fix:** with the Spanish keymap, Ctrl with a symbol (Ctrl+/) gives the symbol, not a control code.
- **Fix:** on MUI 3.8, `mui_app_field_colors` no longer leaves text fields black on black (it only applies on MUI 4
  or later).
- **Fix:** sprites are hidden and freed when the program ends, also after Ctrl-C.
- **Forja 0.8.1:** the copilot's "Fix the error" moves to Ctrl Alt G (CoffinOS keeps Ctrl Alt F) and English
  templates when Forja runs in English. The package is always built with up-to-date Forja and Inferencia.
- **Video:** everything new in Forja 0.8 in Spanish (https://www.youtube.com/watch?v=DvtbXxg0bA8) and English
  (https://www.youtube.com/watch?v=TKwCyB3B76s).

### 2.17.0 (2026-11-17)

The inline assembler, complete for demos; the Amiga `dash` command uses less than half the memory, and Forja 0.8.
Everything that compiled still compiles the same.

- **New:** `asm func`, whole functions in assembler; `jsr` to Dash functions from a block; sections (`data`, `bss`
  and in chip memory `data_c`, `bss_c`); `cnop`; the FPU (`--fpu`) and the rest of the 68020; and interrupts with
  `vblank_server`, `int_server_add` and `int_server_remove`, removed on exit by themselves. Example
  `examples/asm_copper.dash`.
- **New, for demos:** `music_seek(pos, row)`, `music_tick`, `music_speed`, `music_bpm`, `music_playing`;
  `beam_line`, `beam_lines`, `video_pal`, `vblank_count`; `copper_set` and `copper_count` to change the installed
  copper. Also `mui_post_event`, `env_get_text`; `mui_menu_separator` returns its bar. 1079 functions.
- **Fix:** `--gcc` compiles large programs like Forja (it ran out of recursion before) and accepts `f().field = x`.

- **Improvement:** compiling the whole of Forja drops from 18 MB to 7.6 MB of memory: it now fits on an A1200 with
  8 MB of fast. The generated code does not change.
- **New:** `dbg_set(i, expr, value)` changes a variable while debugging (Int, Char, Bool, Fixed or Float); also the
  debug server's `set` command.
- **New:** `icon_save(path, base, type, tool, tooltypes)` writes a `.info` icon with icon.library.
- **Fix:** a text made of many concatenated pieces exhausted the stack of the Amiga `dash` command (Software
  Failure).
- **Fix:** with `--gcc`, `not` of a function returning a pointer no longer gives a gcc warning.
- **Forja 0.8:** tabs that do not fit get buttons and a list, the session remembers bookmarks, folds and extension
  files, Demos is much faster and holds several track files, Change value while debugging, an executable size limit
  for 4 and 64 KB intros, and an end-to-end test on CoffinOS. With Inferencia 0.2, Forja's copilot.

### 2.16.0 (2026-11-17)

Inline assembler, 3D with MiniGL, the help inside the Amiga and twice-as-fast compiling. Everything that compiled
still compiles the same.

- **New:** inline 68k assembler: `asm ... end` blocks in Devpac and ASM-One syntax, with `in`, `out` and `uses` to
  pass variables; the whole 68000 and the common 68020, `incbin` and `dc`. Both ways. Manual, section 26.
- **New:** 3D with MiniGL: 41 `gl_*` functions (window or screen, matrices, shapes, textures, lights, fog).
  Constants in `lib/amiga/gl.dash`. `gl_open` returns false without the library or an FPU.
- **New:** Dash's help for the Amiga, in the package (`Dash/Ayuda/`): `Dash.guide` for MultiView and `Dash.ayuda`
  for Forja, in Spanish and English, with all 1277 entries.
- **New:** `./dash --check` checks without compiling and gives every error (up to 20); `--texto path=file` reads
  a module's unsaved text.
- **New:** `mui_on_activate` and `mui_on_deactivate`; MUI menus that change while the window is open
  (`mui_menu_add`, `mui_menu_extend`, `mui_menu_remove`); `mui_list_add_lines` (300 lines in 0.6 s on an A1200,
  10.6 s before); `mui_request_text`; `rexx_send_wait` (ARexx with a time limit); `str_join`; `l.has(x)`.
  1061 functions.
- **Improvement:** the `dash` command compiles in half the time or less on the Amiga, with the same bytes.
- **Improvement:** `input_menu` picks MUI menus; `mui_text_editor` without Textinput gives a one-line field.
- **Fix:** with `./dash`, a function that changed a parameter (inside an `if`, say) could leave it with its old
  value and overwrite a program datum. Recompile what you built with `./dash`.
- **Fix:** `l.sort(fn(a, b) -> a < b)` with texts sorts; `--profile` sees every function; names that are C words
  (`int`, `main`...) work with `--gcc`.
- **VS Code extension 0.6.0** (in the repository, not in the store yet): run on DashOS, Dash's help and errors
  with `--check`.

### 2.15.0 (2026-11-16)

Dash programs with windows on DashOS, a disk's free space and picking a drawer. Everything that compiled still
compiles the same.

- **New:** `path_free_kb(path)`: the free KB of the disk a path or assign is on (`SYS:`, `Work:`), without asking to
  insert a disk; -1 if it cannot be known.
- **New:** `dialog_drawer(title, initial)`: the system requester to pick a drawer (drawers only). Returns the full
  path (`"Work:Games"`) or `""` if cancelled.
- **New:** `mui_menu_radio`: mutually exclusive MUI menu options; ticking one unticks the others in its group.
  1011 functions.
- **Improvement:** `mui_text_editor(0)` has no fixed height: it grows with the window.
- **Improvement:** `mui_set_text` changes the picture of `mui_image`, `mui_image_button` and `mui_image_toggle` on
  MUI 3.8 too, and a MUI 3.8 text whose number of lines changes is laid out again.
- **Fix:** on AmigaOS 3.9 with its ROM Update, `./dash` programs crashed when asking for memory (Recoverable Alert
  0100000F). Reported by JaviTecH.
- **DashOS:** with `./dash --dashos`, a Dash program opens windows (text, fields, buttons, lists, menus with
  checkmarks, options and submenus, `mui_request`), reads and writes files and drawers, and opens DashOS's file
  selector. Texts come in the system's language.

### 2.14.0 (2026-11-12)

What TrasfondoVentanas virtual spaces need, and exiting without waiting for images. Everything that compiled
still compiles the same.

- **New:** hide other programs' windows: `wm_hide(id)` and `wm_show(id)` (AmigaOS 3.2; the window disappears
  completely and its program keeps running) and `wm_can_hide()`, which says whether the system can. On 3.1 they do
  nothing and return `false`. Bit 256 of `wm_flags` says whether it is hidden. 1008 functions.
- **New:** `window_create` with flag 32 opens the window without activating it: a notice that does not steal focus.
- **Improvement:** `cx_key_add` and `cx_watch_add` accept up to 64 keys (32 before).
- **Fix:** with no own screen or window, `screen_width()` and `screen_height()` measure the public screen (the
  Workbench), not 640 x 256. Useful to size a window before opening it.
- **Fix:** on exit, images `image_decode_start` is still decoding are stopped instead of waited for, and those the
  program never collected are freed. After a crash, Tachyon waited for every photo (almost 3 minutes for a
  1920x1080 one on an A1200) and did not give back 1.4 MB per image.

### 2.13.0 (2026-11-12)

Modal MUI windows. Everything that compiled still compiles the same.

- **New:** `mui_window_modal(win)`, before `mui_window_open(win)`: while `win` is open, the program's other open
  windows sleep (busy pointer, they do not respond) and when it closes, however it is closed, they wake up. They
  can be stacked. Asked for by David Martínez. 1005 functions.
- **Fix:** a program that aborts from `@link` C code now shows what it printed and the message, even if its
  clean-up hangs (found by Tachyon).

### 2.12.1 (2026-11-12)

For Trasfondo 2.9's bar. Nothing changes in what compiled.

- **Fix:** `window_to_back`, `window_to_front` and `screen_show_title` do nothing if the window or the screen already
  is so: they can be called every tick at no cost. `window_to_back` with a backdrop window puts it behind the other
  backdrop ones. Trasfondo's bar inside the title bar now uses 2 points less CPU on a 68030, and the full bar gets
  its place back if the Workbench stops being a backdrop (reported by Ferrán García).

### 2.12.0 (2026-11-12)

What Trasfondo's modern windows and file manager need, which the user asked for. Everything that compiled still
compiles the same.

- **New:** watching clicks and keys without taking them from anyone: `cx_watch_add` (a commodity filter that lets
  the event go on) and `cx_event_x`, `cx_event_y` and `cx_event_ms` (where the pointer was and when it happened).
- **New:** any window's title bar: `wm_box` 8 to 15 (borders, the free part of the bar, the close gadget),
  `wm_box_now` (without waiting while a window is being dragged), `wm_close` (a click on its close gadget, as the
  user would) and `wm_double_click_ms`.
- **New:** for a file manager: a file's protection bits, comment and date, to read and set (`file_protection`,
  `file_comment`, `file_date` and their `file_set_*`; `dir_entry_protection` and `dir_entry_comment` in
  `dir_read`), `file_copy_attrs` (the copy the same as the original, like `Copy CLONE`) and copying in steps to show
  the progress and be able to cancel (`file_copy_begin`, `file_copy_step`, `file_copy_end`; a cancelled copy is
  deleted). 1004 functions.
- **Fix:** a `"rawmouse mouse_leftpress"` filter of `cx_key_add` never arrived: the mouse buttons counted as keys
  held down. Now they do not count unless the description names them.
- **Fix:** `wm_active` no longer waits while a window is being dragged.
- **Fix:** the `./dash` debugger showed the compiler's hidden variables (nameless; Forja showed them as
  "Int = ?" after a `for`). Found by Forja's variable tree that David Martínez asked for.
- **Fix:** a program built with `./dash` that fails with an exception now shows the message instead of hanging
  silently (found by Tachyon on Amiberry).

### 2.11.0 (2026-11-12)

Ctrl-C for programs that loop, and new functions for MUI and for backdrop windows. What compiled still compiles,
except storing a value of another type in a variable (see below).

- **New:** Ctrl-C stops any program that is in a loop: `Break` in the Shell, Forja's Stop button or the end of the
  debugger. The program writes `***Break` and ends with return code 5, with the usual cleanup. Before, an endless
  loop meant rebooting the Amiga. It costs almost nothing: with `./dash`, the tightest loop takes 16 % longer on an
  A1200 and 8 % longer on an A500; next to a call it does not show. Tasks of `task_start` end too. A program that
  handles Ctrl-C itself (`break_check`, MUI, `single_instance`, commodities) stays the same, and `DASH_NO_BREAK=1`
  when compiling turns it off. Forja 0.6.1's Stop needs it (reported by David Martínez).
- **New:** `mui_active_object`, `mui_string_pos` and `mui_set_string_pos`, to paste from a menu at the cursor of an
  MUI text field (in MUI 3.8, Amiga+V does not paste in Tachyon's address bar; reported by Alex Agauser and Ferrán
  García).
- **New:** backdrop windows: the `backdrop` property of `Window`, `window_next_backdrop` to decide it at run time and
  `screen_show_title` for the screen's title bar. Trasfondo's bar now stays behind every other window (reported by
  Ferrán García).
- **Fix:** with MUI 3.8, `mui_string` and `mui_combo` paste, copy and cut with Ctrl or Amiga + V, C and X; MUI 3.8
  did not do it by itself (reported by Alex Agauser and Ferrán García).
- **Fix:** `./dash` got some sums wrong without warning, as in `return espacios(b) - v`: a function copied inline
  overwrote the register of a variable used afterwards (0 instead of 4). Forja found it.
- **Fix:** `./dash` rejects, as `./dash --gcc` already did, storing a value of another type in a variable (a number
  in a `String`, a `Float` in an `Int`...). It used to compile and give garbage or a hang on the Amiga. Such a
  program no longer compiles: convert the value (`Int(x)`, `"#{n}"`...).

### 2.10.0 (2026-11-10)

New functions for regular expressions. What compiled before still does the same.

- **New:** regular expression groups, what each `( )` catches (requested by David Martínez). `regex_group(n)`
  gives the text of group `n` of the last match (0 is all of it). `regex_groups()` gives a `[String]` with all of
  them, like Python's `groups()`. `regex_group_count()`, `regex_group_start(n)` and `regex_group_length(n)` give how
  many there are, where each one starts and how long it is. `regex_group_parent(n)` tells which group holds
  another, for nested ones. Groups are numbered by the order of their `(`; `(?: )` does not count.
- **Tool:** the one that makes a program's `.lha` and `.readme` for Aminet is now called `tools/paquete_aminet.py`.
- The Amiga package carries Forja 0.6.0, like 2.9.1's.
- Tested on emulated A500, A1200 (3.1) and A1200 with OS 3.2, and on DashOS.

### 2.9.1 (2026-11-10)

The language does not change. News in the Amiga package and in Forja, which comes inside it.

- **Forja 0.6.0** updates Dash from the Amiga itself. In the Project menu, "Look for a new version of Dash..."
  asks GitHub and, if there is a newer one, asks whether to install it. It updates the whole Dash drawer: the `dash`
  command, Forja, Inferencia, `lib/` and the examples. It checks everything before changing anything; if something
  arrives damaged, Dash stays as it was. Your own files in the drawer are not touched. When Forja opens it looks
  once a day and only says so in the output (it can be turned off in Preferences). Over ARexx, `ACTUALIZAR`.
- **Forja 0.6.0** has a new button bar: coloured icons with their names, and smaller. The debugger buttons are
  always shown, grey while not debugging, and the one under the pointer lights up.
- The package also brings `dash-2.9.1-amiga.tar`, which is what Forja downloads: each file of the drawer compressed
  on its own, so the Amiga does not need `lha`.
- If you have Dash 2.9.0 or older, install this one by hand (Install from the `.lha`). From 2.9.1 on, Forja brings
  the next ones.
- Tested on the emulated A1200 (FS-UAE) against a copy of GitHub on the PC. Not on a real Amiga.

### 2.9.0 (2026-11-10)

New syntax, a new module and a new function, and two fixes. What compiled before still does the same.

- **New:** `x in ...` tells whether x is in something (requested by David Martínez). `x in (1..10)` and
  `x in (0..20 step 5)` hold the numbers the `for` would give. `x in [1, 5, 9]` or `x in list` look for an equal
  element, and strings are compared by content. `x in text` looks for a piece or a character (`s[0] in "aeiou"`).
  `x in dictionary` looks for a key. `x not in ...` is the opposite.
- **New:** comparisons chain as in Python: `1 <= a <= 10` is `1 <= a and a <= 10`. The middle value cannot call a
  function, because it would run twice: that is an error.
- **New:** `lib/requisitos.dash` reads what a program needs from the `Requires:` line of its `.readme` (the
  Aminet one) and checks on the Amiga what is missing: CPU, FPU, chipset, graphics card, system version, memory and
  libraries. It lets installers know what is missing.
- **New:** `chipset_model()` gives "AGA", "ECS" or "OCS".
- The Amiga package carries its `Dash.readme`, with what Dash needs.
- **Fix:** with `./dash --gcc`, a hand-written list of lists (`[["a", "40"]]`) gave numbers instead of strings.
- **Fix:** with `./dash --gcc`, a program whose only string came from a function (`Print locale_language()`) did
  not link.
- Tested on emulated A500, A1200 (3.1) and A1200 with OS 3.2, and on DashOS.

### 2.8.0 (2026-11-09)

Two new functions and two fixes. What compiled before still does the same.

- **New:** `screen_save_png(file)` saves the front screen, as it looks, to a true colour PNG. It works for screens
  with a palette and for a graphics card's. It gives `false` when memory runs out or the file cannot be written. HAM
  screens do not come out with their colours. It came from Trasfondo's screenshots (asked for by JaviTecH).
- **New:** `rexx_signal()` gives the signal of the `rexx_port` ARexx port, to wait for its commands with
  `mui_wait_event_signals(task_signal() | rexx_signal())` without needing another event (for Tachyon).
- **Fix:** `./dash` made executables the Amiga would not load ("file is not executable") when a very large program
  had more than 65535 references to one same part of itself. Tachyon ran into it.
- `./dash --help` explains `--cpu` and `--fpu`: the values, that the default is the 68000, and that a program built
  for another CPU or with an FPU does not start on a lesser Amiga.
- **Tool:** `tools/emu_run.py` picks the windowless video with `DASH_EMU_SDL_VIDEO`, for Ubuntu's FS-UAE.
- Tested on emulated A500, A1200 (3.1), A1200 with OS 3.2 and the CoffinOS-like Amiga with a graphics card.

### 2.7.0 (2026-11-09)

One new function and two additions to existing ones. What compiled before still does the same.

- **New:** `mui_canvas_take_keys(canvas, true)`: a MUI drawing area gets the window's keys even with the pointer away
  from it, if no other object has the keyboard. It came from Forja's editor, where F5 and F10 only arrived with the
  pointer over the code (reported by David Martínez).
- **New:** `bitmap_create` with depth 0 creates a bitmap like the screen being drawn on, a graphics card's too. It
  is for preparing a drawing out of sight and copying it in one go, without flicker (reported by JaviTecH, for
  Trasfondo's dock).
- **Fix:** `font_use` and `font_style` no longer change the font of the program's public screen
  (`screen_clone_wb`). Window titles showed up in the chosen font.
- The Amiga package comes with Forja 0.5.2: Help or F1 show the help for the name under the cursor (idea by Javier
  R. Santurde "Tolkien"), and F5, F10 and the other editor keys arrive with the pointer anywhere in the window
  (reported by David Martínez).
- **Tool:** `tools/paquete_aminet.py` (formerly under another name) makes, from a drawer and its `paquete.txt`, a program's `.lha` and `.readme`,
  ready for Aminet.
- Tested on emulated A1200 (3.1) and A1200 with OS 3.2.

### 2.6.4 (2026-11-08)

The builtins documentation, expanded, and the fixes that came up while writing it. What compiled before still does
the same.

- **Documentation:** all 961 functions in [BUILTINS.en.md](BUILTINS.en.md) are now explained: what they take, what
  they return and which other functions go with them. Each group starts with an introduction and a complete example.
  Each example is also a test that runs in the emulator. The table shows Dash types (`Int`, `String`...).
- **Fix:** `joy_x` and `joy_y` did not report up or down, and `joy_button` read the second button instead of fire.
- **Fix:** `wait_key` returned 0 if another message arrived before the key, and `wait_click` used all the CPU while
  waiting.
- **Fix:** `gfx_flood` did not fill in a `window_create` window.
- **Fix:** `tilemap_draw` left empty the cells after the first mirrored cell.
- **Fix:** on a screen of your own, `color_pen` gave colour 1 for any colour; `rtg_write_pixel` and `rtg_fill_rect`
  on a palette screen painted almost everything in the last colour. They now use the palette's closest colour.
- **Fix:** `random_range` with `max` below `min` could divide by zero; it now returns `min`.
- **Fix (`./dash --gcc`):** quotes inside an interpolation (`"#{f("x")}"`) were a syntax error. `./dash` already
  got it right.
- **Fix:** a character (`t[i]`) where a string goes, as in `str_find` or `str_replace`, went as a meaningless
  number. It now goes as a one-letter string, on both paths.
- Tested on an emulated A1200 (3.1), A500 and A1200 with OS 3.2.

### 2.6.3 (2026-11-08)

One `./dash --gcc` fix and Forja 0.5.1 in the package. What compiled before still does the same.

- **Fix (`./dash --gcc`):** a program that only used `run_start` and `run_finish` did not link (some runtime string
  functions were missing). `./dash` already got it right.
- The Amiga package brings Forja 0.5.1: while debugging, the code no longer jumps or repaints as a whole on every
  step (reported by David Martínez).
- Tested on an emulated A1200 (3.1).

### 2.6.2 (2026-11-08)

One compiler fix and two tool changes. What compiled before still does the same.

- **Fix (`./dash`):** an interpolation with more than 16 numbers (`"#{a} #{b} ..."`) got some of them wrong: the
  last ones overwrote the first. Found in Forja's map editor. `./dash --gcc` already got it right.
- **Tools:** `tools/emu_run.py --cd FOLDER` mounts that folder as `Proyecto:` and runs the programs in it, so they
  find their files with a relative path.
- **VS Code extension:** the `dash.outputFolder` setting picks where the executables go (an idea of Ferrán
  García), and "Ejecutar en emulador" starts the program in the folder of its `.dash`. It comes with the next
  version of the extension.
- The Amiga package brings Forja 0.5: "Ejecutables en:" in the preferences (an idea of Ferrán García).
- Tested on emulated A1200 (3.1) and A500, both ways.

### 2.6.1 (2026-11-07)

Two fixes. What compiled before still does the same.

- **Fix (`desktop_canvas`):** two programs with a desktop canvas at once (Trasfondo and another) hung the display.
  Now both can run, and each one leaves the backdrop as it was when it ends. Both programs must be built with this
  version or a later one.
- **Fix (sprites):** on a plain PAL or NTSC screen, `sprite_load` warned that it was a graphics card (RTG) screen.
  Found with the example game of the VS Code extension.
- Tested on emulated A1200 (3.1 and 3.2), A500 and CoffinOS.

### 2.6.0 (2026-11-07)

Dropping icons on MUI windows and DashOS's own builtins. What compiled before still does the same.

- **Icons dropped on a MUI window:** `mui_on_drop(object, id)` makes `mui_wait_event()` return `id` when a
  Workbench icon is dropped on that object (on a window, anywhere on it). The paths, with `app_drop()`. Every MUI
  window now takes icons. Tachyon uses it to open a saved page (idea by Ferrán García). Tested with MUI 3.8 and
  MUI 5.
- **DashOS:** 32 builtins of its own (channels, keys, timers, shared memory, processes and groups). They only
  compile for DashOS; on the Amiga they give an error that says so.
- **`return` in `Main`:** without a value it ends the program, now also with `./dash --gcc` (before, only with
  `./dash`).
- Tested on emulated A1200 (3.1 and 3.2) and A500, both ways.

### 2.5.0 (2026-11-07)

Compiler fixes found by Forja, Trasfondo's memory leak and a builtin for the pictures of its dock. What compiled
before still does the same.

- **Pictures at another size:** `image_from_decoded_size(d, width, height)` makes an image from a decoded picture
  (a PNG with transparency, say) at another size, with smooth edges.
- **Fix (memory leak):** builtins that only read their strings got a copy that was never freed when the string was
  computed. Now they get the string as it is: `tooltype`, `date_text`, `file_copy`, `notify`,
  `screen_font_text_width`, `wifi_read`, `net_driver_read`, `rexx_reply`, `dir_change`, `input_text` and the ones
  that load or save files. It was the memory Trasfondo's backdrop lost over the hours (reported by Oskisrp).
- **Fix (`./dash`):** in a very long program, a branch that had to grow could overwrite the next instruction.
- **Fix (`./dash --debug`):** a function nobody calls no longer leaves debug data pointing at another function.
  Forja's debugger could break the program when stepping.
- Tested on emulated A1200 (3.1 and 3.2) and A500, both ways.

### 2.4.0 (2026-11-06)

What Trasfondo 2.2's dock and notifications need. All new features; what already compiled stays the same.

- **Icons at another size:** `icon_draw_size(icon, x, y, width, height)` draws an `icon_load` icon smaller or
  bigger, with soft edges (on true colour screens; on palette ones, at its size and centred).
- **An ARexx port of its own:** `rexx_port(name)` opens it; commands arrive with `rexx_get()` and are answered with
  `rexx_reply(rc, result)`. Before, Dash could only send commands (`rexx_send`). Manual, section 18.
- **Notifications:** `notify(title, text)` leaves a notification on the desktop, with the program's name: to
  Trasfondo's bar by ARexx (port `TRASFONDO`) or, if it isn't running, in its list, which it shows when it starts.
- **Fix:** `run_program` and `run_command` in a program started from the Workbench gave the command only `C:` in
  its path, and so did a Shell opened through `C:WBRun` (Trasfondo's dock). Now they give it a copy of the
  Workbench's path, the same one a double click gives.
- **`wm_bar_gadgets()`:** how far from the right edge the gadgets of the Workbench screen's title bar start (the
  depth gadget), asked to the screen.
- **Pasting in text fields:** in GadTools and ReAction ones (`gt_string`, `gt_integer`, `textfield_create`,
  `integer_create`, `ra_add_string`), right Amiga, left Amiga or Ctrl with V paste the clipboard at the cursor
  (its first line; in a number field, only the digits), with C copy the whole text and with X cut it. Before,
  Amiga + V typed a "v". MUI's already paste by themselves, with right Amiga or Ctrl + V.
- **Fix:** `window_move` just after `window_resize` (or the other way round) gave the window back its old size
  (or place), because the system changes the window later. Now the second one starts from what the first asked
  for. It showed in Trasfondo's bar in the title bar: when it got narrower it left a gap.
- Tested on emulated A1200 (3.1 and 3.2) and A500, through both paths.
- **Fix:** in MUI, a text's colour (`mui_set_text_pen`, a `.dashui`'s `"color"`) uses a pen of the screen on every
  screen. On a 32-bit one with MUI 5 the text stayed dark (Forja).

### 2.3.1 (2026-11-04)

Fixes and the Amiga package with dashgit. Nothing to change in programs.

- **Network with `./dash`:** the direct compiler did not close `bsdsocket.library` at exit. Every program with
  network left it open, and in one Shell FS-UAE refused it from the ninth on.
- **Amiga package:** it brings dashgit, a git written in Dash (`DASH:dashgit`, GPLv2 like git, with
  `DASH:dashgit.LICENSE`; sources at https://github.com/FreeMEM/dashgit). **It is in alpha:** much is still to be
  tested. It brings Forja 0.3, with its Git menu, and the examples' `.dashui` files (without
  `mui_navegador.dashui`, `mui_navegador_editor.dash` did not compile on the Amiga).

### 2.3.0 (2026-11-04)

Dash for DashOS (AArch64), what Trasfondo 2.0's dock and colours ask for and what dashgit, a git written in Dash,
needs. All of it is new; what compiled before stays the same.

- **DashOS:** `./dash --dashos` compiles for DashOS, an AArch64 ELF (little-endian; `--be` big-endian, `--pie` at
  any address), by both paths (`--dashos --gcc`, with clang). Float and Double on the FPU, texts in UTF-8.
  `@amiga struct` and `Ptr X`: views on memory with the 68000's layout, for AmigaOS's structures, with
  `amiga_alloc` and `amiga_free`. On 68k, executables come out as before. Manual, section 25.
- **Windows of other programs and of the Workbench:** `wm_path` (the path of a window's program),
  `file_real_path`, `screen_pixel_rgb` (the screen's colour, whoever drew it), `screen_pen_rgb` (the Workbench's
  colours), `app_window` and `app_drop` (icons dropped on it from the Workbench), `icon_load` and `icon_draw`
  (.info icons as the Workbench draws them, without datatypes) and `window_use` (drawing in the declared window
  again).
- **For git:** `sha1` and `sha1_text`, and bit by bit `sha1_new`, `sha1_add`, `sha1_hex`, `sha1_bytes`...;
  `adler32`, `inflate_used` (where a compressed object ends), `program_exit(rc)` and `locale_gmt_offset`.
- **`./dash --gcc` with C of `@link`:** what is passed to it is no longer kept forever (with `--memcheck`, Tachyon
  left texts and objects alive) and its libraries link in any order and only with what is used.
- **`dash` on the Amiga:** `version dash` gives its version (before, "%s (%d.%d.%d)"), and programs with a catalog
  no longer carry an empty version mark before their own.
- **Installer:** if there is a `DASH:` already, it offers to update that installation where it is; a file in the
  way is moved aside as `.antes`; in `S:User-Startup`, `DASH:` and the Path (also `DASH:Forja` and
  `DASH:Inferencia`: `forja` and `inferencia` from any Shell) only if their drawer is there, so moving the drawer
  no longer stops the boot; Forja's dash path is `DASH:dash`. It brings Forja 0.2 and Inferencia 0.1, with their
  version numbers.
- **MorphOS:** Dash's 68k executables run on MorphOS (Tolkien tried them).
- Tested on emulated A1200 (3.1 and 3.2) and A500, and the installer on Coffin.

### 2.2.0 (2026-11-03)

What Forja's sprite and map editors and Fragua, the games library, need. All of it is new builtins; what compiled
before stays the same, except windows with no screen of their own (below).

- **Tile maps:** `tilemap_create`, `tilemap_load` and `tilemap_save` (IFF `FORM FMAP`, the one of Forja's map
  editor), cells with mirroring (`tilemap_get`, `tilemap_set`), layers (name, type, visible; add, remove, move),
  `tilemap_resize` and objects (`tilemap_object_add`, `_find`, `_x`, `_y`, `_kind`...). `tilemap_draw` and
  `tilemap_draw_masked` draw a piece of the map with a BOB's frames, in one go on the window.
- **Sprites and BOBs:** `sprite_load_attached` (attached 15-colour sprites), `sprite_rgb8`, `sprite_load_colors`,
  `bob_load_colors`, `bob_frame_width` (and `bob_load` reads the frame width Forja saves), `bob_paste` (a frame
  with its mask without saving the background) and `bob_width`, `bob_height`, `bob_frames`.
- **Screens:** `screen_double_buffer` and `screen_flip` (double buffering), `screen_clone_wb` (a public clone of
  the Workbench), `screen_make_default`, `screen_visitors`, `mui_window_screen`, `dialog_screen_mode` and
  `screen_open_mode`. An own screen with no window can now be drawn on (`gfx_rgb8` hung).
- **Windows with no screen of their own:** they open on the default public screen instead of always on the
  Workbench. As long as nobody changes the default public screen, it is the Workbench, as before.
- **Drawing:** `gfx_pens_draw` (a picture of pens in one go, with zoom; on planes, a single blitter copy),
  `color_pen_free`, and `key_down` (whether a key is held down now, for games).
- **For the Amiga:** the package brings Forja with its sprite and map editors.

### 2.1.0 (2026-11-03)

The same `@link` C works on both paths, straight and through C with gcc. It is the step to take programs like
Tachyon to PowerPC.

- **`@link` through C with gcc:** `./dash --gcc` gives the linked C the same runtime functions as the straight
  path (`dl_str_dup`, `dl_arr_get`, `dl_retain`...) and the builtins as `db_name` (`db_time_ms`...). Only the ones
  that C calls go in.
- **`./dash --gcc --cabecera tipos.h programa.dash`:** writes the program's structs as the C path lays them out,
  its constants and the `@export` prototypes, with the same names as the straight path's header. A `Bool` takes
  2 bytes there, so the C is compiled separately for each path, each with its header.
- **`./dash --gcc` from any folder:** before, you had to be in the repository's folder or set `PYTHONPATH`.
- **Constructors:** only the last fields can be left out, and only if they have a default. Before, with a field
  with a default in the middle of the struct, both compilers accepted a call missing a required field after it.
  Now it is an error, as the manual says. A program that compiled like that had its fields shifted.

### 2.0.2 (2026-11-03)

The straight compiler generates faster code. It is now as fast as or faster than the C path (`--gcc`) in almost
everything. Nothing to change in programs.

- **Text:** joining strings (`s = a + b`, `s = "x" + n`, `"...#{x}..."`) takes half the time it did in 2.0.1. It is
  now 9 % faster than through C on an A1200 and 7 % on an A500.
- **Floating point:** half the time of 2.0.1; the same as through C. Calculations that do not change inside a loop
  are done once, before it.
- **Lists:** reading and writing `a[i]` is inline, without calling the runtime: 31 % less time. Still 12-15 %
  slower than through C.
- **Integers:** `r = a + b` is computed in `r`'s register, and division by a constant skips its checks when the
  range is known. Function calls, 8 % faster.

Measured with `tools/comparativa/medir_dash.py` on an emulated A1200 and A500.

### 2.0.1 (2026-11-02)

2.0 goes into `main`. One command, `./dash`, with two paths: straight to hunk (the default) and through C with
gcc (`--gcc`). How to install each one and when to use it: [README, Installation](../README.md#installation).

- **One `dash`:** what was the `./dash1` command in 2.0.0 is now `./dash --gcc`. A program with C inside
  (`@native`, `@c`, `@header`) or a gcc option (`-O`, `-O0`, `--small`, `--multifile`, `--no-hunk`) no longer
  gives an error: `./dash` takes it through C by itself and says so in a line. `./dash --version` says
  "Dash 2.0.1". On the Amiga the command is also called `dash` (it was `dashc`), and its runtimes `dash_*.drt`.
- **Amiberry with JIT no longer closes:** on Amiberry 8.2.2 with JIT, on a PC, the whole emulator closed with
  some programs (Tachyon hit it, inflating with zlib). It is an Amiberry bug
  ([report](https://github.com/BlitterStudio/amiberry/issues/2591)); gcc no longer generates the instructions
  that trigger it (`-fno-branch-count-reg`), also in the straight compiler's runtime. On an A500, some very tight
  loops compiled through C run up to 10 % slower; on an A1200, no clear change.
- **`cpu_start` and `cpu_sample` with several programs at once:** before, two programs measuring the CPU
  (Trasfondo's bar and panel) shared out the tasks and each saw only its own. Now the first one publishes its table
  and the others read it: all of them see every task.
- **VS Code extension:** its tasks, the preview and the debugger use `./dash` and `./dash --gcc`; with a 2.0.0
  they work as before.

### 2.0.0 (2026-10-31, pre-release)

A new compiler. `./dash` is now **dashc**: written in C, it generates the 68000 code itself and links the
executable with its runtime, without gcc or the Python with Lark of before. The 1.x compiler stays, unchanged, as
`./dash1`. The major version goes up because `./dash` no longer compiles programs with C inside them and some options;
`./dash1` compiles them as always. Details in the [manual, section 24](MANUAL_REFERENCIA.en.md#24-dash-20-the-straight-compiler).

- **dashc:** the same language, the same builtins and the same runtime as 1.x, so programs do the same. In Dash's
  test suite every program without C compiles, and those checked in the emulator give the same output as with
  1.x (all but one, because of the emulator's FPU). Building it needs only a C compiler for the PC and Python 3
  (`make -C dashc`). `./dash --version` says "Dash 2.0.0 (dashc)".
- **On the Amiga:** dashc is also compiled for the Amiga (`make -C dashc amiga`, it runs on a 68000) and, from the
  same input file, writes the same executable byte for byte as the PC one. To install it there,
  `dash-2.0.0-amiga.lha` (from `tools/paquete_amiga.py`), with its installer: the Dash drawer and the `DASH:` assign.
- **What to change:** a program with `@native`, `@c` or `@header`, to `./dash1`, or its C into an object with
  `@link` and `@extern`. The options `-O`, `-O0`, `--small`, `--multifile` and `--no-hunk`, to `./dash1`. In both
  cases `./dash` gives an error with the `./dash1` command that does it. `--stack 0` no longer keeps the shell's
  stack.
- **Already compiled C:** `@link "x.o"` or `"libx.a"` links an object or library from the Amiga gcc; `@extern`
  declares its functions (with `Int`, `Bool`, `String`, structs and `Func`); `@export` (new, also in 1.x) lets that
  C call a Dash function by its name. The runtime provides the libc and libm parts that C needs, and
  `dashc --cabecera` writes the program's structs as a C header.
- **dashc options:** `--fpu`, `--cpu`, `--memcheck` (also together with `--fpu`), `--stack`, `--profile` and
  `--debug`, which prepares the program for the new debugger.
- **New debugger:** the `dbg_*` builtins debug, from another program, one compiled with `./dash --debug`
  (breakpoints, stepping, stack, variables, registers and memory). It does not use the CPU's trace mode, which
  Emu68 does not have.
- **`task_start`** accepts a Dash function; dashc checks at compile time that it does not create strings, lists
  or structs (it runs at the same time as the program).
- **New builtins (also in 1.x), 836 in all:** PNG, JPEG, GIF, BMP, WebP and SVG images decoded by the program,
  without datatypes (`image_decode`); TrueType, WOFF and WOFF2 fonts (`font_from_ttf`); network in a separate
  task (`net_bg_*`); gzip and zlib (`inflate_auto`); system and program (`time_unix`, `run_command`,
  `program_path`, `cpu_model`...); the system's tasks, ports and assigns (`tasks_read`, `ports_read`,
  `assigns_read`); ARexx (`rexx_send`); environment variables (`env_get`, `env_set`); memory (`mem_puddle`,
  `mem_trim`); other programs' windows, for tests (`window_find`, `input_menu`...); a window manager (`wm_*`);
  the debugger (`dbg_*`) and more MUI.
- **Windows (also in 1.x):** `On RightClick` (with `rmbtrap`), `On Inactive` and windows without a title bar
  (`title ""`).
- **Memory of linked C:** dashc's `malloc` for that C uses an exec pool, and the `FreePooled` of exec 40
  (Kickstart 3.1) could give back to the system a piece of the pool with blocks still in use, depending on what
  was in that memory before. dashc prevents it.
- **VS Code:** the tasks (compile, run in the emulator, with memory checking or with profiling) and the MUI preview
  ("Ver en Amiga") compile with `./dash`, and with `./dash1` if the program has C (`DASH_FALLBACK_DASH1=1` in
  `./dash`). So does the debugger (F5): it compiles with `./dash --debug` and debugs on the emulated Amiga with the
  new debugger, through `tools/amiga/dbgserver.dash`, which drives it with the `dbg_*` and talks to VS Code over
  the network. A program with C stays with `./dash1 --debug` and gdb, as before.
- **Measurements:** the executables of the test programs usually come out somewhat smaller than with gcc, though
  some are larger. In Tachyon, for now, slower than 1.x in almost every phase (up to 18 %, on an emulated A1200).
- Tested on emulated A1200 and A500 (FS-UAE).

### 1.0.1 (2026-10-28)

Faster programs that use less memory. Nothing in the language changes: what compiled with 1.0.0 compiles the same.
Details and measurements in [RECURSOS_LOOP.md](RECURSOS_LOOP.md) ("Tercera ronda", in Spanish).

- **Strings:** each string keeps its length and `s = a + b` is written in place in `s` when it fits. Joining a
  string and a number is 17 % faster; interpolation, 8 %.
- **Dictionaries:** literal keys carry their hash computed at compile time. Looking up with a literal key is
  34-41 % faster.
- **Comparing with a literal:** `s == "hello"` checks the first character before calling `strcmp`. A chain of
  comparisons is 54 % faster.
- **Float:** on a 68020, 030 or 040, multiplication uses the processor's 32-bit instruction: 20 % faster. On the
  68000, 2 % slower (the cost of checking the processor).
- **Memory:** each program uses 8 KB less (the stack for processor exceptions is no longer separate).
- **RTG:** the desktop canvas without a backdrop no longer reads from the graphics card when it updates.
- **Cost:** executables are 1.8 % larger; returning a string and creating a struct with a string, 2-3 % slower.
- Not tested on a 68060 or on real hardware.

### 1.0.0 (2026-10-27)

The first version with a number. It gathers everything done so far (full log in [ROADMAP.md](ROADMAP.md)):

- **Language:** inferred types, `Int`, `Float` (in software) and `Fixed` (16.16), strings with interpolation,
  typed lists and dictionaries, structs with methods and interfaces, functions as values and lambdas, modules with
  a private part, automatic memory without a garbage collector (per-iteration temporaries and reference counts).
- **No Gurus from a slip:** a field of `nil` or a processor exception ends the program with a message and the
  normal clean-up; `--memcheck` checks memory and `--debug` stops in the debugger.
- **686 builtins** (94 of them MUI): Intuition, GadTools, ReAction, MUI 3.8 and 5, graphics (also RTG), sprites,
  Copper, Blitter, audio and ProTracker modules, IFF and datatypes, network (TCP, UDP and TLS with AmiSSL),
  processes, commodities, language catalogs, the clipboard, the Workbench backdrop and system monitors. List in
  [BUILTINS.en.md](BUILTINS.en.md).
- **Tools:** catalogs without FlexCat (`tools/catalogo.py`), the emulator without a window (`tools/emu_run.py`),
  benchmarks and the visual editor of MUI windows (`.dashui`).
- **VS Code:** colours, errors as you type, completion, compiling and running on the emulated Amiga, debugging
  (also on a real Amiga over the network) and the MUI visual editor. From this version it tells you about new
  versions of Dash.
- **What programs need:** Kickstart 3.0 and a 68000; MUI and TLS need a 68020. `--cpu 68020` to `68060` tunes
  the code for each processor.
- **To compile:** Python 3 with Lark and bebbo's Amiga gcc (6.5); see [INSTALACION.en.md](INSTALACION.en.md).
