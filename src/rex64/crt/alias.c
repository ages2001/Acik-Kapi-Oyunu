/* RetroExtender - REX64: setjmp by the names Wine's sources use (mkwine64.sh)
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
__asm__(".text\n.globl __wine_setjmpex\n__wine_setjmpex: jmp _setjmpex\n.globl __wine_longjmp\n__wine_longjmp: jmp rex_jump\n");
