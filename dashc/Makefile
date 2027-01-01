# dashc: prueba de concepto de Dash autosuficiente (genera ejecutables de Amiga sin compilador de C).
#   make            dashc para este ordenador (solo hace falta un compilador de C del PC)
#   make amiga      dashc que corre en el Amiga (gcc de bebbo)
#   make runtime    rehace runtime/dashrt.o (gcc de bebbo y el Dash de Python); va en git para no necesitarlos
#   make test       compila tests/*.dash con dashc y con ./dash y compara su salida en FS-UAE
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -std=c99
# la fecha de la versión de dash ($VER: para la orden Version del Amiga)
FECHA := $(shell date +%-d.%-m.%Y)
CFLAGS += -DDASH_FECHA='"$(FECHA)"'
AMIGA = /opt/amiga/bin/m68k-amigaos-
# los literales Double, con el s2d de Ryu (exacto; el strtod de libnix falla en la última cifra)
RYU = -I../runtime/ryu ../runtime/ryu/dash_ryu.c
# zlib para descomprimir el runtime de --memcheck (build/rt_blob.c): la de runtime/zlib, solo lo de inflate
Z = ../runtime/zlib
ZLIB = -DZ_PREFIX -DNO_GZIP -I$(Z) $(Z)/inflate.c $(Z)/inftrees.c $(Z)/inffast.c $(Z)/zutil.c $(Z)/adler32.c $(Z)/crc32.c
SRC = src/main.c src/util.c src/lexer.c src/parser.c src/gen68k.c src/hunk.c src/dashui.c src/asm68k.c
# (lo que gen68k.c incluye)
INC = src/efectos.c src/nonil.c src/orden.c

dashc: $(SRC) $(INC) src/dashc.h src/t68k_base.c src/t68k_ops.c src/t68k_arith.c src/t68k_opt.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c
	$(CC) $(CFLAGS) -o $@ $(SRC) build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c $(RYU) $(ZLIB)

# dashc para DashOS (AArch64, little-endian o con --be big-endian; docs/AARCH64_LOOP.md): el mismo recorrido con el generador de ARM; escribe
# un objeto ELF que se enlaza con el runtime para ARM
dashc-a64: $(SRC) $(INC) src/elf.c src/dashc.h src/ta64_base.c src/ta64_ops.c src/t64_lit.c src/ta64_arith.c src/ta64_opt.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c
	$(CC) $(CFLAGS) -DDASH_A64 -o $@ $(SRC) src/elf.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c $(RYU) $(ZLIB)

# dashc para x86-64 (Dash 3.0, docs/DASH3_LOOP.md, E2): el mismo recorrido con el generador de Intel; el objeto ELF
# se enlaza con el runtime de escritorio (la libc del sistema)
dashc-x64: $(SRC) $(INC) src/elf.c src/coff.c src/dashc.h src/tx64_base.c src/tx64_ops.c src/t64_lit.c src/tx64_arith.c src/tx64_opt.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c
	$(CC) $(CFLAGS) -DDASH_A64 -DDASH_X64 -o $@ $(SRC) src/elf.c src/coff.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c $(RYU) $(ZLIB)

# dashc para PowerPC (AmigaOS 4 y MorphOS, docs/PPC_LOOP.md): el objeto ELF de 32 bits se enlaza con el runtime de cada uno
dashc-ppc: $(SRC) $(INC) src/elf.c src/enlaza_ppc.c src/dashc.h src/tppc_base.c src/tppc_ops.c src/tppc_arith.c src/tppc_opt.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c
	$(CC) $(CFLAGS) -DDASH_PPC -o $@ $(SRC) src/elf.c src/enlaza_ppc.c build/rt_blob.c build/rt_fpu_blob.c build/rt_fpu_mc_blob.c build/builtins_tab.c $(RYU) $(ZLIB)

