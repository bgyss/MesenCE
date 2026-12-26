/* The 68000 in one file, but with its instructions in 2 functions: Clang needs more than 10 minutes to compile Beetle Saturn's
 * version with a single function. (Beetle Saturn has the 2 functions in files of their own, which can't be linked on Linux: both
 * define the same other functions.) */

#define M68K_SPLIT_SWITCH
#include "../src/mednafen/hw_cpu/m68k/m68k.c"
#include "../src/mednafen/hw_cpu/m68k/m68k_instr_split0.c"
#include "../src/mednafen/hw_cpu/m68k/m68k_instr_split1.c"
