/* Lo que los diálogos de ficheros (dialogos.c) piden a un programa con ventanas de SDL. Lo incluyen kit_ventanas.c,
   amiga_gui.c y amiga_gl.c: un programa puede llevar varios, por eso son débiles. En Windows no hace falta: el diálogo
   atiende él mismo las ventanas del programa y el aviso es un MessageBox */
#ifndef _WIN32
__attribute__((weak)) void dash_sdl_atiende(void);
__attribute__((weak)) void dash_sdl_aviso(const char *titulo, const char *texto);

/* Contesta al escritorio; lo que llegue (clics, teclas) queda en la cola de SDL para después */
void dash_sdl_atiende(void) { SDL_PumpEvents(); }

void dash_sdl_aviso(const char *titulo, const char *texto)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, titulo, texto, NULL);
}
#endif