amiga: build/dashc.amiga
# (los runtimes de --memcheck y --fpu van aparte, en build/dashc_mc.drt y build/dashc_fpu.drt: se copian junto a dashc)
# -fomit-frame-pointer: sin link/unlk en cada función (un 4 % menos al compilar en un A1200, docs/DASHC_LOOP.md)
AMIGA_DEPS = $(SRC) $(INC) src/dashc.h build/rt_blob_amiga.c build/rt_fpu_blob_amiga.c build/rt_fpu_mc_blob_amiga.c build/dashc_mc.drt build/dashc_fpu.drt build/dashc_fpu_mc.drt build/builtins_tab.c
AMIGA_CC = -O2 -fomit-frame-pointer -noixemul -std=c99 -fno-branch-count-reg -DDASH_FECHA='"$(FECHA)"'
AMIGA_IN = $(SRC) build/rt_blob_amiga.c build/rt_fpu_blob_amiga.c build/rt_fpu_mc_blob_amiga.c build/builtins_tab.c $(RYU) $(ZLIB) \
	build/softfloat_df.o build/softfloat.o build/fastfp.o -lm   # (el float por software, como ./dash: el de la ROM se cuelga en FS-UAE)
build/dashc.amiga: $(AMIGA_DEPS)
	$(AMIGA)gcc -m68000 $(AMIGA_CC) -o $@ $(AMIGA_IN)
# para 68020 o más (no va en el paquete: solo un 3 % más rápido que el de 68000 en un A1200)
amiga020: build/dashc020.amiga
build/dashc020.amiga: $(AMIGA_DEPS)
	$(AMIGA)gcc -m68020 $(AMIGA_CC) -o $@ $(AMIGA_IN)

# lo que pide y devuelve cada builtin (la tabla va en git: no hace falta Python para construir dashc)
build/builtins_tab.c: runtime/builtins_tab.c
	@mkdir -p build
	cp runtime/builtins_tab.c $@

# los dos runtimes dentro de dashc, ya preparados (dashc --preparar: leídos, con los textos troceados y los
# nombres atados; si no, eso costaba 5 s en cada compilación en un A1200): el normal tal cual y el de --memcheck
# comprimido. build/preparar es dashc sin runtime dentro.
build/rt_stub.c:
	@mkdir -p build
	echo 'const unsigned char rt_normal[1], rt_mc_z[1], rt_fpu[1], rt_fpu_mc[1]; const unsigned int rt_normal_len, rt_mc_zlen, rt_mc_len, rt_fpu_len, rt_fpu_mc_len;' > $@
build/preparar: $(SRC) $(INC) src/dashc.h build/rt_stub.c build/builtins_tab.c
	$(CC) $(CFLAGS) -o $@ $(SRC) build/rt_stub.c build/builtins_tab.c $(RYU) $(ZLIB)
build/dashrt.drt: runtime/dashrt.o build/preparar
	build/preparar --preparar $< $@
build/dashrt_mc.drt: runtime/dashrt_mc.o build/preparar
	build/preparar --preparar $< $@
build/rt_blob.c: build/dashrt.drt build/dashrt_mc.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py build/dashrt.drt build/dashrt_mc.drt > $@
build/rt_blob_amiga.c: build/dashrt.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py build/dashrt.drt - > $@
build/dashc_mc.drt: build/dashrt.drt build/dashrt_mc.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py build/dashrt.drt build/dashrt_mc.drt $@
build/dashrt_fpu.drt: runtime/dashrt_fpu.o build/preparar
	build/preparar --preparar $< $@
build/rt_fpu_blob.c: build/dashrt_fpu.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu $< > $@
build/rt_fpu_blob_amiga.c: runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu - - > $@
build/dashc_fpu.drt: build/dashrt_fpu.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu $< $@
build/dashrt_fpu_mc.drt: runtime/dashrt_fpu_mc.o build/preparar
	build/preparar --preparar $< $@
build/rt_fpu_mc_blob.c: build/dashrt_fpu_mc.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu-mc $< > $@
build/rt_fpu_mc_blob_amiga.c: runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu-mc - - > $@
build/dashc_fpu_mc.drt: build/dashrt_fpu_mc.drt runtime/rt_blob.py
	python3 runtime/rt_blob.py --fpu-mc $< $@

# el runtime de ./dash (gen_lib.py), compilado y con lo que necesita: runtime/build_lib.py
runtime:
	python3 runtime/build_lib.py
	python3 runtime/gen_builtins_tab.py runtime/builtins_tab.c

test: dashc
	python3 tests/run.py

clean:
	rm -rf dashc build

.PHONY: amiga runtime test clean
