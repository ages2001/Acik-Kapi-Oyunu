/*
 * rexldrc.c - REXLDR.COM: REXLDR for a command prompt
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   REXLDR java -version            typed at a command prompt
 *   REXLDR javac Hello.java > log   output, input and exit code as usual
 *
 * REXLDR.EXE is a Windows program: started from a command prompt it has no
 * console to hand on, so a text program got a window of its own, which closed
 * with its last line, and the prompt did not wait.  REXLDR.COM is the same
 * program (rexldr.c) as a console program - a 32-bit one, the name only makes
 * CMD.EXE choose it when "REXLDR" is typed without an extension.  A text
 * program runs in this console and REXLDR waits for it and passes its exit
 * code on; a Windows program is started and the prompt comes back, as it is
 * without RetroExtender.
 */
#define REX_CONSOLE 1
#include "rexldr.c"
