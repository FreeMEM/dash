/* Generador de x86-64 de dashc (docs/DASH3_LOOP.md, fase E2): las optimizaciones que el recorrido pide por su
   nombre. Las del 68000 (divisiones y multiplicaciones de 16 bits) no hacen falta en x86-64. */

static int gen_ranged(Node *n) { (void)n; return 0; }

static int arg_direct(Node *e, int i) { (void)e; (void)i; return 0; }
static int args_pushed(Node **a, int n, const char *str) { (void)a; (void)n; (void)str; return 0; }
